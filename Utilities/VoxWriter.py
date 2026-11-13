"""
Writer for MagicaVoxel .vox files (version 150), pure Python, no extra libraries.

Writes a scene made of named parts: every part is its own model placed by the scene graph, grouped like the
hero files (Body_0 / Arm_L_0 / Shoulder_L_0 ...), so the file opens in MagicaVoxel with its outliner and
Utilities/VoxReader.py reads the same names back. A file with a single unnamed part is a plain "Merge" model.
"""

import struct


def _chunk(chunk_id, content, children=b""):
    return chunk_id + struct.pack("<ii", len(content), len(children)) + content + children


def _string(text):
    data = text.encode("utf-8")
    return struct.pack("<i", len(data)) + data


def _dict(values):
    data = struct.pack("<i", len(values))
    for key, value in values.items():
        data += _string(key) + _string(value)
    return data


def write_vox(path, parts, palette):
    """
    parts: list of (path, voxels) where path is a tuple of node names from the root to the part
           (("Arm_L_0", "Shoulder_L_0") puts the part Shoulder_L_0 in the group Arm_L_0) and voxels is
           a dict {(x, y, z): color_index} in scene coordinates (Z up, the model faces -Y).
    palette: list of up to 255 (r, g, b, a) tuples; color index i uses palette[i - 1].
    """
    models = b""
    model_boxes = []
    for _, voxels in parts:
        xs = [p[0] for p in voxels]
        ys = [p[1] for p in voxels]
        zs = [p[2] for p in voxels]
        low = (min(xs), min(ys), min(zs))
        size = (max(xs) - low[0] + 1, max(ys) - low[1] + 1, max(zs) - low[2] + 1)
        if max(size) > 256:
            raise ValueError("A part is larger than 256 voxels")
        content = struct.pack("<i", len(voxels))
        for (x, y, z), color in sorted(voxels.items()):
            content += struct.pack("<BBBB", x - low[0], y - low[1], z - low[2], color)
        models += _chunk(b"SIZE", struct.pack("<iii", *size)) + _chunk(b"XYZI", content)
        model_boxes.append((low, size))

    # Scene graph: root transform -> root group -> one transform per group / part.
    nodes = []
    next_id = [0]

    def new_id():
        value = next_id[0]
        next_id[0] += 1
        return value

    def transform(node_id, child_id, name, translation):
        attributes = {"_name": name} if name else {}
        frame = {"_t": "%d %d %d" % translation} if translation else {}
        content = struct.pack("<i", node_id) + _dict(attributes) + struct.pack("<iiii", child_id, -1, 0 if name else -1, 1) + _dict(frame)
        nodes.append(_chunk(b"nTRN", content))

    def group(node_id, children):
        nodes.append(_chunk(b"nGRP", struct.pack("<i", node_id) + _dict({}) + struct.pack("<i", len(children)) + struct.pack("<" + "i" * len(children), *children)))

    def shape(node_id, model_id):
        nodes.append(_chunk(b"nSHP", struct.pack("<i", node_id) + _dict({}) + struct.pack("<i", 1) + struct.pack("<i", model_id) + _dict({})))

    # Tree of names: {name: (children dict, model index or None)}.
    tree = {}
    for model_index, (part_path, _) in enumerate(parts):
        level = tree
        for name in part_path[:-1]:
            level = level.setdefault(name, ({}, None))[0]
        level[part_path[-1]] = ({}, model_index)

    def emit(level):
        """Writes transforms for every entry of a level; returns their ids."""
        ids = []
        for name, (children, model_index) in level.items():
            transform_id = new_id()
            ids.append(transform_id)
            if model_index is not None:
                shape_id = new_id()
                low, size = model_boxes[model_index]
                # MagicaVoxel places a model by its center: translation = low corner + half size (rounded down).
                translation = tuple(low[i] + size[i] // 2 for i in range(3))
                transform(transform_id, shape_id, name, translation)
                shape(shape_id, model_index)
            else:
                group_id = new_id()
                transform(transform_id, group_id, name, None)
                group(group_id, emit(children))
        return ids

    root_transform = new_id()
    root_group = new_id()
    transform(root_transform, root_group, "", None)
    group(root_group, emit(tree))

    rgba = b""
    for index in range(256):
        color = palette[index] if index < len(palette) else (0, 0, 0, 255)
        rgba += struct.pack("<BBBB", *color)

    layer = _chunk(b"LAYR", struct.pack("<i", 0) + _dict({"_name": "Body"}) + struct.pack("<i", -1))
    children = models + b"".join(nodes) + layer + _chunk(b"RGBA", rgba)
    with open(path, "wb") as handle:
        handle.write(b"VOX " + struct.pack("<i", 150) + _chunk(b"MAIN", b"", children))
