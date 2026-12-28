#!/usr/bin/env python3
"""Recover original Cycle 1 PNG bytes; never decode/re-encode an output image.

Both --root and --output are explicit. Relative output paths are rooted at
--root, not the working directory. The output is a managed directory: unexpected
entries and symlinks are errors, never deletion targets. --check is read-only.

Generated arrays/headers remain authoritative. Non-generated cursor metadata is
emitted only while its audited source implementation matches exactly apart from
comments/whitespace. Font metadata describes original JUCE roles, not a Qt theme.
"""

import argparse
import binascii
import hashlib
import json
from pathlib import Path
import re
import struct
import sys
import zlib


SOURCE_GROUPS = (
    ("Images", "lib/src/Binary/Images", {
        "folder_png": (30, 20, 6),
        "grabtex_png": (32, 32, 6),
        "icons_png": (288, 216, 6),
        "keys2_png": (60, 84, 6),
        "mag_png": (24, 24, 6),
    }),
    ("Gradients", "lib/src/Binary/Gradients", {
        "blue_png": (512, 1, 2),
        "burntalum_png": (512, 1, 2),
        "magenta_png": (512, 1, 2),
    }),
    ("CycleImages", "cycle/src/Binary/CycleImages", {
        "bannertitle_png": (371, 69, 6),
        "blackground_png": (256, 256, 6),
        "cycleicon_png": (72, 72, 6),
        "cyclelogo_png": (160, 65, 6),
        "mouseparts2_png": (68, 29, 6),
    }),
)
PNG_SIGNATURE = b"\x89PNG\r\n\x1a\n"
GRAPHICS_SOURCE = "lib/src/UI/MiscGraphics.cpp"
INITIALIZER_SOURCE = "cycle/src/App/Initializer.cpp"
DEFINITIONS_SOURCE = "lib/src/Definitions.h"

# Fail closed rather than silently retaining stale cursor cells or hotspots.
CURSOR_BODY = """
    static const Image cursorIcons = PNGImageFormat::loadFrom(
            Images::icons_png, Images::icons_pngSize);
    int x = 0;
    int y = 2;
    Point<int> hotspot;
    switch (type) {
        case PencilCursor:        x = 1; break;
        case PencilEditCursor:    x = 2; break;
        case CrossCursor:         hotspot = { 11, 11 }; break;
        case CrossAddCursor:      x = 5; y = 6; hotspot = { 11, 11 }; break;
        case CrossSubCursor:      x = 4; y = 6; hotspot = { 11, 11 }; break;
        case NotApplicableCursor: x = 8; y = 7; break;
        default:                  break;
    }
    return {
        cursorIcons.getClippedImage(Rectangle<int>(x * 24, y * 24, 24, 24)),
        hotspot.x,
        hotspot.y
    };
"""
CURSOR_CELLS = (
    ("PencilCursor", 1, 2, 0, 0),
    ("PencilEditCursor", 2, 2, 0, 0),
    ("CrossCursor", 0, 2, 11, 11),
    ("CrossAddCursor", 5, 6, 11, 11),
    ("CrossSubCursor", 4, 6, 11, 11),
    ("NotApplicableCursor", 8, 7, 0, 0),
)


class RecoveryError(ValueError):
    """Source or output no longer satisfies the original-asset contract."""


def strip_comments(source):
    tokens = r'"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|//[^\n]*|/\*.*?\*/'
    return re.sub(
        tokens,
        lambda match: " " if match[0].startswith(("//", "/*")) else match[0],
        source,
        flags=re.DOTALL,
    )


def compact(source):
    return re.sub(r"\s+", "", strip_comments(source))


def function_body(source, symbol):
    source = strip_comments(source)
    start = re.search(r"\b" + re.escape(symbol) + r"\s*\([^)]*\)\s*(?:const\s*)?\{", source)
    if start is None:
        raise RecoveryError(f"Missing source function: {symbol}")
    depth = 1
    for token in re.finditer(r'"(?:\\.|[^"\\])*"|[{}]', source[start.end():]):
        if token[0] == "{":
            depth += 1
        elif token[0] == "}":
            depth -= 1
        if depth == 0:
            return source[start.end():start.end() + token.start()]
    raise RecoveryError(f"Unterminated source function: {symbol}")


def unique_matches(pattern, source, label):
    result = {}
    for name, value in re.findall(pattern, strip_comments(source), flags=re.DOTALL):
        if name in result:
            raise RecoveryError(f"{label}: duplicate {name}")
        result[name] = value
    return result


def parse_byte_array(initializer, label):
    tokens = initializer.strip().split(",")
    if not tokens[-1].strip():
        tokens.pop()
    if not tokens or any(re.fullmatch(r"0|[1-9][0-9]*", token.strip()) is None for token in tokens):
        raise RecoveryError(f"{label}: expected decimal byte literals only")
    try:
        return bytes(int(token) for token in tokens)
    except ValueError as error:
        raise RecoveryError(f"{label}: byte literal outside 0..255") from error


def png_chunks(data, label):
    if not data.startswith(PNG_SIGNATURE):
        raise RecoveryError(f"{label}: invalid PNG signature")
    offset = len(PNG_SIGNATURE)
    while offset < len(data):
        if len(data) - offset < 12:
            raise RecoveryError(f"{label}: truncated PNG chunk header")
        length = struct.unpack_from(">I", data, offset)[0]
        end = offset + 12 + length
        if end > len(data):
            raise RecoveryError(f"{label}: truncated PNG chunk payload")
        kind = data[offset + 4:offset + 8]
        if re.fullmatch(rb"[A-Za-z]{2}[A-Z][A-Za-z]", kind) is None:
            raise RecoveryError(f"{label}: invalid PNG chunk type {kind!r}")
        if kind[0] < 97 and kind not in (b"IHDR", b"PLTE", b"IDAT", b"IEND"):
            raise RecoveryError(f"{label}: unknown critical PNG chunk {kind!r}")
        payload = data[offset + 8:end - 4]
        crc = struct.unpack_from(">I", data, end - 4)[0]
        if binascii.crc32(kind + payload) & 0xffffffff != crc:
            raise RecoveryError(f"{label}: PNG {kind!r} CRC mismatch")
        yield kind, payload
        offset = end
        if kind == b"IEND":
            if payload or offset != len(data):
                raise RecoveryError(f"{label}: invalid IEND or bytes after IEND (declared size)")
            return
    raise RecoveryError(f"{label}: missing PNG IEND")


def inspect_png(data, expected, label):
    chunks = iter(png_chunks(data, label))
    kind, header = next(chunks, (None, b""))
    if kind != b"IHDR" or len(header) != 13:
        raise RecoveryError(f"{label}: missing or invalid first IHDR")
    width, height, depth, colour, compression, filters, interlace = struct.unpack(">IIBBBBB", header)
    if (width, height, colour) != expected or depth != 8 or (compression, filters, interlace) != (0, 0, 0):
        raise RecoveryError(f"{label}: unexpected original PNG dimensions/format: {width}x{height}, {depth}/{colour}")
    compressed = []
    data_ended = False
    for kind, payload in chunks:
        if kind == b"IHDR":
            raise RecoveryError(f"{label}: duplicate IHDR")
        if kind == b"IDAT":
            if data_ended:
                raise RecoveryError(f"{label}: noncontiguous IDAT chunks")
            compressed.append(payload)
        elif compressed:
            data_ended = True
    validate_png_stream(b"".join(compressed), width, height, colour, label)
    return {"width": width, "height": height, "bit_depth": depth, "colour_type": colour}


def validate_png_stream(compressed, width, height, colour, label):
    row_size = width * (4 if colour == 6 else 3) + 1
    expected_size = row_size * height
    decoder = zlib.decompressobj()
    try:
        # Bounded validation only: decompressed pixels never become output assets.
        rows = decoder.decompress(compressed, expected_size + 1)
    except zlib.error as error:
        raise RecoveryError(f"{label}: invalid PNG compressed image data") from error
    if (len(rows) != expected_size or not decoder.eof
            or decoder.unused_data or decoder.unconsumed_tail):
        raise RecoveryError(f"{label}: truncated, oversized or trailing PNG compressed image data")
    if any(value > 4 for value in rows[::row_size]):
        raise RecoveryError(f"{label}: invalid PNG scanline filter")


def recover_group(root, namespace, stem, expected):
    cpp = (root / (stem + ".cpp")).read_text(encoding="utf-8")
    header = (root / (stem + ".h")).read_text(encoding="utf-8")
    namespace_body = re.search(r"\bnamespace\s+" + namespace + r"\s*\{(.*?)\}", strip_comments(header), re.DOTALL)
    if namespace_body is None:
        raise RecoveryError(f"{stem}.h: missing namespace {namespace}")
    declarations = re.findall(r"extern\s+const\s+char\s*\*\s*(\w+_png)\s*;", namespace_body[1])
    sizes = unique_matches(r"\bconst\s+int\s+(\w+_png)Size\s*=\s*([0-9]+)\s*;", namespace_body[1], stem)
    pointers = unique_matches(
        r"\bconst\s+char\s*\*\s*" + namespace + r"::(\w+_png)\s*=\s*\(\s*const\s+char\s*\*\s*\)\s*(\w+)\s*;",
        cpp, stem,
    )
    arrays = unique_matches(r"\bstatic\s+const\s+unsigned\s+char\s+(\w+)\[\]\s*=\s*\{(.*?)\}\s*;", cpp, stem)
    if len(declarations) != len(expected) or any(set(names) != set(expected) for names in (declarations, sizes, pointers)):
        raise RecoveryError(f"{stem}: original PNG declaration/size/pointer inventory mismatch")
    recovered = []
    for symbol, dimensions in expected.items():
        array_name = pointers[symbol]
        if array_name not in arrays:
            raise RecoveryError(f"{stem}: missing array {array_name} for {symbol}")
        data = parse_byte_array(arrays[array_name], f"{stem}:{array_name}")
        size = int(sizes[symbol])
        if size <= 0 or size > len(data):
            raise RecoveryError(f"{stem}:{symbol}: declared size {size} exceeds array or is not positive")
        png = data[:size]
        image = inspect_png(png, dimensions, symbol)
        if data[size:] not in (b"", b"\0\0"):
            raise RecoveryError(f"{stem}:{symbol}: unexpected generated array padding")
        record = {
            "file": symbol[:-4] + ".png",
            "source": stem + ".cpp",
            "header": stem + ".h",
            "symbol": namespace + "::" + symbol,
            "array": array_name,
            "declared_size": size,
            "array_padding_bytes": len(data) - size,
            "sha256": hashlib.sha256(png).hexdigest(),
            **image,
        }
        recovered.append((record, png))
    return recovered


def atlas_metadata(graphics):
    icon_body = function_body(graphics, "MiscGraphics::getIcon")
    expected_crop = """
        const_cast<MiscGraphics*>(this)->ensureIconsLoaded();
        return icons.getClippedImage(Rectangle<int>(x * 24, y * 24, 24, 24));
    """
    if compact(expected_crop) != compact(icon_body):
        raise RecoveryError("MiscGraphics::getIcon: original atlas crop changed")
    cursor_body = function_body(graphics, "MiscGraphics::createCursor")
    if compact(cursor_body) != compact(CURSOR_BODY):
        raise RecoveryError("MiscGraphics::createCursor: audited cursor source changed; review descriptors")
    return {
        "file": "icons.png",
        "cell_width": 24,
        "cell_height": 24,
        "columns": 12,
        "rows": 9,
        "source": GRAPHICS_SOURCE,
        "symbol": "MiscGraphics::getIcon",
        "cursor_source_symbol": "MiscGraphics::createCursor",
        "cursors": [
            {
                "id": name,
                "cell": [x, y],
                "rect": [24 * x, 24 * y, 24, 24],
                "hotspot": [hx, hy],
            }
            for name, x, y, hx, hy in CURSOR_CELLS
        ],
    }


def font_metadata(root, graphics):
    initializer = (root / INITIALIZER_SOURCE).read_text(encoding="utf-8")
    constants = function_body(initializer, "Initializer::setConstants")
    families = re.search(r'const\s+String\s+fontFace\s*=\s*platformSplit\(\s*"([^"]+)"\s*,\s*"([^"]+)"\s*,\s*"([^"]+)"\s*\)\s*;', constants)
    if families is None or "constants.setConstant(FontFace,fontFace);" not in compact(constants):
        raise RecoveryError("Initializer::setConstants: unsupported FontFace definition")
    definitions = compact((root / DEFINITIONS_SOURCE).read_text(encoding="utf-8"))
    for platform, argument in (("WINDOWS", "X"), ("MAC", "Y"), ("LINUX", "Z")):
        mapping = f"(defined(JUCE_{platform})&&(JUCE_{platform}==1))#defineplatformSplit(X,Y,Z){argument}"
        if mapping not in definitions:
            raise RecoveryError("Definitions.h: platformSplit mapping changed")
    init = function_body(graphics, "MiscGraphics::init")
    if "Stringfontface=getStrConstant(FontFace);" not in compact(init) or "Silkscreen::" in init:
        raise RecoveryError("MiscGraphics::init: shared font source changed")
    roles = unique_matches(
        r"(silkscreen|verdana12|verdana16)\s*=\s*new\s+Font\(FontOptions\(fontface,\s*([0-9]+(?:\.[0-9]*)?)f,\s*Font::plain\)\)\s*;",
        init, "shared fonts",
    )
    overrides = unique_matches(r"(\w+)->setHeight\(\s*([0-9]+(?:\.[0-9]*)?)f\s*\)\s*;", init, "font heights")
    if set(roles) != {"silkscreen", "verdana12", "verdana16"} or set(overrides) != {"silkscreen"}:
        raise RecoveryError("MiscGraphics::init: unsupported shared font roles/overrides")
    return {
        "scope": "MiscGraphics shared roles only; not a global UI font policy",
        "family_source": INITIALIZER_SOURCE,
        "family_source_symbol": "Initializer::setConstants",
        "platform_macro_source": DEFINITIONS_SOURCE,
        "families": dict(zip(("windows", "macos", "linux"), families.groups())),
        "role_source": GRAPHICS_SOURCE,
        "role_source_symbol": "MiscGraphics::init",
        "roles": [
            {
                "id": name,
                "family_constant": "FontFace",
                "style": "plain",
                "constructor_height": float(height),
                "juce_height": float(overrides.get(name, height)),
            }
            for name, height in roles.items()
        ],
        "height_units": "JUCE Font height; not a Qt pixelSize or pointSize conversion",
        "embedded_silkscreen_loaded_by_init": False,
    }


def recover_files(root):
    recovered = []
    for namespace, stem, expected in SOURCE_GROUPS:
        recovered.extend(recover_group(root, namespace, stem, expected))
    recovered.sort(key=lambda item: item[0]["file"])
    graphics = (root / GRAPHICS_SOURCE).read_text(encoding="utf-8")
    manifest = {
        "schema_version": 1,
        "generator": "scripts/extract_cycle_v1_ui_assets.py",
        "byte_contract": "Exact generated array prefix of declared *_pngSize bytes; no PNG transcoding",
        "assets": [record for record, data in recovered],
        "icon_atlas": atlas_metadata(graphics),
        "fonts": font_metadata(root, graphics),
    }
    files = {record["file"]: data for record, data in recovered}
    files["manifest.json"] = (json.dumps(manifest, indent=2, ensure_ascii=False) + "\n").encode("utf-8")
    return files


def validate_output_directory(output, expected_names):
    if output.is_symlink():
        raise RecoveryError(f"{output}: output directory must not be a symlink")
    if not output.exists():
        return
    if not output.is_dir():
        raise RecoveryError(f"{output}: output is not a directory")
    for path in sorted(output.iterdir()):
        if path.name not in expected_names or path.is_symlink() or not path.is_file():
            raise RecoveryError(f"{path}: unexpected output entry; refusing to overwrite or remove it")


def synchronize_files(output, files, check=False):
    validate_output_directory(output, files)
    if check and not output.exists():
        raise RecoveryError(f"{output}: missing output directory")
    differences = []
    for name, data in files.items():
        path = output / name
        if not path.exists():
            differences.append((path, data, "missing"))
        elif path.read_bytes() != data:
            differences.append((path, data, "differs from original source"))
    if check and differences:
        raise RecoveryError("\n".join(f"{path}: {reason}" for path, data, reason in differences))
    if not check:
        output.mkdir(parents=True, exist_ok=True)
        for path, data, reason in differences:
            path.write_bytes(data)
    return len(differences)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", required=True, type=Path, help="Amaranth source root")
    parser.add_argument("--output", required=True, type=Path, help="Managed output directory, relative to --root or absolute")
    parser.add_argument("--check", action="store_true", help="Validate exact bytes/manifest without writing")
    args = parser.parse_args(argv)
    root = args.root.resolve()
    output = args.output if args.output.is_absolute() else root / args.output
    try:
        files = recover_files(root)
        changed = synchronize_files(output, files, args.check)
    except (OSError, RecoveryError) as error:
        print(f"Asset recovery failed: {error}", file=sys.stderr)
        return 1
    action = "Verified" if args.check else f"Recovered ({changed} files updated)"
    print(f"{action}: {len(files) - 1} original PNGs and manifest in {output}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
