#!/usr/bin/env python3
"""Snapshot sources, seal an original executable, then capture it twice. Never builds.

Run snapshot before the coordinated canonical build, seal after that build, and
capture before changing the production construction bodies. Each output directory
is new and lives under the repository's build directory. A stale source snapshot
must be replaced by a new checkpoint, never refreshed in place.
"""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess


ROOT = Path(__file__).resolve().parents[5]
SUPPORT = "cycle/src/App/tests/Support"
FOUNDATION = "46d57736"
AUTHORITIES = (
    "cycle/src/App/MeshDefaults.cpp", "cycle/src/App/MeshDefaults.h",
    "cycle/src/Inter/EnvelopeInter2D.cpp", "cycle/src/Inter/EnvelopeInter2D.h",
    "lib/src/Inter/Interactor.cpp", "lib/src/Inter/Interactor.h",
    "lib/src/Curve/Mesh/Mesh.cpp", "lib/src/Curve/Mesh/Mesh.h",
    "lib/src/Curve/Mesh/EnvelopeMesh.cpp", "lib/src/Curve/Mesh/EnvelopeMesh.h",
    "lib/src/Curve/Mesh/VertCube.cpp", "lib/src/Curve/Mesh/VertCube.h",
    "lib/src/Curve/Mesh/Vertex.cpp", "lib/src/Curve/Mesh/Vertex.h",
    "lib/src/Curve/Rasterization/Rasterizer/EnvRasterizer.cpp",
    "lib/src/Curve/Rasterization/Rasterizer/EnvRasterizer.h",
)
PROOF_SOURCES = (
    "cycle/src/App/tests/TestEnvelopeConstructionProof.cpp",
    f"{SUPPORT}/EnvelopeConstructionProof.h",
    f"{SUPPORT}/EnvelopeConstructionProofTrace.cpp",
    f"{SUPPORT}/EnvelopeConstructionProofFixture.cpp",
    f"{SUPPORT}/EnvelopeConstructionProofScenarios.cpp",
    f"{SUPPORT}/CaptureEnvelopeConstructionProof.py",
    f"{SUPPORT}/TestCaptureEnvelopeConstructionProof.py",
)
WITNESSES = (
    "EnvelopeConstructionProof::capture()",
    "MeshDefaults::initialiseIfNeeded(",
    "Interactor::addNewCube(",
    "EnvelopeInter2D::addNewCube(",
    "Interactor::initVertsWithDepthDims(",
    "EnvelopeInter2D::adjustAddedLine(",
)
COUNTERS = ("deepMeshCopies", "vertexCopies", "ownerEntriesCopied", "jsonWrites", "xmlWrites", "jsonReads")
REQUIRED_PHASES = {
    "fresh/volume/from-volume", "fresh/pitch/from-volume", "fresh/scratch/from-volume",
    "fresh/volume/from-wave-pitch", "scratch/default-noncurrent-selected-layer",
    "guard/null", "guard/wrong-type", "guard/vertex-only", "guard/cube-only",
    "primitive/real-initVertsWithDepthDims", "primitive/real-envelope-adjustAddedLine",
    "interactor/one-intercept-inherits-owner-order", "interactor/one-intercept-no-overlap-fallback",
    "interactor/multiple-intercepts-interior", "interactor/multiple-intercepts-extrapolation",
    "history/undo-original-add-not-defaults", "history/redo-original-add-not-defaults",
    "cost/default-with-0-unrelated-layers", "cost/default-with-64-unrelated-layers",
}
RUNTIME_FAILURE = re.compile(r"assertion\s+(?:failure|failed)|fatal error|segmentation fault|test cases:.*failed", re.I)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def git(*arguments):
    return subprocess.check_output(["git", "--no-pager", "--no-optional-locks", *arguments], cwd=ROOT)


def write_new(path, data):
    with path.open("xb") as output:
        output.write(data)


def write_json(path, value):
    write_new(path, (json.dumps(value, indent=2) + "\n").encode())


def new_scratch(path):
    path = path.resolve()
    if ROOT / "build" not in path.parents:
        raise RuntimeError("Evidence must live below this repository's build directory")
    path.mkdir(parents=True, exist_ok=False)
    return path


def source_paths():
    paths = set(PROOF_SOURCES)
    for directory in ("cycle/src", "lib/src"):
        for path in (ROOT / directory).rglob("*"):
            relative = path.relative_to(ROOT).as_posix()
            if path.is_file() and path.suffix in {".h", ".hpp", ".cpp", ".c", ".mm"}:
                if "tests" not in path.relative_to(ROOT).parts:
                    paths.add(relative)
    paths.update({"CMakeLists.txt", "CMakePresets.json", "cycle/CMakeLists.txt", "lib/CMakeLists.txt",
                  f"{SUPPORT}/CycleTestHarness.cpp", f"{SUPPORT}/CycleTestHarness.h"})
    return sorted(paths)


def verify_snapshot(checkpoint, live=False):
    manifest_path = checkpoint / "sources.json"
    manifest = json.loads(manifest_path.read_text())
    if manifest.get("stage") != "source-snapshot-not-runtime-proof":
        raise RuntimeError("Not a construction source checkpoint")
    for name, expected in manifest["sources"].items():
        if digest(checkpoint / "sources" / name) != expected:
            raise RuntimeError(f"Frozen source changed: {name}")
        if live and digest(ROOT / name) != expected:
            raise RuntimeError(f"Source changed since snapshot; create a new checkpoint: {name}")
    return manifest


def snapshot(output):
    output = new_scratch(output)
    head = git("rev-parse", "HEAD").decode().strip()
    foundation = git("rev-parse", FOUNDATION).decode().strip()
    for name in AUTHORITIES:
        original = hashlib.sha256(git("show", f"{foundation}:{name}")).hexdigest()
        if digest(ROOT / name) != original:
            raise RuntimeError(f"Original construction authority has changed since {FOUNDATION}: {name}")
    manifest = {"stage": "source-snapshot-not-runtime-proof", "head": head,
                "foundation": foundation, "authorities": list(AUTHORITIES), "sources": {}}
    for name in source_paths():
        source = ROOT / name
        destination = output / "sources" / name
        destination.parent.mkdir(parents=True, exist_ok=True)
        data = source.read_bytes()
        write_new(destination, data)
        manifest["sources"][name] = hashlib.sha256(data).hexdigest()
    for name, expected in manifest["sources"].items():
        if digest(ROOT / name) != expected:
            raise RuntimeError(f"Concurrent source change during snapshot: {name}")
    if git("rev-parse", "HEAD").decode().strip() != head:
        raise RuntimeError("HEAD changed during snapshot; retain this incomplete checkpoint and start another")
    write_new(output / "preexisting-production.diff", git("diff", "HEAD", "--", "cycle/src", "lib/src",
                                                         "CMakeLists.txt", "cycle/CMakeLists.txt", "lib/CMakeLists.txt"))
    write_json(output / "sources.json", manifest)
    return {"stage": manifest["stage"], "head": head, "frozenFiles": len(manifest["sources"]),
            "manifestSha256": digest(output / "sources.json")}


def seal(checkpoint, executable, compilation_database):
    checkpoint = checkpoint.resolve()
    verify_snapshot(checkpoint, live=True)
    executable = executable.resolve()
    database = json.loads(compilation_database.read_text())
    required = {str((ROOT / name).resolve()) for name in PROOF_SOURCES if name.endswith(".cpp")}
    entries = [entry for entry in database if str((Path(entry["directory"]) / entry["file"]).resolve()) in required]
    observed = {str((Path(entry["directory"]) / entry["file"]).resolve()) for entry in entries}
    if observed != required:
        raise RuntimeError("Compilation database does not contain all four new construction proof translation units")
    symbols = subprocess.check_output(["nm", "-C", str(executable)], timeout=30).decode()
    if any(witness not in symbols for witness in WITNESSES):
        raise RuntimeError("Executable lacks an original-path/proof witness; do not seal a stale or stripped binary")
    destination = checkpoint / "original-Cycle_tests"
    with executable.open("rb") as source, destination.open("xb") as output:
        shutil.copyfileobj(source, output)
    destination.chmod(0o555)
    if digest(executable) != digest(destination):
        raise RuntimeError("Executable changed while sealing")
    verify_snapshot(checkpoint, live=True)
    write_json(checkpoint / "proof-compile-commands.json", entries)
    write_new(checkpoint / "original-witnesses.txt", "\n".join(WITNESSES).encode() + b"\n")
    result = {"stage": "sealed-original-executable-not-yet-captured", "executableSha256": digest(destination),
              "sourceManifestSha256": digest(checkpoint / "sources.json"),
              "proofCompileCommandsSha256": digest(checkpoint / "proof-compile-commands.json"),
              "sourceToBinaryBoundary": "Parent performs coordinated canonical build before seal; this records sources, compile commands and positive linked witnesses, not a compiler attestation"}
    write_json(checkpoint / "sealed.json", result)
    return result


def validate_proof(proof):
    if (proof.get("schema") != "cycle-envelope-construction-v1"
            or proof.get("floatEncoding") != "ieee754-binary32-hex"
            or proof.get("diagnosticsEnabled") is not True):
        raise RuntimeError("Missing construction schema, exact float encoding, or enabled operation counters")
    phases = proof.get("phases")
    if not isinstance(phases, list) or not phases:
        raise RuntimeError("No construction phases")
    names = [phase.get("name") for phase in phases]
    if len(set(names)) != len(names) or not REQUIRED_PHASES.issubset(names):
        raise RuntimeError("Duplicate or missing original-path construction phases")
    for phase in phases:
        if not all(key in phase for key in ("before", "after", "events", "counts")):
            raise RuntimeError(f"Incomplete phase: {phase.get('name')}")
        for name in COUNTERS:
            value = phase["counts"].get(name)
            if type(value) is not int or value < 0:
                raise RuntimeError(f"Invalid operation counter: {phase['name']}/{name}")
        for state in (phase["before"], phase["after"]):
            mesh = state.get("target")
            for vertex in mesh.get("vertices", []) if mesh else []:
                values = vertex.get("valueBits", [])
                if len(values) != 6 or any(not isinstance(value, str) or not re.fullmatch(r"[0-9a-f]{8}", value)
                                           for value in values):
                    raise RuntimeError(f"Non-bit-exact vertex data in {phase['name']}")
                if not isinstance(vertex.get("owners"), list):
                    raise RuntimeError(f"Missing ordered owner list in {phase['name']}")
    return len(phases)


def run_capture(executable, output, timeout):
    environment = os.environ.copy()
    environment.pop("AMARANTH_ENVELOPE_CONSTRUCTION_BASELINE", None)
    environment["AMARANTH_ENVELOPE_CONSTRUCTION_WRITE"] = str(output)
    command = [str(executable), "[envelope-construction-capture]", "--reporter", "console"]
    try:
        result = subprocess.run(command, cwd=ROOT, env=environment, capture_output=True, timeout=timeout)
        transcript = result.stdout + result.stderr
    except subprocess.TimeoutExpired as failure:
        transcript = (failure.stdout or b"") + (failure.stderr or b"") + b"\nCAPTURE TIMEOUT\n"
        write_new(output.with_suffix(".log"), transcript)
        raise RuntimeError(f"Capture timed out; retain {output.with_suffix('.log')}") from failure
    write_new(output.with_suffix(".log"), transcript)
    text = transcript.decode(errors="replace")
    if result.returncode != 0 or "All tests passed" not in text or RUNTIME_FAILURE.search(text):
        raise RuntimeError(f"Original capture failed or asserted; inspect {output.with_suffix('.log')}")
    proof = json.loads(output.read_text())
    validate_proof(proof)
    return {"command": command, "output": output.name, "sha256": digest(output),
            "log": output.with_suffix(".log").name, "returncode": result.returncode}


def capture(checkpoint, output, timeout):
    checkpoint = checkpoint.resolve()
    verify_snapshot(checkpoint)
    sealed = json.loads((checkpoint / "sealed.json").read_text())
    executable = checkpoint / "original-Cycle_tests"
    if (digest(executable) != sealed["executableSha256"]
            or digest(checkpoint / "sources.json") != sealed["sourceManifestSha256"]
            or digest(checkpoint / "proof-compile-commands.json") != sealed["proofCompileCommandsSha256"]):
        raise RuntimeError("Sealed original identity changed")
    output = new_scratch(output)
    runs = [run_capture(executable, output / name, timeout) for name in ("original.json", "original-repeat.json")]
    if runs[0]["sha256"] != runs[1]["sha256"]:
        raise RuntimeError("Fresh-process original captures differ; retain both, do not accept a baseline")
    result = {"stage": "repeated-original-runtime-proof", "checkpoint": str(checkpoint),
              "executableSha256": sealed["executableSha256"],
              "sourceManifestSha256": sealed["sourceManifestSha256"], "captures": runs,
              "phases": validate_proof(json.loads((output / "original.json").read_text()))}
    write_json(output / "provenance.json", result)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    prepare = commands.add_parser("snapshot", help="Freeze original source/proof inputs; does not build or launch")
    prepare.add_argument("output", type=Path)
    freeze = commands.add_parser("seal", help="Freeze a parent-built original executable; does not run it")
    freeze.add_argument("checkpoint", type=Path)
    freeze.add_argument("executable", type=Path)
    freeze.add_argument("compilation_database", type=Path)
    run = commands.add_parser("capture", help="Run the sealed executable twice in fresh processes")
    run.add_argument("checkpoint", type=Path)
    run.add_argument("output", type=Path)
    run.add_argument("--timeout", type=int, default=240)
    args = parser.parse_args()
    if args.command == "snapshot":
        result = snapshot(args.output)
    elif args.command == "seal":
        result = seal(args.checkpoint, args.executable, args.compilation_database)
    else:
        result = capture(args.checkpoint, args.output, args.timeout)
    print(json.dumps(result, indent=2))


if __name__ == "__main__":
    main()
