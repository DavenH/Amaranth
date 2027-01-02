#!/usr/bin/env python3
"""Publish signed Amaranth release VST3s for the current macOS user."""

import argparse
import contextlib
import json
import plistlib
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

from plugin_build import MANIFEST, ROOT, git

LIBRARY = Path.home() / "Library"
PLUGINS = LIBRARY / "Audio/Plug-Ins/VST3/Amaranth"
STATE = LIBRARY / "Application Support/Amaranth/Plugin Builds"
OUTPUT = ROOT / "build/plugin-publish"
HISTORY_SIZE = 3
EFFECTS = ("Balance", "Bitcrusher", "Chorus", "Delay", "Distortion", "Equalizer", "Maximizer", "Reverb", "Ring Modulator")
GROUPS = {
    "cycle": ("Cycle", ["cycle/Cycle.vst3"]),
    "cycle-v2": ("CycleV2", ["cycle-v2/CycleV2.vst3"]),
    "effects": ("AmaranthEffects", [f"effects/VST3/Amaranth {name}.vst3" for name in EFFECTS]),
}


def info(bundle):
    return plistlib.loads((bundle / "Contents/Info.plist").read_bytes())


def describe(bundle):
    if not bundle.exists():
        return "none"
    if (bundle / MANIFEST).is_file():
        data = json.loads((bundle / MANIFEST).read_text())
        dirty = " modified" if data["modified"] else ""
        return (f'{data["release"]}.{data["build"]}  {data["revision"][:8]}{dirty}'
                f'  {data["configuration"]}  {data["fingerprint"][:12]}')
    legacy = info(bundle)
    return f'{legacy["CFBundleShortVersionString"]} (bundle {legacy["CFBundleVersion"]})'


@contextlib.contextmanager
def publication(state):
    import fcntl

    state.mkdir(parents=True, exist_ok=True)
    with (state / "lock").open("a") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        yield


def reserve(state, directory):
    counter = state / "last-build"
    last = int(counter.read_text()) if counter.exists() else 0
    for _, paths in GROUPS.values():
        for path in paths:
            bundle = directory / Path(path).name
            if bundle.exists():
                value = str(info(bundle)["CFBundleVersion"])
                if value.isdecimal():
                    last = max(last, int(value))
    number = max(last + 1, 2603 + int(git("rev-list", "--count", "HEAD") or 503))
    pending = counter.with_suffix(".tmp")
    pending.write_text(f"{number}\n")
    pending.replace(counter)
    return number


def build(groups, number):
    targets = [GROUPS[group][0] for group in groups]
    subprocess.run(["cmake", "--preset", "plugin-release", "-B", OUTPUT,
                    f"-DAMARANTH_BUILD_NUMBER={number}",
                    "-DBUILD_EFFECTS=" + ("ON" if "effects" in groups else "OFF")], cwd=ROOT, check=True)
    subprocess.run(["cmake", "--build", OUTPUT, "--parallel", "10", "--target", *targets],
                   cwd=ROOT, check=True)


def prepare(source, candidate, number):
    shutil.copytree(source, candidate, symlinks=True)
    if number is not None:
        manifest = candidate / MANIFEST
        data = json.loads(manifest.read_text())
        if data["build"] != number or data["configuration"] != "Release":
            raise ValueError(f"Stale build at {source}")
        data["published"] = True
        manifest.write_text(json.dumps(data, indent=2) + "\n")
        if candidate.name == "Cycle.vst3":
            content = ROOT / "cycle/content"
            resources = manifest.parent
            shutil.copytree(content / "mesh", resources / "mesh")
            presets = resources / "presets"
            presets.mkdir()
            for preset in (content / "presets").glob("*.cyc"):
                shutil.copy2(preset, presets)
        subprocess.run(["codesign", "--force", "--sign", "-", candidate], check=True)
    subprocess.run(["codesign", "--verify", "--strict", candidate], check=True)


def publish(paths, number, directory, state, rollback=1):
    directory.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=state) as staging:
        changes = []
        for path in paths:
            name = Path(path).name
            target = directory / name
            history = state / name.removesuffix(".vst3")
            history.mkdir(exist_ok=True)
            backups = sorted((p for p in history.glob("*.vst3") if p.stem.isdecimal()),
                             key=lambda p: int(p.stem), reverse=True)
            if target.is_symlink() or (target.exists() and not (target / "Contents/MacOS" / target.stem).is_file()):
                raise ValueError(f"Unexpected installation at {target}")
            if number is None and len(backups) < rollback:
                raise ValueError(f"No installation {rollback} builds back for {name}")
            candidate = Path(staging) / name
            prepare(OUTPUT / path if number is not None else backups[rollback - 1], candidate, number)
            backup = history / f"{time.time_ns()}.vst3" if target.exists() else None
            changes.append((candidate, target, backup, describe(target), describe(candidate), backups))

        # Finish signing the entire set before touching any live bundle.
        with contextlib.ExitStack() as undo:
            for candidate, target, backup, *_ in changes:
                if backup:
                    target.rename(backup)
                    undo.callback(backup.rename, target)
                candidate.rename(target)
                undo.callback(target.rename, candidate)
            undo.pop_all()

        for _, target, backup, before, after, backups in changes:
            if number is None:
                shutil.rmtree(backups.pop(rollback - 1))
            if backup:
                backups.insert(0, backup)
            for expired in backups[HISTORY_SIZE:]:
                shutil.rmtree(expired)
            print(f"{target.stem}\n  Previous   {before}\n  Installed  {after}"
                  f"\n  Signature  Verified\n  Location   {target}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("product", choices=[*GROUPS, "all"])
    parser.add_argument("--rollback", nargs="?", type=int, const=1, choices=range(1, HISTORY_SIZE + 1),
                        help="Restore a previous installation (default: one build back)")
    args = parser.parse_args()
    if sys.platform != "darwin":
        parser.error("Local VST3 deployment requires macOS")
    groups = list(GROUPS) if args.product == "all" else [args.product]
    with publication(STATE):
        number = None
        if not args.rollback:
            number = reserve(STATE, PLUGINS)
            build(groups, number)
        publish([path for group in groups for path in GROUPS[group][1]], number, PLUGINS, STATE, args.rollback)


if __name__ == "__main__":
    main()
