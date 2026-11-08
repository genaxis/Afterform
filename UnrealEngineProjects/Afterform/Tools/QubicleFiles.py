"""
Qubicle files for the voxel pipeline (2026-11-09): writes .qb for editing in Qubicle and reads back what Qubicle saves.

  .qb    Qubicle Binary 1.1: a list of named matrices. Written by Tools/VoxToFbx.py, one matrix per part.
  .qbcl  Qubicle 3 project: a tree of nodes (model, matrix, compound), each matrix zlib-packed in columns.
         Saved by Qubicle; Tools/VoxToFbx.py reads Assets/Source/Qubicle/<Name>.qbcl instead of the .vox when it exists.

Axes. MagicaVoxel is Z up; Qubicle keeps its own left-handed Y-up space. One voxel maps as
  Qubicle (x, y, z) = MagicaVoxel (x, z, -y - 1)
which is what the owner's own .qbcl files of 2026-01 hold (checked against the .vox of the same heroes), so a model looks
the same in both editors, and a .qb written left-handed opens in that space without a flip.

Run alone for a self-check:  python -I Tools/QubicleFiles.py <file.qb|file.qbcl>  (prints the matrices and voxel counts).
"""

import struct
import sys
import zlib

# Bit 0 of a .qbcl voxel's fourth byte = solid; the value 2 there marks a run (repeat count in the first byte).
QBCL_RUN = 2


def to_qubicle(position):
    """MagicaVoxel voxel -> Qubicle voxel."""
    x, y, z = position
    return (x, z, -y - 1)


def from_qubicle(position):
    """Qubicle voxel -> MagicaVoxel voxel."""
    x, y, z = position
    return (x, -z - 1, y)


def write_qb(path, parts):
    """
    parts: part name -> {MagicaVoxel position: (r, g, b)}. One matrix per part, left-handed, uncompressed, RGBA,
    alpha 255 = solid, 0 = empty.
    """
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
    with open(path, "wb") as file:
        file.write(out)


def read_qb(path):
    """A .qb file -> part name -> {MagicaVoxel position: (r, g, b)}."""
    data = open(path, "rb").read()
    _version, color_format, z_axis, compressed, _mask, count = struct.unpack("<IIIIII", data[:24])
    if compressed:
        raise ValueError("%s: compressed .qb is not supported, save it uncompressed or as .qbcl" % path)
    offset = 24
    parts = {}
    for _ in range(count):
        length = data[offset]
        name = data[offset + 1:offset + 1 + length].decode("latin1")
        offset += 1 + length
        sx, sy, sz, px, py, pz = struct.unpack("<IIIiii", data[offset:offset + 24])
        offset += 24
        voxels = {}
        for z in range(sz):
            for y in range(sy):
                for x in range(sx):
                    a, b, c, alpha = data[offset:offset + 4]
                    offset += 4
                    if alpha:
                        color = (c, b, a) if color_format == 1 else (a, b, c)
                        # A right-handed file stores z mirrored.
                        qz = pz + z if z_axis == 0 else -(pz + z) - 1
                        voxels[from_qubicle((px + x, py + y, qz))] = color
        parts[name] = voxels
    return parts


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


if __name__ == "__main__":
    for file_path in sys.argv[1:]:
        loaded = read_any(file_path)
        print("%s: %d matrices, %d voxels" % (file_path, len(loaded), sum(len(v) for v in loaded.values())))
        for part, cells in sorted(loaded.items()):
            print("  %-28s %6d" % (part, len(cells)))
