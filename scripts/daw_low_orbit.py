#!/usr/bin/env python3
"""Populate an empty DAW session with the 24-bar Low Orbit arrangement on macOS."""

import argparse
from pathlib import Path

from cycle_automation_support.session import Session
from daw_demo import CYCLE, populate_instruments

DLS = "AudioUnit:Synths/aumu,dls ,appl"
EQ = "AudioUnit:Effects/aufx,nbeq,appl"
DELAY = "AudioUnit:Effects/aufx,dely,appl"
LIMITER = "AudioUnit:Effects/aufx,lmtr,appl"
ROOM = "AudioUnit:Effects/aufx,mrev,appl"


def sequence(track, bars, variant):
    notes = []
    for bar in range(bars):
        root = [38, 34, 41, 36][(bar + variant) % 4]

        def note(step, pitch, length, velocity=82):
            notes.append(dict(beat=bar * 4 + step / 4, duration=length / 4, pitch=pitch, velocity=velocity))

        if track == "bass":
            for step, pitch, length in [(0, 0, 2.8), (3, 0, .8), (4, 7, 1.6), (6, 12, 1.8),
                                        (9, 7, 1.7), (12, 3, 2.6), (15, 2, .8)]:
                note(step, root + pitch, length, 108 - step * 13 % 50)
        elif track == "arp":
            for step in range(16):
                note(step, root + 24 + [0, 3, 7, 12, 10, 7, 3, 7][step % 8], .65, 58 + step * 11 % 38)
        elif track == "keys":
            for interval in [0, 7, 15 if root == 38 else 16]:
                note(0, root + 12 + interval, 7)
                note(10, root + 12 + interval, 5, 68)
        elif track == "pad":
            for interval in [0, 7, 12, 19]:
                note(0, root + interval, 15.9, 56)
        elif track == "drums":
            for step in range(0, 16, 2):
                if step % 4 == 0:
                    note(step, 36 if step % 8 == 0 else 38, 1.5, 98)
                if variant:
                    note(step, 42, .65, 58)
    return notes


def arrangement():
    commands = [dict(type="renameProject", name="Low Orbit"),
                dict(type="setLoop", enabled=True, startBeat=32, endBeat=48)]
    parts = [
        ("Bass", CYCLE, -8, [EQ, DELAY], [(0, 4, "Pulse A"), (4, 4, "Pulse B"), (8, 4, "Pulse A"),
                                       (12, 4, "Pulse B"), (18, 4, "Pulse A"), (22, 2, "Fill")]),
        ("Arp", CYCLE, -13, [DELAY], [(4, 4, "Orbit"), (8, 4, "Orbit II"), (12, 4, "Orbit"),
                                     (16, 2, "Turn"), (20, 4, "Orbit II")]),
        ("Keys", DLS, -12, [], [(0, 4, "Voicing A"), (4, 4, "Voicing B"), (10, 6, "Open chords"),
                               (16, 4, "Voicing A"), (20, 4, "Voicing B")]),
        ("Pad", DLS, -16, [ROOM], [(2, 6, "Drift"), (8, 8, "Horizon"), (18, 6, "Drift")]),
        ("Drums", DLS, -8, [], [(0, 4, "Kick"), (4, 4, "Groove"), (8, 4, "Groove II"),
                               (12, 4, "Groove II"), (16, 2, "Break"), (18, 4, "Groove"), (22, 2, "Fill")]),
    ]
    for name, instrument, gain, effects, clips in parts:
        track = name.lower()
        commands.extend([dict(type="addTrack", trackId=track, name=name, channel=10 if track == "drums" else 1),
                         dict(type="loadInstrument", trackId=track, plugin=instrument),
                         dict(type="setTrackGain", trackId=track, gain=gain)])
        commands.extend(dict(type="addEffect", trackId=track, plugin=effect) for effect in effects)
        for bar, bars, title in clips:
            values = [20, 27, 74, 85, 61, 48, 67, 101, 92, 36, 24]
            commands.append(dict(type="createClip", trackId=track, clipId=f"{track}-{bar}", name=title,
                                 startBeat=bar * 4, lengthBeats=bars * 4,
                                 notes=sequence(track, bars, int(title.endswith(("B", "II")) or track == "drums" and bar > 0)),
                                 cc=[dict(beat=i * bars * .4, controller=1, value=v) for i, v in enumerate(values)]))
    commands.extend(dict(type="addEffect", trackId="master", plugin=plugin) for plugin in [EQ, LIMITER])
    return commands


def populate(session):
    populate_instruments(session, arrangement(), [CYCLE, DLS, EQ, DELAY, LIMITER, ROOM],
                         {"bass": "SimpleBass", "arp": "Plucked"})
    session.command(dict(type="selectClip", clipId="bass-8"))
    session.command(dict(type="seek", beat=38))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("socket", type=Path)
    with Session(parser.parse_args().socket) as client:
        populate(client)
