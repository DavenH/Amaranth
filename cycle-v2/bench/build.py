"""Build the current driver against the workspace or a Git tree."""
from pathlib import Path
import hashlib
import platform
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
DRIVER = ROOT / "cycle-v2/bench"
TEMP = ROOT / ".context/tmp"


def output(*cmd):
    return subprocess.check_output(cmd, cwd=ROOT, text=True).strip()


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def build(ref=None):
    commit = output("git", "rev-parse", "--verify", "--end-of-options", (ref or "HEAD") + "^{commit}")
    source = ROOT
    directory = ROOT / "build/standalone-release"
    if ref:
        source = TEMP / ("bench-" + commit)
        if not source.exists():
            with tempfile.TemporaryDirectory(dir=TEMP) as tmp:
                tree = Path(tmp) / "tree"
                tree.mkdir()
                archive = Path(tmp) / "source.tar"
                subprocess.run(["git", "archive", commit, "-o", archive], cwd=ROOT, check=True)
                subprocess.run(["tar", "-xf", archive, "-C", tree], check=True)
                (tree / ".env").symlink_to(ROOT / ".env")
                tree.rename(source)
        directory = source / "build"
    log = TEMP / ("cycle-bench-" + ("reference-" if ref else "") + commit + ".log")
    print(f"Building {ref or 'workspace'} {commit[:10]} (log {log})", flush=True)
    with log.open("w") as stream:
        cache_file = directory / "CMakeCache.txt"
        cache = cache_file.read_text() if cache_file.exists() else ""
        driver_option = "CMAKE_PROJECT_CycleV2_INCLUDE"
        driver = DRIVER / "Target.cmake"
        configured = f"={driver}\n" in cache if ref else driver_option not in cache
        preset = sha(source / "CMakePresets.json")
        if not configured or f"CYCLE_BENCH_PRESET:STRING={preset}" not in cache:
            subprocess.run(["cmake", "--preset", "standalone-release", "-B", directory,
                            "-DBUILD_TESTING=OFF", f"-DCYCLE_BENCH_PRESET:STRING={preset}",
                            f"-D{driver_option}={driver}" if ref else f"-U{driver_option}"],
                           cwd=source, stdout=stream, stderr=subprocess.STDOUT, check=True)
        subprocess.run(["cmake", "--build", directory, "--target", "CycleBench", "--parallel", "10"],
                       cwd=ROOT, stdout=stream, stderr=subprocess.STDOUT, check=True)
    exe = directory / "cycle-v2/CycleBench"
    cache = (directory / "CMakeCache.txt").read_text().splitlines()

    def setting(key):
        return next(line.split("=", 1)[1] for line in cache if line.startswith(key + ":"))

    compiler = setting("CMAKE_CXX_COMPILER")
    return exe, dict(commit=commit, dirty=bool(not ref and output("git", "status", "--porcelain")),
                     compiler=output(compiler, "--version").splitlines()[0],
                     configuration="Release", flags=setting("CMAKE_CXX_FLAGS") + " " + setting("CMAKE_CXX_FLAGS_RELEASE"),
                     binary=sha(exe))


def hardware():
    cpu = platform.processor()
    if platform.system() == "Darwin":
        cpu = output("sysctl", "-n", "machdep.cpu.brand_string")
    return dict(platform=platform.platform(), machine=platform.machine(), cpu=cpu)
