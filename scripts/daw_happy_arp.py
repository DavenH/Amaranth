#!/usr/bin/env python3
"""Arrange the factory Happy Arp MIDI in an empty DAW session. Requires mido."""

import argparse
from pathlib import Path

import mido

from cycle_automation_support.profiles import ROOT
from cycle_automation_support.session import Session
from daw_demo import CYCLE, populate_instruments

SOURCE = ROOT / "cycle-v2/content/midi/happy-arp.mid"
PRESETS = {"bass": "Subbass", "counter": "Plucked2", "lead": "Plucked"}
PHRASE_BEATS = 16


def voices(midi):
    parts = {key: [] for key in PRESETS}
    for track in midi.tracks:
        tick = 0
        held = {}
        for event in track:
            tick += event.time
            if event.type not in ("note_on", "note_off"):
                continue
            key = event.channel, event.note
            if event.type == "note_on" and event.velocity:
                held[key] = tick, event.velocity
                continue
            start, velocity = held.pop(key)
            # Plunk's two voices overlap in pitch, but the quieter answer tops
            # out at velocity 84 and the theme starts at 103.
            if track.name == "Bass":
                part = "bass"
            elif track.name == "Plunk":
                part = "lead" if velocity >= 103 else "counter"
            else:
                raise ValueError(f"Unexpected pitched track {track.name}")
            parts[part].append((start, event.note, tick - start, velocity))
        if held:
            raise ValueError(f"Unterminated notes in {track.name}")
    return {key: sorted(notes) for key, notes in parts.items()}


def placements(part, notes, ticks):
    span = PHRASE_BEATS * ticks
    patterns = {}
    for index in range(8):
        start = index * span
        clip = f"{part}-{index + 1}"
        phrase = [(s - start, pitch, duration, vel) for s, pitch, duration, vel in notes
                  if start <= s < start + span]
        # The last bass and counterline releases are one tick early. Keep the
        # pattern intact and shorten only that placement's playback window.
        trim = index == 7 and part in ("bass", "counter")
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
            title = {"bass": "Pulse", "counter": "Answer", "lead": "Arp"}[part]
            if part != "bass":
                title += " " + chr(ord("A") + len(patterns))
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
    for part, name, gain, pan in [("bass", "Bass", -6, 0), ("counter", "Counterline", -12, -.16),
                                  ("lead", "Lead", -8.5, .1)]:
        commands.extend([dict(type="addTrack", trackId=part, name=name),
                         dict(type="loadInstrument", trackId=part, plugin=CYCLE),
                         dict(type="setTrackGain", trackId=part, gain=gain),
                         dict(type="setPan", trackId=part, pan=pan)])
        commands.extend(placements(part, parts[part], midi.ticks_per_beat))
    return commands


def populate(session):
    populate_instruments(session, arrangement(), [CYCLE], PRESETS)
    session.command(dict(type="selectClip", clipId="lead-1"))
    session.command(dict(type="seek", beat=0))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("socket", type=Path)
    with Session(parser.parse_args().socket) as client:
        populate(client)
