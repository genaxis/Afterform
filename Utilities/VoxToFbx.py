"""
Exports every Afterform MagicaVoxel model (the MODELS list of Utilities/VoxToGltf.py) for the static-mesh pipeline of
2026-11-08 (owner): characters, weapons and props all become Static Meshes whose body parts stay separate.

  python -I Utilities/VoxToFbx.py                 every model
  python -I Utilities/VoxToFbx.py Hans Trion      only these (asset names without SM_)

For each model it writes, under Assets\\Export:
  Qubicle\\<Name>.qb     every part as its own named matrix: opens in Qubicle for editing (save there as .qbcl);
  Fbx\\<Name>.fbx        every part as its own named object with its own material slot (Hand_R, Index_01_R, Head...),
                         so in Unreal a single part can be selected (by material slot or polygroup) to paint weights;
  Fbx\\<Name>.json       sockets for a character: the rest position and axes of every joint, weapons attach to them.

Qubicle (2026-11-09): open Export\\Qubicle\\<Name>.qb in Qubicle, edit, save into Assets\\Source\\Qubicle
and run this script again; the joints still come from the .vox, matrix names are the parts.
  <Name>.qbcl  a saved project = the whole model: it replaces all the .vox voxels;
  <Name>.qb    an export; Qubicle exports only the selected matrices, so it replaces the parts it names and the other
               parts stay as they were (2026-11-11, the owner's first round trip: a Head alone, compressed).
With both there the older one is laid first. Utilities/VoxToGltf.py lays the same files over the moving body (SK_<Name>),
so run this script first, then VoxToGltf, then the import. A .qb saved from Qubicle over Export\\Qubicle\\<Name>.qb itself is not
lost: the next run sees it is not its own file and keeps it in Source\\Qubicle\\<Name>.qb before writing a new export.
A .fbx exported by hand from Qubicle into Source\\Qubicle\\<Name>.fbx is imported instead of the generated one
(Utilities/ImportVoxelModels.py), but then the parts are whatever Qubicle wrote.

Rules: 1 voxel = 10 cm; Unreal axes: X forward (the model's front, -Y in MagicaVoxel), Y right, Z up. A character's
origin is on the ground between the feet; a weapon's origin is its grip; any other model's origin is its middle.
Vertex color = voxel color, vertex alpha = 1 on parts whose name contains "Glow" (the emissive mask of M_Voxel).
"""

import json
import math
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import VoxToGltf as gltf  # noqa: E402
import QubicleFiles as qubicle  # noqa: E402
from VoxReader import read_vox  # noqa: E402

import ProjectPaths  # noqa: E402
EXPORT = ProjectPaths.ASSETS_EXPORT
QUBICLE_SOURCE = qubicle.SOURCE
CM = 10.0  # one voxel in centimeters


def asset_name(name):
    """SK_Hans / SM_Trion -> Hans / Trion (the static mesh is SM_<Name>)."""
    for prefix in ("SK_", "SM_", "SK_", "SM_"):
        if name.startswith(prefix):
            return name[len(prefix):]
    return name


part_label = qubicle.part_label


def to_fbx(p):
    """MagicaVoxel voxels -> FBX centimeters (right-handed, Z up): Unreal's importer mirrors Y into its own axes."""
    return (-p[1] * CM, p[0] * CM, p[2] * CM)


def to_unreal(p):
    """MagicaVoxel voxels -> Unreal centimeters (X forward, Y right, Z up)."""
    return (-p[1] * CM, -p[0] * CM, p[2] * CM)


def build_parts(model, part_of, glowing, origin):
    """Per part: vertices, polygons (quads), normals and colors of its exposed faces. A face between two parts stays."""
    parts = {}
    voxels = model.voxels
    for position, color_index in voxels.items():
        part = part_of(position)
        r, g, b, _a = model.palette[color_index]
        color = (r / 255.0, g / 255.0, b / 255.0, 1.0 if position in glowing else 0.0)
        data = parts.setdefault(part, {"vertices": [], "quads": [], "normals": [], "colors": [], "index": {}})
        for direction in gltf.DIRECTIONS:
            neighbor = (position[0] + direction[0], position[1] + direction[1], position[2] + direction[2])
            if neighbor in voxels and part_of(neighbor) == part:
                continue
            quad = []
            for corner in gltf.face_corners(position, direction):
                local = (corner[0] - origin[0], corner[1] - origin[1], corner[2] - origin[2])
                key = local
                if key not in data["index"]:
                    data["index"][key] = len(data["vertices"])
                    data["vertices"].append(to_fbx(local))
                quad.append(data["index"][key])
            data["quads"].append(quad)
            normal = to_fbx(direction)
            data["normals"].extend([tuple(c / CM for c in normal)] * 4)
            data["colors"].extend([color] * 4)
    return parts


# The axes of gear (owner, 2026-11-12: sort out the axes of the heroes' gear). One rule for every mesh in the engine:
#   a weapon with a length (a blade, a spear, a barrel, a staff): +X runs along it to its point or muzzle, +Z is its upper side;
#   a thing held upright (a bow, a shield, a book, a censer): +Z up, +X the side that faces the enemy;
#   the origin at the grip.
# The models are drawn as their authors like (a sword standing up, a pistol lying along its side); the export turns the mesh.
# Each turn is written in the engine's axes: where the old X, Y and Z go.
TURNS = {
    # A blade drawn standing up: its length (old +Z) goes to +X, its edge (old +X) down, so the flat stays on the sides.
    "blade": lambda x, y, z: (z, y, -x),
    # Drawn lying along -Y (the saber, the blaster, the rifle): the point or muzzle goes to +X, the top stays up.
    "side": lambda x, y, z: (-y, x, z),
    # Drawn lying along +Y (the staff): its far end goes to +X, the top stays up.
    "quarter": lambda x, y, z: (y, -x, z),
    # Drawn with its back to the enemy: half a turn around the upright.
    "about": lambda x, y, z: (-x, -y, z),
}
# Where the hand holds a long weapon whose model has no part named as its handle: this share of its length from the butt
# (the thinner end). Without it the origin was the middle of the model, and the lower half of a pole ran into the ground.
LONG_GRIPS = {"Trion": 0.36, "Nori": 0.4}


def long_grip(model, share):
    """A point on the middle line of a long model, share of its length from its thinner end (voxels)."""
    low, high = model.bounds()
    axis = max(range(3), key=lambda i: high[i] - low[i])
    length = high[axis] - low[axis] + 1
    ends = [0, 0]
    for position in model.voxels:
        along = (position[axis] - low[axis]) / float(length)
        if along < 0.15:
            ends[0] += 1
        elif along > 0.85:
            ends[1] += 1
    from_low = ends[0] <= ends[1]
    grip = [(low[i] + high[i] + 1) / 2.0 for i in range(3)]
    grip[axis] = low[axis] + length * share if from_low else high[axis] + 1 - length * share
    return tuple(grip)


GEAR_TURNS = {"Nesk": "blade", "Trion": "blade", "Raito": "blade", "Lasta": "blade", "Jata": "blade",
              "Spek": "side", "Vex": "side", "Lefo": "side", "Nori": "quarter", "Kasken": "about", "Dirp": "about"}


def turn_parts(parts, turn):
    """Turns the finished mesh. FBX space is the engine's with Y mirrored, so a point goes there and back around the turn."""
    def turned(v):
        x, y, z = turn(v[0], -v[1], v[2])
        return (x, -y, z)
    for data in parts.values():
        data["vertices"] = [turned(v) for v in data["vertices"]]
        data["normals"] = [turned(n) for n in data["normals"]]


def _floats(values):
    return ",".join("%.6g" % v for v in values)


def write_fbx(path, parts):
    """An ASCII FBX 7.4 scene: one Model + Geometry + Material per part (part name everywhere)."""
    lines = ["; FBX 7.4.0 project file", "; Afterform VoxToFbx", "FBXHeaderExtension:  {", "\tFBXHeaderVersion: 1003", "\tFBXVersion: 7400",
             '\tCreator: "Afterform VoxToFbx"', "}", "GlobalSettings:  {", "\tVersion: 1000", "\tProperties70:  {"]
    for key, kind, value in (("UpAxis", "int", 2), ("UpAxisSign", "int", 1), ("FrontAxis", "int", 1), ("FrontAxisSign", "int", -1),
                             ("CoordAxis", "int", 0), ("CoordAxisSign", "int", 1), ("OriginalUpAxis", "int", 2), ("OriginalUpAxisSign", "int", 1)):
        lines.append('\t\tP: "%s", "int", "Integer", "",%d' % (key, value))
    lines += ['\t\tP: "UnitScaleFactor", "double", "Number", "",1', '\t\tP: "OriginalUnitScaleFactor", "double", "Number", "",1', "\t}", "}"]
    count = len(parts)
    lines += ["Definitions:  {", "\tVersion: 100", "\tCount: %d" % (count * 3), '\tObjectType: "Model" {', "\t\tCount: %d" % count, "\t}",
              '\tObjectType: "Geometry" {', "\t\tCount: %d" % count, "\t}", '\tObjectType: "Material" {', "\t\tCount: %d" % count, "\t}", "}",
              "Objects:  {"]
    connections = []
    for number, (name, data) in enumerate(sorted(parts.items())):
        geometry, model, material = 1000000 + number, 2000000 + number, 3000000 + number
        flat = [c for v in data["vertices"] for c in v]
        polygon = []
        for quad in data["quads"]:
            polygon += [quad[0], quad[1], quad[2], -quad[3] - 1]
        normals = [c for n in data["normals"] for c in n]
        colors = [c for col in data["colors"] for c in col]
        lines += ['\tGeometry: %d, "Geometry::%s", "Mesh" {' % (geometry, name),
                  "\t\tVertices: *%d {" % len(flat), "\t\t\ta: " + _floats(flat), "\t\t}",
                  "\t\tPolygonVertexIndex: *%d {" % len(polygon), "\t\t\ta: " + ",".join(str(i) for i in polygon), "\t\t}",
                  "\t\tGeometryVersion: 124",
                  "\t\tLayerElementNormal: 0 {", "\t\t\tVersion: 101", '\t\t\tName: ""', '\t\t\tMappingInformationType: "ByPolygonVertex"',
                  '\t\t\tReferenceInformationType: "Direct"', "\t\t\tNormals: *%d {" % len(normals), "\t\t\t\ta: " + _floats(normals), "\t\t\t}", "\t\t}",
                  "\t\tLayerElementColor: 0 {", "\t\t\tVersion: 101", '\t\t\tName: "Col"', '\t\t\tMappingInformationType: "ByPolygonVertex"',
                  '\t\t\tReferenceInformationType: "Direct"', "\t\t\tColors: *%d {" % len(colors), "\t\t\t\ta: " + _floats(colors), "\t\t\t}", "\t\t}",
                  "\t\tLayerElementMaterial: 0 {", "\t\t\tVersion: 101", '\t\t\tName: ""', '\t\t\tMappingInformationType: "AllSame"',
                  '\t\t\tReferenceInformationType: "IndexToDirect"', "\t\t\tMaterials: *1 {", "\t\t\t\ta: 0", "\t\t\t}", "\t\t}",
                  "\t\tLayer: 0 {", "\t\t\tVersion: 100",
                  '\t\t\tLayerElement:  {', '\t\t\t\tType: "LayerElementNormal"', "\t\t\t\tTypedIndex: 0", "\t\t\t}",
                  '\t\t\tLayerElement:  {', '\t\t\t\tType: "LayerElementColor"', "\t\t\t\tTypedIndex: 0", "\t\t\t}",
                  '\t\t\tLayerElement:  {', '\t\t\t\tType: "LayerElementMaterial"', "\t\t\t\tTypedIndex: 0", "\t\t\t}", "\t\t}", "\t}",
                  '\tModel: %d, "Model::%s", "Mesh" {' % (model, name), "\t\tVersion: 232", "\t\tProperties70:  {", "\t\t}", "\t\tShading: T",
                  '\t\tCulling: "CullingOff"', "\t}",
                  '\tMaterial: %d, "Material::%s", "" {' % (material, name), "\t\tVersion: 102", '\t\tShadingModel: "lambert"', "\t\tMultiLayer: 0",
                  "\t\tProperties70:  {", "\t\t}", "\t}"]
        connections += ['\tC: "OO",%d,0' % model, '\tC: "OO",%d,%d' % (geometry, model), '\tC: "OO",%d,%d' % (material, model)]
    lines += ["}", "Connections:  {"] + connections + ["}", ""]
    with open(path, "w", encoding="utf-8", newline="\n") as file:
        file.write("\n".join(lines))


def parts_by_name(model, part_of):
    """Part name -> {position: (r, g, b)}: one Qubicle matrix per part (Utilities/QubicleFiles.py keeps the axes)."""
    parts = {}
    for position, color_index in model.voxels.items():
        parts.setdefault(part_of(position), {})[position] = model.palette[color_index][:3]
    return parts


def keep_saved_export(short, model, part_of):
    """
    The owner saved from Qubicle over Export/Qubicle/<Name>.qb instead of into Source/Qubicle, and this run is about to
    write over it. This script writes the .qb and the .json together, so a .qb that is younger than its .json and is
    not what this run would write is the owner's: its parts go into Source/Qubicle/<Name>.qb (on top of the parts
    already kept there, unless a younger .qbcl has replaced those). True when it kept something.
    """
    export = os.path.join(EXPORT, "Qubicle", short + ".qb")
    written = os.path.join(EXPORT, "Fbx", short + ".json")
    if not (os.path.exists(export) and os.path.exists(written)):
        return False
    if os.path.getmtime(export) - os.path.getmtime(written) < 60:
        return False
    with open(export, "rb") as file:
        if file.read() == qubicle.qb_bytes(parts_by_name(model, part_of)):
            return False
    saved = qubicle.read_any(export)
    kept_path = os.path.join(QUBICLE_SOURCE, short + ".qb")
    project = os.path.join(QUBICLE_SOURCE, short + ".qbcl")
    kept = {}
    if os.path.exists(kept_path) and not (os.path.exists(project) and os.path.getmtime(project) > os.path.getmtime(kept_path)):
        kept = qubicle.read_any(kept_path)
    kept.update(saved)
    os.makedirs(QUBICLE_SOURCE, exist_ok=True)
    qubicle.write_qb(kept_path, kept)
    print("%s: the .qb saved over the export is kept as %s (%s)" % (short, kept_path, ", ".join(sorted(saved))))
    return True


def _quaternion(axes):
    """Rotation (x, y, z, w) whose X, Y, Z axes are the three given unit vectors (Unreal space)."""
    (m00, m10, m20), (m01, m11, m21), (m02, m12, m22) = axes
    trace = m00 + m11 + m22
    if trace > 0:
        s = math.sqrt(trace + 1.0) * 2
        return ((m21 - m12) / s, (m02 - m20) / s, (m10 - m01) / s, 0.25 * s)
    if m00 > m11 and m00 > m22:
        s = math.sqrt(1.0 + m00 - m11 - m22) * 2
        return (0.25 * s, (m01 + m10) / s, (m02 + m20) / s, (m21 - m12) / s)
    if m11 > m22:
        s = math.sqrt(1.0 + m11 - m00 - m22) * 2
        return ((m01 + m10) / s, 0.25 * s, (m12 + m21) / s, (m02 - m20) / s)
    s = math.sqrt(1.0 + m22 - m00 - m11) * 2
    return ((m02 + m20) / s, (m12 + m21) / s, 0.25 * s, (m10 - m01) / s)


def convert(name, folder, base, kind):
    merged_path = os.path.join(gltf.ASSET_ROOT, folder, "Merge", base + "_Merge.vox")
    if not os.path.exists(merged_path):
        merged_path = os.path.join(gltf.ASSET_ROOT, folder, "Merge", base + "_Model.vox")
    merged = read_vox(merged_path)
    source = read_vox(os.path.join(gltf.ASSET_ROOT, folder, "Source", base + "_Source.vox"))
    if kind == "character":
        gltf.name_unnamed_parts(source)
        gltf.name_lone_arm(source)
    glowing = gltf.emissive_positions(merged, source)
    short = asset_name(name)
    sockets = {}
    if kind == "character":
        bone_of = gltf.assign_bones(merged, source)
        skeleton = gltf.compute_skeleton(bone_of)
        origin = skeleton["root"][0]

        def part_of(position):
            return part_label(bone_of.get(position, "root"))

        for bone, (where, axes) in skeleton.items():
            local = gltf._sub(where, origin)
            unreal_axes = [tuple(c / CM for c in to_unreal(axis)) for axis in axes]
            # The mirror into Unreal's axes flips one axis: keep the frame right-handed for a valid rotation.
            unreal_axes[2] = tuple(-c for c in unreal_axes[2])
            sockets[bone] = {"location": to_unreal(local), "rotation": _quaternion(unreal_axes)}
    else:
        handle = [p for p, path in source.part_path.items() if any("handle" in n.lower() for n in path) and p in merged.voxels]
        b = gltf.box(handle) if handle else gltf.box(list(merged.voxels))
        origin = gltf.GRIPS.get(name, tuple((b[0][i] + b[1][i]) / 2.0 for i in range(3)))
        if short in LONG_GRIPS:
            origin = long_grip(merged, LONG_GRIPS[short])
        path_of = source.part_path

        def part_of(position):
            path = path_of.get(position)
            return part_label(path[-1]) if path else "Body"

    # A model edited in Qubicle wins: its matrices are the parts, the joints still come from the .vox (same space).
    edited = qubicle.with_edits(short, merged, part_of, glowing)
    if keep_saved_export(short, edited[0], edited[1]):
        edited = qubicle.with_edits(short, merged, part_of, glowing)
    merged, part_of, glowing = edited

    parts = build_parts(merged, part_of, glowing, origin)
    if short in GEAR_TURNS:
        turn_parts(parts, TURNS[GEAR_TURNS[short]])
    os.makedirs(os.path.join(EXPORT, "Fbx"), exist_ok=True)
    os.makedirs(os.path.join(EXPORT, "Qubicle"), exist_ok=True)
    write_fbx(os.path.join(EXPORT, "Fbx", short + ".fbx"), parts)
    qubicle.write_qb(os.path.join(EXPORT, "Qubicle", short + ".qb"), parts_by_name(merged, part_of))
    with open(os.path.join(EXPORT, "Fbx", short + ".json"), "w", encoding="utf-8") as file:
        json.dump({"kind": kind, "parts": sorted(parts), "sockets": sockets}, file, indent=1)
    return short, len(parts), sum(len(d["quads"]) for d in parts.values())


def main():
    wanted = set(sys.argv[1:])
    for model in gltf.MODELS:
        if wanted and asset_name(model[0]) not in wanted:
            continue
        short, count, quads = convert(*model)
        print("%-28s %3d parts %7d faces" % (short, count, quads))


if __name__ == "__main__":
    main()
