#!/usr/bin/env python3
"""Run native JUCE/Pango comparisons; Pillow only checks and assembles native tiles."""

import argparse
import hashlib
import json
import math
from pathlib import Path
import shutil
import subprocess
import sys

from PIL import Image, ImageChops, ImageDraw, ImageFont


HEIGHTS = (9, 10.5, 12, 14, 18)
RENDERERS = ("juceDirect", "juceCached", "pangoGray", "pangoLcd")
BACKGROUND = (24, 24, 24)
TEXT = "Attack  Decay  Sustain  Release"
PROBES = (
    ("stem-probe", "Illuminating minimum: il1I O0 rn m"),
    ("numeric-probe", "Frequency  440 Hz  −12.5 dB"),
)


def sha256(path):
    with path.open("rb") as source:
        digest = hashlib.sha256()
        for block in iter(lambda: source.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def run_command(command, timeout):
    return subprocess.run(
        [str(part) for part in command], capture_output=True, text=True,
        timeout=timeout, check=True,
    )


def resolve_font(family, explicit, timeout):
    match = run_command(["fc-match", "-f", "%{file}\n", family], timeout)
    details = run_command(["fc-match", "-v", family], timeout).stdout
    path = (explicit if explicit is not None else Path(match.stdout.strip())).expanduser()
    path = path.resolve(strict=True)
    if not path.is_file():
        raise ValueError(f"Not a font file: {path}")
    return {"path": str(path), "sha256": sha256(path), "pattern": family,
            "explicit": explicit is not None, "fcMatchFile": match.stdout.strip(),
            "fcMatchDetails": details}


def system_settings(timeout):
    settings = {}
    if not shutil.which("gsettings"):
        return {"status": "unavailable"}
    for schema, keys in (
        ("org.gnome.desktop.interface", ("font-name", "text-scaling-factor",
                                         "font-antialiasing", "font-hinting", "font-rgba-order")),
        ("org.gnome.settings-daemon.plugins.xsettings", ("antialiasing", "hinting", "rgba-order")),
    ):
        for key in keys:
            command = ["gsettings", "get", schema, key]
            try:
                result = run_command(command, timeout)
                settings[f"{schema}.{key}"] = {"status": "ok", "value": result.stdout.strip()}
            except (OSError, subprocess.SubprocessError) as error:
                settings[f"{schema}.{key}"] = {"status": "unavailable", "error": str(error)}
    return settings


def make_request(fonts):
    samples = []
    rows = [(f"{height:g}", TEXT, height) for height in HEIGHTS]
    rows.extend((name, text, 12) for name, text in PROBES)
    for scale in (1, 2):
        for style, font in zip(("regular", "bold"), fonts):
            for phase in (0, 0.5):
                for name, text, height in rows:
                    samples.append({
                        "id": f"{style}-{name}-{scale}x-p{phase:g}", "text": text,
                        "fontFile": font, "height": height, "scale": scale, "phase": phase,
                        "width": 440 * scale, "heightPixels": 44 * scale,
                    })
    return {"fontFiles": list(fonts), "samples": samples}


def add_check(checks, name, passed, **details):
    checks.append({"name": name, "status": "pass" if passed else "fail", **details})


def load_tile(path, sample, checks, renderer):
    label = f"{sample['id']}/{renderer}"
    with Image.open(path) as source:
        source.load()
        add_check(checks, f"{label}/png", source.format == "PNG")
        add_check(checks, f"{label}/dimensions",
                  source.size == (sample["width"], sample["heightPixels"]),
                  actual=list(source.size), expected=[sample["width"], sample["heightPixels"]])
        rgba = source.convert("RGBA")
    add_check(checks, f"{label}/opaque", rgba.getchannel("A").getextrema() == (255, 255))
    rgb = rgba.convert("RGB")
    background = Image.new("RGB", rgb.size, BACKGROUND)
    add_check(checks, f"{label}/nonempty", ImageChops.difference(rgb, background).getbbox() is not None)
    red, green, blue = rgb.split()
    colored = (ImageChops.difference(red, green).getbbox() is not None
               or ImageChops.difference(green, blue).getbbox() is not None)
    if renderer == "pangoGray":
        add_check(checks, f"{label}/neutral", not colored)
    return rgb, colored


def check_cache_roundtrip(sample, direct, cached, checks):
    same_size = direct.size == cached.size
    differing_pixels = None
    max_delta = None
    if same_size:
        difference = ImageChops.difference(direct, cached)
        red, green, blue = difference.split()
        pixel_delta = ImageChops.lighter(ImageChops.lighter(red, green), blue)
        differing_pixels = direct.width * direct.height - pixel_delta.histogram()[0]
        max_delta = pixel_delta.getextrema()[1]
    add_check(checks, f"{sample['id']}/cache-roundtrip-rounding",
              same_size and max_delta <= 1, exact=same_size and differing_pixels == 0,
              differingPixelCount=differing_pixels, maxChannelDelta=max_delta,
              integralDevicePhase=float(sample["phase"] * sample["scale"]).is_integer())


def check_cap_calibration(sample, result, checks):
    juce = result.get("juceCapHeight")
    pango = result.get("pangoCapHeight")
    valid = all(isinstance(value, (int, float)) and math.isfinite(value) and value > 0
                for value in (juce, pango))
    absolute_error = abs(pango - juce) if valid else None
    relative_error = absolute_error / juce if valid else None
    add_check(checks, f"{sample['id']}/cap-height-calibration",
              valid and (relative_error <= 0.005 or absolute_error <= 0.02),
              absoluteErrorDevicePixels=absolute_error, relativeError=relative_error,
              absoluteToleranceDevicePixels=0.02, relativeTolerance=0.005)


def check_metadata(sample, result, checks):
    label = sample["id"]
    for field in ("text", "scale", "phase"):
        add_check(checks, f"{label}/{field}", result.get(field) == sample[field])
    for field in ("fontFile", "renderedFontFile"):
        actual = Path(result[field]).resolve(strict=True)
        add_check(checks, f"{label}/{field}", actual == Path(sample["fontFile"]), actual=str(actual))
    expected = {"juceHeight": sample["height"],
                "baseline": (30 + sample["phase"]) * sample["scale"],
                "x": (12 + sample["phase"]) * sample["scale"]}
    for field, value in expected.items():
        actual = result.get(field)
        add_check(checks, f"{label}/{field}",
                  isinstance(actual, (int, float)) and math.isclose(actual, value, abs_tol=1e-6),
                  actual=actual, expected=value)
    for field in ("pangoPixelSize", "juceCapHeight", "pangoCapHeight"):
        value = result.get(field)
        add_check(checks, f"{label}/{field}",
                  isinstance(value, (int, float)) and math.isfinite(value) and value > 0,
                  actual=value)
    check_cap_calibration(sample, result, checks)


def validate_results(request, results, output, checks, hashes):
    requested = {sample["id"]: sample for sample in request["samples"]}
    returned = results["samples"]
    ids = [sample["id"] for sample in returned]
    if len(ids) != len(set(ids)) or set(ids) != set(requested):
        raise ValueError("Native results must contain every requested ID exactly once, with no extras")
    if not isinstance(results.get("versions"), dict):
        raise ValueError("Native results must contain a versions object")
    tiles = {}
    lcd_colored = 0
    for result in returned:
        sample = requested[result["id"]]
        check_metadata(sample, result, checks)
        images = {}
        for renderer in RENDERERS:
            path = (output / result["images"][renderer]).resolve(strict=True)
            if not path.is_relative_to(output):
                raise ValueError(f"Native image outside output directory: {path}")
            image, colored = load_tile(path, sample, checks, renderer)
            hashes[str(path.relative_to(output))] = sha256(path)
            images[renderer] = image
            if renderer == "pangoLcd":
                checks.append({"name": f"{sample['id']}/lcd-color-support",
                               "status": "pass" if colored else "unsupported"})
                if colored:
                    lcd_colored += 1
        check_cache_roundtrip(sample, images["juceDirect"], images["juceCached"], checks)
        tiles[sample["id"]] = images
    checks.append({"name": "lcd-color-support",
                   "status": "pass" if lcd_colored == len(returned) else "unsupported",
                   "coloredSamples": lcd_colored, "totalSamples": len(returned)})
    return tiles


def assemble_sheets(request, tiles, output):
    sheets = []
    font = ImageFont.load_default()  # Sheet chrome only; never renders a sample.
    label_width, header, gap = 170, 70, 8
    for scale in (1, 2):
        for style in ("regular", "bold"):
            for phase in (0, 0.5):
                suffix = f"{scale}x-p{phase:g}"
                rows = [sample for sample in request["samples"]
                        if sample["id"].startswith(f"{style}-") and sample["id"].endswith(suffix)]
                width, height = 440 * scale, 44 * scale
                sheet = Image.new("RGB", (label_width + 4 * (width + gap),
                                          header + len(rows) * (height + gap)), (40, 40, 40))
                draw = ImageDraw.Draw(sheet)
                draw.text((8, 8), f"{style} / {scale}x / phase {phase:g} logical px", font=font)
                draw.text((8, 26), "Labels: Pillow chrome only. Tiles: native pixels, no resizing.", font=font)
                for column, renderer in enumerate(RENDERERS):
                    draw.text((label_width + column * (width + gap), 48), renderer, font=font)
                for row, sample in enumerate(rows):
                    y = header + row * (height + gap)
                    label = sample["id"].removeprefix(f"{style}-").removesuffix(f"-{suffix}")
                    draw.text((8, y + 8), f"{label} / h={sample['height']:g}", font=font)
                    for column, renderer in enumerate(RENDERERS):
                        sheet.paste(tiles[sample["id"]][renderer],
                                    (label_width + column * (width + gap), y))
                name = f"comparison-{style}-{suffix}.png"
                sheet.save(output / name)
                sheets.append(name)
    sheets.extend(assemble_focus_sheets(tiles, output))
    return sheets


def assemble_focus_sheets(tiles, output):
    sheets = []
    font = ImageFont.load_default()  # Sheet chrome only.
    header, tile_height = 36, 44
    group_height = header + 3 * tile_height
    for style in ("regular", "bold"):
        sheet = Image.new("RGB", (440, len(RENDERERS) * group_height), (40, 40, 40))
        draw = ImageDraw.Draw(sheet)
        for group, renderer in enumerate(RENDERERS):
            y = group * group_height
            draw.text((8, y + 4), f"{style} / {renderer}", font=font)
            draw.text((8, y + 20), "native 1x; no resizing", font=font)
            for row, name in enumerate(("12", "stem-probe", "numeric-probe")):
                tile = tiles[f"{style}-{name}-1x-p0"][renderer]
                sheet.paste(tile, (0, y + header + row * tile_height))
        name = f"focus-{style}-1x.png"
        sheet.save(output / name)
        sheets.append(name)
    return sheets


def write_json(path, value):
    path.write_text(json.dumps(value, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")


def parse_args(argv=None):
    parser = argparse.ArgumentParser(
        description="Run headless native JUCE/Pango text comparison and assemble exact-pixel sheets.",
        epilog="JUCE cached is a synthetic cache roundtrip, NOT the actual Cycle cache or OpenGL path. "
               "Cache comparison allows at most 1 channel level of alpha-rounding error; exact equality "
               "and differing pixel counts are reported. Cap heights must agree within 0.5% or 0.02 "
               "device pixels. Renderer stderr containing 'Assertion failure' fails even with exit 0. "
               "Pillow renders sheet labels only. Colorless LCD output is unsupported, not a pass. "
               "Defaults are relative to the current working directory; no display is required by this runner.",
    )
    parser.add_argument("--renderer", type=Path,
                        default=Path("build/standalone-debug/cycle-v2/CycleV2TextComparison"))
    parser.add_argument("--output", type=Path, default=Path("build/text-comparison"))
    parser.add_argument("--font-family", default="Ubuntu")
    parser.add_argument("--font-file", type=Path)
    parser.add_argument("--bold-font-file", type=Path)
    parser.add_argument("--timeout", type=float, default=60,
                        help="Timeout in seconds per subprocess (default: 60)")
    args = parser.parse_args(argv)
    if not math.isfinite(args.timeout) or args.timeout <= 0:
        parser.error("--timeout must be finite and positive")
    return args


def run_comparison(args):
    output = args.output.expanduser().resolve()
    output.mkdir(parents=True, exist_ok=True)
    report = {"request": None, "results": None, "fonts": [], "sha256": {}, "checks": [],
              "status": "fail", "cacheScope": "synthetic roundtrip, not Cycle cache/OpenGL"}
    try:
        report["systemSettings"] = system_settings(args.timeout)
        for pattern, explicit in ((args.font_family, args.font_file),
                                  (f"{args.font_family}:weight=bold", args.bold_font_file)):
            report["fonts"].append(resolve_font(pattern, explicit, args.timeout))
        request = make_request([font["path"] for font in report["fonts"]])
        report["request"] = request
        request_path = output / "request.json"
        write_json(request_path, request)
        report["sha256"]["request.json"] = sha256(request_path)
        renderer = args.renderer.expanduser().resolve(strict=True)
        report["renderer"] = {"path": str(renderer), "sha256": sha256(renderer)}
        results_path = output / "results.json"
        results_path.unlink(missing_ok=True)  # Never accept an earlier run's result manifest.
        process = run_command([renderer, request_path, output], args.timeout)
        report["process"] = {"stdout": process.stdout, "stderr": process.stderr, "returncode": 0}
        add_check(report["checks"], "renderer-no-assertion-failure",
                  "Assertion failure" not in process.stderr)
        report["sha256"]["results.json"] = sha256(results_path)
        results = json.loads(results_path.read_text(encoding="utf-8"))
        report["results"] = results
        tiles = validate_results(request, results, output, report["checks"], report["sha256"])
        report["sheets"] = assemble_sheets(request, tiles, output)
        for name in report["sheets"]:
            report["sha256"][name] = sha256(output / name)
        # Also detect fonts modified while the helper was running.
        for font in report["fonts"]:
            add_check(report["checks"], f"font-unchanged/{font['path']}",
                      sha256(Path(font["path"])) == font["sha256"])
        statuses = {check["status"] for check in report["checks"]}
        report["status"] = "fail" if "fail" in statuses else (
            "unsupported" if "unsupported" in statuses else "pass")
    except (OSError, ValueError, KeyError, TypeError, subprocess.SubprocessError) as error:
        report["error"] = str(error)
        if isinstance(error, (subprocess.CalledProcessError, subprocess.TimeoutExpired)):
            report["process"] = {"stdout": error.stdout, "stderr": error.stderr,
                                  "returncode": getattr(error, "returncode", None)}
            for key in ("stdout", "stderr"):
                if isinstance(report["process"][key], bytes):
                    report["process"][key] = report["process"][key].decode("utf-8", errors="replace")
        add_check(report["checks"], "runner", False, error=str(error))
    write_json(output / "report.json", report)
    print(f"{report['status']}: {output / 'report.json'}")
    if "error" in report:
        print(report["error"], file=sys.stderr)
    return 0 if report["status"] == "pass" else 1


def main(argv=None):
    return run_comparison(parse_args(argv))


if __name__ == "__main__":
    sys.exit(main())
