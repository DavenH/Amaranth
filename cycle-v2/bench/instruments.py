"""Record a preset replay and summarize leaf samples from Instruments XML."""
from collections import Counter
import os
from pathlib import Path
import subprocess
import xml.etree.ElementTree as ET


def developer_environment():
    env = os.environ.copy()
    default = Path("/Applications/Xcode.app/Contents/Developer")
    if default.is_dir() and "DEVELOPER_DIR" not in env:
        env["DEVELOPER_DIR"] = str(default)
    try:
        subprocess.run(["xcrun", "--find", "xctrace"], env=env, check=True, capture_output=True)
    except subprocess.CalledProcessError as error:
        raise SystemExit(error.stderr.decode().strip() + "\nOpen full Xcode and finish first-launch setup.")
    except FileNotFoundError:
        raise SystemExit("Time Profiler needs full Xcode. Open Xcode once and check xcrun --find xctrace.")
    return env


def hotspots(xml):
    root = ET.parse(xml)
    ids = {e.get("id"): e for e in root.iter() if e.get("id")}

    def resolve(element):
        return ids.get(element.get("ref"), element)

    counts = Counter()
    missing = 0
    for row in root.iter("row"):
        trace = row.find("tagged-backtrace")
        if trace is None:
            trace = row.find("backtrace")
        if trace is None:
            missing += 1
            continue
        trace = resolve(trace)
        nested = trace.find("backtrace")
        stack = resolve(nested) if nested is not None else trace
        leaf = stack.find(".//frame")
        name = resolve(leaf).get("name") if leaf is not None else None
        if not name:
            name = trace.get("fmt", "").split("←")[0].strip()
        if name and not name.startswith("0x"):
            counts[name] += 1
        else:
            missing += 1
    if not counts:
        raise ValueError(f"No named samples in {xml}. Inspect the raw Instruments trace.")
    return dict(unresolved=missing, samples=sum(counts.values()),
                hotspots=[dict(function=name, samples=n) for name, n in counts.most_common()])


def record(env, exe, args, path):
    trace = path.with_suffix(".trace")
    xml = path.with_suffix(".xml")
    subprocess.run(["xcrun", "xctrace", "record", "--template", "Time Profiler",
                    "--output", trace, "--launch", "--", exe, "graph", args.preset,
                    str(args.voices), "trace", "-"], env=env, check=True)
    toc = subprocess.check_output(["xcrun", "xctrace", "export", "--input", trace, "--toc"], env=env)
    schemas = {table.get("schema") for table in ET.fromstring(toc).iter("table")}
    schema = next((s for s in ("time-profile", "time-sample") if s in schemas), None)
    if not schema:
        raise ValueError(f"No Time Profiler data in {trace}")
    query = f'/trace-toc/run[@number="1"]/data/table[@schema="{schema}"]'
    subprocess.run(["xcrun", "xctrace", "export", "--input", trace, "--xpath", query,
                    "--output", xml], env=env, check=True)
    return dict(trace=str(trace), xml=str(xml), schema=schema, **hotspots(xml))
