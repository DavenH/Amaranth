#!/usr/bin/env python3

"""Port the supported Cycle 1 canonical preset shape to a Cycle 2 graph.

Cycle 1 must first export the legacy .cyc document as canonical preset JSON.
This script translates ownership and routing while preserving authored meshes,
guide curves, envelope meshes, and cube-component guide assignments. The shared
C++ representation migrator emits format 9 with explicit mesh dimensions and
orthogonal Envelope Yellow poles.
"""

import argparse
from collections import Counter
import copy
import hashlib
import json
import math
import os
from pathlib import Path
import struct
import subprocess
import tempfile

from simplify_cycle_v2_presets import simplify_graph


MESH_GROUPS = {
    "guides": 3,
    "time": 4,
    "magnitude": 5,
    "phase": 6,
    "waveshaper": 9,
    "impulseResponse": 10,
}

ENVELOPE_GROUPS = {
    "volume": 0,
    "pitch": 1,
    "scratch": 2,
    "wavePitch": 8,
}

LEGACY_MIDI_REFERENCE_OFFSET = -12
LEGACY_PITCH_ENVELOPE_OUTPUT_ID = 401
PITCH_ENVELOPE_OUTPUT_ID = 450
MAXIMUM_GROUP_ORDER = 10
MAXIMUM_UNISON_VOICES = 36

MODULATION_SOURCE_NAMES = {
    1: "voiceTime",
    2: "inverseVelocity",
    4: "keyScale",
    5: "channelPressure",
    101: "modWheel",
}

DEFAULT_AXIS_INPUTS = {
    "yellow": 1,
    "red": 4,
    "blue": 2,
}

DEFAULT_MODULATION_MAPPINGS = [
    {"in": 1, "out": 100, "dim": 0},
    {"in": 4, "out": 100, "dim": 1},
    {"in": 2, "out": 100, "dim": 2},
    {"in": 1, "out": 200, "dim": 0},
    {"in": 4, "out": 200, "dim": 1},
    {"in": 2, "out": 200, "dim": 2},
    {"in": 1, "out": 300, "dim": 0},
    {"in": 4, "out": 300, "dim": 1},
    {"in": 2, "out": 300, "dim": 2},
    {"in": 4, "out": 400, "dim": 1},
    {"in": 2, "out": 400, "dim": 2},
    {"in": 4, "out": 450, "dim": 1},
    {"in": 2, "out": 450, "dim": 2},
    {"in": 4, "out": 500, "dim": 1},
    {"in": 2, "out": 500, "dim": 2},
]

LEGACY_PRESENTATION_NODE_IDS = {
    "pitchEnvelope1": "pitchEnvelope",
    "scratchEnvelope1": "scratchEnvelope",
    "volumeEnvelope1": "volumeEnvelope",
}

LAYOUT_MARGIN = 100.0
LAYOUT_GAP = 80.0
LAYOUT_CELL_WIDTH = 366.0
LAYOUT_SPINE_Y = 900.0
LAYOUT_DIRECT_STACK_GAP = 34.0
LAYOUT_DIRECT_OPERATION_GAP = 128.0
LAYOUT_DIRECT_LAYER_OFFSET = 168.0
LAYOUT_SCRATCH_FANOUT_GAP = 180.0
LAYOUT_GLOBAL_LANE_Y = 1424.0
LAYOUT_GLOBAL_NODE_GAP = 48.0

NODE_FOOTPRINTS = {
    "voiceContext": (280.0, 148.0),
    "modulationTriple": (280.0, 126.0),
    "modulationSource": (250.0, 48.0),
    "trilinearMesh": (286.0, 269.0),
    "spectralLayer": (80.0, 80.0),
    "fft": (278.0, 178.0),
    "ifft": (278.0, 178.0),
    "envelope": (295.2, 244.0),
    "add": (150.0, 118.0),
    "multiply": (150.0, 118.0),
    "impulseResponse": (256.0, 210.0),
    "waveshaper": (241.0, 292.0),
    "unison": (295.2, 161.0),
    "reverb": (216.0, 194.0),
    "delay": (216.0, 194.0),
    "equalizer": (256.0, 230.0),
    "output": (190.0, 160.0),
    "globalInput": (116.0, 116.0),
    "gain": (190.0, 194.0),
    "globalOutput": (116.0, 116.0),
}


def graph_migrator_path():
    configured = os.environ.get("CYCLE_V2_GRAPH_MIGRATOR")
    candidates = [
        Path(configured) if configured else None,
        Path(__file__).resolve().parents[1]
        / "build" / "tests" / "cycle-v2" / "CycleV2GraphMigrator",
    ]
    for candidate in candidates:
        if candidate is not None and candidate.is_file():
            return candidate
    raise RuntimeError(
        "CycleV2GraphMigrator is required; build the tests preset first")


def run_graph_migrator(source, destination, raw=False):
    arguments = [str(graph_migrator_path())]
    if raw:
        arguments.append("--raw")
    arguments.extend((str(source), str(destination)))
    completed = subprocess.run(
        arguments,
        check=False,
        capture_output=True,
        text=True,
    )
    if completed.returncode != 0:
        detail = completed.stderr.strip() or completed.stdout.strip()
        raise ValueError(f"Cycle V2 graph migration failed: {detail}")


def write_canonical_graph(graph, destination):
    with tempfile.TemporaryDirectory(
            prefix="cycle-v2-serialization-") as directory:
        source = Path(directory) / "input.cyclegraph"
        first_pass = Path(directory) / "first.cyclegraph"
        source.write_text(json.dumps(graph), encoding="utf-8")
        run_graph_migrator(source, first_pass)
        run_graph_migrator(first_pass, destination)
    canonical = destination.read_text(encoding="utf-8")
    with destination.open("w", encoding="utf-8", newline="\n") as output:
        output.write(canonical)


def migrate_global_audio_graph(graph):
    with tempfile.TemporaryDirectory(prefix="cycle-v2-migration-") as directory:
        source = Path(directory) / "legacy.cyclegraph"
        explicit = Path(directory) / "explicit.cyclegraph"
        source.write_text(json.dumps(graph, indent=4) + "\n", encoding="utf-8")
        run_graph_migrator(source, explicit, raw=True)
        with explicit.open(encoding="utf-8") as migrated_file:
            return json.load(migrated_file)


def node(node_id, kind, x, y, parameters=None, model=None):
    result = {
        "id": node_id,
        "kind": kind,
        "definitionVersion": 1,
        "position": {"x": x, "y": y},
    }
    result["parameters"] = parameters if parameters is not None else {}
    if model is not None:
        result["model"] = model
    return result


def node_footprint(entry):
    return NODE_FOOTPRINTS.get(entry["kind"], (216.0, 194.0))


def set_node_position(nodes_by_id, node_id, x, y):
    if node_id in nodes_by_id:
        nodes_by_id[node_id]["position"] = {"x": x, "y": y}


def set_port_side(nodes_by_id, node_id, group, port_id, side):
    if node_id not in nodes_by_id:
        return
    port_sides = nodes_by_id[node_id].setdefault("portSides", {})
    port_sides.setdefault(group, {})[port_id] = side


def position_is_clear(nodes_by_id, node_id, x, y, ignored_ids=()):
    width, height = node_footprint(nodes_by_id[node_id])
    ignored = set(ignored_ids)
    ignored.add(node_id)
    for other_id, other in nodes_by_id.items():
        if other_id in ignored or other["kind"] == "spectralLayer":
            continue
        other_x = other["position"]["x"]
        other_y = other["position"]["y"]
        other_width, other_height = node_footprint(other)
        if x < other_x + other_width and other_x < x + width \
                and y < other_y + other_height and other_y < y + height:
            return False
    return True


def numbered_node_ids(nodes_by_id, prefix, suffix=""):
    result = []
    index = 1
    while f"{prefix}{index}{suffix}" in nodes_by_id:
        result.append(f"{prefix}{index}{suffix}")
        index += 1
    return result


def layer_mesh_has_vertices(layer):
    mesh = layer["mesh"]
    vertices = mesh.get("vertices")
    if vertices is None:
        vertices = mesh.get("mainMesh", {}).get("vertices", [])
    return bool(vertices)


def direct_layer_pair_operation(nodes_by_id, edges, layer_ids):
    if len(layer_ids) != 2:
        return None
    destinations = []
    for layer_id in layer_ids:
        destinations.extend(
            graph_edge["destNodeId"]
            for graph_edge in edges
            if graph_edge["sourceNodeId"] == layer_id
            and graph_edge["destNodeId"] in nodes_by_id
            and nodes_by_id[graph_edge["destNodeId"]]["kind"]
            in ("add", "multiply")
        )
    if len(destinations) == 2 and destinations[0] == destinations[1]:
        return destinations[0]
    return None


def layout_accumulator_branch(
        nodes_by_id, edges, prefix, start_x, operation_y, mesh_direction):
    layer_ids = numbered_node_ids(nodes_by_id, f"{prefix}Layer")
    if not layer_ids:
        return start_x

    pair_operation = direct_layer_pair_operation(nodes_by_id, edges, layer_ids)
    if pair_operation is not None:
        mesh_height = NODE_FOOTPRINTS["trilinearMesh"][1]
        top_y = operation_y \
            - (mesh_height + LAYOUT_DIRECT_STACK_GAP) / 2.0
        set_node_position(nodes_by_id, layer_ids[0], start_x, top_y)
        set_node_position(
            nodes_by_id,
            layer_ids[1],
            start_x,
            top_y + mesh_height + LAYOUT_DIRECT_STACK_GAP)
        operation_x = start_x + NODE_FOOTPRINTS["trilinearMesh"][0] \
            + LAYOUT_DIRECT_OPERATION_GAP
        set_node_position(nodes_by_id, pair_operation, operation_x, operation_y)
        return operation_x + NODE_FOOTPRINTS["add"][0]

    operation_ids = {
        graph_edge["destNodeId"]
        for graph_edge in edges
        if graph_edge["destNodeId"] in nodes_by_id
        and nodes_by_id[graph_edge["destNodeId"]]["kind"] in ("add", "multiply")
        and graph_edge["sourceNodeId"] in layer_ids
    }
    if len(layer_ids) == 1 and not operation_ids:
        mesh_y = operation_y + LAYOUT_DIRECT_LAYER_OFFSET * mesh_direction
        set_node_position(nodes_by_id, layer_ids[0], start_x, mesh_y)
        return start_x + NODE_FOOTPRINTS["trilinearMesh"][0]

    for zero_index, layer_id in enumerate(layer_ids):
        x = start_x + zero_index * LAYOUT_CELL_WIDTH
        operation_id = f"{prefix}Op{zero_index + 1}"
        mesh_y = operation_y - 349.0 if mesh_direction < 0 \
            else operation_y + NODE_FOOTPRINTS["add"][1] + LAYOUT_GAP
        set_node_position(nodes_by_id, layer_id, x - 68.0, mesh_y)
        set_node_position(nodes_by_id, operation_id, x, operation_y)
        set_node_position(
            nodes_by_id,
            f"{layer_id}Process",
            x + 195.0,
            mesh_y + 94.0)
        set_port_side(
            nodes_by_id,
            layer_id,
            "outputs",
            "out",
            "bottom" if mesh_direction < 0 else "top")
        set_port_side(
            nodes_by_id,
            operation_id,
            "inputs",
            "right",
            "top" if mesh_direction < 0 else "bottom")

    right_edge = start_x + (len(layer_ids) - 1) * LAYOUT_CELL_WIDTH \
        + NODE_FOOTPRINTS["add"][0]
    return right_edge


def apply_compact_layout(nodes, edges):
    nodes_by_id = {entry["id"]: entry for entry in nodes}
    if "voice" not in nodes_by_id:
        set_node_position(nodes_by_id, "output", LAYOUT_MARGIN, LAYOUT_MARGIN)
        return
    spine_y = LAYOUT_SPINE_Y
    transform_y = spine_y - 14.0
    voice_attachments = {}
    for graph_edge in edges:
        if graph_edge["destNodeId"] == "voice":
            voice_attachments[graph_edge["destPortId"]] = \
                graph_edge["sourceNodeId"]
    attachment_ids = [
        voice_attachments[port_id]
        for port_id in ("modulation", "unison", "pitch", "scratch")
        if port_id in voice_attachments
    ]
    attachment_gap = 44.0
    attachment_height = sum(
        node_footprint(nodes_by_id[node_id])[1]
        for node_id in attachment_ids)
    attachment_height += attachment_gap * max(0, len(attachment_ids) - 1)
    attachment_y = spine_y - attachment_height / 2.0
    for node_id in attachment_ids:
        set_node_position(nodes_by_id, node_id, LAYOUT_MARGIN, attachment_y)
        attachment_y += node_footprint(nodes_by_id[node_id])[1] + attachment_gap

    attachment_width = max(
        (node_footprint(nodes_by_id[node_id])[0] for node_id in attachment_ids),
        default=0.0)
    main_start_x = LAYOUT_MARGIN + attachment_width + LAYOUT_GAP
    voice_height = node_footprint(nodes_by_id["voice"])[1]
    set_node_position(
        nodes_by_id,
        "voice",
        main_start_x,
        spine_y - voice_height / 2.0)

    time_layers = numbered_node_ids(nodes_by_id, "timeLayer")
    time_start_x = main_start_x \
        + NODE_FOOTPRINTS["voiceContext"][0] + 100.0
    set_node_position(nodes_by_id, "timeLayer1", time_start_x, transform_y)
    set_node_position(
        nodes_by_id,
        "timeLayer1Process",
        time_start_x + 280.0,
        transform_y + 94.0)
    time_end_x = time_start_x + NODE_FOOTPRINTS["trilinearMesh"][0]
    for zero_index, layer_id in enumerate(time_layers[1:]):
        operation_id = f"timeOp{zero_index + 1}"
        operation_x = time_start_x + NODE_FOOTPRINTS["trilinearMesh"][0] \
            + LAYOUT_GAP + zero_index * LAYOUT_CELL_WIDTH
        set_node_position(nodes_by_id, operation_id, operation_x, transform_y)
        set_node_position(
            nodes_by_id,
            layer_id,
            operation_x - 68.0,
            transform_y - 349.0)
        set_node_position(
            nodes_by_id,
            f"{layer_id}Process",
            operation_x + 195.0,
            transform_y - 255.0)
        set_port_side(nodes_by_id, layer_id, "outputs", "out", "bottom")
        set_port_side(nodes_by_id, operation_id, "inputs", "right", "top")
        time_end_x = operation_x + NODE_FOOTPRINTS["add"][0]

    fft_x = time_end_x + 120.0
    set_node_position(nodes_by_id, "fft", fft_x, transform_y)

    spectral_start_x = fft_x + NODE_FOOTPRINTS["fft"][0] + 120.0
    magnitude_end_x = layout_accumulator_branch(
        nodes_by_id, edges, "magnitude", spectral_start_x, transform_y - 150.0, -1)
    phase_end_x = layout_accumulator_branch(
        nodes_by_id, edges, "phase", spectral_start_x, transform_y + 170.0, 1)
    spectral_end_x = max(magnitude_end_x, phase_end_x)
    ifft_x = spectral_end_x + 110.0
    set_node_position(nodes_by_id, "ifft", ifft_x, transform_y)

    post_x = ifft_x + NODE_FOOTPRINTS["ifft"][0] \
        + LAYOUT_GAP
    volume_multiply_x = None
    for node_id in (
            "volumeMultiply", "waveshaper", "impulseResponse", "equalizer",
            "delay", "reverb", "output"):
        if node_id not in nodes_by_id:
            continue
        set_node_position(nodes_by_id, node_id, post_x, transform_y)
        if node_id == "volumeMultiply":
            volume_multiply_x = post_x
        width, _ = node_footprint(nodes_by_id[node_id])
        post_x += width + LAYOUT_GAP

    auxiliary_y = transform_y + 170.0 + NODE_FOOTPRINTS["add"][1] \
        + LAYOUT_GAP + NODE_FOOTPRINTS["trilinearMesh"][1] + LAYOUT_GAP
    volume_envelopes = numbered_node_ids(nodes_by_id, "volumeEnvelope")
    volume_envelopes.sort(key=lambda node_id: bool(
        nodes_by_id[node_id]["parameters"].get("enabled", False)))
    volume_cell_width = NODE_FOOTPRINTS["envelope"][0] + LAYOUT_GAP
    if volume_multiply_x is not None:
        volume_anchor_x = volume_multiply_x \
            - len(volume_envelopes) * volume_cell_width
        volume_y = transform_y \
            + NODE_FOOTPRINTS["multiply"][1] + LAYOUT_GAP
    else:
        volume_anchor_x = ifft_x \
            + NODE_FOOTPRINTS["ifft"][0] + LAYOUT_GAP
        volume_y = auxiliary_y
    for index, node_id in enumerate(volume_envelopes):
        set_node_position(
            nodes_by_id,
            node_id,
            volume_anchor_x + index * volume_cell_width,
            volume_y)

    attached_node_ids = set(attachment_ids)
    local_envelopes = [
        node_id
        for prefix in ("pitchEnvelope", "scratchEnvelope")
        for node_id in numbered_node_ids(nodes_by_id, prefix)
        if node_id not in attached_node_ids
    ]
    for node_id in local_envelopes:
        target_ids = [
            graph_edge["destNodeId"]
            for graph_edge in edges
            if graph_edge["sourceNodeId"] == node_id
            and graph_edge["destPortId"] == "scratch"
            and graph_edge["destNodeId"] in nodes_by_id
        ]
        if target_ids:
            target_positions = [
                nodes_by_id[target_id]["position"] for target_id in target_ids
            ]
            leftmost_target_x = min(
                position["x"] for position in target_positions)
            envelope_width, envelope_height = node_footprint(
                nodes_by_id[node_id])
            target_centres = [
                position["y"] + NODE_FOOTPRINTS["trilinearMesh"][1] / 2.0
                for position in target_positions
            ]
            candidate_x = leftmost_target_x - envelope_width \
                - LAYOUT_SCRATCH_FANOUT_GAP
            candidate_y = sum(target_centres) / len(target_centres) \
                - envelope_height / 2.0
            ignored_ids = [
                candidate_id for candidate_id in nodes_by_id
                if candidate_id.startswith("modulationOverride")
            ]
            while not position_is_clear(
                    nodes_by_id,
                    node_id,
                    candidate_x,
                    candidate_y,
                    ignored_ids):
                candidate_x -= envelope_width + LAYOUT_GAP
            set_node_position(
                nodes_by_id, node_id, candidate_x, candidate_y)
        else:
            set_node_position(nodes_by_id, node_id, time_start_x, auxiliary_y)

    modulation_targets = {}
    for graph_edge in edges:
        source_id = graph_edge["sourceNodeId"]
        if not source_id.startswith("modulationOverride"):
            continue
        target_sources = modulation_targets.setdefault(
            graph_edge["destNodeId"], [])
        if source_id not in target_sources:
            target_sources.append(source_id)
    unplaced_override_ids = {
        source_id
        for source_ids in modulation_targets.values()
        for source_id in source_ids
    }
    for target_id, source_ids in modulation_targets.items():
        target = nodes_by_id[target_id]
        target_height = node_footprint(target)[1]
        source_height = NODE_FOOTPRINTS["modulationTriple"][1]
        source_gap = 12.0
        source_x = target["position"]["x"]
        direction = -1.0
        if target["kind"] == "trilinearMesh" \
                and target["parameters"].get("signalType") == "spectralPhase":
            direction = 1.0
        source_y = target["position"]["y"] - source_height - LAYOUT_GAP \
            if direction < 0.0 \
            else target["position"]["y"] + target_height + LAYOUT_GAP
        for index, source_id in enumerate(source_ids):
            candidate_y = source_y \
                + direction * index * (source_height + source_gap)
            ignored_ids = unplaced_override_ids - {source_id}
            while not position_is_clear(
                    nodes_by_id,
                    source_id,
                    source_x,
                    candidate_y,
                    ignored_ids):
                candidate_y += direction * (source_height + source_gap)
            set_node_position(
                nodes_by_id,
                source_id,
                source_x,
                candidate_y)
            unplaced_override_ids.remove(source_id)

    visible_nodes = [
        entry for entry in nodes if entry["kind"] != "spectralLayer"
    ]
    min_x = min(entry["position"]["x"] for entry in visible_nodes)
    min_y = min(entry["position"]["y"] for entry in visible_nodes)
    offset_x = LAYOUT_MARGIN - min_x
    offset_y = max(0.0, LAYOUT_MARGIN - min_y)
    for entry in nodes:
        entry["position"]["x"] += offset_x
        entry["position"]["y"] += offset_y


def tighten_global_audio_layout(nodes, edges):
    nodes_by_id = {entry["id"]: entry for entry in nodes}
    if "globalInput" not in nodes_by_id:
        return

    # Migration inserts Gain before wet effects. Follow the resulting serial path.
    downstream = {
        entry["sourceNodeId"]: entry["destNodeId"]
        for entry in edges if entry["connectionKind"] == "signal"
    }
    global_node_ids = []
    node_id = "globalInput"
    while node_id is not None:
        if node_id in global_node_ids:
            raise ValueError("cycle in migrated global audio path")
        global_node_ids.append(node_id)
        node_id = downstream.get(node_id)

    voice = nodes_by_id.get("voice")
    if voice is None:
        x = global_y = LAYOUT_MARGIN
        if "voiceOutput" in nodes_by_id:
            set_node_position(
                nodes_by_id, "voiceOutput", LAYOUT_MARGIN, LAYOUT_MARGIN)
            global_y += node_footprint(nodes_by_id["voiceOutput"])[1] \
                + LAYOUT_GLOBAL_NODE_GAP
    else:
        voice_bottom = max(
            entry["position"]["y"] + node_footprint(entry)[1]
            for entry in nodes
            if entry["id"] not in global_node_ids
            and entry["kind"] != "spectralLayer")
        global_y = max(LAYOUT_GLOBAL_LANE_Y, voice_bottom + LAYOUT_GLOBAL_NODE_GAP)
        x = voice["position"]["x"] + LAYOUT_GLOBAL_NODE_GAP

    for node_id in global_node_ids:
        set_node_position(nodes_by_id, node_id, x, global_y)
        x += node_footprint(nodes_by_id[node_id])[0] + LAYOUT_GLOBAL_NODE_GAP


def edge(source, source_port, destination, destination_port,
         connection_kind="signal", attachment_type="none"):
    return {
        "sourceNodeId": source,
        "sourcePortId": source_port,
        "destNodeId": destination,
        "destPortId": destination_port,
        "connectionKind": connection_kind,
        "attachmentType": attachment_type,
    }


def flat_curve_model(mesh):
    vertices = [
        {
            "id": vertex["id"] + 1,
            "x": vertex["phase"],
            "y": vertex["amp"],
            "curve": vertex["weight"],
        }
        for vertex in mesh["vertices"]
    ]
    return {
        "schema": "flatCurve",
        "version": 1,
        "revision": 1,
        "state": {
            "version": 1,
            "type": "flatCurve",
            "revision": 1,
            "vertices": vertices,
        },
    }


def flat_curve_validation_issue(mesh):
    vertices = mesh.get("vertices", [])
    if len(vertices) < 2:
        return "fewer than two vertices"
    identities = set()
    for vertex in vertices:
        identity = vertex["id"]
        if identity in identities:
            return f"duplicate vertex id {identity}"
        identities.add(identity)
        for field in ("phase", "amp", "weight"):
            value = vertex[field]
            if not math.isfinite(value) or value < 0.0 or value > 1.0:
                return f"vertex {identity} {field} is outside [0, 1]: {value}"
    return None


def trimesh_model(mesh):
    return {
        "schema": "trimesh",
        "version": 2,
        "revision": 1,
        "mesh": copy.deepcopy(mesh),
    }


def envelope_model(layer, morph):
    mesh = copy.deepcopy(layer["mesh"])
    cube_count = len(mesh["mainMesh"]["cubes"])
    return {
        "schema": "envelope",
        "version": 2,
        "revision": 1,
        "state": {
            "version": 2,
            "type": "envelope",
            "revision": 1,
            "mesh": mesh,
            "logarithmic": bool(layer["properties"].get("logarithmic", False)),
            "red": morph["position"]["red"],
            "blue": morph["position"]["blue"],
            "cubeIds": list(range(1, cube_count + 1)),
        },
    }


def require_single_active_layer(groups, group_name):
    layers = groups[MESH_GROUPS[group_name]]["layers"]
    active = [layer for layer in layers if layer["properties"]["active"]]
    if len(active) != 1:
        raise ValueError(
            f"Expected one active {group_name} layer, found {len(active)}")
    return active[0]


def envelope_layers(preset, purpose):
    group = preset["meshLibrary"]["groups"][ENVELOPE_GROUPS[purpose]]
    if "layers" in group:
        return group["layers"]
    return preset["envelopeProps"]["groups"][purpose]["layers"]


def guide_assignments_for_layer(layer, destination, target_kind="trimeshCubeComponent"):
    field_names = {"key": "red", "mod": "blue"}
    result = []
    mesh = layer["mesh"]
    if target_kind == "envelopeCubeComponent":
        mesh = mesh["mainMesh"]
    for cube_index, cube in enumerate(mesh["cubes"]):
        for field, guide_index in cube.get("guides", {}).items():
            if guide_index < 0:
                continue
            target_field = field_names.get(field, field)
            result.append({
                "guideId": f"guide{guide_index + 1}",
                "targetNodeId": destination,
                "target": {
                    "kind": target_kind,
                    "cubeIndex": cube_index,
                    "field": target_field,
                },
            })
    return result


def active_envelope_layer(preset, purpose):
    active = [layer for layer in envelope_layers(preset, purpose)
              if layer["properties"]["active"]]
    if len(active) > 1:
        raise ValueError(
            f"Expected at most one active {purpose} envelope, found {len(active)}")
    return active[0] if active else None


def effective_scratch_envelope(layer):
    if not layer["properties"]["active"]:
        return False
    mesh = layer.get("mesh")
    if mesh is None:
        return False
    return len(mesh.get("mainMesh", {}).get("cubes", [])) > 1


def translated_octave(octave_knob):
    mapped_octave = 4.0 * (octave_knob - 0.5) + 0.5
    return round(mapped_octave)


def translated_control_interval(control_frequency_order):
    return str(1 << int(control_frequency_order))


def engine_realized_float(value):
    return struct.unpack("<f", struct.pack("<f", value))[0]


def translated_voice_duration(voice_length_knob):
    unit_value = engine_realized_float(voice_length_knob)
    return engine_realized_float(math.exp(8.0 * unit_value - 3.0))


def translated_master_gain(volume_knob):
    unit_value = engine_realized_float(volume_knob)
    return engine_realized_float(math.exp(6.0 * unit_value - 3.0))


def translated_impulse_size(size_knob):
    """Return Cycle V2's canonical knob value for Cycle 1's IR length."""
    exponent = int(7.0 + size_knob * 7.0 + 1.0e-5)
    return (exponent - 7.0) / 7.0


def resolved_guide_noise_seed(properties, guide_index):
    stored_seed = properties.get("noiseSeed", -1)
    if stored_seed >= 0:
        return stored_seed
    mixed = ((guide_index + 1) * 0x9e3779b9) & 0xffffffff
    return mixed % 0x2000


def morph_state(preset):
    authored = preset.get("morphPanel") or {}
    return {
        "position": authored.get(
            "position", {"time": 0.5, "red": 0.5, "blue": 0.5}),
        "linking": authored.get(
            "linking", {"time": True, "red": False, "blue": False}),
        "primaryAxis": authored.get("primaryAxis", 0),
    }


def default_modulation_mappings_for_preset(preset, blue_input=2):
    groups = preset["meshLibrary"]["groups"]
    result = []
    for group_name, base_id in (("time", 100), ("magnitude", 200), ("phase", 300)):
        for index, _ in enumerate(groups[MESH_GROUPS[group_name]]["layers"]):
            output_id = base_id + 3 * index
            result.extend([
                {"in": 1, "out": output_id, "dim": 0},
                {"in": 4, "out": output_id, "dim": 1},
                {"in": blue_input, "out": output_id, "dim": 2},
            ])
    for purpose, base_id in (("volume", 400), ("pitch", 450), ("scratch", 500)):
        for index, _ in enumerate(envelope_layers(preset, purpose)):
            output_id = base_id + 2 * index
            result.extend([
                {"in": 4, "out": output_id, "dim": 1},
                {"in": blue_input, "out": output_id, "dim": 2},
            ])
    return result


def canonical_modulation_mappings(mappings):
    result = copy.deepcopy(mappings)
    for mapping in result:
        if mapping["out"] == LEGACY_PITCH_ENVELOPE_OUTPUT_ID:
            mapping["out"] = PITCH_ENVELOPE_OUTPUT_ID
    return result


def modulation_mappings_for_preset(preset):
    actual = preset.get("modMatrix", {}).get("mappings")
    if actual is None:
        actual = default_modulation_mappings_for_preset(preset)
    return canonical_modulation_mappings(actual)


def modulation_mapping_index(preset):
    result = {}
    for mapping in modulation_mappings_for_preset(preset):
        key = (mapping["out"], mapping["dim"])
        if key in result and result[key] != mapping["in"]:
            raise ValueError(
                f"conflicting modulation sources for output {key[0]} "
                f"dimension {key[1]}")
        result[key] = mapping["in"]
    return result


def modulation_source_configuration(preset, input_id, fallback_constant=0.5):
    if input_id in MODULATION_SOURCE_NAMES:
        return {
            "source": MODULATION_SOURCE_NAMES[input_id],
            "controller": 1,
            "constant": 0.5,
        }
    if 100 <= input_id < 200:
        return {
            "source": "midiCC",
            "controller": input_id - 100,
            "constant": 0.5,
        }
    if 200 <= input_id < 220:
        utilities = preset.get("modMatrix", {}).get("utilities")
        utility_index = input_id - 200
        if utilities is None or utility_index >= len(utilities):
            raise ValueError(
                f"modulation utility {utility_index + 1} has no exported value")
        return {
            "source": "constant",
            "controller": 1,
            "constant": utilities[utility_index],
        }
    if input_id >= 220:
        return {
            "source": "constant",
            "controller": 1,
            "constant": fallback_constant,
        }
    raise ValueError(f"unsupported modulation input {input_id}")


def modulation_validation_issues(preset):
    try:
        mappings = modulation_mapping_index(preset)
        for input_id in mappings.values():
            modulation_source_configuration(preset, input_id)
    except ValueError as error:
        return [str(error)]
    return []


def append_modulation_overrides(
        preset, nodes, edges, output_bindings, position):
    mappings = modulation_mapping_index(preset)
    axes = ("yellow", "red", "blue")
    baseline_inputs = {}
    for dimension, axis in enumerate(axes):
        candidates = [
            mappings.get((output_id, dimension))
            for output_id, (_, dimensions) in output_bindings.items()
            if dimension in dimensions
        ]
        counts = Counter(candidates)
        maximum_count = max(counts.values(), default=0)
        preferred = DEFAULT_AXIS_INPUTS[axis]
        if counts.get(preferred) == maximum_count:
            baseline_inputs[axis] = preferred
        else:
            baseline_inputs[axis] = next(
                (input_id for input_id in candidates
                 if counts[input_id] == maximum_count),
                preferred)

    morph = next(entry for entry in nodes if entry["id"] == "morph")
    for axis, input_id in baseline_inputs.items():
        constant = position["time" if axis == "yellow" else axis]
        configuration = {
            "source": "constant",
            "controller": 1,
            "constant": constant,
        } if input_id is None else modulation_source_configuration(
            preset, input_id, constant)
        morph["parameters"][f"{axis}Source"] = configuration["source"]
        morph["parameters"][f"{axis}Controller"] = configuration["controller"]
        morph["parameters"][f"{axis}Constant"] = configuration["constant"]

    target_overrides = {}
    for output_id, (node_id, dimensions) in output_bindings.items():
        for dimension in dimensions:
            axis = axes[dimension]
            input_id = mappings.get((output_id, dimension))
            if input_id == baseline_inputs[axis]:
                continue
            if input_id is None:
                configuration = {
                    "source": "constant",
                    "controller": 1,
                    "constant": position["time" if axis == "yellow" else axis],
                }
            else:
                configuration = modulation_source_configuration(
                    preset,
                    input_id,
                    position["time" if axis == "yellow" else axis])
            target_overrides.setdefault(node_id, {})[axis] = configuration

    for index, (target_id, overrides) in enumerate(target_overrides.items(), 1):
        source_id = f"modulationOverride{index}"
        parameters = {}
        for axis in axes:
            configuration = overrides.get(axis, {
                "source": "constant",
                "controller": 1,
                "constant": position["time" if axis == "yellow" else axis],
            })
            parameters[f"{axis}Source"] = configuration["source"]
            parameters[f"{axis}Controller"] = configuration["controller"]
            parameters[f"{axis}Constant"] = configuration["constant"]
        nodes.append(node(source_id, "modulationTriple", 100, 100, parameters))
        for axis in overrides:
            edges.append(edge(source_id, axis, target_id, axis))


def envelope_node(preset, layer, purpose, node_id, x, y, level=1.0):
    morph = morph_state(preset)
    return node(
        node_id,
        "envelope",
        x,
        y,
        {
            "enabled": bool(layer["properties"]["active"]),
            "purpose": purpose,
            "logarithmic": bool(layer["properties"].get("logarithmic", False)),
            "red": morph["position"]["red"],
            "blue": morph["position"]["blue"],
            "level": level,
            "declick": bool(preset["settings"].get("Declick", True))
                if purpose == "volume" else False,
        },
        envelope_model(layer, morph),
    )


def effective_reverb_high_pass(preset, stored_value):
    product_version = preset.get("details", {}).get("productVersion")
    if product_version is not None and float(product_version) < 1.5:
        return 0.05
    return stored_value


def convert(source):
    issues = validate_conversion(source)
    if issues:
        formatted = "\n".join(f"- {issue}" for issue in issues)
        raise ValueError(f"Preset cannot be represented without loss:\n{formatted}")

    preset = source["preset"]
    groups = preset["meshLibrary"]["groups"]
    morph = morph_state(preset)
    position = morph["position"]
    axes = ["yellow", "red", "blue"]
    oscillator_knobs = list(preset["oscControls"].get("knobs", []))
    oscillator_knobs.extend([0.5] * (3 - len(oscillator_knobs)))
    octave = translated_octave(oscillator_knobs[1])
    oversampling = preset["settings"].get("OversampleFactorRltm", 1)
    control_interval = translated_control_interval(
        preset["settings"].get("ControlFreq", 8))
    guide_layers = groups[MESH_GROUPS["guides"]]["layers"]
    has_spectral_layers = any(
        layer_mesh_has_vertices(layer)
        for group_name in ("magnitude", "phase")
        for layer in groups[MESH_GROUPS[group_name]]["layers"])

    nodes = [
        node("voice", "voiceContext", 100, 520, {
            "domain": "waveform",
            "octave": octave,
            "voiceLength": oscillator_knobs[2],
            "pitch": 0.0,
            "portamento": False,
            "oversampling": f"{oversampling}x",
            "controlInterval": control_interval,
        }),
        node("morph", "modulationTriple", 100, 100, {
            "yellowSource": "voiceTime",
            "yellowController": 1,
            "yellowConstant": position["time"],
            "redSource": "keyScale",
            "redController": 1,
            "redConstant": position["red"],
            "blueSource": "inverseVelocity",
            "blueController": 1,
            "blueConstant": position["blue"],
        }),
    ]
    if has_spectral_layers:
        nodes.extend([
            node("fft", "fft", 1050, 500, {"cycleFrames": 2048, "mode": "cycle"}),
            node("ifft", "ifft", 2150, 500, {"cycleFrames": 2048, "mode": "cyclic"}),
        ])
    edges = [
        edge("morph", "modulation", "voice", "modulation",
             "configurationAttachment", "modulationTriple"),
    ]
    unison = preset["effects"]["Unison"]
    if unison["enabled"]:
        knobs = unison["knobs"]
        group_mode = unison.get("groupMode", True)
        individual_voices = unison.get("voices", [])
        # Order is the group control. Individual playback uses the entire model.
        order = int(MAXIMUM_GROUP_ORDER * knobs[3] + 1) if group_mode else len(individual_voices)
        order = min(MAXIMUM_GROUP_ORDER, order)
        voices = [{"detune": 0.5, "pan": 0.5, "phase": 0.0}]
        if not group_mode:
            voices = [
                {
                    "detune": voice.get("fine", 0.5),
                    "pan": voice.get("pan", 0.5),
                    "phase": voice.get("phase", 0.0),
                }
                for voice in individual_voices
            ]
        nodes.append(node("unison", "unison", 100, 300, {
            "enabled": True,
            "mode": "group" if group_mode else "individual",
            "order": order,
            "width": 70.0 * knobs[0],
            "panSpread": knobs[1],
            "phase": knobs[2],
            "jitter": knobs[4],
        }, {
            "schema": "unisonVoices",
            "version": 1,
            "revision": 1,
            "voices": voices,
        }))
        edges.append(edge(
            "unison", "unison", "voice", "unison",
            "configurationAttachment", "unison"))
    guide_assignments = []
    modulation_output_bindings = {}
    mesh_parameters = {
        "range": 0.5,
        "signalType": "time",
        "polarity": "bipolar",
        "yellow": position["time"],
        "red": position["red"],
        "blue": position["blue"],
        "primaryAxis": axes[morph["primaryAxis"]],
    }
    mesh_scratch_channels = {}

    time_source = None
    for index, layer in enumerate(groups[MESH_GROUPS["time"]]["layers"], 1):
        layer_id = f"timeLayer{index}"
        process_id = f"{layer_id}Process"
        pan = layer["properties"].get("pan", 0.5)
        parameters = dict(mesh_parameters)
        parameters["enabled"] = bool(layer["properties"]["active"])
        nodes.append(node(
            layer_id,
            "trilinearMesh",
            470,
            380 + 190 * index,
            parameters,
            trimesh_model(layer["mesh"])))
        modulation_output_bindings[100 + 3 * (index - 1)] = \
            (layer_id, (0, 1, 2))
        layer_source = (layer_id, "out")
        if abs(pan - 0.5) > 0.000001:
            nodes.append(node(
                process_id, "spectralLayer", 700, 380 + 190 * index, {
                "pan": pan,
            }))
            edges.append(edge(layer_id, "out", process_id, "in"))
            layer_source = (process_id, "out")
        guide_assignments.extend(guide_assignments_for_layer(layer, layer_id))
        mesh_scratch_channels[layer_id] = \
            layer["properties"].get("scratchChannel", -1)
        if time_source is None:
            time_source = layer_source
            continue
        operation_id = f"timeOp{index - 1}"
        nodes.append(node(operation_id, "add", 780, 430 + 95 * index))
        edges.append(edge(time_source[0], time_source[1], operation_id, "left"))
        edges.append(edge(layer_source[0], layer_source[1], operation_id, "right"))
        time_source = (operation_id, "out")
    if has_spectral_layers:
        edges.append(edge(time_source[0], time_source[1], "fft", "time"))

    def append_spectral_stack(group_name, fft_port, ifft_port, y):
        signal = ("fft", fft_port)
        emitted_index = 0
        for source_index, layer in enumerate(
                groups[MESH_GROUPS[group_name]]["layers"]):
            if not layer_mesh_has_vertices(layer):
                continue
            emitted_index += 1
            index = emitted_index
            layer_id = f"{group_name}Layer{index}"
            process_id = f"{layer_id}Process"
            operation_id = f"{group_name}Op{index}"
            parameters = dict(mesh_parameters)
            parameters["enabled"] = bool(layer["properties"]["active"])
            parameters["range"] = layer["properties"].get("range", 0.5)
            mode = "additive" if group_name == "phase" \
                or layer["properties"]["mode"] == 0 \
                else "multiplicative"
            parameters["signalType"] = "spectralPhase" \
                if group_name == "phase" else "spectralMagnitude"
            parameters["polarity"] = "unipolar" \
                if mode == "additive" else "bipolar"
            if group_name == "magnitude":
                parameters["magnitudeMode"] = "spectrum" if mode == "additive" else "filter"
            operation = "add" if mode == "additive" else "multiply"
            nodes.append(node(
                layer_id, "trilinearMesh", 1150, y + 170 * (index - 1),
                parameters, trimesh_model(layer["mesh"])))
            output_base = 200 if group_name == "magnitude" else 300
            modulation_output_bindings[output_base + 3 * source_index] = \
                (layer_id, (0, 1, 2))
            nodes.append(node(operation_id, operation, 1810, y + 170 * (index - 1)))
            pan = layer["properties"].get("pan", 0.5)
            layer_source = (layer_id, "out")
            if abs(pan - 0.5) > 0.000001:
                nodes.append(node(
                    process_id,
                    "spectralLayer",
                    1490,
                    y + 170 * (index - 1),
                    {"pan": pan}))
                edges.append(edge(layer_id, "out", process_id, "in"))
                layer_source = (process_id, "out")
            edges.extend([
                edge(signal[0], signal[1], operation_id, "left"),
                edge(layer_source[0], layer_source[1], operation_id, "right"),
            ])
            guide_assignments.extend(guide_assignments_for_layer(layer, layer_id))
            mesh_scratch_channels[layer_id] = \
                layer["properties"].get("scratchChannel", -1)
            signal = (operation_id, "out")
        edges.append(edge(signal[0], signal[1], "ifft", ifft_port))

    if has_spectral_layers:
        append_spectral_stack("magnitude", "mag", "mag", 70)
        append_spectral_stack("phase", "phase", "phase", 820)

    guide_props = preset["guideCurveProps"]["guides"]
    guides = []
    for index, layer in enumerate(guide_layers):
        props = guide_props[index] if index < len(guide_props) else {
            "noiseLevel": 0.0,
            "offsetLevel": 0.0,
            "phaseLevel": 0.0,
        }
        guides.append({
            "id": f"guide{index + 1}",
            "shortLabel": f"G{index + 1}",
            "name": "",
            "colourIndex": index,
            "shelfOrder": index,
            "enabled": bool(layer["properties"]["active"]),
            "noise": props["noiseLevel"],
            "dcOffset": props["offsetLevel"],
            "phase": props["phaseLevel"],
            "noiseSeed": resolved_guide_noise_seed(props, index),
            "revision": 1,
            "model": flat_curve_model(layer["mesh"]),
        })

    signal_node, signal_port = ("ifft", "time") if has_spectral_layers else time_source
    waveshaper = preset["effects"]["Waveshaper"]
    waveshaper_layers = groups[MESH_GROUPS["waveshaper"]]["layers"]
    if waveshaper["enabled"]:
        nodes.append(node("waveshaper", "waveshaper", 2450, 500, {
            "enabled": True,
            "pre": waveshaper["knobs"][0],
            "post": waveshaper["knobs"][1],
            "aaFactor": str(waveshaper["oversampleFactor"]),
        }, flat_curve_model(waveshaper_layers[0]["mesh"])))

    envelope_y = {"volume": 120, "pitch": 1050, "scratch": 1280}
    envelope_ids = {purpose: {} for purpose in ("volume", "pitch", "scratch")}
    for purpose in ("volume", "pitch", "scratch"):
        for index, layer in enumerate(envelope_layers(preset, purpose), 1):
            if purpose == "pitch" and not layer["properties"]["active"]:
                continue
            if purpose == "scratch" and not effective_scratch_envelope(layer):
                continue
            envelope_id = f"{purpose}Envelope{index}"
            nodes.append(envelope_node(
                preset, layer, purpose, envelope_id,
                2450 + 310 * (index - 1), envelope_y[purpose]))
            guide_assignments.extend(guide_assignments_for_layer(
                layer, envelope_id, "envelopeCubeComponent"))
            if layer["properties"]["active"]:
                envelope_ids[purpose][index - 1] = envelope_id
                output_base = {"volume": 400, "pitch": 450, "scratch": 500}[
                    purpose]
                modulation_output_bindings[output_base + 2 * (index - 1)] = \
                    (envelope_id, (1, 2))

    volume_id = next(iter(envelope_ids["volume"].values()), None)
    if volume_id is None and preset["settings"].get("Declick", True):
        volume_id = "volumeEnvelope1"
        volume_layers = envelope_layers(preset, "volume")
        if not volume_layers:
            nodes.append(node(volume_id, "envelope", 2450, envelope_y["volume"], {
                "enabled": False,
                "purpose": "volume",
                "logarithmic": False,
                "red": morph["position"]["red"],
                "blue": morph["position"]["blue"],
                "level": 1.0,
                "declick": True,
            }))
    if volume_id is not None:
        nodes.append(node("volumeMultiply", "multiply", 2780, 500))
        edges.append(edge(signal_node, signal_port, "volumeMultiply", "left"))
        edges.append(edge(volume_id, "env", "volumeMultiply", "right"))
        signal_node = "volumeMultiply"
        signal_port = "out"
    if waveshaper["enabled"]:
        edges.append(edge(signal_node, signal_port, "waveshaper", "time"))
        signal_node = "waveshaper"
        signal_port = "time"

    impulse = preset["effects"]["ImpulseModeller"]
    if impulse["enabled"]:
        impulse_layer = groups[MESH_GROUPS["impulseResponse"]]["layers"][0]
        nodes.append(node("impulseResponse", "impulseResponse", 2600, 660, {
            "enabled": True,
            "size": translated_impulse_size(impulse["knobs"][0]),
            "post": impulse["knobs"][1],
            "highPass": impulse["knobs"][2] if len(impulse["knobs"]) > 2 else 0.0,
        }, flat_curve_model(impulse_layer["mesh"])))
        edges.append(edge(
            signal_node, signal_port, "impulseResponse", "time"))
        signal_node = "impulseResponse"
        signal_port = "time"

    equalizer = preset["effects"].get("EQ") or {"enabled": False}
    if equalizer["enabled"]:
        knobs = equalizer["knobs"]
        parameters = {"enabled": True}
        for index in range(5):
            parameters[f"band{index + 1}Gain"] = knobs[index]
            parameters[f"band{index + 1}Frequency"] = knobs[index + 5]
        nodes.append(node("equalizer", "equalizer", 2720, 660, parameters))
        edges.append(edge(signal_node, signal_port, "equalizer", "time"))
        signal_node = "equalizer"
        signal_port = "time"

    delay = preset["effects"]["Delay"]
    if delay["enabled"]:
        nodes.append(node("delay", "delay", 2860, 660, {
            "enabled": True,
            "time": delay["knobs"][0],
            "feedback": delay["knobs"][1],
            "spinIters": delay["knobs"][2],
            "spin": delay["knobs"][3],
            "wet": delay["knobs"][4],
        }))
        edges.append(edge(signal_node, signal_port, "delay", "time"))
        signal_node = "delay"
        signal_port = "time"

    reverb = preset["effects"]["Reverb"]
    if reverb["enabled"]:
        nodes.append(node("reverb", "reverb", 3000, 660, {
            "enabled": True,
            "size": reverb["knobs"][0],
            "damp": reverb["knobs"][1],
            "width": reverb["knobs"][2],
            "highPass": effective_reverb_high_pass(
                preset, reverb["knobs"][3]),
            "wet": reverb["knobs"][4],
        }))
        edges.append(edge(signal_node, signal_port, "reverb", "time"))
        signal_node = "reverb"
        signal_port = "time"
    pitch_id = next(iter(envelope_ids["pitch"].values()), None)
    if pitch_id is not None:
        edges.append(edge(pitch_id, "env", "voice", "pitch"))
    for mesh_node_id, scratch_channel in mesh_scratch_channels.items():
        scratch_id = envelope_ids["scratch"].get(scratch_channel)
        if scratch_id is not None:
            edges.append(edge(
                scratch_id, "env", mesh_node_id, "scratch",
                "processingAttachment", "scratchEnvelope"))

    append_modulation_overrides(
        preset,
        nodes,
        edges,
        modulation_output_bindings,
        position)

    nodes.append(node("output", "output", 3150, 500, {
        "gain": oscillator_knobs[0],
    }))
    edges.append(edge(signal_node, signal_port, "output", "time"))

    graph = {
        "format": "cycle-v2-graph",
        "formatVersion": 4,
        "unisonWidthLayoutVersion": 1,
        "nodes": nodes,
        "guides": guides,
        "guideHeatmaps": [],
        "guideAssignments": guide_assignments,
        "edges": edges,
        "probes": [],
    }
    simplify_graph(graph)
    apply_compact_layout(graph["nodes"], graph["edges"])
    migrated = migrate_global_audio_graph(graph)
    tighten_global_audio_layout(migrated["nodes"], migrated["edges"])
    return migrated


def validate_conversion(source):
    preset = source["preset"]
    issues = []
    required_sections = (
        "meshLibrary", "oscControls", "effects", "settings", "guideCurveProps",
    )
    for section in required_sections:
        if section not in preset:
            issues.append(f"missing canonical section: {section}")
    if issues:
        return issues

    groups = preset["meshLibrary"]["groups"]
    if not groups[MESH_GROUPS["time"]]["layers"]:
        issues.append("time layer group is empty")

    for group_name in ("time", "magnitude", "phase"):
        for index, layer in enumerate(groups[MESH_GROUPS[group_name]]["layers"], 1):
            properties = layer["properties"]
            if properties.get("gain", 0.0) != 0.0:
                issues.append(
                    f"{group_name} layer {index} has unmapped gain "
                    f"{properties['gain']}")
            if properties.get("fineTune", 0.0) != 0.0:
                issues.append(
                    f"{group_name} layer {index} has unmapped fine tune "
                    f"{properties['fineTune']}")
    for purpose in ("volume", "pitch", "scratch"):
        active_count = sum(
            bool(layer["properties"]["active"])
            for layer in envelope_layers(preset, purpose)
        )
        if active_count > 1 and purpose != "scratch":
            issues.append(
                f"{purpose} has {active_count} active Envelopes; Cycle V2 accepts one")
    for index, layer in enumerate(envelope_layers(preset, "scratch"), 1):
        if layer["properties"]["active"] and layer.get("mesh") is None:
            issues.append(
                f"active scratch Envelope {index} has no authored mesh")
    wave_loaded = preset["effects"]["ImpulseModeller"].get("waveLoaded", False) \
        or bool(preset.get("multisample", {}).get("samples", []))
    if wave_loaded and any(
            layer["properties"]["active"]
            for layer in envelope_layers(preset, "wavePitch")):
        issues.append("active wave-pitch Envelope has no Cycle V2 destination")

    unison = preset["effects"]["Unison"]
    if unison["enabled"] and not unison.get("groupMode", True):
        voice_count = len(unison.get("voices", []))
        if voice_count == 0:
            issues.append("active individual-mode Unison has no voices")
        elif voice_count > MAXIMUM_UNISON_VOICES:
            issues.append(
                f"individual-mode Unison has {voice_count} voices; "
                f"Cycle V2 supports {MAXIMUM_UNISON_VOICES}")
        else:
            for index, voice in enumerate(unison.get("voices", []), 1):
                for field in ("fine", "pan", "phase"):
                    value = voice.get(field, 0.0)
                    if not math.isfinite(value) or value < 0.0 or value > 1.0:
                        issues.append(
                            f"individual-mode Unison voice {index} {field} "
                            f"is outside [0, 1]: {value}")
                        break
    impulse = preset["effects"]["ImpulseModeller"]
    if impulse["enabled"] and impulse.get("waveLoaded", False):
        issues.append("sample-backed ImpulseModeller has no Cycle V2 resource mapping")
    if impulse["enabled"] \
            and not groups[MESH_GROUPS["impulseResponse"]]["layers"]:
        issues.append("active ImpulseModeller has no authored curve layer")
    if impulse["enabled"] \
            and groups[MESH_GROUPS["impulseResponse"]]["layers"]:
        issue = flat_curve_validation_issue(
            groups[MESH_GROUPS["impulseResponse"]]["layers"][0]["mesh"])
        if issue is not None:
            issues.append(f"ImpulseModeller curve is not representable: {issue}")
    if preset.get("multisample", {}).get("samples", []):
        issues.append("external multisamples have no Cycle V2 destination")
    issues.extend(modulation_validation_issues(preset))

    oversampling = preset["settings"].get("OversampleFactorRltm", 1)
    if oversampling not in (1, 2, 4, 8):
        issues.append(f"unsupported realtime oversampling factor: {oversampling}")
    waveshaper = preset["effects"]["Waveshaper"]
    if waveshaper["enabled"] \
            and not groups[MESH_GROUPS["waveshaper"]]["layers"]:
        issues.append("active Waveshaper has no authored curve layer")
    if waveshaper["enabled"] \
            and groups[MESH_GROUPS["waveshaper"]]["layers"]:
        issue = flat_curve_validation_issue(
            groups[MESH_GROUPS["waveshaper"]]["layers"][0]["mesh"])
        if issue is not None:
            issues.append(f"Waveshaper curve is not representable: {issue}")
    guide_layers = groups[MESH_GROUPS["guides"]]["layers"]
    for index, layer in enumerate(guide_layers, 1):
        issue = flat_curve_validation_issue(layer["mesh"])
        if issue is not None:
            issues.append(f"Guide {index} curve is not representable: {issue}")
    return issues


def validate_audio_parity_subset(source):
    preset = source["preset"]
    groups = preset["meshLibrary"]["groups"]
    issues = []

    for group_name in ("time", "magnitude", "phase"):
        layers = groups[MESH_GROUPS[group_name]]["layers"]
        active = [layer for layer in layers if layer["properties"]["active"]]
        active_count = len(active)
        if group_name == "magnitude" and active_count == 0:
            issues.append("magnitude requires at least one active layer; found 0")
            continue
        if group_name == "time" and active_count != 1:
            issues.append(
                f"{group_name} requires exactly one active layer; found {active_count}")
            continue
        for properties in (layer["properties"] for layer in active):
            if properties["gain"] != 0.0 or properties["fineTune"] != 0.0:
                issues.append(f"{group_name} layer gain and fine tune must be neutral")
            if group_name == "time" and properties["pan"] != 0.5:
                issues.append("time layer pan must be centered")
            if group_name == "phase" and properties["mode"] != 0:
                issues.append("phase layer must use additive mode")

    unsupported_effects = ("ImpulseModeller", "Unison", "Delay", "Reverb", "EQ")
    for effect_name in unsupported_effects:
        if preset["effects"][effect_name]["enabled"]:
            issues.append(f"active {effect_name} is not supported by strict audio parity")

    active_envelopes = {
        purpose: [
            layer for layer in envelope_layers(preset, purpose)
            if layer["properties"]["active"]
        ]
        for purpose in ("volume", "pitch", "scratch")
    }
    if active_envelopes["pitch"]:
        issues.append("active pitch envelope is not supported by strict audio parity")

    if preset.get("multisample", {}).get("samples", []):
        issues.append("external multisamples are not supported by strict audio parity")
    issues.extend(modulation_validation_issues(preset))

    oversampling = preset["settings"].get("OversampleFactorRltm", 1)
    if oversampling not in (1, 2, 4, 8):
        issues.append(f"unsupported realtime oversampling factor: {oversampling}")

    for guide in preset["guideCurveProps"]["guides"]:
        if guide["noiseLevel"] != 0.0:
            issues.append("Guide noise must be disabled for deterministic audio parity")

    if len(active_envelopes["volume"]) > 1:
        issues.append("strict audio parity supports at most one volume envelope")
    if len(active_envelopes["scratch"]) > 1:
        issues.append("strict audio parity supports at most one scratch envelope")
    magnitude_layers = groups[MESH_GROUPS["magnitude"]]["layers"]
    active_magnitude_layers = [
        layer for layer in magnitude_layers if layer["properties"]["active"]
    ]
    if (active_envelopes["scratch"]
            and len(active_magnitude_layers) == 1
            and not active_magnitude_layers[0]["mesh"]["vertices"]):
        issues.append("scratch envelope requires an authored magnitude layer")

    return issues


def file_sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def equivalence_manifest(source, source_document, destination, factory_preset):
    preset = source["preset"]
    oscillator_knobs = list(preset["oscControls"].get("knobs", []))
    oscillator_knobs.extend([0.5] * (3 - len(oscillator_knobs)))
    duration = translated_voice_duration(oscillator_knobs[2])
    master_gain = translated_master_gain(oscillator_knobs[0])
    octave = translated_octave(oscillator_knobs[1])
    source_document = source_document.resolve()
    destination = destination.resolve()
    repository = Path(__file__).resolve().parents[1]
    return {
        "schema": "cycle-v1-v2-audio-equivalence.v1",
        "status": "verified",
        "v1": {
            "factoryPreset": factory_preset,
            "sourceDocument": str(source_document.relative_to(repository)),
            "sha256": file_sha256(source_document),
        },
        "v2": {
            "graph": str(destination.relative_to(repository)),
            "sha256": file_sha256(destination),
            "renderOverrides": {
                "voiceDurationSeconds": duration,
            },
        },
        "translation": {
            "midiNoteOffset": 12 * octave,
            "legacyMidiReferenceOffset": LEGACY_MIDI_REFERENCE_OFFSET,
            "v1MasterGain": master_gain,
            "v2OutputGainUnitValue": oscillator_knobs[0],
            "v2OutputHeadroom": 0.125,
            "timeLayer": "timeLayer1",
            "magnitudeLayer": "magnitudeLayer1 -> magnitudeLayer1Process",
            "phaseLayer": "phaseLayer1 -> phaseLayer1Process",
            "volumeEnvelope": "volumeEnvelope when active",
            "scratchEnvelope": "scratchEnvelope when active",
            "morph": "morph",
            "constantGainPolicy": "Cycle1 master gain maps to Output; Cycle2 fixed headroom remains separate",
        },
        "thresholds": {
            "correlationMin": 0.98,
            "gainMatchedResidualMax": 0.20,
            "spectrumRmseDbMax": 6.0,
            "cyclogramMeanRowDifferenceMax": 0.20,
        },
    }


def preserve_presentation(converted, existing):
    existing_nodes = {node["id"]: node for node in existing.get("nodes", [])}
    for node in converted.get("nodes", []):
        previous = existing_nodes.get(node["id"])
        if previous is None:
            legacy_id = LEGACY_PRESENTATION_NODE_IDS.get(node["id"])
            previous = existing_nodes.get(legacy_id)
        if previous is None:
            continue
        for property_name in ("position", "portSides", "editorWidth", "editorHeight"):
            if property_name in previous:
                node[property_name] = copy.deepcopy(previous[property_name])
            else:
                node.pop(property_name, None)
    converted["probes"] = copy.deepcopy(existing.get("probes", []))
    return converted


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("source", type=Path, help="Cycle 1 canonical preset JSON")
    parser.add_argument("destination", type=Path, help="Cycle 2 .cyclegraph output")
    parser.add_argument("--strict-audio-parity", action="store_true")
    parser.add_argument("--manifest", type=Path)
    parser.add_argument("--source-document", type=Path)
    parser.add_argument("--factory-preset")
    parser.add_argument(
        "--preserve-presentation",
        action="store_true",
        help="reuse node positions and editor presentation from the destination",
    )
    args = parser.parse_args()

    with args.source.open(encoding="utf-8") as source_file:
        source = json.load(source_file)
    if args.strict_audio_parity:
        issues = validate_audio_parity_subset(source)
        if issues:
            formatted = "\n".join(f"- {issue}" for issue in issues)
            raise ValueError(f"Preset is outside the strict audio parity subset:\n{formatted}")
    converted = convert(source)
    if args.preserve_presentation and args.destination.is_file():
        with args.destination.open(encoding="utf-8") as existing_file:
            converted = preserve_presentation(converted, json.load(existing_file))
    args.destination.parent.mkdir(parents=True, exist_ok=True)
    write_canonical_graph(converted, args.destination)
    if args.manifest is not None:
        if not args.strict_audio_parity:
            raise ValueError("--manifest requires --strict-audio-parity")
        if args.source_document is None or not args.factory_preset:
            raise ValueError("--manifest requires --source-document and --factory-preset")
        manifest = equivalence_manifest(
            source, args.source_document, args.destination, args.factory_preset)
        args.manifest.parent.mkdir(parents=True, exist_ok=True)
        with args.manifest.open("w", encoding="utf-8") as manifest_file:
            json.dump(manifest, manifest_file, indent=4)
            manifest_file.write("\n")


if __name__ == "__main__":
    main()
