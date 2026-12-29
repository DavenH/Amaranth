"""Stamp a newly linked macOS VST3 before signing or copying it."""

import hashlib
import json
import plistlib
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
MANIFEST = Path("Contents/Resources/AmaranthBuild.json")


def git(*args):
    try:
        return subprocess.check_output(["git", *args], cwd=ROOT, stderr=subprocess.DEVNULL).decode().strip()
    except (OSError, subprocess.CalledProcessError):
        return None


def stamp(binary, release, number, config):
    contents = binary.parent.parent
    plist = contents / "Info.plist"
    info = plistlib.loads(plist.read_bytes())
    if info["CFBundleShortVersionString"] != release or info["CFBundleVersion"] != str(number):
        raise SystemExit(f"Inconsistent version in {plist}")
    status = git("status", "--porcelain")
    data = dict(release=release, build=int(number), revision=git("rev-parse", "HEAD") or "unknown",
                modified=None if status is None else bool(status), configuration=config,
                workspace=ROOT.name, fingerprint=hashlib.sha256(binary.read_bytes()).hexdigest())
    output = contents.parent / MANIFEST
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(json.dumps(data, indent=2) + "\n")
    subprocess.run(["codesign", "--force", "--sign", "-", contents.parent], check=True)


if __name__ == "__main__":
    stamp(Path(sys.argv[1]), *sys.argv[2:])
