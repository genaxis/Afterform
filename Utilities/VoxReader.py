"""
Reader for MagicaVoxel .vox files (format version 150 / 200), pure Python, no extra libraries.

Reads every model of the file together with the scene graph (nTRN / nGRP / nSHP), so a file with several
parts placed in the MagicaVoxel scene comes out as one list of voxels in a common space.
Also reads the palette and the materials (MATL), so emissive colors can be told apart.

Used by Utilities/VoxToGltf.py. Coordinates stay in MagicaVoxel space here (Z up); converting to Unreal happens there.
"""

import math
import struct

# MagicaVoxel's palette used when a file has no RGBA chunk.
DEFAULT_PALETTE = [
    0x00000000, 0xffffffff, 0xffccffff, 0xff99ffff, 0xff66ffff, 0xff33ffff, 0xff00ffff, 0xffffccff, 0xffccccff, 0xff99ccff, 0xff66ccff, 0xff33ccff, 0xff00ccff, 0xffff99ff, 0xffcc99ff, 0xff9999ff,
    0xff6699ff, 0xff3399ff, 0xff0099ff, 0xffff66ff, 0xffcc66ff, 0xff9966ff, 0xff6666ff, 0xff3366ff, 0xff0066ff, 0xffff33ff, 0xffcc33ff, 0xff9933ff, 0xff6633ff, 0xff3333ff, 0xff0033ff, 0xffff00ff,
    0xffcc00ff, 0xff9900ff, 0xff6600ff, 0xff3300ff, 0xff0000ff, 0xffffffcc, 0xffccffcc, 0xff99ffcc, 0xff66ffcc, 0xff33ffcc, 0xff00ffcc, 0xffffcccc, 0xffcccccc, 0xff99cccc, 0xff66cccc, 0xff33cccc,
    0xff00cccc, 0xffff99cc, 0xffcc99cc, 0xff9999cc, 0xff6699cc, 0xff3399cc, 0xff0099cc, 0xffff66cc, 0xffcc66cc, 0xff9966cc, 0xff6666cc, 0xff3366cc, 0xff0066cc, 0xffff33cc, 0xffcc33cc, 0xff9933cc,
    0xff6633cc, 0xff3333cc, 0xff0033cc, 0xffff00cc, 0xffcc00cc, 0xff9900cc, 0xff6600cc, 0xff3300cc, 0xff0000cc, 0xffffff99, 0xffccff99, 0xff99ff99, 0xff66ff99, 0xff33ff99, 0xff00ff99, 0xffffcc99,
    0xffcccc99, 0xff99cc99, 0xff66cc99, 0xff33cc99, 0xff00cc99, 0xffff9999, 0xffcc9999, 0xff999999, 0xff669999, 0xff339999, 0xff009999, 0xffff6699, 0xffcc6699, 0xff996699, 0xff666699, 0xff336699,
    0xff006699, 0xffff3399, 0xffcc3399, 0xff993399, 0xff663399, 0xff333399, 0xff003399, 0xffff0099, 0xffcc0099, 0xff990099, 0xff660099, 0xff330099, 0xff000099, 0xffffff66, 0xffccff66, 0xff99ff66,
    0xff66ff66, 0xff33ff66, 0xff00ff66, 0xffffcc66, 0xffcccc66, 0xff99cc66, 0xff66cc66, 0xff33cc66, 0xff00cc66, 0xffff9966, 0xffcc9966, 0xff999966, 0xff669966, 0xff339966, 0xff009966, 0xffff6666,
    0xffcc6666, 0xff996666, 0xff666666, 0xff336666, 0xff006666, 0xffff3366, 0xffcc3366, 0xff993366, 0xff663366, 0xff333366, 0xff003366, 0xffff0066, 0xffcc0066, 0xff990066, 0xff660066, 0xff330066,
    0xff000066, 0xffffff33, 0xffccff33, 0xff99ff33, 0xff66ff33, 0xff33ff33, 0xff00ff33, 0xffffcc33, 0xffcccc33, 0xff99cc33, 0xff66cc33, 0xff33cc33, 0xff00cc33, 0xffff9933, 0xffcc9933, 0xff999933,
    0xff669933, 0xff339933, 0xff009933, 0xffff6633, 0xffcc6633, 0xff996633, 0xff666633, 0xff336633, 0xff006633, 0xffff3333, 0xffcc3333, 0xff993333, 0xff663333, 0xff333333, 0xff003333, 0xffff0033,
    0xffcc0033, 0xff990033, 0xff660033, 0xff330033, 0xff000033, 0xffffff00, 0xffccff00, 0xff99ff00, 0xff66ff00, 0xff33ff00, 0xff00ff00, 0xffffcc00, 0xffcccc00, 0xff99cc00, 0xff66cc00, 0xff33cc00,
    0xff00cc00, 0xffff9900, 0xffcc9900, 0xff999900, 0xff669900, 0xff339900, 0xff009900, 0xffff6600, 0xffcc6600, 0xff996600, 0xff666600, 0xff336600, 0xff006600, 0xffff3300, 0xffcc3300, 0xff993300,
    0xff663300, 0xff333300, 0xff003300, 0xffff0000, 0xffcc0000, 0xff990000, 0xff660000, 0xff330000, 0xff0000ee, 0xff0000dd, 0xff0000bb, 0xff0000aa, 0xff000088, 0xff000077, 0xff000055, 0xff000044,
    0xff000022, 0xff000011, 0xff00ee00, 0xff00dd00, 0xff00bb00, 0xff00aa00, 0xff008800, 0xff007700, 0xff005500, 0xff004400, 0xff002200, 0xff001100, 0xffee0000, 0xffdd0000, 0xffbb0000, 0xffaa0000,
    0xff880000, 0xff770000, 0xff550000, 0xff440000, 0xff220000, 0xff110000, 0xffeeeeee, 0xffdddddd, 0xffbbbbbb, 0xffaaaaaa, 0xff888888, 0xff777777, 0xff555555, 0xff444444, 0xff222222, 0xff111111,
]


class VoxModel:
    """Result of reading a .vox file."""

    def __init__(self):
        # Voxel position (x, y, z) in scene space -> palette index (1..255).
        self.voxels = {}
        # palette[index] = (r, g, b, a) bytes for index 0..255 (index 0 is unused / empty).
        self.palette = [(0, 0, 0, 0)] * 256
        # Material index -> dict of properties ("_type": "_emit", "_emit": "1.0", ...).
        self.materials = {}
        # Voxel position -> tuple of scene node names from the root to the part ("Arms_0", "Arm_L_0", "Forearm_L_0").
        self.part_path = {}

    def bounds(self):
        """Returns ((min x, min y, min z), (max x, max y, max z)) of the voxels, inclusive."""
        xs = [p[0] for p in self.voxels]
        ys = [p[1] for p in self.voxels]
        zs = [p[2] for p in self.voxels]
        return (min(xs), min(ys), min(zs)), (max(xs), max(ys), max(zs))

    def is_emissive(self, color_index):
        """True if the palette entry uses an emissive material in MagicaVoxel."""
        material = self.materials.get(color_index)
        return bool(material) and material.get("_type") == "_emit" and float(material.get("_emit", "0") or 0) > 0.0


def _read_string(data, offset):
    length = struct.unpack_from("<i", data, offset)[0]
    offset += 4
    return data[offset:offset + length].decode("utf-8", "replace"), offset + length


def _read_dict(data, offset):
    count = struct.unpack_from("<i", data, offset)[0]
    offset += 4
    result = {}
    for _ in range(count):
        key, offset = _read_string(data, offset)
        value, offset = _read_string(data, offset)
        result[key] = value
    return result, offset


def _decode_rotation(byte):
    """MagicaVoxel packs a 3x3 rotation into one byte: which column is non-zero in rows 1 and 2, plus three signs."""
    first = byte & 3
    second = (byte >> 2) & 3
    third = 3 - first - second
    columns = [first, second, third]
    matrix = [[0, 0, 0], [0, 0, 0], [0, 0, 0]]
    for row in range(3):
        sign = -1 if (byte >> (4 + row)) & 1 else 1
        matrix[row][columns[row]] = sign
    return matrix


def _mat_mul(a, b):
    return [[sum(a[i][k] * b[k][j] for k in range(3)) for j in range(3)] for i in range(3)]


def _mat_vec(m, v):
    return tuple(m[i][0] * v[0] + m[i][1] * v[1] + m[i][2] * v[2] for i in range(3))


IDENTITY = [[1, 0, 0], [0, 1, 0], [0, 0, 1]]

# Name given to a part that has no name in MagicaVoxel: this prefix, its layer name, "#", its node id ("~Arms#40").
UNNAMED_PREFIX = "~"


def read_vox(path):
    """Reads a .vox file and returns a VoxModel with every visible model placed by the scene graph."""
    with open(path, "rb") as file:
        data = file.read()

    if data[:4] != b"VOX ":
        raise ValueError(path + " is not a MagicaVoxel file")

    sizes = []
    models = []
    palette_raw = None
    transforms = {}
    groups = {}
    shapes = {}
    # Layer id -> layer name (unnamed parts are tagged with their layer, see UNNAMED_PREFIX).
    layer_names = {}
    result = VoxModel()

    offset = 8
    # MAIN chunk header, its children follow directly.
    offset += 12
    while offset < len(data):
        chunk_id = data[offset:offset + 4]
        content_size, children_size = struct.unpack_from("<ii", data, offset + 4)
        content = offset + 12
        if chunk_id == b"SIZE":
            sizes.append(struct.unpack_from("<iii", data, content))
        elif chunk_id == b"XYZI":
            count = struct.unpack_from("<i", data, content)[0]
            raw = data[content + 4:content + 4 + count * 4]
            models.append([tuple(raw[i:i + 4]) for i in range(0, len(raw), 4)])
        elif chunk_id == b"RGBA":
            palette_raw = data[content:content + 1024]
        elif chunk_id == b"MATL":
            material_id = struct.unpack_from("<i", data, content)[0]
            properties, _ = _read_dict(data, content + 4)
            result.materials[material_id] = properties
        elif chunk_id == b"nTRN":
            node_id = struct.unpack_from("<i", data, content)[0]
            attributes, cursor = _read_dict(data, content + 4)
            child, _reserved, layer, frame_count = struct.unpack_from("<iiii", data, cursor)
            cursor += 16
            frame = {}
            if frame_count > 0:
                frame, cursor = _read_dict(data, cursor)
            translation = tuple(int(v) for v in frame.get("_t", "0 0 0").split())
            rotation = _decode_rotation(int(frame["_r"])) if "_r" in frame else IDENTITY
            hidden = attributes.get("_hidden", "0") == "1"
            transforms[node_id] = (child, translation, rotation, hidden, attributes.get("_name", ""), layer)
        elif chunk_id == b"LAYR":
            layer_id = struct.unpack_from("<i", data, content)[0]
            layer_attributes, _ = _read_dict(data, content + 4)
            layer_names[layer_id] = layer_attributes.get("_name", "")
        elif chunk_id == b"nGRP":
            node_id = struct.unpack_from("<i", data, content)[0]
            _attributes, cursor = _read_dict(data, content + 4)
            count = struct.unpack_from("<i", data, cursor)[0]
            groups[node_id] = list(struct.unpack_from("<" + "i" * count, data, cursor + 4))
        elif chunk_id == b"nSHP":
            node_id = struct.unpack_from("<i", data, content)[0]
            _attributes, cursor = _read_dict(data, content + 4)
            count = struct.unpack_from("<i", data, cursor)[0]
            cursor += 4
            model_ids = []
            for _ in range(count):
                model_ids.append(struct.unpack_from("<i", data, cursor)[0])
                _model_attributes, cursor = _read_dict(data, cursor + 4)
            shapes[node_id] = model_ids
        offset = content + content_size + children_size

    # Palette: voxel color index i uses entry i - 1 of the RGBA chunk.
    if palette_raw:
        for index in range(1, 256):
            base = (index - 1) * 4
            result.palette[index] = tuple(palette_raw[base:base + 4])
    else:
        for index in range(1, 256):
            value = DEFAULT_PALETTE[index]
            result.palette[index] = (value & 0xff, (value >> 8) & 0xff, (value >> 16) & 0xff, (value >> 24) & 0xff)

    def place_model(model_index, translation, rotation, path):
        size = sizes[model_index]
        # MagicaVoxel rotates a model around its center: work with voxel centers, then snap back to the grid.
        for x, y, z, color in models[model_index]:
            local = (x + 0.5 - size[0] / 2.0, y + 0.5 - size[1] / 2.0, z + 0.5 - size[2] / 2.0)
            rotated = _mat_vec(rotation, local)
            position = tuple(int(math.floor(rotated[i] + translation[i])) for i in range(3))
            result.voxels[position] = color
            result.part_path[position] = path

    def walk(node_id, translation, rotation, path):
        if node_id in transforms:
            child, local_translation, local_rotation, hidden, name, layer = transforms[node_id]
            if hidden:
                return
            # A part without a name keeps at least its layer and its own id ("~Arms#40"), so the parts stay apart.
            if not name and child in shapes:
                name = "%s%s#%d" % (UNNAMED_PREFIX, layer_names.get(layer, ""), node_id)
            moved = _mat_vec(rotation, local_translation)
            child_path = path + (name,) if name else path
            walk(child, (translation[0] + moved[0], translation[1] + moved[1], translation[2] + moved[2]), _mat_mul(rotation, local_rotation), child_path)
        elif node_id in groups:
            for child in groups[node_id]:
                walk(child, translation, rotation, path)
        elif node_id in shapes:
            for model_index in shapes[node_id]:
                place_model(model_index, translation, rotation, path)

    if transforms:
        walk(0, (0, 0, 0), IDENTITY, ())
    else:
        # Old files without a scene graph: one model at the origin.
        for model_index in range(len(models)):
            place_model(model_index, (0, 0, 0), IDENTITY, ())

    return result
