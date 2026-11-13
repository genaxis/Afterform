"""
Qubicle files for the voxel pipeline (2026-11-09): writes .qb for editing in Qubicle and reads back what Qubicle saves.

  .qb    Qubicle Binary 1.1: a list of named matrices. Written by Utilities/VoxToFbx.py, one matrix per part (uncompressed);
         read back uncompressed or compressed (Qubicle's own export compresses and writes a visibility mask in alpha).
  .qbcl  Qubicle 3 project: a tree of nodes (model, matrix, compound), each matrix zlib-packed in columns.
         Saved by Qubicle; Utilities/VoxToFbx.py reads Assets/Source/Qubicle/<Name>.qbcl instead of the .vox when it exists.

Axes. MagicaVoxel is Z up; Qubicle keeps its own left-handed Y-up space. One voxel maps as
  Qubicle (x, y, z) = MagicaVoxel (x, z, -y - 1)
which is what the owner's own .qbcl files of 2026-01 hold (checked against the .vox of the same heroes), so a model looks
the same in both editors, and a .qb written left-handed opens in that space without a flip.

Run alone for a self-check:  python -I Utilities/QubicleFiles.py <file.qb|file.qbcl>  (prints the matrices and voxel counts).
"""

import os
import struct
import sys
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from VoxReader import VoxModel  # noqa: E402

# The owner's Qubicle files: <Name>.qbcl (a saved project, the whole model) and <Name>.qb (an export of some matrices).
import ProjectPaths  # noqa: E402
SOURCE = os.path.join(ProjectPaths.ASSETS_SOURCE, "Qubicle")

# Bit 0 of a .qbcl voxel's fourth byte = solid; the value 2 there marks a run (repeat count in the first byte).
QBCL_RUN = 2

# A compressed .qb: these two values stand in the place of a voxel.
QB_RUN = 2
QB_NEXT_SLICE = 6


def to_qubicle(position):
    """MagicaVoxel voxel -> Qubicle voxel."""
    x, y, z = position
    return (x, z, -y - 1)


def from_qubicle(position):
    """Qubicle voxel -> MagicaVoxel voxel."""
    x, y, z = position
    return (x, -z - 1, y)


def qb_bytes(parts):
    """
    parts: part name -> {MagicaVoxel position: (r, g, b)}. One matrix per part, left-handed, uncompressed, RGBA,
    alpha 255 = solid, 0 = empty. A part without voxels is left out.
    """
    parts = {name: voxels for name, voxels in parts.items() if voxels}
    out = bytearray(struct.pack("<4BIIIII", 1, 1, 0, 0, 0, 0, 0, 0, len(parts)))
    for name, voxels in sorted(parts.items()):
        cells = {to_qubicle(p): color for p, color in voxels.items()}
        low = [min(c[i] for c in cells) for i in range(3)]
        size = [max(c[i] for c in cells) - low[i] + 1 for i in range(3)]
        encoded = name.encode("ascii", "replace")[:255]
        out += struct.pack("<B", len(encoded)) + encoded + struct.pack("<IIIiii", *size, *low)
        for z in range(size[2]):
            for y in range(size[1]):
                for x in range(size[0]):
                    color = cells.get((low[0] + x, low[1] + y, low[2] + z))
                    out += b"\x00\x00\x00\x00" if color is None else struct.pack("4B", color[0], color[1], color[2], 255)
    return bytes(out)


def write_qb(path, parts):
    with open(path, "wb") as file:
        file.write(qb_bytes(parts))


def read_qb(path):
    """A .qb file -> part name -> {MagicaVoxel position: (r, g, b)}."""
    data = open(path, "rb").read()
    _version, color_format, z_axis, compressed, _mask, count = struct.unpack("<IIIIII", data[:24])
    offset = 24
    parts = {}
    for _ in range(count):
        length = data[offset]
        name = data[offset + 1:offset + 1 + length].decode("latin1")
        offset += 1 + length
        sx, sy, sz, px, py, pz = struct.unpack("<IIIiii", data[offset:offset + 24])
        offset += 24
        if compressed:
            cells, offset = _packed_slices(data, offset, sx, sy, sz, path)
        else:
            cells = data[offset:offset + sx * sy * sz * 4]
            offset += len(cells)
        voxels = {}
        for z in range(sz):
            for y in range(sy):
                for x in range(sx):
                    at = (x + y * sx + z * sx * sy) * 4
                    a, b, c, alpha = cells[at:at + 4]
                    # Alpha is 255 or, with the visibility mask on (Qubicle's own export), the mask of open sides.
                    if alpha:
                        color = (c, b, a) if color_format == 1 else (a, b, c)
                        # A right-handed file stores z mirrored.
                        qz = pz + z if z_axis == 0 else -(pz + z) - 1
                        voxels[from_qubicle((px + x, py + y, qz))] = color
        # Two matrices with one name (Qubicle allows it) become one part.
        parts.setdefault(name, {}).update(voxels)
    return parts


def _packed_slices(data, offset, sx, sy, sz, path):
    """
    A compressed .qb matrix (what Qubicle's own export writes by default) -> its cells as in an uncompressed one.
    Slice by slice along z: a voxel, or QB_RUN + count + voxel, until QB_NEXT_SLICE.
    """
    cells = bytearray(sx * sy * sz * 4)
    for z in range(sz):
        index = 0
        while True:
            entry = data[offset:offset + 4]
            offset += 4
            if len(entry) < 4:
                raise ValueError("%s: the file ends inside a matrix" % path)
            code = struct.unpack("<I", entry)[0]
            if code == QB_NEXT_SLICE:
                break
            repeat = 1
            if code == QB_RUN:
                repeat = struct.unpack("<I", data[offset:offset + 4])[0]
                entry = data[offset + 4:offset + 8]
                offset += 8
            if index + repeat > sx * sy:
                raise ValueError("%s: a slice holds more voxels than its matrix" % path)
            at = (z * sx * sy + index) * 4
            cells[at:at + repeat * 4] = entry * repeat
            index += repeat
    return cells, offset


def _string(data, offset):
    length = struct.unpack("<I", data[offset:offset + 4])[0]
    return data[offset + 4:offset + 4 + length].decode("utf-8", "replace"), offset + 4 + length


def _matrix_voxels(raw, size, position):
    """One .qbcl matrix: columns along Y, X outside, Z inside; each column = entry count + entries (color or run)."""
    sx, sy, sz = size
    voxels = {}
    offset = 0
    for x in range(sx):
        for z in range(sz):
            count = struct.unpack("<H", raw[offset:offset + 2])[0]
            offset += 2
            y = 0
            read = 0
            while read < count:
                entry = raw[offset:offset + 4]
                offset += 4
                read += 1
                repeat = 1
                if entry[3] == QBCL_RUN:
                    repeat = entry[0]
                    entry = raw[offset:offset + 4]
                    offset += 4
                    read += 1
                for _ in range(repeat):
                    if entry[3] & 1:
                        voxels[from_qubicle((position[0] + x, position[1] + y, position[2] + z))] = (entry[0], entry[1], entry[2])
                    y += 1
            if y != sy:
                raise ValueError("matrix column %d,%d has %d voxels, expected %d" % (x, z, y, sy))
    return voxels


def read_qbcl(path):
    """A .qbcl file -> part name -> {MagicaVoxel position: (r, g, b)}. Hidden matrices are skipped."""
    data = open(path, "rb").read()
    if data[:4] != b"QBCL":
        raise ValueError("%s is not a Qubicle project" % path)
    width, height = struct.unpack("<II", data[12:20])
    offset = 20 + width * height * 4
    for _ in range(7):  # title, description, metadata, author, company, website, copyright
        _text, offset = _string(data, offset)
    offset += 16  # file id
    parts = {}

    def node(offset):
        kind, _unknown = struct.unpack("<II", data[offset:offset + 8])
        name, offset = _string(data, offset + 8)
        visible = data[offset]
        offset += 3
        size = struct.unpack("<3I", data[offset:offset + 12])
        position = struct.unpack("<3i", data[offset + 12:offset + 24])
        offset += 36  # size, position, pivot
        if kind in (0, 2):
            packed = struct.unpack("<I", data[offset:offset + 4])[0]
            raw = zlib.decompress(data[offset + 4:offset + 4 + packed])
            offset += 4 + packed
            if kind == 0 and visible:
                voxels = _matrix_voxels(raw, size, position)
                if voxels:
                    # Two matrices with one name (Qubicle allows it) become one part.
                    parts.setdefault(name, {}).update(voxels)
        if kind in (1, 2):
            children = struct.unpack("<I", data[offset:offset + 4])[0]
            offset += 4
            for _ in range(children):
                offset = node(offset)
        return offset

    node(offset)
    return parts


def read_any(path):
    return read_qbcl(path) if path.lower().endswith(".qbcl") else read_qb(path)


def part_label(text):
    """hand_r -> Hand_R, index_01_l -> Index_01_L, BodyGlow_0 -> BodyGlow."""
    if text.endswith("_0") and text[:-2]:
        text = text[:-2]
    return "_".join(piece[:1].upper() + piece[1:] for piece in text.split("_"))


def edits(short):
    """The owner's Qubicle files of a model (SOURCE/<Name>.qbcl and .qb), the older one first."""
    found = [os.path.join(SOURCE, short + extension) for extension in (".qbcl", ".qb")]
    return sorted((path for path in found if os.path.exists(path)), key=os.path.getmtime)


def apply_edit(path, model, part_of, glowing, glow_colors):
    """
    A model with a Qubicle file laid over it: voxels with their own palette, the part of every voxel and the glowing
    voxels (a matrix whose name has "Glow", or a color the .vox uses only on glow parts).
    A .qbcl is a whole project and replaces everything. A .qb is an export of the selected matrices: the parts it names
    are replaced (a named matrix without voxels removes its part), the other parts stay.
    """
    result = VoxModel()
    result.palette = [(0, 0, 0, 0)]
    colors = {}
    part = {}
    glow = set()

    def put(position, color, name, lit):
        if color not in colors:
            colors[color] = len(result.palette)
            result.palette.append(color + (255,))
        result.voxels[position] = colors[color]
        part[position] = name
        if lit:
            glow.add(position)

    loaded = {}
    for name, voxels in read_any(path).items():
        loaded.setdefault(part_label(name), {}).update(voxels)
    if not path.lower().endswith(".qbcl"):
        for position, color_index in model.voxels.items():
            name = part_of(position)
            if name not in loaded:
                put(position, model.palette[color_index][:3], name, position in glowing)
    for name, voxels in loaded.items():
        for position, color in voxels.items():
            put(position, color, name, "glow" in name.lower() or color in glow_colors)
    return result, part, glow


def with_edits(short, model, part_of, glowing):
    """
    A .vox model (its voxels, the part name of a voxel, its glowing voxels) with the owner's Qubicle files laid over it.
    Without such files the same three come back untouched. Utilities/VoxToFbx.py (the Static Mesh) and Utilities/VoxToGltf.py
    (the moving body) both go through here, so an edit shows in both.
    """
    glow_colors = {model.palette[c][:3] for p, c in model.voxels.items() if p in glowing}
    for path in edits(short):
        model, by_position, glowing = apply_edit(path, model, part_of, glowing, glow_colors)
        part_of = by_position.__getitem__
    return model, part_of, glowing


if __name__ == "__main__":
    for file_path in sys.argv[1:]:
        loaded = read_any(file_path)
        print("%s: %d matrices, %d voxels" % (file_path, len(loaded), sum(len(v) for v in loaded.values())))
        for part, cells in sorted(loaded.items()):
            print("  %-28s %6d" % (part, len(cells)))
