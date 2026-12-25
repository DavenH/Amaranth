#!/usr/bin/env python3
"""Arrange the factory Happy Arp MIDI in an empty DAW session. Requires mido."""

import argparse
import time
from pathlib import Path

import mido

from cycle_automation_support.profiles import ROOT
from cycle_automation_support.session import Session

CYCLE = str(ROOT / "build/plugin-debug/cycle/Cycle.vst3")
SOURCE = ROOT / "cycle-v2/content/midi/happy-arp.mid"
THEME = SOURCE.with_name("happy-sweet.mid")
PRESETS = {"lead": "Plucked", "bass": "SimpleBass", "backing": "Plucked2"}
PHRASE_BEATS = 16
INTRO_PHRASES = 4


def track_notes(midi, name):
    track = next(track for track in midi.tracks if track.name == name)
    tick = 0
    held = {}
    notes = []
    for event in track:
        tick += event.time
        if event.type not in ("note_on", "note_off"):
            continue
        key = event.channel, event.note
        if event.type == "note_on" and event.velocity:
            held[key] = tick, event.velocity
        else:
            start, velocity = held.pop(key)
            notes.append((start, event.note, tick - start, velocity))
    if held:
        raise ValueError(f"Unterminated notes in {name}")
    return sorted(notes)


def voices(midi):
    theme = mido.MidiFile(THEME)
    if theme.ticks_per_beat != midi.ticks_per_beat:
        raise ValueError("Happy Sweet and Happy Arp must use the same tick resolution")
    span = PHRASE_BEATS * midi.ticks_per_beat
    entrance = INTRO_PHRASES * span
    # The later lead is an octave up with different velocities on its quieter notes.
    melody = {(s, p, d) for s, p, d, _ in track_notes(theme, "Plunk 1")}
    parts = {key: [] for key in PRESETS}
    for note in track_notes(midi, "Plunk"):
        start, pitch, duration, _ = note
        octave = 12 if start >= entrance else 0
        if (start % span, pitch - octave, duration) in melody:
            parts["lead"].append(note)
        elif start >= entrance:
            parts["backing"].append(note)
    if len(parts["lead"]) != 8 * len(melody):
        raise ValueError("Incomplete Happy Sweet phrase in Happy Arp")
    parts["bass"] = [(s, p + 12, d, v) for s, p, d, v in track_notes(midi, "Bass") if s >= entrance]
    return parts


def placements(part, notes, ticks):
    span = PHRASE_BEATS * ticks
    patterns = {}
    for index in range(8):
        start = index * span
        clip = f"{part}-{index + 1}"
        phrase = [(s - start, pitch, duration, vel) for s, pitch, duration, vel in notes
                  if start <= s < start + span]
        if not phrase:
            continue
        # The last bass and backing releases are one tick early. Keep the
        # pattern intact and shorten only that placement's playback window.
        trim = index == 7 and part in ("bass", "backing")
        if trim:
            beat, pitch, length, vel = phrase[-1]
            if beat + length != span - 1:
                raise ValueError("Unexpected final release")
            phrase[-1] = beat, pitch, length + 1, vel
        signature = tuple(phrase)
        if signature in patterns:
            yield dict(type="duplicateClip", clipId=patterns[signature], newId=clip,
                       startBeat=start / ticks)
        else:
            title = {"bass": "Pulse", "backing": "Answer", "lead": "Sweet"}[part]
            if part == "lead":
                title += " B" if patterns else " A"
            patterns[signature] = clip
            events = [dict(beat=s / ticks, pitch=p, duration=d / ticks, velocity=v)
                      for s, p, d, v in phrase]
            yield dict(type="createClip", trackId=part, clipId=clip, name=title,
                       startBeat=start / ticks, lengthBeats=PHRASE_BEATS, notes=events)
        if trim:
            yield dict(type="resizeClip", clipId=clip, lengthBeats=(span - 1) / ticks)


def arrangement():
    midi = mido.MidiFile(SOURCE)
    parts = voices(midi)
    tempo = next(event.tempo for event in midi if event.type == "set_tempo")
    commands = [dict(type="renameProject", name="Happy Arp"),
                dict(type="setTempo", tempo=round(mido.tempo2bpm(tempo))),
                dict(type="setLoop", enabled=False, startBeat=0, endBeat=128)]
    for part, name, gain, pan in [("lead", "Lead", -9, 0), ("bass", "Bass", -10, 0),
                                  ("backing", "Backing", -12, -.16)]:
        commands.extend([dict(type="addTrack", trackId=part, name=name),
                         dict(type="loadInstrument", trackId=part, plugin=CYCLE),
                         dict(type="setTrackGain", trackId=part, gain=gain),
                         dict(type="setPan", trackId=part, pan=pan)])
        commands.extend(placements(part, parts[part], midi.ticks_per_beat))
    return commands


def populate(session):
    def call(op, **kwargs):
        return session.command(dict(type=op, **kwargs), timeout=60)["result"]["data"]

    def wait(op, **kwargs):
        deadline = time.monotonic() + 120
        while time.monotonic() < deadline:
            state = call(op, **kwargs)
            if not state.get("loading") and state.get("status") != "running":
                if state.get("error") or state.get("errors"):
                    raise RuntimeError(state.get("error") or state.get("errors"))
                return
            time.sleep(.2)
        raise TimeoutError(op)

    if len(call("inspectProject")["project"]["children"]) > 1:
        raise ValueError("This demo needs an empty project")
    known = {p["path"] for p in call("listPlugins")["plugins"]}
    if CYCLE not in known:
        wait("getScanStatus", **call("scanPlugins", path=CYCLE))
    call("batch", commands=arrangement())
    wait("inspectProject")
    for track, name in PRESETS.items():
        programs = call("listPrograms", trackId=track)
        call("selectProgram", trackId=track, index=programs.index(name))
    call("selectClip", clipId="lead-1")
    call("seek", beat=0)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("socket", type=Path)
    with Session(parser.parse_args().socket) as client:
        populate(client)
