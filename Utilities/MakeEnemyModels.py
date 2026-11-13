"""
Builds the voxel models of the four enemies of the Forge of Heavenly Chains (GDD 15) as MagicaVoxel files:
  python -I Utilities/MakeEnemyModels.py

For each enemy it writes, like the hero files:
  Assets/Source/MagicaVoxel/Enemies/<Name>/Source/Enemy<Name>_Source.vox  - named body parts (Head_0, Arm_L_0/Forearm_L_0 ...)
  Assets/Source/MagicaVoxel/Enemies/<Name>/Merge/Enemy<Name>_Merge.vox    - the same voxels as one model
Both open in MagicaVoxel. Utilities/VoxToGltf.py turns them into rigged meshes (one bone per body part).

Rules: 1 voxel = 10 cm (GDD 5.6), Z up, the model faces -Y, +X is the character's left, T-pose (the poses of
Tools-baked animations are authored against a T-pose, like the heroes). Parts with "Glow" in the name are emissive.
Each enemy is sized to its collision capsule and its weak point sits where the game data puts it.
"""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from VoxWriter import write_vox  # noqa: E402

import ProjectPaths  # noqa: E402
ASSET_ROOT = os.path.join(ProjectPaths.ASSETS_SOURCE, "MagicaVoxel", "Enemies")
HERO_ROOT = os.path.join(ProjectPaths.ASSETS_SOURCE, "MagicaVoxel", "Characters")

# Palette: name -> sRGB color. Glow colors are used only by Glow parts.
COLORS = {
    "iron_dark": (38, 36, 42), "iron": (64, 60, 68), "iron_light": (98, 92, 102), "rivet": (138, 130, 128),
    "rust": (122, 62, 38), "rust_dark": (82, 40, 28), "rust_light": (156, 88, 52),
    "chain": (132, 130, 138), "chain_dark": (78, 76, 86),
    "leather": (88, 58, 40), "leather_dark": (56, 38, 30),
    "cloth": (104, 30, 28), "cloth_dark": (66, 22, 24),
    "bone": (208, 198, 172), "bone_dark": (148, 138, 118),
    "ash": (122, 112, 106), "ash_dark": (86, 78, 74),
    "soot": (26, 24, 28),
    "gold": (214, 166, 62), "gold_dark": (150, 104, 36),
    "ember": (255, 132, 36), "ember_hot": (255, 208, 104), "eye": (255, 84, 36),
    "spark": (255, 238, 128), "spark_blue": (150, 226, 255),
    # Amber Metropolis (GDD 5: dark bronze, amber, graphite; accent electric turquoise).
    "bronze": (120, 84, 48), "bronze_dark": (78, 54, 34), "bronze_light": (158, 116, 70),
    "amber": (232, 150, 40), "amber_dark": (168, 96, 26), "amber_light": (255, 196, 92),
    "graphite": (52, 54, 58), "graphite_dark": (34, 35, 39), "graphite_light": (84, 88, 94),
    "glass": (96, 132, 140), "volt": (90, 255, 226), "volt_white": (220, 255, 250), "amber_glow": (255, 184, 70),
    # Hero ability effects: Gwil's coral (Coral Theater, GDD 13.2) with Focus-aquamarine tips, Hans's chain gold.
    "coral": (226, 104, 98), "coral_dark": (160, 62, 72), "coral_light": (255, 162, 140), "focus_glow": (110, 255, 205),
    "chain_gold_glow": (255, 196, 96),
    # Silicon Terraces (GDD 5: sandstone, glass, pale silicon; cold cyan, mirage purple).
    "sandstone": (196, 168, 122), "sandstone_dark": (148, 122, 86), "sandstone_light": (224, 200, 158),
    "silicon": (172, 180, 190), "silicon_dark": (112, 120, 134), "silicon_light": (214, 220, 228),
    "glass_pale": (150, 198, 210), "obsidian": (30, 26, 40), "obsidian_light": (64, 56, 84),
    "cyan_glow": (110, 240, 255), "mirage_glow": (190, 120, 255), "prism_white": (240, 250, 255),
    # Frida: ash white, pale gold, the soft light of Grace.
    "veil_white": (222, 216, 204), "veil_grey": (166, 160, 152), "pale_gold": (226, 196, 120),
    "skin_pale": (216, 190, 168), "skin_shade": (184, 156, 138), "grace_glow": (255, 236, 170),
    # Archive of the Nameless (Mnemora: ash, silver-blue light, masks; parchment, ink, wax seals, gold leaf).
    "parchment": (214, 198, 160), "parchment_dark": (166, 148, 108), "parchment_light": (236, 226, 196),
    "ink": (22, 20, 34), "ink_blue": (40, 46, 78), "ink_light": (70, 76, 112),
    "wax": (150, 28, 36), "wax_dark": (100, 18, 26),
    "silver": (170, 182, 200), "silver_dark": (110, 120, 140),
    "mnemora_glow": (160, 205, 255), "ink_glow": (176, 118, 255),
    # Entropy Engine (Nar-Kael: torn geometry, red-purple flashes, glitch light; machines of a broken law).
    "machine": (88, 82, 100), "machine_dark": (50, 46, 60), "machine_light": (136, 128, 148),
    "void": (18, 14, 26), "void_light": (46, 36, 62),
    "rift_red": (232, 40, 92), "rift_violet": (150, 62, 236), "glitch_cyan": (60, 255, 222), "glitch_magenta": (255, 52, 204),
    "repair_glow": (110, 255, 120), "heart_red": (255, 70, 70), "heart_amber": (255, 176, 40), "heart_violet": (190, 90, 255),
    # Lens Without a Centre (Silicon Terraces): living glass.
    "lens_white": (230, 240, 248), "lens_shade": (178, 196, 216), "lens_vein": (210, 140, 180),
    # River of Captured Faces (Mnemora: a red river, white masks taken from the fallen, wet dark skin, rope and steel).
    "river": (120, 22, 34), "river_dark": (70, 12, 22), "river_light": (168, 44, 52),
    "mask": (226, 220, 206), "mask_shade": (170, 162, 150), "wet": (46, 54, 62), "wet_light": (78, 88, 98),
    "steel": (150, 156, 166), "rope": (128, 104, 74), "river_glow": (255, 60, 70), "tear_glow": (190, 230, 255),
    # Heart of the Rift: a dark shell, the three worlds in its veins and the pale gold of the Interworld.
    "heart_shell": (40, 38, 52), "heart_shell_light": (78, 74, 96), "eydora_glow": (150, 255, 90), "interworld_glow": (255, 236, 190),
}
NAMES = list(COLORS)
PALETTE = [COLORS[name] + (255,) for name in NAMES]


def color_index(name):
    return NAMES.index(name) + 1


class Model:
    """A voxel character made of named parts. Later boxes win over earlier ones."""

    def __init__(self):
        # part path -> {position: color name}
        self.parts = {}
        # position -> part path that owns it
        self.owner = {}

    def put(self, path, x, y, z, color):
        old = self.owner.get((x, y, z))
        if old is not None and old != path:
            del self.parts[old][(x, y, z)]
        self.parts.setdefault(path, {})[(x, y, z)] = color
        self.owner[(x, y, z)] = path

    def box(self, path, x0, x1, y0, y1, z0, z1, colors):
        """Fills an inclusive box. colors: one name, or a list picked per voxel with a fixed hash (texture)."""
        for x in range(min(x0, x1), max(x0, x1) + 1):
            for y in range(min(y0, y1), max(y0, y1) + 1):
                for z in range(min(z0, z1), max(z0, z1) + 1):
                    self.put(path, x, y, z, pick(colors, x, y, z))

    def mirror_box(self, path_left, path_right, x0, x1, y0, y1, z0, z1, colors):
        """Left box at x0..x1 (+X = character's left) and the mirrored right box."""
        self.box(path_left, x0, x1, y0, y1, z0, z1, colors)
        self.box(path_right, -1 - x1, -1 - x0, y0, y1, z0, z1, colors)

    def band(self, z0, z1, colors, only=None):
        """Recolors every voxel between two heights (belts, chain wraps) without changing its part."""
        for (x, y, z), path in list(self.owner.items()):
            if z0 <= z <= z1 and (only is None or path in only) and self._is_surface(x, y, z):
                self.parts[path][(x, y, z)] = pick(colors, x, y, z)

    def carve(self, paths, keep):
        """Removes voxels of the given parts where keep(x, y, z) is False (shaping boxes into rounder forms)."""
        for path in paths:
            for position in [p for p in self.parts.get(path, {}) if not keep(*p)]:
                del self.parts[path][position]
                del self.owner[position]

    def _is_surface(self, x, y, z):
        return any((x + dx, y + dy, z + dz) not in self.owner for dx, dy, dz in ((1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0), (0, 0, 1), (0, 0, -1)))

    def shade_bottoms(self):
        """Darkens the underside of every overhang a little: reads as volume from the game camera."""
        darker = {"iron": "iron_dark", "iron_light": "iron", "rust": "rust_dark", "rust_light": "rust", "leather": "leather_dark",
                  "cloth": "cloth_dark", "bone": "bone_dark", "ash": "ash_dark", "chain": "chain_dark",
                  "bronze": "bronze_dark", "bronze_light": "bronze", "graphite": "graphite_dark", "graphite_light": "graphite",
                  "amber": "amber_dark", "sandstone": "sandstone_dark", "sandstone_light": "sandstone",
                  "silicon": "silicon_dark", "silicon_light": "silicon", "obsidian_light": "obsidian",
                  "parchment": "parchment_dark", "parchment_light": "parchment", "ink_light": "ink_blue", "silver": "silver_dark",
                  "machine": "machine_dark", "machine_light": "machine", "void_light": "void", "lens_white": "lens_shade",
                  "river": "river_dark", "river_light": "river", "mask": "mask_shade", "wet_light": "wet", "heart_shell_light": "heart_shell"}
        for path, voxels in self.parts.items():
            if "Glow" in path[-1]:
                continue
            for (x, y, z), color in list(voxels.items()):
                if (x, y, z - 1) not in self.owner and z > 0 and color in darker:
                    voxels[(x, y, z)] = darker[color]

    def write(self, name, root=ASSET_ROOT, base=None):
        base = base or "Enemy%s" % name
        folder = os.path.join(root, name)
        os.makedirs(os.path.join(folder, "Source"), exist_ok=True)
        os.makedirs(os.path.join(folder, "Merge"), exist_ok=True)
        parts = [(path, {p: color_index(c) for p, c in voxels.items()}) for path, voxels in self.parts.items() if voxels]
        write_vox(os.path.join(folder, "Source", "%s_Source.vox" % base), parts, PALETTE)
        merged = {}
        for _, voxels in parts:
            merged.update(voxels)
        write_vox(os.path.join(folder, "Merge", "%s_Merge.vox" % base), [((base,), merged)], PALETTE)
        zs = [p[2] for p in merged]
        xs = [p[0] for p in merged]
        print("%-14s %5d voxels, height %d, width %d, %d parts" % (name, len(merged), max(zs) - min(zs) + 1, max(xs) - min(xs) + 1, len(parts)))


def pick(colors, x, y, z):
    if isinstance(colors, str):
        return colors
    # Well-mixed hash: neighbouring voxels get unrelated picks (no stripes).
    value = ((x * 73856093) ^ (y * 19349663) ^ (z * 83492791)) & 0xFFFFFFFF
    value ^= value >> 13
    value = (value * 0x5BD1E995) & 0xFFFFFFFF
    value ^= value >> 15
    return colors[value % len(colors)]


# Part paths shared by every enemy (the names Utilities/VoxToGltf.py maps to bones).
BODY = "Body_0"
HEAD, NECK, CHEST, ABS, PELVIS = (BODY, "Head_0"), (BODY, "Neck_0"), (BODY, "Chest_0"), (BODY, "Abs_0"), (BODY, "Pelvis_0")


def arm(side, part):
    return ("Arm_%s_0" % side, "%s_%s_0" % (part, side))


def leg(side, part):
    return ("Leg_%s_0" % side, "%s_%s_0" % (part, side))


def legs(model, x0, x1, foot, shin, hip, colors_foot, colors_shin, colors_hip):
    """Both legs. foot/shin/hip = (y0, y1, z0, z1); the forefoot is the front half of the foot."""
    fy0, fy1, fz0, fz1 = foot
    middle = (fy0 + fy1) // 2
    model.mirror_box(leg("L", "Forefoot"), leg("R", "Forefoot"), x0, x1, fy0, middle, fz0, fz1, colors_foot)
    model.mirror_box(leg("L", "Foot"), leg("R", "Foot"), x0, x1, middle + 1, fy1, fz0, fz1, colors_foot)
    model.mirror_box(leg("L", "Shin"), leg("R", "Shin"), x0, x1, shin[0], shin[1], shin[2], shin[3], colors_shin)
    model.mirror_box(leg("L", "Hip"), leg("R", "Hip"), x0 - 1, x1, hip[0], hip[1], hip[2], hip[3], colors_hip)


def arms(model, shoulder, forearm, hand, colors_arm, colors_hand):
    """Both arms in T-pose along X. Each argument: (x0, x1, y0, y1, z0, z1) of the left side."""
    model.mirror_box(arm("L", "Shoulder"), arm("R", "Shoulder"), *shoulder, colors_arm)
    model.mirror_box(arm("L", "Forearm"), arm("R", "Forearm"), *forearm, colors_arm)
    model.mirror_box(arm("L", "Hand"), arm("R", "Hand"), *hand, colors_hand)


# ---------------------------------------------------------------------------------------------
# Chain Worker (ENEMY_001): a hunched forge slave wrapped in chains, cracked bone mask on the face.
# 5.8 m (58 voxels). Weak point: the mask (front of the head, ~5 m up).
# ---------------------------------------------------------------------------------------------

def chain_worker():
    m = Model()
    rags = ["leather", "leather", "leather_dark", "cloth_dark"]
    skin = ["ash", "ash", "ash_dark"]
    legs(m, 2, 6, (-4, 2, 0, 2), (-2, 1, 3, 15), (-2, 2, 16, 25), ["iron_dark", "leather_dark"], skin, rags)
    # Shackles on the ankles.
    m.band(4, 5, ["chain", "chain_dark"], only={leg("L", "Shin"), leg("R", "Shin")})

    m.box(PELVIS, -7, 6, -3, 2, 26, 30, rags)
    m.box(ABS, -6, 5, -3, 2, 31, 36, skin)
    # Broad chest, narrower below the shoulders so the arms only touch it at the top.
    m.box(CHEST, -7, 6, -5, 2, 37, 41, rags)
    m.box(CHEST, -9, 8, -5, 2, 42, 47, rags)
    # Chain wrapped across the chest.
    m.band(40, 41, ["chain", "chain_dark"], only={CHEST})
    m.box(NECK, -2, 1, -3, 0, 48, 49, skin)
    m.box(HEAD, -4, 3, -4, 3, 50, 57, skin)
    m.box(HEAD, -4, 3, 0, 3, 52, 57, "cloth_dark")          # hood
    m.box(HEAD, -3, 2, -4, 3, 57, 57, "cloth_dark")
    # Cracked bone mask with burning eye holes.
    m.box((BODY, "Mask_0"), -3, 2, -5, -5, 50, 56, ["bone", "bone", "bone_dark"])
    for x, z in ((1, 56), (0, 55), (0, 54), (-1, 53), (-1, 52), (-2, 51)):
        m.put((BODY, "Mask_0"), x, -5, z, "soot")
    m.box((BODY, "HeadGlow_0"), -2, -2, -6, -6, 54, 54, "eye")
    m.box((BODY, "HeadGlow_0"), 1, 1, -6, -6, 54, 54, "eye")

    arms(m, (9, 17, -2, 1, 42, 46), (18, 25, -2, 1, 42, 46), (26, 30, -3, 2, 41, 47), skin, ["ash_dark", "ash"])
    # Chains wound around the forearms.
    for x in (19, 21, 23):
        m.box(arm("L", "Forearm"), x, x, -2, 1, 42, 46, "chain")
        m.box(arm("R", "Forearm"), -1 - x, -1 - x, -2, 1, 42, 46, "chain")
    m.shade_bottoms()
    m.write("ChainWorker")


# ---------------------------------------------------------------------------------------------
# Forge Overseer (ENEMY_005): armored brute with a furnace on its back and two smoking chimneys.
# 6.9 m (69 voxels), very wide. Weak point: the furnace grill on the back.
# ---------------------------------------------------------------------------------------------

def forge_overseer():
    m = Model()
    armor = ["iron", "iron", "iron_light", "iron_dark"]
    trim = ["rust", "rust_light", "rust_dark"]
    legs(m, 3, 9, (-6, 3, 0, 3), (-3, 2, 4, 17), (-3, 3, 18, 28), "iron_dark", armor, ["leather_dark", "iron"])
    m.band(16, 17, trim, only={leg("L", "Shin"), leg("R", "Shin")})

    m.box(PELVIS, -10, 9, -4, 4, 29, 34, trim)
    m.box(ABS, -9, 8, -4, 4, 35, 40, ["leather_dark", "iron_dark"])
    m.box(CHEST, -11, 10, -7, 6, 41, 46, armor)
    m.box(CHEST, -13, 12, -7, 6, 47, 56, armor)
    m.band(41, 41, trim, only={CHEST})
    m.band(56, 56, trim, only={CHEST})
    # Rivets on the chest plate.
    for x in (-10, -6, 5, 9):
        for z in (44, 50, 54):
            m.put(CHEST, x, -8, z, "rivet")

    # Furnace on the back (part of the chest bone) with a glowing grill facing backwards.
    m.box((BODY, "ChestFurnace_0"), -7, 6, 7, 16, 40, 55, ["iron_dark", "iron_dark", "soot", "iron"])
    m.box((BODY, "ChestFurnace_0"), -6, 5, 17, 17, 42, 53, "iron_dark")
    for x in range(-5, 5):
        if x % 2 == 0:
            m.box((BODY, "ChestGlow_0"), x, x, 17, 17, 43, 52, ["ember", "ember_hot"])
    # Two chimneys with embers on top.
    for x0 in (-6, 3):
        m.box((BODY, "ChestChimney_0"), x0, x0 + 2, 10, 12, 56, 62, ["iron_dark", "soot"])
        m.box((BODY, "ChestGlowTop_0"), x0 + 1, x0 + 1, 11, 11, 63, 63, "ember_hot")

    m.box(NECK, -3, 2, -5, -1, 57, 58, "leather_dark")
    m.box(HEAD, -5, 4, -7, 0, 59, 66, armor)
    m.box(HEAD, -6, -6, -4, -2, 64, 68, "iron_light")        # horns
    m.box(HEAD, 5, 5, -4, -2, 64, 68, "iron_light")
    m.box(HEAD, -4, 3, -8, -8, 61, 65, "iron_dark")          # visor
    m.box((BODY, "HeadGlow_0"), -3, 2, -9, -9, 63, 63, "eye")

    arms(m, (13, 21, -4, 3, 47, 55), (22, 30, -4, 3, 47, 55), (31, 35, -3, 2, 48, 54), armor, ["iron_dark", "rust_dark"])
    m.band(47, 47, trim, only={arm("L", "Shoulder"), arm("R", "Shoulder")})
    m.shade_bottoms()
    m.write("ForgeOverseer")


# ---------------------------------------------------------------------------------------------
# Furnace Shooter (ENEMY_002): tall thin hooded figure with a furnace chest and a cannon arm.
# 7.2 m (72 voxels), narrow. Weak point: the furnace grill in the chest (front).
# ---------------------------------------------------------------------------------------------

def furnace_shooter():
    m = Model()
    cloth = ["cloth", "cloth", "cloth_dark"]
    legs(m, 2, 4, (-4, 1, 0, 1), (-1, 1, 2, 19), (-2, 1, 20, 33), "iron_dark", ["iron_dark", "iron"], cloth)

    m.box(PELVIS, -5, 4, -2, 1, 34, 37, cloth)
    m.box(ABS, -4, 3, -2, 1, 38, 42, ["iron_dark", "soot"])
    m.box(CHEST, -6, 5, -4, 3, 43, 52, ["iron", "iron_dark"])
    m.box(CHEST, -7, 6, -4, 3, 53, 58, cloth)                # cloak over the shoulders
    m.box((BODY, "ChestFurnace_0"), -4, 3, -5, -5, 43, 52, "iron_dark")
    for z in range(44, 52):
        if z % 2 == 0:
            m.box((BODY, "ChestGlow_0"), -3, 2, -5, -5, z, z, ["ember", "ember_hot"])

    m.box(NECK, -2, 1, -2, 1, 59, 61, "soot")
    m.box(HEAD, -3, 2, -3, 2, 62, 69, cloth)
    m.box(HEAD, -2, 1, -1, 1, 70, 71, "cloth_dark")          # hood tip
    m.box(HEAD, -2, 1, -4, -4, 64, 67, "soot")               # dark face under the hood
    m.box((BODY, "HeadGlow_0"), -2, -2, -5, -5, 66, 66, "eye")
    m.box((BODY, "HeadGlow_0"), 1, 1, -5, -5, 66, 66, "eye")

    arms(m, (7, 14, -2, 1, 53, 56), (15, 22, -2, 1, 53, 56), (23, 26, -2, 1, 52, 57), cloth, ["iron_dark", "iron"])
    # The right forearm is a furnace cannon with a glowing muzzle.
    m.box(arm("R", "Forearm"), -23, -16, -3, 2, 52, 57, ["iron", "iron_dark", "rust_dark"])
    m.box(arm("R", "Hand"), -27, -24, -3, 2, 52, 57, ["iron_dark", "soot"])
    m.box(arm("R", "HandGlow"), -28, -28, -2, 1, 53, 56, ["ember", "ember_hot"])
    m.shade_bottoms()
    m.write("FurnaceShooter")


# ---------------------------------------------------------------------------------------------
# Spark Runner (ENEMY_003): small hunched skittering creature with a spark core on its head.
# 4.0 m (40 voxels). Weak point: the spark core on top of the head.
# ---------------------------------------------------------------------------------------------

def spark_runner():
    m = Model()
    hide = ["rust", "rust_dark", "iron_dark"]
    legs(m, 2, 4, (-4, 2, 0, 1), (0, 2, 2, 9), (-2, 1, 10, 16), ["iron_dark", "soot"], hide, hide)

    m.box(PELVIS, -5, 4, -3, 1, 17, 19, hide)
    m.box(ABS, -4, 3, -3, 1, 20, 23, ["iron_dark", "rust_dark"])
    m.box(CHEST, -5, 4, -5, 2, 24, 27, hide)
    m.box(CHEST, -6, 5, -5, 2, 28, 31, hide)
    for y in (0, 2):
        m.box(CHEST, -1, 0, y, y, 32, 33, "iron_light")      # spikes on the back

    m.box(NECK, -2, 1, -6, -3, 32, 33, "rust_dark")
    m.box(HEAD, -3, 2, -9, -2, 34, 38, hide)
    m.box(HEAD, -2, 1, -10, -10, 34, 36, "iron_dark")        # snout
    m.box((BODY, "HeadGlow_0"), -2, -2, -10, -10, 37, 37, "spark")
    m.box((BODY, "HeadGlow_0"), 1, 1, -10, -10, 37, 37, "spark")
    # Spark core on top of the head.
    m.box((BODY, "HeadGlow_0"), -2, 1, -6, -4, 39, 39, ["spark", "spark_blue"])
    m.box((BODY, "HeadGlow_0"), -1, 0, -5, -5, 40, 40, "spark_blue")

    arms(m, (6, 11, -3, -1, 28, 30), (12, 17, -3, -1, 28, 30), (18, 21, -4, 0, 27, 31), hide, ["iron_dark", "iron_light"])
    m.shade_bottoms()
    m.write("SparkRunner")


# ---------------------------------------------------------------------------------------------
# Chain Herald (ELITE_001): elite area control. Tall figure in a heavy coat, chains crossed over the chest,
# a glowing lock-seal on the chest (weak point), a gold crown of chain spikes (elite accent). 7.8 m (78 voxels).
# ---------------------------------------------------------------------------------------------

def chain_herald():
    m = Model()
    coat = ["cloth_dark", "cloth_dark", "cloth", "soot"]
    armor = ["iron", "iron_dark", "iron_light"]
    legs(m, 3, 8, (-5, 2, 0, 2), (-4, 3, 3, 17), (-4, 3, 18, 31), ["iron_dark", "iron"], coat, coat)

    m.box(PELVIS, -10, 9, -5, 4, 32, 36, coat)
    m.box(ABS, -9, 8, -5, 4, 37, 43, ["leather_dark", "cloth_dark"])
    m.box(CHEST, -10, 9, -6, 4, 44, 51, armor)
    m.box(CHEST, -13, 12, -7, 5, 52, 60, armor)
    m.band(52, 52, ["gold", "gold_dark"], only={CHEST})
    m.band(32, 32, ["gold", "gold_dark"], only={PELVIS})

    # Two chains crossed over the chest (an X), one link color after the other.
    for z in range(44, 61):
        front = -8 if z >= 52 else -7
        for sign in (-1, 1):
            x = int(round(sign * (-11 + (z - 44) * 1.35)))
            for dx in (0, 1):
                m.put(CHEST, x + dx, front, z, "chain" if (z + dx) % 2 == 0 else "chain_dark")

    # The lock-seal in the middle of the chest: an iron frame around a glowing core (the weak point).
    m.box((BODY, "ChestSeal_0"), -3, 2, -8, -8, 52, 58, "iron_light")
    m.box((BODY, "ChestGlow_0"), -2, 1, -9, -9, 53, 57, ["ember", "ember_hot"])

    m.box(NECK, -3, 2, -4, 1, 61, 62, "leather_dark")
    m.box(HEAD, -5, 4, -6, 3, 63, 74, armor)
    m.box(HEAD, -5, 4, -6, -6, 66, 70, "iron_dark")          # visor
    m.box((BODY, "HeadGlow_0"), -3, 2, -7, -7, 68, 68, "eye")
    # Gold crown of chain spikes.
    m.band(74, 74, ["gold", "gold_dark"], only={HEAD})
    for x in (-5, -2, 1, 4):
        m.box((BODY, "HeadCrown_0"), x, x + 1, -2, -1, 75, 77, ["gold", "gold_dark"])

    arms(m, (13, 22, -4, 3, 54, 60), (23, 32, -3, 2, 54, 60), (33, 37, -3, 2, 53, 61), armor, ["iron_dark", "soot"])
    m.band(60, 60, ["gold", "gold_dark"], only={arm("L", "Shoulder"), arm("R", "Shoulder")})
    for x in (24, 27, 30):
        m.box(arm("L", "Forearm"), x, x, -3, 2, 54, 60, "chain")
        m.box(arm("R", "Forearm"), -1 - x, -1 - x, -3, 2, 54, 60, "chain")
    m.shade_bottoms()
    m.write("ChainHerald")


# ---------------------------------------------------------------------------------------------
# Warden of the Celestial Chain (BOSS_001, mini-boss): "a gigantic mask mounted on a chain-like spine" (GDD 15).
# 13.8 m (138 voxels). It stands in its arena and only turns. Built on the same skeleton as everyone else:
# the legs are its coiled base, abs + chest are the chain spine, the head is the mask, the arms end in hooks.
# Weak point: the glowing seal on the forehead of the mask (high up: a target for ranged heroes).
# ---------------------------------------------------------------------------------------------

def chain_warden():
    m = Model()
    iron = ["iron", "iron_dark", "iron_light"]
    links = ["chain", "chain_dark"]
    legs(m, 4, 16, (-9, 8, 0, 4), (-8, 7, 5, 14), (-8, 7, 15, 24), ["iron_dark", "soot"], links, iron)

    m.box(PELVIS, -18, 17, -10, 9, 25, 32, iron)
    m.band(32, 32, ["gold", "gold_dark"], only={PELVIS})

    # The chain spine: stacked links with hook ribs.
    for z in range(33, 73):
        m.box(ABS, -5, 4, -5, 4, z, z, "chain" if (z // 3) % 2 == 0 else "chain_dark")
    for z in (40, 50, 60):
        m.box(ABS, -10, 9, -1, 0, z, z + 1, "iron_light")
    m.box(CHEST, -10, 9, -7, 6, 73, 92, iron)
    m.band(92, 92, ["gold", "gold_dark"], only={CHEST})
    m.box(NECK, -4, 3, -4, 3, 93, 97, links)

    # The mask: an iron shell with a cracked bone face, burning eyes, a mouth slit and chains hanging at the sides.
    m.box(HEAD, -16, 15, -8, 4, 98, 137, iron)
    m.box(HEAD, -15, 14, -10, -9, 99, 136, ["bone", "bone", "bone_dark"])
    for x, z in ((-12, 134), (-11, 132), (-11, 131), (-10, 129), (-9, 127), (8, 112), (9, 110), (10, 109), (11, 107), (12, 105)):
        m.put(HEAD, x, -10, z, "soot")
    m.box(HEAD, -6, 5, -10, -10, 106, 107, "soot")
    m.box((BODY, "HeadGlow_0"), -10, -6, -10, -10, 118, 121, ["eye", "ember"])
    m.box((BODY, "HeadGlow_0"), 5, 9, -10, -10, 118, 121, ["eye", "ember"])
    m.box((BODY, "HeadSeal_0"), -3, 2, -11, -11, 126, 132, ["gold", "gold_dark"])
    m.box((BODY, "HeadSealGlow_0"), -2, 1, -12, -12, 127, 131, ["ember_hot", "spark"])
    # Shape the mask: a narrower chin and a rounded crown instead of a box; a heavy brow over the eyes.
    def mask_shape(x, y, z):
        half = abs(x + 0.5)
        if z < 108:
            return half <= 16.0 - (108 - z) * 0.9
        if z > 130:
            return half <= 16.0 - (z - 130) * 1.6
        return True
    m.carve([HEAD, (BODY, "HeadGlow_0")], mask_shape)
    m.box(HEAD, -12, 11, -11, -11, 123, 124, "bone_dark")
    for x in (-17, 16):
        for z in range(108, 131):
            m.put((BODY, "HeadChain_0"), x, -3, z, "chain" if z % 2 == 0 else "chain_dark")

    # Long arms ending in hooks.
    arms(m, (10, 27, -3, 2, 84, 89), (28, 45, -3, 2, 84, 89), (46, 50, -3, 2, 78, 92), iron, ["iron_light", "iron"])
    for x in (30, 35, 40):
        m.box(arm("L", "Forearm"), x, x, -3, 2, 84, 89, "chain")
        m.box(arm("R", "Forearm"), -1 - x, -1 - x, -3, 2, 84, 89, "chain")
    m.box(arm("L", "Hand"), 51, 53, -2, 1, 78, 81, "iron_light")
    m.box(arm("R", "Hand"), -54, -52, -2, 1, 78, 81, "iron_light")
    m.shade_bottoms()
    m.write("ChainWarden")


# ---------------------------------------------------------------------------------------------
# Chain Anchor (Warden phase 2, GDD 7.7 phase anchor): a rigid iron anchor post with a cold glowing core.
# 3 m (30 voxels); a static model, so it has no limb bones.
# ---------------------------------------------------------------------------------------------

def chain_anchor():
    m = Model()
    post = ("Anchor_0",)
    m.box(post, -7, 6, -7, 6, 0, 2, ["iron_dark", "soot"])
    m.box(post, -3, 2, -3, 2, 3, 24, ["iron", "iron_dark"])
    m.box(post, -10, 9, -2, 1, 17, 19, ["iron", "iron_light"])
    for x0 in (-10, 8):
        m.box(post, x0, x0 + 1, -2, 1, 13, 16, "iron_light")
    m.box(post, -4, 3, -2, 1, 25, 29, "iron")
    m.box(post, -2, 1, -2, 1, 26, 28, "soot")
    m.band(6, 7, ["chain", "chain_dark"], only={post})
    m.band(21, 22, ["chain", "chain_dark"], only={post})
    m.box(("AnchorGlow_0",), -1, 0, -4, -4, 9, 14, ["spark_blue", "spark"])
    m.box(("AnchorGlow_0",), -1, 0, 3, 3, 9, 14, ["spark_blue", "spark"])
    m.shade_bottoms()
    m.write("ChainAnchor")


# ---------------------------------------------------------------------------------------------
# Talos Varlo (dimension boss of the Forge, GDD 15): "a gigantic suit of smith's armor with chains instead of muscles".
# 15 m (150 voxels). Furnaces on its body: a big one on the chest (the weak point that opens when it overheats),
# one on the back with two chimneys, small vents on the shoulders. Carries the forge hammer (SM_TalosHammer).
# ---------------------------------------------------------------------------------------------

def talos_varlo():
    m = Model()
    armor = ["iron", "iron", "iron_dark", "iron_light"]
    links = ["chain", "chain_dark", "chain"]
    legs(m, 6, 18, (-12, 7, 0, 5), (-9, 6, 6, 30), (-8, 6, 31, 52), ["iron_dark", "soot"], armor, links)
    # Greaves over the shins, chain muscles show on the thighs.
    m.band(18, 22, ["rust", "rust_dark"], only={leg("L", "Shin"), leg("R", "Shin")})

    m.box(PELVIS, -20, 19, -10, 9, 53, 62, armor)
    m.box(PELVIS, -8, 7, -11, -11, 46, 62, ["leather", "leather_dark"])     # smith's apron
    m.band(62, 62, ["gold", "gold_dark"], only={PELVIS})
    for z in range(63, 76):                                                  # chain muscles of the belly
        m.box(ABS, -14, 13, -9, 8, z, z, "chain" if (z // 2) % 2 == 0 else "chain_dark")
    m.box(CHEST, -18, 17, -12, 11, 76, 85, armor)
    m.box(CHEST, -22, 21, -12, 11, 86, 108, armor)
    m.band(108, 108, ["gold", "gold_dark"], only={CHEST})

    # Chest furnace: iron frame, glowing grill (weak point).
    m.box((BODY, "ChestFurnace_0"), -9, 8, -14, -13, 84, 103, ["iron_dark", "soot"])
    for x in range(-7, 7):
        if x % 2 == 0:
            m.box((BODY, "ChestGlow_0"), x, x, -15, -15, 86, 101, ["ember", "ember_hot"])
    # Back furnace with two chimneys.
    m.box((BODY, "ChestFurnaceBack_0"), -11, 10, 12, 21, 80, 104, ["iron_dark", "soot", "iron"])
    for x0 in (-9, 5):
        m.box((BODY, "ChestChimney_0"), x0, x0 + 3, 15, 18, 105, 120, ["iron_dark", "soot"])
        m.box((BODY, "ChestGlowTop_0"), x0 + 1, x0 + 2, 16, 17, 121, 121, "ember_hot")

    m.box(NECK, -6, 5, -8, 3, 109, 114, links)
    m.box(HEAD, -10, 9, -11, 6, 115, 140, armor)
    m.box(HEAD, -10, 9, -12, -12, 120, 136, "iron_dark")                    # face plate
    m.box((BODY, "HeadGlow_0"), -7, 6, -13, -13, 129, 130, "eye")            # visor slit
    m.box((BODY, "HeadGlow_0"), -1, 0, -13, -13, 120, 128, "eye")            # T of the visor
    for sign in (-1, 1):                                                     # horns
        for step in range(10):
            x = sign * (11 + step // 3) if sign > 0 else -1 - (11 + step // 3)
            m.box(HEAD, x, x + (1 if sign > 0 else -1), -3, 0, 136 + step, 136 + step, "iron_light")

    arms(m, (22, 44, -7, 6, 94, 108), (45, 66, -6, 5, 95, 106), (67, 74, -7, 6, 93, 108), armor, ["iron_dark", "iron"])
    for x in (48, 53, 58, 63):
        m.box(arm("L", "Forearm"), x, x + 1, -6, 5, 95, 106, links)
        m.box(arm("R", "Forearm"), -2 - x, -1 - x, -6, 5, 95, 106, links)
    # Shoulder vents: small furnaces on the pauldrons.
    m.box(arm("L", "ShoulderGlow"), 30, 34, -2, 1, 109, 109, ["ember", "ember_hot"])
    m.box(arm("R", "ShoulderGlow"), -35, -31, -2, 1, 109, 109, ["ember", "ember_hot"])
    m.box(arm("L", "Shoulder"), 26, 38, -8, 7, 105, 108, armor)
    m.box(arm("R", "Shoulder"), -39, -27, -8, 7, 105, 108, armor)
    m.shade_bottoms()
    m.write("TalosVarlo")


def talos_hammer():
    """The forge hammer: grip (origin), long shaft, heavy head with a glowing rune on both faces. 7.8 m long."""
    m = Model()
    m.box(("Handle_0",), -2, 1, -2, 1, 0, 12, ["leather", "leather_dark"])
    m.box(("Shaft_0",), -2, 1, -2, 1, -3, -1, "iron_light")
    m.box(("Shaft_0",), -2, 1, -2, 1, 13, 55, ["iron", "iron_dark"])
    m.box(("HammerHead_0",), -12, 11, -8, 7, 56, 77, ["iron", "iron_dark", "iron_light"])
    m.band(66, 67, ["gold", "gold_dark"], only={("HammerHead_0",)})
    m.box(("HammerGlow_0",), -3, 2, -9, -9, 62, 71, ["ember", "ember_hot"])
    m.box(("HammerGlow_0",), -3, 2, 8, 8, 62, 71, ["ember", "ember_hot"])
    m.shade_bottoms()
    m.write("TalosHammer")


# ---------------------------------------------------------------------------------------------
# Aspect of Tarvel: Unbreakable Chain (Dimension Guardian of the Forge, GUARDIANENEMY_2): "a colossal human chain
# assembled into the form of a guardian". 20 m (200 voxels). Its whole body is woven chain; bound human figures are
# links of it (chest, thighs, forearms). A gold chain halo behind the faceless head; the heart is a glowing
# celestial link in the chest (the weak point). It stands under a pillar of light (SM_TarvelBeacon).
# ---------------------------------------------------------------------------------------------

def chain_weave(m, parts):
    """
    Recolors the surface of the parts into interlocked chain links: rows 6 voxels tall, links 7 wide with a dark eye
    in the middle; every other row is shifted by half a link, like mail. Rims alternate bright and dark steel.
    """
    for path in parts:
        for (x, y, z) in list(m.parts.get(path, {})):
            if not m._is_surface(x, y, z):
                continue
            row = z // 6
            # Position along the surface: X on the front and back, Y on the sides.
            along = x + y + (row % 2) * 3
            u, v = along % 7, z % 6
            if v == 0 or u == 0:
                color = "soot"
            elif 2 <= u <= 4 and 2 <= v <= 3:
                color = "iron_dark"
            else:
                color = "chain" if (along // 7 + row) % 2 == 0 else "chain_dark"
            m.parts[path][(x, y, z)] = color


def bound_figure(m, path, x, y, z, facing=-1):
    """
    A bound human on the surface of a part (a link of the human chain): torso, legs, head and arms raised and
    chained above it, standing out of the chain by one voxel. y is the surface layer the figure lies on;
    facing -1 = it lies on the front (-Y) face, +1 = on the back face.
    """
    skin = ["bone", "bone", "bone_dark", "ash"]
    depth = y + facing
    m.box(path, x - 3, x + 3, depth, depth, z, z + 9, skin)                       # torso
    m.box(path, x - 2, x - 1, depth, depth, z - 7, z - 1, "bone_dark")            # legs
    m.box(path, x + 1, x + 2, depth, depth, z - 7, z - 1, "bone_dark")
    m.box(path, x - 2, x + 1, depth, depth + facing, z + 10, z + 13, "bone")      # head, leaning out of the chain
    m.box(path, x - 2, x + 1, depth + facing, depth + facing, z + 11, z + 11, "soot")  # closed eyes
    for side in (-4, 4):
        m.box(path, x + side, x + side, depth, depth, z + 6, z + 15, skin)        # arms raised
    m.box(path, x - 5, x + 5, depth, depth + facing, z + 16, z + 16, ["iron_light", "rivet"])  # the chain that binds the hands


def tarvel():
    m = Model()
    iron = ["iron", "iron_dark"]
    legs(m, 8, 22, (-14, 9, 0, 6), (-11, 8, 7, 40), (-10, 8, 41, 68), ["iron_dark", "soot"], iron, iron)
    m.box(PELVIS, -24, 23, -12, 11, 69, 80, iron)
    m.box(ABS, -17, 16, -10, 9, 81, 98, iron)
    m.box(CHEST, -21, 20, -13, 12, 99, 112, iron)
    m.box(CHEST, -30, 29, -15, 14, 113, 142, iron)
    # A V-shaped torso: the upper chest flares out to the shoulders.
    m.carve([CHEST], lambda x, y, z: z < 113 or abs(x + 0.5) <= 21.5 + (z - 113) * 0.3)
    m.box(NECK, -6, 5, -6, 5, 143, 150, iron)
    m.box(HEAD, -12, 11, -12, 9, 151, 178, iron)
    arms(m, (27, 54, -9, 8, 123, 141), (55, 80, -8, 7, 124, 140), (81, 90, -8, 7, 121, 142), iron, iron)
    # Heavy pauldrons of piled chain over the shoulders.
    m.box(arm("L", "Shoulder"), 24, 44, -11, 10, 136, 146, iron)
    m.box(arm("R", "Shoulder"), -45, -25, -11, 10, 136, 146, iron)
    body = [PELVIS, ABS, CHEST, NECK, HEAD] + [leg(s, p) for s in "LR" for p in ("Hip", "Shin")] \
        + [arm(s, p) for s in "LR" for p in ("Shoulder", "Forearm", "Hand")]
    chain_weave(m, body)

    # Gold bands where the links are locked together.
    m.band(80, 80, ["gold", "gold_dark"], only={PELVIS})
    m.band(142, 142, ["gold", "gold_dark"], only={CHEST})
    m.band(146, 146, ["gold", "gold_dark"], only={arm("L", "Shoulder"), arm("R", "Shoulder")})

    # The human chain: bound figures woven into the chest, the belly, the thighs, the shins and the back.
    for x, z in ((-20, 120), (18, 120), (-19, 101), (17, 101), (-1, 100)):
        bound_figure(m, CHEST, x, -15 if z > 112 else -13, z)
    for x, z in ((-11, 87), (9, 87)):
        bound_figure(m, ABS, x, -10, z)
    for x, z in ((-20, 100), (-7, 100), (6, 100), (19, 100), (-20, 121), (-7, 125), (6, 125), (19, 121)):
        bound_figure(m, CHEST, x, 14 if z > 112 else 12, z, facing=1)
    for side in "LR":
        sign = 1 if side == "L" else -1
        bound_figure(m, leg(side, "Hip"), sign * 15 + (0 if sign > 0 else -1), -10, 50)
        bound_figure(m, leg(side, "Shin"), sign * 15 + (0 if sign > 0 else -1), -11, 20)
        bound_figure(m, leg(side, "Hip"), sign * 15 + (0 if sign > 0 else -1), 8, 50, facing=1)

    # Forearms: figures lie along the top of the arm (T-pose), heads toward the hands.
    for x in (60, 70):
        for sign in (1, -1):
            px = x if sign > 0 else -1 - x
            path = arm("L" if sign > 0 else "R", "Forearm")
            m.box(path, px - 3, px + 3, -3, 2, 140, 140, ["ash", "ash_dark"])
            m.box(path, px + 4 * sign - (1 if sign < 0 else 0), px + 4 * sign + (1 if sign > 0 else 0), -2, 1, 140, 141, "bone")

    # Chains hanging from the forearms and the hands (they swing with the arms).
    for x in (58, 66, 74):
        for sign in (1, -1):
            px = x if sign > 0 else -1 - x
            path = arm("L" if sign > 0 else "R", "Forearm")
            for z in range(108, 125):
                m.put(path, px, 0, z, "chain" if z % 2 == 0 else "chain_dark")
    for sign in (1, -1):
        px0, px1 = (84, 87) if sign > 0 else (-88, -85)
        path = arm("L" if sign > 0 else "R", "Hand")
        for z in range(96, 121):
            m.box(path, px0, px1, -1, 0, z, z, "chain" if z % 3 else "iron_dark")
        m.box(path, px0 - 1, px1 + 1, -2, 1, 94, 96, ["iron_light", "rivet"])   # the hook at the end

    # The heart: a glowing celestial link in a gold lock frame on the chest (weak point).
    m.box((BODY, "ChestLock_0"), -8, 7, -16, -16, 118, 137, ["gold", "gold_dark"])
    for x in range(-8, 8):
        for z in range(118, 138):
            dx, dz = (x + 0.5) / 7.0, (z - 127.5) / 9.5
            ring = dx * dx + dz * dz
            if 0.45 <= ring <= 1.0:
                m.put((BODY, "ChestGlow_0"), x, -17, z, "spark" if (x + z) % 3 else "ember_hot")
            elif ring < 0.45:
                m.put((BODY, "ChestLock_0"), x, -17, z, "soot")

    # Faceless head: a smooth bone mask with two cold slits, chains falling from the crown like hair.
    m.box((BODY, "HeadMask_0"), -10, 9, -13, -13, 153, 176, ["bone", "bone", "bone_dark"])
    m.box((BODY, "HeadGlow_0"), -7, -3, -14, -14, 166, 166, "spark_blue")
    m.box((BODY, "HeadGlow_0"), 2, 6, -14, -14, 166, 166, "spark_blue")
    def head_shape(x, y, z):
        half = abs(x + 0.5)
        return half <= 12.0 - max(0, z - 172) * 1.5 and half <= 12.0 - max(0, 156 - z) * 0.8
    m.carve([HEAD, (BODY, "HeadMask_0")], head_shape)
    for x in (-11, -7, 6, 10):
        for z in range(150, 172):
            m.put((BODY, "HeadChain_0"), x, 10, z, "chain" if z % 2 == 0 else "chain_dark")

    # Halo of chain behind the head: a gold ring with glowing nodes (the "law" it embodies).
    for step in range(360):
        angle = math.radians(step)
        for radius in (19.0, 20.0, 21.0):
            hx = int(round(math.cos(angle) * radius - 0.5))
            hz = int(round(167 + math.sin(angle) * radius))
            m.put((BODY, "HeadHalo_0"), hx, 12, hz, "gold" if step % 20 < 14 else "gold_dark")
    for node in range(8):
        angle = node * math.pi / 4.0
        hx = int(round(math.cos(angle) * 19.5 - 0.5))
        hz = int(round(167 + math.sin(angle) * 19.5))
        m.box((BODY, "HeadHaloGlow_0"), hx - 1, hx + 1, 11, 11, hz - 1, hz + 1, ["spark", "spark_blue"])

    m.shade_bottoms()
    m.write("Tarvel")


def tarvel_beacon():
    """
    Landmark pillar of the Guardian (GDD 15.12: visible from afar): a gold socket and a glowing column, 10 m tall;
    the game stretches it upward. The 2x2 Handle at the bottom puts the model origin on the ground.
    """
    m = Model()
    m.box(("Handle_0",), -1, 0, -1, 0, 0, 0, "gold_dark")
    m.box(("Socket_0",), -5, 4, -5, 4, 1, 2, ["gold", "gold_dark"])
    m.box(("BeaconGlow_0",), -3, 2, -3, 2, 3, 99, ["spark", "spark", "ember_hot"])
    m.write("TarvelBeacon")


# ---------------------------------------------------------------------------------------------
# Anchor Acolyte (COMMONENEMY_8, support): "a figure with a small anchor floating above its head". 5.4 m robed figure,
# chain belt, hands raised a little; the floating anchor (part of the head bone, so it follows the head) has a cold
# glowing core: the weak point, high and visible - a priority target for ranged heroes.
# ---------------------------------------------------------------------------------------------

def anchor_acolyte():
    m = Model()
    # A grey-ash robe: reads apart from the red cloth of the forge fighters.
    robe = ["ash_dark", "ash_dark", "soot", "chain_dark"]
    skin = ["bone_dark", "ash"]
    legs(m, 2, 5, (-4, 2, 0, 1), (-2, 1, 2, 14), (-3, 2, 15, 22), "soot", robe, robe)
    # The robe falls to the ankles around the legs (on the pelvis bone, it moves with the hips).
    m.box(PELVIS, -8, 7, -4, 3, 10, 26, robe)
    m.carve([PELVIS], lambda x, y, z: z >= 20 or abs(x + 0.5) <= 6.0 + (20 - z) * 0.25)
    m.box(ABS, -6, 5, -3, 2, 27, 32, robe)
    m.band(27, 28, ["chain", "chain_dark"], only={ABS})
    m.box(CHEST, -7, 6, -4, 3, 33, 42, robe)
    m.box(NECK, -2, 1, -2, 1, 43, 44, skin)
    m.box(HEAD, -3, 2, -3, 2, 45, 51, "cloth_dark")                 # hood
    m.box(HEAD, -2, 1, -4, -4, 46, 49, "soot")                      # dark face in the hood
    m.box((BODY, "HeadGlow_0"), -2, -2, -5, -5, 48, 48, "spark_blue")
    m.box((BODY, "HeadGlow_0"), 1, 1, -5, -5, 48, 48, "spark_blue")
    # The floating anchor: shank, stock, flukes, ring; separated from the hood by a gap of air.
    anchor = (BODY, "HeadAnchor_0")
    m.box(anchor, -1, 0, -1, 0, 55, 63, ["iron", "iron_light"])
    m.box(anchor, -4, 3, -1, 0, 62, 62, "iron_light")
    m.box(anchor, -4, 3, -1, 0, 55, 55, "iron")
    m.box(anchor, -4, -4, -1, 0, 56, 57, "iron")
    m.box(anchor, 3, 3, -1, 0, 56, 57, "iron")
    m.box(anchor, -1, 0, -1, 0, 64, 65, "gold")
    m.box((BODY, "HeadAnchorGlow_0"), -1, 0, -2, -2, 58, 60, ["spark_blue", "spark"])
    m.box((BODY, "HeadAnchorGlow_0"), -1, 0, 1, 1, 58, 60, ["spark_blue", "spark"])
    arms(m, (7, 13, -2, 1, 38, 41), (14, 20, -2, 1, 38, 41), (21, 24, -2, 1, 37, 42), robe, skin)
    # Chains hanging from the wrists (the bond it casts on its allies).
    for sign in (1, -1):
        x = 19 if sign > 0 else -20
        path = arm("L" if sign > 0 else "R", "Forearm")
        for z in range(28, 38):
            m.put(path, x, 0, z, "chain" if z % 2 == 0 else "chain_dark")
    m.shade_bottoms()
    m.write("AnchorAcolyte")


# ---------------------------------------------------------------------------------------------
# Celestial Hook-Executioner (ELITEENEMY_4, position control): "a tall silhouette carrying a harpoon hook". 8.6 m,
# thin and long-armed, an executioner's hood with an iron face plate, a chain winch on the chest (glowing drum:
# the weak point) that reels the hook back, a gold elite band. Carries SM_HarpoonHook.
# ---------------------------------------------------------------------------------------------

def hook_executioner():
    m = Model()
    hide = ["leather_dark", "leather", "soot"]
    iron = ["iron", "iron_dark", "iron_light"]
    legs(m, 2, 6, (-5, 2, 0, 2), (-2, 2, 3, 22), (-3, 2, 23, 38), "iron_dark", ["iron_dark", "leather_dark"], hide)
    m.box(PELVIS, -8, 7, -4, 3, 39, 44, hide)
    m.box(PELVIS, -5, 4, -5, -5, 30, 44, ["cloth", "cloth_dark"])     # executioner's apron
    m.box(ABS, -6, 5, -3, 3, 45, 52, ["leather_dark", "soot"])
    m.box(CHEST, -8, 7, -4, 4, 53, 62, iron)
    m.box(CHEST, -10, 9, -4, 4, 63, 70, iron)
    m.band(70, 70, ["gold", "gold_dark"], only={CHEST})
    # The winch on the chest: an iron drum wound with chain and a glowing hub.
    m.box((BODY, "ChestWinch_0"), -4, 3, -7, -5, 56, 65, ["chain", "chain_dark"])
    m.box((BODY, "ChestGlow_0"), -1, 0, -8, -8, 59, 62, ["ember", "ember_hot"])
    m.box(NECK, -2, 1, -2, 1, 71, 73, "leather_dark")
    m.box(HEAD, -4, 3, -4, 3, 74, 85, ["cloth_dark", "cloth_dark", "soot"])   # tall pointed hood
    m.carve([HEAD], lambda x, y, z: z <= 81 or abs(x + 0.5) <= 4.0 - (z - 81) * 0.9)
    m.box(HEAD, -3, 2, -5, -5, 75, 80, "iron_dark")                           # face plate
    m.box((BODY, "HeadGlow_0"), -2, 1, -6, -6, 78, 78, "eye")
    arms(m, (11, 22, -2, 2, 64, 68), (23, 36, -2, 1, 64, 68), (37, 41, -2, 2, 63, 69), hide, ["iron_dark", "iron"])
    m.band(64, 64, ["gold", "gold_dark"], only={arm("L", "Shoulder"), arm("R", "Shoulder")})
    for x in (26, 30, 34):
        m.box(arm("L", "Forearm"), x, x, -2, 1, 64, 68, "chain")
        m.box(arm("R", "Forearm"), -1 - x, -1 - x, -2, 1, 64, 68, "chain")
    m.shade_bottoms()
    m.write("HookExecutioner")


def harpoon_hook():
    """The harpoon hook: grip (origin), a long shaft, a curved barbed hook on top, chain wound below it. 8.4 m."""
    m = Model()
    m.box(("Handle_0",), -1, 0, -1, 0, 0, 10, ["leather", "leather_dark"])
    m.box(("Shaft_0",), -1, 0, -1, 0, -14, -1, ["iron_dark", "iron"])
    m.box(("Shaft_0",), -1, 0, -1, 0, 11, 56, ["iron", "iron_dark"])
    for z in range(44, 54, 2):
        m.box(("ShaftChain_0",), -2, 1, -2, 1, z, z, "chain")
    # The hook: up the shaft, over the top and down the front, with a barb at the tip.
    hook = ("Hook_0",)
    m.box(hook, -1, 0, -1, 0, 57, 66, ["iron_light", "iron"])
    for step in range(9):
        y = -1 - step
        z = 67 + (2 if 2 <= step <= 6 else 1 if step in (1, 7) else 0)
        m.box(hook, -1, 0, y, y, z, z + 1, ["iron_light", "iron"])
    m.box(hook, -1, 0, -10, -10, 58, 67, ["iron_light", "rivet"])
    m.box(hook, -1, 0, -9, -9, 58, 59, "iron_light")               # barb
    m.box(("HookGlow_0",), -1, 0, -11, -11, 60, 63, ["ember", "ember_hot"])   # red-hot edge of the hook
    m.shade_bottoms()
    m.write("HarpoonHook")


# =============================================================================================
# Amber Metropolis (GDD 15.9, world Eidora): ranged pressure, terminals, electrical zones, urban networks.
# Palette from GDD 5: dark bronze, amber, graphite; accent electric turquoise. Silhouettes follow the content register.
# =============================================================================================

# ---------------------------------------------------------------------------------------------
# Amber Bruiser (COMMONENEMY_1, frontal pressure): "broad humanoid with an amber shoulder block". 6.0 m, very wide,
# a slab of amber across the shoulders and back, a small sunk head with a turquoise visor slit.
# Weak point: the glowing amber core in the front of the chest.
# ---------------------------------------------------------------------------------------------

def amber_bruiser():
    m = Model()
    bronze = ["bronze", "bronze", "bronze_dark", "bronze_light"]
    graphite = ["graphite", "graphite", "graphite_light"]
    legs(m, 3, 9, (-6, 3, 0, 3), (-3, 2, 4, 16), (-3, 3, 17, 26), "graphite_dark", bronze, graphite)
    m.box(PELVIS, -10, 9, -4, 4, 27, 31, graphite)
    m.box(ABS, -9, 8, -4, 4, 32, 37, ["graphite_dark", "bronze_dark"])
    m.box(CHEST, -12, 11, -6, 5, 38, 50, bronze)
    m.band(38, 38, ["amber_dark", "bronze_dark"], only={CHEST})
    # The amber block across the shoulders and the back: the readable silhouette.
    m.box((BODY, "ChestBlock_0"), -15, 14, -3, 9, 47, 57, ["amber", "amber", "amber_light", "amber_dark"])
    m.carve([(BODY, "ChestBlock_0")], lambda x, y, z: not (abs(x + 0.5) > 13.0 and z > 55))
    # The amber core in the chest (weak point): a lit crack framed in bronze.
    m.box(CHEST, -4, 3, -7, -7, 41, 48, "bronze_dark")
    m.box((BODY, "ChestGlow_0"), -3, 2, -8, -8, 42, 47, "amber_glow")
    # Small head sunk between the shoulders, a turquoise visor slit.
    m.box(NECK, -3, 2, -5, -1, 51, 52, "graphite_dark")
    m.box(HEAD, -4, 3, -7, 0, 52, 58, graphite)
    m.box((BODY, "HeadGlow_0"), -3, 2, -8, -8, 55, 55, "volt")
    arms(m, (15, 21, -4, 3, 46, 53), (22, 30, -4, 3, 46, 53), (31, 35, -4, 3, 45, 54), bronze, ["graphite_dark", "graphite"])
    m.band(46, 46, ["amber_dark", "bronze_dark"], only={arm("L", "Forearm"), arm("R", "Forearm")})
    m.shade_bottoms()
    m.write("AmberBruiser")


# ---------------------------------------------------------------------------------------------
# Volt Spearman (COMMONENEMY_2, ranged pressure): "tall, slender enemy with a long spear antenna". 7.5 m, thin,
# a graphite coat, a spear-antenna in the right hand (the tip glows when it charges), a capacitor coil in the chest
# (weak point) and two antenna rods on the head.
# ---------------------------------------------------------------------------------------------

def volt_spearman():
    m = Model()
    coat = ["graphite", "graphite", "graphite_dark", "bronze_dark"]
    legs(m, 2, 4, (-4, 1, 0, 1), (-1, 1, 2, 22), (-2, 1, 23, 36), "graphite_dark", ["graphite_dark", "bronze_dark"], coat)
    m.box(PELVIS, -5, 4, -2, 1, 37, 40, coat)
    m.box(PELVIS, -4, 3, -3, -3, 26, 40, ["bronze_dark", "graphite_dark"])     # coat tail in front
    m.box(ABS, -4, 3, -2, 1, 41, 46, ["graphite_dark", "bronze_dark"])
    m.box(CHEST, -6, 5, -3, 2, 47, 58, coat)
    m.band(58, 58, ["bronze", "bronze_light"], only={CHEST})
    m.box(CHEST, -3, 2, -4, -4, 49, 56, "bronze_dark")
    m.box((BODY, "ChestGlow_0"), -2, 1, -5, -5, 50, 55, ["volt", "volt_white"])
    m.box(NECK, -1, 0, -1, 0, 59, 61, "graphite_dark")
    m.box(HEAD, -3, 2, -3, 2, 62, 70, ["bronze", "bronze_dark"])
    m.box(HEAD, -2, 1, -4, -4, 64, 67, "graphite_dark")                         # face plate
    m.box((BODY, "HeadGlow_0"), -2, 1, -5, -5, 66, 66, "volt")
    for x in (-3, 2):
        m.box(HEAD, x, x, 0, 0, 71, 77, "graphite_light")                       # antenna rods
        m.box((BODY, "HeadGlowTip_0"), x, x, 0, 0, 78, 78, "volt_white")
    arms(m, (7, 13, -2, 1, 54, 57), (14, 21, -2, 1, 54, 57), (22, 25, -2, 1, 53, 58), coat, ["graphite_dark", "bronze"])
    # The spear-antenna continues the right hand: a long rod with coils and a glowing tip.
    m.box(arm("R", "Hand"), -50, -26, -1, 0, 55, 56, ["graphite_light", "graphite"])
    for x in (-30, -34, -38):
        m.box(arm("R", "Hand"), x, x, -2, 1, 54, 57, "bronze_light")
    m.box(arm("R", "HandGlow"), -54, -51, -1, 0, 54, 57, ["volt", "volt_white"])
    m.shade_bottoms()
    m.write("VoltSpearman")


# ---------------------------------------------------------------------------------------------
# Signal Moth (COMMONENEMY_3, support): "small flying silhouette with screen-like wings". 4.6 m with its feelers;
# the body hangs in the air above thin dangling legs, two pairs of glass wings show lit screen pixels.
# Weak point: the screen core in the front of its body.
# ---------------------------------------------------------------------------------------------

def signal_moth():
    m = Model()
    shell = ["bronze_dark", "graphite", "bronze"]
    # Dangling legs: the body floats ~2 m above the ground.
    legs(m, 1, 1, (-1, 0, 12, 13), (0, 0, 14, 17), (-1, 0, 18, 21), "graphite_light", "graphite_light", "graphite")
    m.box(PELVIS, -3, 2, -1, 4, 20, 25, shell)                                  # abdomen (hangs back)
    m.box(PELVIS, -2, 1, 5, 7, 21, 24, ["amber_dark", "bronze_dark"])
    m.box(ABS, -3, 2, -2, 2, 26, 28, shell)
    m.box(CHEST, -4, 3, -3, 2, 29, 36, shell)
    m.box((BODY, "ChestGlow_0"), -2, 1, -4, -4, 30, 34, ["volt", "amber_light"])
    # Screen-like wings: glass panes with lit pixels, two on each side, on the chest bone (they stay spread).
    for sign in (1, -1):
        for (x0, x1, z0, z1) in ((5, 19, 30, 41), (5, 15, 21, 29)):
            lo, hi = (x0, x1) if sign > 0 else (-1 - x1, -1 - x0)
            m.box((BODY, "ChestWing_0"), lo, hi, 0, 0, z0, z1, ["glass", "glass", "graphite"])
            for x in range(x0 + 1, x1, 3):
                for z in range(z0 + 1, z1, 3):
                    xx = x if sign > 0 else -1 - x
                    m.put((BODY, "ChestWingGlow_0"), xx, -1, z, "volt" if (x + z) % 2 else "amber_light")
    m.box(NECK, -1, 0, -2, -1, 37, 37, "graphite_dark")
    m.box(HEAD, -3, 2, -5, 0, 38, 43, shell)
    m.box((BODY, "HeadGlow_0"), -3, -2, -6, -6, 40, 42, "volt")                # compound eyes
    m.box((BODY, "HeadGlow_0"), 1, 2, -6, -6, 40, 42, "volt")
    for x in (-2, 1):
        m.box(HEAD, x, x, -4, -4, 44, 47, "graphite_light")                     # feelers
    arms(m, (4, 6, -2, -1, 31, 32), (7, 9, -2, -1, 31, 32), (10, 11, -2, -1, 31, 32), "graphite", "graphite_light")
    m.shade_bottoms()
    m.write("SignalMoth")


# ---------------------------------------------------------------------------------------------
# Street Spark Hound (COMMONENEMY_4, status threat): "low quadrupedal form with sparks along its back". 3.5 m high.
# The front legs are the arms of the shared skeleton (in T-pose they stick out; the animator lowers them like arms, so
# they stand under the chest), the hind legs are the legs. Weak point: the spark battery on its back.
# ---------------------------------------------------------------------------------------------

def street_spark_hound():
    m = Model()
    hide = ["graphite", "graphite_dark", "bronze_dark"]
    # Hind legs under the hips (behind: +Y). The model origin is under the hips, so the body is kept short.
    legs(m, 3, 6, (5, 10, 0, 2), (6, 9, 3, 10), (5, 9, 11, 17), "graphite_dark", hide, hide)
    m.box(PELVIS, -6, 5, 4, 11, 15, 22, hide)
    m.box(PELVIS, -1, 0, 12, 18, 20, 21, "graphite_light")                      # tail cable
    m.box((BODY, "PelvisGlow_0"), -1, 0, 19, 19, 20, 21, "volt")
    m.box(ABS, -5, 4, -2, 3, 16, 23, hide)
    m.box(CHEST, -6, 5, -9, -3, 16, 25, hide)
    m.band(16, 16, ["bronze_dark", "graphite_dark"], only={CHEST, ABS})
    # Sparks along the back: a battery spine (the weak point in the middle) and spikes.
    m.box(ABS, -2, 1, -4, 2, 24, 25, "bronze")
    m.box((BODY, "ChestGlow_0"), -2, 1, -3, 1, 26, 27, ["volt", "volt_white", "amber_light"])
    for y in (-8, -6):
        m.box((BODY, "ChestGlowSpike_0"), -1, 0, y, y, 26, 27, "volt")
    for y in (6, 9):
        m.box((BODY, "PelvisGlowSpike_0"), -1, 0, y, y, 23, 24, "volt")
    m.box(NECK, -3, 2, -12, -10, 22, 25, hide)
    m.box(HEAD, -4, 3, -18, -11, 21, 28, hide)
    m.box(HEAD, -3, 2, -21, -19, 21, 24, "graphite_dark")                       # snout
    m.box((BODY, "HeadGlow_0"), -3, -3, -19, -19, 26, 26, "volt")
    m.box((BODY, "HeadGlow_0"), 2, 2, -19, -19, 26, 26, "volt")
    m.box(HEAD, -4, -4, -13, -12, 29, 31, "graphite_light")                     # ears
    m.box(HEAD, 3, 3, -13, -12, 29, 31, "graphite_light")
    # Front legs as arms in T-pose from the front of the chest: 2.1 m long, so lowered they reach the ground.
    arms(m, (6, 11, -8, -5, 20, 23), (12, 19, -8, -5, 20, 23), (20, 26, -9, -4, 19, 24), hide, ["graphite_dark", "bronze_dark"])
    m.shade_bottoms()
    m.write("StreetSparkHound")


# ---------------------------------------------------------------------------------------------
# Terminal Warden (ELITEENEMY_1, space control): "massive shield-bearing enemy with a screen instead of a face".
# 7.8 m, a bronze slab of a shield on the left arm, amber blocks on the shoulders, a gold elite band.
# Weak point: the screen face. Places terminals (EnemyTerminal) that run current between them.
# ---------------------------------------------------------------------------------------------

def terminal_warden():
    m = Model()
    armor = ["bronze", "bronze", "bronze_dark", "bronze_light"]
    graphite = ["graphite", "graphite_dark", "graphite_light"]
    legs(m, 4, 11, (-7, 4, 0, 3), (-4, 3, 4, 20), (-4, 4, 21, 33), "graphite_dark", armor, graphite)
    m.box(PELVIS, -12, 11, -5, 5, 34, 39, graphite)
    m.box(ABS, -11, 10, -5, 5, 40, 46, ["graphite_dark", "bronze_dark"])
    m.box(CHEST, -13, 12, -7, 6, 47, 56, armor)
    m.box(CHEST, -15, 14, -7, 6, 57, 66, armor)
    m.band(66, 66, ["gold", "gold_dark"], only={CHEST})
    for x0 in (-15, 10):
        m.box((BODY, "ChestBlock_0"), x0, x0 + 4, -4, 4, 67, 70, ["amber", "amber_light", "amber_dark"])
    m.box(NECK, -3, 2, -4, 1, 67, 68, "graphite_dark")
    # The screen instead of a face: dark glass with a lit grid and a turquoise "eye" line.
    m.box(HEAD, -6, 5, -7, 3, 69, 78, graphite)
    m.box(HEAD, -5, 4, -8, -8, 70, 77, "glass")
    for x in range(-4, 4, 2):
        for z in (71, 74):
            m.put((BODY, "HeadGlow_0"), x, -9, z, "amber_glow")
    m.box((BODY, "HeadGlow_0"), -4, 3, -9, -9, 76, 76, "volt")
    arms(m, (16, 24, -4, 4, 58, 66), (25, 33, -4, 4, 58, 66), (34, 38, -3, 3, 57, 66), armor, ["graphite_dark", "graphite"])
    m.band(58, 58, ["gold", "gold_dark"], only={arm("L", "Shoulder"), arm("R", "Shoulder")})
    # The shield: a bronze slab in front of the left forearm (it faces forward whatever the arm does).
    shield = arm("L", "Forearm")
    m.box(shield, 22, 37, -7, -6, 50, 74, ["bronze", "bronze_dark", "bronze_light"])
    m.box(shield, 22, 37, -8, -8, 50, 50, ["amber", "amber_dark"])
    m.box(shield, 22, 37, -8, -8, 74, 74, ["amber", "amber_dark"])
    m.box((("Arm_L_0", "ForearmGlow_L_0")), 28, 31, -8, -8, 60, 64, "volt")
    m.shade_bottoms()
    m.write("TerminalWarden")


def terminal():
    """
    A terminal of the Terminal Warden: a graphite pillar 3 m tall with an amber screen and a turquoise emitter on top
    (the cable to its partner runs from there). A static model, like the chain anchors.
    """
    m = Model()
    post = ("Terminal_0",)
    m.box(post, -5, 4, -5, 4, 0, 2, ["graphite_dark", "bronze_dark"])
    m.box(post, -3, 2, -3, 2, 3, 24, ["graphite", "graphite_light", "graphite_dark"])
    m.box(post, -3, 2, -4, -4, 10, 19, "glass")
    for z in range(11, 19, 2):
        m.box(("TerminalGlow_0",), -2, 1, -5, -5, z, z, "amber_light")
    m.box(post, -4, 3, -4, 3, 25, 26, "bronze")
    m.box(("TerminalGlowTop_0",), -2, 1, -2, 1, 27, 29, ["volt", "volt_white"])
    m.shade_bottoms()
    m.write("Terminal")


# ---------------------------------------------------------------------------------------------
# Glass-Line Sniper (ELITEENEMY_2, ranged pressure): "extremely tall, narrow silhouette carrying a rail rifle".
# 9.2 m, a long graphite coat, a hooded head with one big turquoise lens (weak point), a rail rifle in the right hand
# with a glowing rail, a gold elite band.
# ---------------------------------------------------------------------------------------------

def glass_line_sniper():
    m = Model()
    coat = ["graphite", "graphite_dark", "graphite", "bronze_dark"]
    legs(m, 2, 4, (-4, 1, 0, 1), (-1, 1, 2, 28), (-2, 1, 29, 46), "graphite_dark", ["graphite_dark", "bronze_dark"], coat)
    m.box(PELVIS, -5, 4, -2, 2, 47, 50, coat)
    m.box(PELVIS, -5, 4, 3, 3, 30, 50, coat)                                    # coat tail behind
    m.box(ABS, -4, 3, -2, 1, 51, 56, ["graphite_dark", "bronze_dark"])
    m.box(CHEST, -6, 5, -3, 2, 57, 74, coat)
    m.band(74, 74, ["gold", "gold_dark"], only={CHEST})
    m.box(CHEST, -1, 0, -4, -4, 58, 72, "bronze")                               # coat clasp line
    m.box(NECK, -1, 0, -1, 0, 75, 77, "graphite_dark")
    m.box(HEAD, -3, 2, -3, 2, 78, 90, ["graphite", "graphite_dark"])
    m.carve([HEAD], lambda x, y, z: z <= 87 or abs(x + 0.5) <= 3.0 - (z - 87) * 0.8)
    m.box(HEAD, -2, 1, -4, -4, 82, 88, "graphite_dark")
    m.box((BODY, "HeadGlow_0"), -1, 0, -5, -5, 84, 87, ["volt", "volt_white"])  # the lens
    m.box(HEAD, 2, 2, 1, 1, 91, 95, "graphite_light")                           # range antenna
    arms(m, (7, 13, -2, 1, 70, 73), (14, 21, -2, 1, 70, 73), (22, 25, -2, 1, 69, 74), coat, ["graphite_dark", "bronze"])
    # The rail rifle continues the right hand: a long graphite body with a glowing rail along its front.
    rifle = arm("R", "Hand")
    m.box(rifle, -47, -22, -2, 1, 70, 73, ["graphite", "graphite_dark", "graphite_light"])
    m.box(rifle, -30, -26, -1, 0, 66, 69, "bronze_dark")                         # grip / power cell
    m.box(arm("R", "HandGlow"), -46, -28, -3, -3, 72, 72, "volt")
    m.box(arm("R", "HandGlow"), -50, -48, -1, 0, 71, 72, "volt_white")           # muzzle
    m.shade_bottoms()
    m.write("GlassLineSniper")


# ---------------------------------------------------------------------------------------------
# Conductor of the Thirteenth Line (MINIBOSSENEMY_1, mini-boss of the Amber Metropolis): "conductor figure with cables
# instead of arms". 10.8 m, a long graphite coat with bronze buttons, a peaked conductor's cap with an amber badge,
# arms that are long cables with bronze couplings ending in glowing plugs. Weak point: the route lantern on the chest.
# ---------------------------------------------------------------------------------------------

def conductor():
    m = Model()
    coat = ["graphite", "graphite", "graphite_dark", "bronze_dark"]
    legs(m, 3, 6, (-5, 2, 0, 2), (-2, 2, 3, 30), (-3, 2, 31, 50), "graphite_dark", ["graphite_dark", "bronze_dark"], coat)
    m.box(PELVIS, -8, 7, -4, 3, 51, 56, coat)
    # The coat falls to the knees, flaring out.
    m.box(PELVIS, -10, 9, -5, 4, 26, 50, coat)
    m.carve([PELVIS], lambda x, y, z: z >= 46 or abs(x + 0.5) <= 7.5 + (46 - z) * 0.12)
    m.box(ABS, -7, 6, -4, 3, 57, 64, coat)
    m.box(CHEST, -9, 8, -4, 3, 65, 86, coat)
    m.band(64, 64, ["bronze", "bronze_light"], only={ABS})
    for z in (60, 68, 82):
        for x in (-3, 2):
            m.put(CHEST if z > 64 else ABS, x, -5, z, "bronze_light")       # buttons
    # The route lantern on the chest (weak point): a bronze frame around an amber light.
    m.box(CHEST, -4, 3, -5, -5, 71, 79, "bronze_dark")
    m.box((BODY, "ChestGlow_0"), -3, 2, -6, -6, 72, 78, "amber_glow")
    m.box(NECK, -2, 1, -2, 1, 87, 89, "graphite_dark")
    m.box(HEAD, -5, 4, -5, 3, 90, 100, ["graphite", "graphite_dark"])
    m.box(HEAD, -4, 3, -6, -6, 92, 98, "graphite_dark")                              # dark face
    m.box((BODY, "HeadGlow_0"), -3, 2, -7, -7, 95, 95, "volt")                       # visor line
    # The conductor's cap: crown, band, peak, badge.
    m.box(HEAD, -7, 6, -7, 4, 101, 104, ["graphite", "graphite_dark"])
    m.box(HEAD, -6, 5, -6, 3, 105, 106, "graphite")
    m.band(101, 101, ["bronze", "bronze_light"], only={HEAD})
    m.box(HEAD, -6, 5, -9, -8, 101, 101, "graphite_dark")                            # peak
    m.box((BODY, "HeadGlowBadge_0"), -1, 0, -8, -8, 103, 104, "amber_glow")
    # Cable arms with bronze couplings and glowing plugs.
    arms(m, (10, 24, -1, 0, 82, 83), (25, 40, -1, 0, 82, 83), (41, 46, -2, 1, 81, 84), ["graphite_dark", "graphite"], ["bronze", "bronze_dark"])
    for x in range(14, 40, 6):
        m.box(arm("L", "Shoulder" if x <= 24 else "Forearm"), x, x, -2, 1, 81, 84, "bronze")
        m.box(arm("R", "Shoulder" if x <= 24 else "Forearm"), -1 - x, -1 - x, -2, 1, 81, 84, "bronze")
    m.box(arm("L", "HandGlow"), 47, 48, -1, 0, 82, 83, ["volt", "volt_white"])
    m.box(arm("R", "HandGlow"), -49, -48, -1, 0, 82, 83, ["volt", "volt_white"])
    m.shade_bottoms()
    m.write("Conductor")


def traffic_core():
    """
    Mother Traffic Core (BOSSENEMY_1): "a colossal hovering city node with traffic-light segments". A static model with
    its Handle at the bottom: the game puts that origin at the middle of the capsule, so the node hangs ~9 m above the
    ground with its cables dangling. An octagonal amber-graphite node 4 m wide, four bronze segments around it, a column
    of three traffic lenses (red, yellow, green) in front, the turquoise core between them (weak point), antennas.
    """
    m = Model()
    m.box(("Handle_0",), -1, 0, -1, 0, 0, 0, "graphite_dark")
    node = ("Node_0",)
    # Dangling cables under the node (the hovering look), with glowing ends.
    for x, y in ((-12, -8), (10, -6), (-6, 10), (8, 11), (0, 0), (-14, 4), (13, 3)):
        top = 22
        bottom = 4 + (abs(x * 3 + y) % 9)
        m.box(node, x, x, y, y, bottom, top, ["graphite_dark", "graphite"])
        m.box(("NodeCableGlow_0",), x, x, y, y, bottom - 1, bottom - 1, "volt")
    # The octagonal body.
    m.box(node, -20, 19, -20, 19, 23, 62, ["graphite", "graphite_dark", "amber_dark"])
    m.carve([node], lambda x, y, z: z < 23 or abs(x + 0.5) + abs(y + 0.5) <= 30.0)
    m.band(23, 24, ["bronze", "bronze_dark"], only={node})
    m.band(61, 62, ["bronze", "bronze_dark"], only={node})
    # Four bronze segments on the diagonals (the "core segments" that open in Network Overload).
    for sx, sy in ((1, 1), (1, -1), (-1, 1), (-1, -1)):
        x0 = 12 if sx > 0 else -16
        y0 = 12 if sy > 0 else -16
        m.box(("NodeSegment_0",), x0, x0 + 3, y0, y0 + 3, 28, 57, ["bronze", "bronze_light", "bronze_dark"])
    # The traffic column in front: three lens housings, dark colored glass (the big lamp above shows the lit signal).
    m.box(node, -6, 5, -22, -21, 26, 60, "graphite_dark")
    for z0, glass in ((50, "rust"), (39, "amber_dark"), (28, "graphite_light")):
        m.box(node, -4, 3, -23, -23, z0, z0 + 7, glass)
    m.box(("NodeLensGlowRed_0",), -2, 1, -24, -24, 52, 55, "eye")
    m.box(("NodeLensGlowGreen_0",), -2, 1, -24, -24, 30, 33, "focus_glow")
    # The core between the lenses (weak point): turquoise.
    m.box(("NodeCoreGlow_0",), -3, 2, -24, -24, 39, 44, ["volt", "volt_white"])
    # Antennas on top.
    for x, y in ((-10, 0), (9, 0), (0, 9)):
        m.box(node, x, x, y, y, 63, 74, "graphite_light")
        m.box(("NodeAntennaGlow_0",), x, x, y, y, 75, 75, "amber_glow")
    m.shade_bottoms()
    m.write("TrafficCore")


# ---------------------------------------------------------------------------------------------
# Aspect of Lumar: Amber Chain (GUARDIANENEMY_1, Guardian of the Amber Metropolis): "a gigantic energy heart suspended
# in an amber network". A static model with its Handle at the bottom (it hangs from the middle of the capsule): an amber
# heart 5 m across with glowing veins, a turquoise core in front (weak point), chains of amber links running up and out
# to the network and dangling below. Plus its landmark column and the amber nodes of the network (phase 2).
# ---------------------------------------------------------------------------------------------

def lumar_heart():
    m = Model()
    m.box(("Handle_0",), -1, 0, -1, 0, 0, 0, "bronze_dark")
    heart = ("Heart_0",)
    # Two lobes and a point below: a heart shape, rounded by carving.
    m.box(heart, -24, 23, -16, 15, 26, 72, ["amber", "amber_dark", "amber", "bronze"])

    def heart_shape(x, y, z):
        cx = abs(x + 0.5)
        if z >= 52:
            # Two lobes side by side.
            lobe = ((cx - 11.0) ** 2 + (z - 58.0) ** 2) ** 0.5
            return lobe <= 13.5 and abs(y + 0.5) <= 15.5 - max(0.0, (z - 64)) * 0.6
        # The lower part narrows to a point.
        return cx <= 24.0 - (52 - z) * 0.9 and abs(y + 0.5) <= 15.5 - (52 - z) * 0.3
    m.carve([heart], heart_shape)
    # Glowing veins across the heart.
    for z in range(30, 70, 6):
        for x in range(-22, 23):
            if (x + z) % 7 == 0:
                for y in (-16, 15):
                    if (x, y, z) in m.owner:
                        m.put(("HeartGlowVein_0",), x, y, z, "amber_glow")
    # The core in front (weak point).
    m.box(("HeartCoreGlow_0",), -3, 2, -17, -17, 44, 50, ["volt", "volt_white"])
    m.box(heart, -5, 4, -17, -17, 42, 42, "bronze")
    m.box(heart, -5, 4, -17, -17, 52, 52, "bronze")
    # Chains of amber links: up and out to the network, and dangling below.
    links = ("HeartChain_0",)
    for dx, dy in ((1, 1), (1, -1), (-1, 1), (-1, -1)):
        for step in range(0, 26, 2):
            x = int(dx * (14 + step))
            y = int(dy * (8 + step * 0.6))
            z = 66 + step
            m.box(links, x - 1, x, y, y, z, z + 1, "amber" if step % 4 == 0 else "bronze_dark")
    for x, y in ((-10, 0), (9, 4), (0, -6), (-4, 8)):
        for z in range(8, 26, 2):
            m.box(links, x, x, y, y, z, z, "amber" if z % 4 == 0 else "bronze_dark")
        m.box(("HeartChainGlow_0",), x, x, y, y, 7, 7, "amber_glow")
    m.shade_bottoms()
    m.write("LumarHeart")


def lumar_beacon():
    """The landmark of Lumar: an amber column of light 10 m tall on a bronze socket (stretched upward by the game)."""
    m = Model()
    m.box(("Handle_0",), -1, 0, -1, 0, 0, 0, "bronze_dark")
    m.box(("Socket_0",), -5, 4, -5, 4, 1, 2, ["bronze", "bronze_dark"])
    m.box(("BeaconGlow_0",), -3, 2, -3, 2, 3, 99, ["amber_glow", "amber_glow", "volt"])
    m.write("LumarBeacon")


def amber_node():
    """A node of the amber network (Lumar's phase 2 anchor): a graphite stand 3 m tall holding a glowing amber crystal."""
    m = Model()
    stand = ("Node_0",)
    m.box(stand, -6, 5, -6, 5, 0, 2, ["graphite_dark", "bronze_dark"])
    m.box(stand, -2, 1, -2, 1, 3, 14, ["graphite", "graphite_dark"])
    m.box(stand, -5, 4, -1, 0, 14, 15, "bronze")
    crystal = ("NodeGlow_0",)
    for z in range(16, 30):
        half = 4 - abs(z - 22) // 2
        m.box(crystal, -half, half - 1, -half, half - 1, z, z, "amber_glow")
    m.shade_bottoms()
    m.write("AmberNode")


# =============================================================================================
# Silicon Terraces (GDD 15.9): sandstone, glass, pale silicon; cold cyan and mirage purple light.
# =============================================================================================

# ---------------------------------------------------------------------------------------------
# Prismatic Walker (COMMONENEMY_10, frontal pressure): "angular humanoid with a prismatic head". 6 m, a wedge-shaped
# sandstone chest with glass facets, prism blades on the forearms, a glass pyramid for a head with a lit cyan core
# (weak point). Its false silhouettes are the same model, washed out in violet by the game.
# ---------------------------------------------------------------------------------------------

def prismatic_walker():
    m = Model()
    stone = ["sandstone", "sandstone", "sandstone_dark", "sandstone_light"]
    silicon = ["silicon", "silicon_dark", "silicon_light"]
    glass = ["glass_pale", "glass_pale", "glass", "silicon_light"]
    legs(m, 2, 6, (-5, 2, 0, 2), (-2, 2, 3, 15), (-3, 2, 16, 25), "silicon_dark", stone, silicon)
    m.box(PELVIS, -8, 7, -3, 3, 26, 30, silicon)
    m.box(ABS, -6, 5, -3, 3, 31, 35, ["silicon_dark", "sandstone_dark"])
    # Angular chest: a wedge, narrow at the waist, wide at the shoulders.
    m.box(CHEST, -11, 10, -5, 4, 36, 47, stone)
    m.carve([CHEST], lambda x, y, z: abs(x + 0.5) <= 6.5 + (z - 36) * 0.45)
    m.box(CHEST, -4, 3, -6, -6, 39, 45, ["glass_pale", "glass"])
    m.box(NECK, -2, 1, -2, 1, 48, 49, "silicon_dark")
    # The prismatic head: a glass block that narrows into a pyramid, the cyan core shining through its face.
    m.box(HEAD, -4, 3, -4, 3, 50, 61, glass)
    m.carve([HEAD], lambda x, y, z: z <= 55 or max(abs(x + 0.5), abs(y + 0.5)) <= 4.5 - (z - 55) * 0.7)
    m.box((BODY, "HeadGlow_0"), -2, 1, -5, -5, 53, 55, ["cyan_glow", "prism_white"])
    arms(m, (11, 17, -2, 2, 41, 45), (18, 25, -2, 2, 41, 45), (26, 30, -3, 3, 40, 46), stone, silicon)
    # Prism blades along the forearms.
    m.mirror_box(arm("L", "Forearm"), arm("R", "Forearm"), 18, 26, -1, 0, 46, 49, glass)
    m.mirror_box(arm("L", "ForearmGlow"), arm("R", "ForearmGlow"), 20, 25, -1, 0, 50, 50, "mirage_glow")
    m.shade_bottoms()
    m.write("PrismaticWalker")


# ---------------------------------------------------------------------------------------------
# Terrace Needlecaster (COMMONENEMY_11, ranged pressure): "slender shooter with long legs". 8.1 m, more than half of it
# stilt legs, a narrow sandstone body, needles on its back, a long launcher tube in the right hand and a glass magazine
# of lit needles across the chest (weak point). Its needles fly level: a hero on another terrace is above or below them.
# ---------------------------------------------------------------------------------------------

def terrace_needlecaster():
    m = Model()
    stone = ["sandstone", "sandstone_dark", "sandstone_light"]
    silicon = ["silicon", "silicon", "silicon_dark", "silicon_light"]
    legs(m, 2, 3, (-4, 1, 0, 1), (-1, 0, 2, 30), (-1, 1, 31, 46), "silicon_dark", silicon, stone)
    m.box(PELVIS, -4, 3, -2, 2, 47, 50, stone)
    m.box(ABS, -3, 2, -2, 1, 51, 55, ["silicon_dark", "sandstone_dark"])
    m.box(CHEST, -5, 4, -3, 2, 56, 66, stone)
    m.band(66, 66, ["silicon_light", "silicon"], only={CHEST})
    m.box(CHEST, -3, 2, -4, -4, 58, 64, "glass")
    m.box((BODY, "ChestGlow_0"), -2, 1, -5, -5, 59, 63, ["cyan_glow", "prism_white"])
    for x in (-3, 0, 2):
        m.box(CHEST, x, x, 3, 3, 62, 72, "silicon_light")                       # needles on the back
        m.put((BODY, "ChestGlowTip_0"), x, 3, 73, "cyan_glow")
    m.box(NECK, -1, 0, -1, 0, 67, 69, "silicon_dark")
    m.box(HEAD, -3, 2, -4, 2, 70, 77, silicon)
    m.carve([HEAD], lambda x, y, z: z <= 74 or abs(y + 0.5) <= 3.5 - (z - 74))
    m.box((BODY, "HeadGlow_0"), -2, 1, -5, -5, 73, 73, "cyan_glow")            # visor slit
    arms(m, (6, 11, -2, 1, 62, 65), (12, 19, -2, 1, 62, 65), (20, 23, -2, 1, 61, 66), stone, silicon)
    # The launcher continues the right hand: a long thin tube with a cyan muzzle.
    m.box(arm("R", "Hand"), -44, -22, -1, 0, 62, 64, ["silicon", "silicon_dark"])
    m.box(arm("R", "HandGlow"), -47, -45, -1, 0, 62, 64, "cyan_glow")
    m.shade_bottoms()
    m.write("TerraceNeedlecaster")


# ---------------------------------------------------------------------------------------------
# Mirror Seed (COMMONENEMY_12, support): "small crystal on legs". 3.6 m, an octahedron of mirror glass on short
# silicon legs, its core lit violet (weak point). It reflects its allies into weak copies.
# ---------------------------------------------------------------------------------------------

def mirror_seed():
    m = Model()
    glass = ["glass_pale", "glass_pale", "silicon_light", "glass"]
    legs(m, 3, 4, (-3, 1, 0, 1), (-1, 0, 2, 9), (-1, 1, 10, 13), "silicon_dark", "silicon", "silicon_dark")
    m.box(PELVIS, -5, 4, -3, 3, 13, 15, ["sandstone_dark", "silicon_dark"])
    m.box(ABS, -4, 3, -3, 3, 16, 17, "silicon_dark")
    m.box(CHEST, -7, 6, -7, 6, 18, 34, glass)
    m.carve([CHEST], lambda x, y, z: abs(x + 0.5) + abs(y + 0.5) <= 7.5 - abs(z - 26) * 0.75)
    m.box((BODY, "ChestGlow_0"), -1, 0, -7, -6, 25, 27, ["mirage_glow", "prism_white"])
    m.box(NECK, -1, 0, -1, 0, 35, 35, "silicon_light")
    m.box(HEAD, -1, 0, -1, 0, 36, 37, "glass_pale")
    m.box((BODY, "HeadGlow_0"), -1, 0, -1, 0, 38, 38, "cyan_glow")
    arms(m, (6, 7, -1, 0, 24, 25), (8, 10, -1, 0, 24, 25), (11, 12, -1, 0, 24, 25), "silicon", "silicon_light")
    m.shade_bottoms()
    m.write("MirrorSeed")


# ---------------------------------------------------------------------------------------------
# Silicon Leaper (COMMONENEMY_13, status threat): "flat jumper with a broad back". 3.2 m, low and wide on four legs
# (the front legs are the arms, like the Spark Hound), a broad silicon back plate with violet seams (weak point).
# ---------------------------------------------------------------------------------------------

def silicon_leaper():
    m = Model()
    hide = ["sandstone", "sandstone_dark", "silicon_dark"]
    legs(m, 4, 7, (5, 10, 0, 2), (6, 9, 3, 9), (5, 9, 10, 15), "silicon_dark", hide, hide)
    m.box(PELVIS, -8, 7, 3, 11, 13, 19, hide)
    m.box(ABS, -8, 7, -3, 2, 14, 20, hide)
    m.box(CHEST, -8, 7, -9, -4, 14, 21, hide)
    # The broad flat back: a plate wider than the body with glass ridges and lit seams.
    m.box(ABS, -11, 10, -8, 10, 21, 22, ["silicon", "silicon_light", "silicon_dark"])
    for x in (-9, -5, 4, 8):
        m.box(ABS, x, x, -6, 8, 23, 23, "glass_pale")
    m.box((BODY, "AbsGlow_0"), -2, 1, -4, 5, 23, 24, ["mirage_glow", "cyan_glow"])
    m.box(NECK, -3, 2, -12, -10, 15, 19, hide)
    m.box(HEAD, -5, 4, -18, -11, 13, 19, hide)
    m.box(HEAD, -4, 3, -20, -19, 13, 16, "silicon_dark")                       # flat snout
    m.box((BODY, "HeadGlow_0"), -4, -3, -19, -19, 18, 18, "mirage_glow")
    m.box((BODY, "HeadGlow_0"), 2, 3, -19, -19, 18, 18, "mirage_glow")
    # Front legs as arms in T-pose: 1.8 m long, so lowered they reach the ground.
    arms(m, (8, 12, -8, -5, 15, 18), (13, 19, -8, -5, 15, 18), (20, 25, -9, -4, 14, 19), hide, ["silicon_dark", "sandstone_dark"])
    m.shade_bottoms()
    m.write("SiliconLeaper")


# ---------------------------------------------------------------------------------------------
# Cartographer of Mirages (ELITEENEMY_5, space control): "tall enemy with a holographic map on its back". 8.9 m, a long
# sandstone robe with a gold elite band, a hooded silicon head with one cyan lens (weak point), a stylus in the right
# hand, and behind it a frame holding a glowing violet-cyan map of terraces.
# ---------------------------------------------------------------------------------------------

def cartographer():
    m = Model()
    robe = ["sandstone", "sandstone_dark", "sandstone", "silicon_dark"]
    silicon = ["silicon", "silicon_dark", "silicon_light"]
    legs(m, 2, 5, (-4, 1, 0, 1), (-2, 1, 2, 30), (-3, 2, 31, 48), "silicon_dark", robe, robe)
    m.box(PELVIS, -6, 5, -4, -4, 30, 52, robe)                                  # robe panel in front
    m.box(PELVIS, -6, 5, 4, 4, 30, 52, robe)                                    # and behind
    m.box(PELVIS, -6, 5, -3, 3, 49, 53, robe)
    m.box(ABS, -5, 4, -3, 3, 54, 60, ["sandstone_dark", "silicon_dark"])
    m.box(CHEST, -7, 6, -4, 3, 61, 74, robe)
    m.band(74, 74, ["gold", "gold_dark"], only={CHEST})
    m.box(NECK, -2, 1, -2, 1, 75, 76, "silicon_dark")
    m.box(HEAD, -4, 3, -4, 3, 77, 86, silicon)
    m.box(HEAD, -5, 4, -3, 4, 83, 89, robe)                                     # hood
    m.carve([HEAD], lambda x, y, z: z <= 87 or abs(x + 0.5) <= 5.0 - (z - 87) * 1.5)
    m.box(HEAD, -2, 1, -5, -5, 80, 84, "silicon_dark")
    m.box((BODY, "HeadGlow_0"), -1, 0, -6, -6, 81, 83, ["cyan_glow", "prism_white"])
    # The holographic map: a silicon frame behind the back, a lit grid of terraces inside it.
    m.box(CHEST, -1, 0, 4, 4, 66, 70, "silicon")
    for x in range(-12, 12):
        for z in (58, 86):
            m.put((BODY, "Chest_0"), x, 5, z, "silicon_dark")
    for z in range(58, 87):
        for x in (-12, 11):
            m.put((BODY, "Chest_0"), x, 5, z, "silicon_dark")
    for x in range(-11, 11):
        for z in range(59, 86):
            if x % 3 == 0 or z % 4 == 0:
                m.put((BODY, "ChestGlowMap_0"), x, 6, z, "mirage_glow" if (x + z) % 5 else "cyan_glow")
    arms(m, (8, 14, -2, 2, 68, 72), (15, 23, -2, 2, 68, 72), (24, 28, -3, 3, 67, 73), robe, silicon)
    m.box(arm("R", "Hand"), -36, -29, -1, 0, 69, 70, "silicon_light")          # stylus
    m.box(arm("R", "HandGlow"), -38, -37, -1, 0, 69, 70, "mirage_glow")
    m.shade_bottoms()
    m.write("Cartographer")


# ---------------------------------------------------------------------------------------------
# Obsidian Refractor (ELITEENEMY_6, frontline + ranged counter): "heavy crystalline shield". 7.5 m, a massive obsidian
# body with a gold elite band, a tall faceted glass shield on the left forearm (it catches shots), and a cluster of lit
# violet crystals on its back (weak point: flank it).
# ---------------------------------------------------------------------------------------------

def obsidian_refractor():
    m = Model()
    obsidian = ["obsidian", "obsidian", "obsidian_light"]
    stone = ["sandstone_dark", "obsidian_light", "sandstone_dark"]
    legs(m, 4, 11, (-7, 4, 0, 3), (-4, 3, 4, 19), (-4, 4, 20, 31), "obsidian", obsidian, stone)
    m.box(PELVIS, -12, 11, -5, 5, 32, 37, stone)
    m.box(ABS, -11, 10, -5, 5, 38, 44, obsidian)
    m.box(CHEST, -14, 13, -7, 6, 45, 62, obsidian)
    m.band(62, 62, ["gold", "gold_dark"], only={CHEST})
    for x, height in ((-4, 8), (0, 11), (3, 7)):
        m.box((BODY, "ChestGlow_0"), x - 1, x, 7, 9, 52, 52 + height, ["mirage_glow", "prism_white"])
    m.box(NECK, -3, 2, -4, 1, 63, 64, "obsidian")
    m.box(HEAD, -5, 4, -6, 3, 65, 73, obsidian)
    m.carve([HEAD], lambda x, y, z: z <= 70 or abs(x + 0.5) <= 5.0 - (z - 70) * 1.2)
    m.box((BODY, "HeadGlow_0"), -3, 2, -7, -7, 68, 68, "cyan_glow")
    arms(m, (15, 23, -4, 4, 52, 60), (24, 32, -4, 4, 52, 60), (33, 37, -3, 3, 51, 60), obsidian, ["obsidian", "obsidian_light"])
    # The crystalline shield: a tall faceted glass slab in front of the left forearm, a cyan seam down its middle.
    shield = arm("L", "Forearm")
    m.box(shield, 18, 40, -9, -7, 30, 72, ["glass_pale", "glass", "silicon_light", "glass_pale"])
    m.carve([shield], lambda x, y, z: y > -7 or abs(x - 29) + abs(z - 51) * 0.55 <= 17.0)
    m.box(("Arm_L_0", "ForearmGlow_L_0"), 28, 30, -10, -10, 40, 62, "cyan_glow")
    m.shade_bottoms()
    m.write("ObsidianRefractor")


# ---------------------------------------------------------------------------------------------
# Architect of False Steps (MINIBOSSENEMY_3, mini-boss of the Silicon Terraces): "a many-armed builder of terraces".
# 10.9 m, a heavy sandstone builder with a gold band, a helmet with a set-square crest, two working arms and two more
# pairs folded at its sides holding sandstone blocks and a glowing trowel, a silicon scaffold on its back. Weak point:
# the cyan level-crystal in its chest (what it measures the terraces with).
# ---------------------------------------------------------------------------------------------

def architect():
    m = Model()
    stone = ["sandstone", "sandstone", "sandstone_dark", "sandstone_light"]
    silicon = ["silicon", "silicon_dark", "silicon_light"]
    legs(m, 4, 10, (-7, 4, 0, 3), (-4, 3, 4, 30), (-4, 4, 31, 46), "silicon_dark", stone, silicon)
    m.box(PELVIS, -12, 11, -6, 6, 47, 53, silicon)
    m.box(ABS, -10, 9, -6, 6, 54, 62, ["sandstone_dark", "silicon_dark"])
    m.box(CHEST, -15, 14, -9, 8, 63, 86, stone)
    m.band(86, 86, ["gold", "gold_dark"], only={CHEST})
    m.band(63, 63, ["gold", "gold_dark"], only={CHEST})
    # The level-crystal: a glass frame with a lit cyan core (weak point).
    m.box(CHEST, -5, 4, -10, -10, 70, 80, "silicon_dark")
    m.box((BODY, "ChestGlow_0"), -3, 2, -11, -11, 72, 78, ["cyan_glow", "prism_white"])
    # Two more pairs of arms folded at the sides (on the chest): sandstone blocks in the lower hands, a trowel above.
    for sign in (1, -1):
        lo = (lambda a, b: (a, b)) if sign > 0 else (lambda a, b: (-1 - b, -1 - a))
        x0, x1 = lo(15, 22)
        m.box((BODY, "ChestArmLow_0"), x0, x1, -6, -2, 66, 69, stone)
        x0, x1 = lo(20, 23)
        m.box((BODY, "ChestArmLow_0"), x0, x1, -12, -6, 66, 69, silicon)
        x0, x1 = lo(18, 25)
        m.box((BODY, "ChestBlock_0"), x0, x1, -19, -12, 62, 71, ["sandstone", "sandstone_light"])
        x0, x1 = lo(15, 21)
        m.box((BODY, "ChestArmMid_0"), x0, x1, -4, 0, 75, 78, stone)
        x0, x1 = lo(19, 22)
        m.box((BODY, "ChestArmMid_0"), x0, x1, -10, -4, 75, 78, silicon)
        x0, x1 = lo(20, 21)
        m.box((BODY, "ChestGlowTrowel_0"), x0, x1, -16, -11, 76, 77, "cyan_glow")
    # The scaffold on its back: silicon bars and rungs.
    for x in (-10, 9):
        m.box(CHEST, x, x, 9, 9, 55, 100, "silicon_light")
    for z in range(58, 100, 6):
        m.box(CHEST, -10, 9, 9, 9, z, z, "silicon")
    m.box(NECK, -4, 3, -4, 3, 87, 88, "silicon_dark")
    m.box(HEAD, -6, 5, -7, 5, 89, 100, silicon)
    m.box((BODY, "HeadGlow_0"), -4, 3, -8, -8, 94, 95, "cyan_glow")              # visor
    # The set-square crest: a right triangle of gold on top of the helmet.
    for z in range(101, 109):
        m.box(HEAD, -1, 0, -6, -6 + (108 - z), z, z, ["gold", "gold_dark"])
    arms(m, (15, 24, -4, 4, 78, 85), (25, 35, -4, 4, 78, 85), (36, 41, -4, 4, 77, 86), stone, silicon)
    # The working hands hold a long silicon rule (left) and a hammer (right).
    m.box(arm("L", "Hand"), 42, 60, -1, 0, 81, 82, ["silicon_light", "gold_dark"])
    m.box(arm("R", "Hand"), -50, -42, -1, 0, 81, 82, "silicon_dark")
    m.box(arm("R", "Hand"), -54, -50, -3, 2, 78, 85, ["sandstone_dark", "silicon_dark"])
    m.shade_bottoms()
    m.write("Architect")


# ---------------------------------------------------------------------------------------------
# Saint Parallax (BOSSENEMY_3, boss of the Silicon Terraces): "a hovering figure composed of several displaced
# silhouettes". 11.5 m, hovering: a long robe of pale silicon that ends above the ground over thin dangling legs, a
# faceless mirror-glass hood, wide sleeves with lit hands, a broken halo of glass shards behind the head, and the big
# central lens on its chest (weak point; its light tells the real Saint from its projections).
# ---------------------------------------------------------------------------------------------

def saint_parallax():
    m = Model()
    robe = ["silicon_light", "silicon", "silicon_light", "glass_pale"]
    glass = ["glass_pale", "glass", "silicon_light"]
    # Thin legs dangling under the robe: the toes do not touch the ground.
    legs(m, 2, 3, (-3, 1, 4, 5), (-1, 0, 6, 17), (-1, 1, 18, 22), "silicon_dark", "silicon_dark", "silicon")
    m.box(PELVIS, -12, 11, -10, 9, 23, 62, robe)
    m.carve([PELVIS], lambda x, y, z: math.hypot(x + 0.5, y + 0.5) <= 7.0 + (62 - z) * 0.14)
    m.box(ABS, -7, 6, -6, 5, 58, 62, robe)
    m.box(CHEST, -9, 8, -8, 7, 63, 85, robe)
    m.band(85, 85, ["gold", "gold_dark"], only={CHEST})
    # The central lens: a cyan ring around a white core, on the chest.
    for x in range(-7, 7):
        for z in range(68, 81):
            distance = math.hypot(x + 0.5, z - 74.0)
            if distance <= 3.0:
                m.put((BODY, "ChestGlow_0"), x, -9, z, "prism_white" if distance < 1.6 else "cyan_glow")
            elif distance <= 5.2:
                m.put((BODY, "ChestGlowRing_0"), x, -9, z, "cyan_glow" if (x + z) % 3 else "mirage_glow")
            elif distance <= 6.2:
                m.put(CHEST, x, -9, z, "gold_dark")
    m.box(NECK, -2, 1, -2, 1, 86, 87, "silicon")
    m.box(HEAD, -5, 4, -6, 4, 88, 100, glass)
    m.carve([HEAD], lambda x, y, z: z <= 96 or abs(x + 0.5) <= 5.0 - (z - 96) * 1.0)
    m.box(HEAD, -6, 5, -4, 5, 90, 102, robe)                                    # the hood around the mirror face
    m.carve([HEAD], lambda x, y, z: z <= 99 or abs(x + 0.5) <= 6.0 - (z - 99) * 1.6)
    # The broken halo of glass shards behind the head (gaps: displaced pieces).
    for index in range(20):
        angle = 2.0 * math.pi * index / 20
        if index % 5 == 2:
            continue
        x = int(round(math.cos(angle) * 12))
        z = 96 + int(round(math.sin(angle) * 12))
        m.box((BODY, "HeadGlowHalo_0"), x - 1, x, 7, 7, z - 1, z, "mirage_glow" if index % 2 else "cyan_glow")
    # Wide sleeves in T-pose, lit hands.
    arms(m, (9, 17, -5, 4, 74, 82), (18, 27, -4, 3, 75, 81), (28, 29, -2, 1, 75, 80), robe, "silicon")
    m.mirror_box(arm("L", "HandGlow"), arm("R", "HandGlow"), 30, 32, -2, 1, 75, 80, "cyan_glow")
    m.shade_bottoms()
    m.write("SaintParallax")


# =============================================================================================
# Hero ability effects (prototype kit, GDD 18.2 / 18.3). Static models with a Handle at the bottom: origin on the ground.
# =============================================================================================

def chain_zone_post():
    """
    A post of Hans's chain zone (Grace of the Fall): an iron stake 4 m tall wrapped in chain, a ring of chain-gold at the
    top that glows; links hang from it toward the ground. Ten of them ring the zone.
    """
    m = Model()
    m.box(("Handle_0",), -1, 0, -1, 0, 0, 0, "iron_dark")
    post = ("Post_0",)
    m.box(post, -3, 2, -3, 2, 1, 3, ["iron_dark", "soot"])
    m.box(post, -1, 0, -1, 0, 4, 34, ["iron", "iron_dark"])
    for z in range(6, 32, 4):
        m.box(post, -2, 1, -2, 1, z, z + 1, ["chain", "chain_dark"])
    m.box(post, -3, 2, -1, 0, 35, 36, "gold_dark")
    m.box(post, -3, -3, -1, 0, 37, 39, "gold_dark")
    m.box(post, 2, 2, -1, 0, 37, 39, "gold_dark")
    m.box(("PostGlow_0",), -2, 1, -1, 0, 40, 40, "chain_gold_glow")
    # Hanging links on both sides.
    for x in (-3, 2):
        for z in range(18, 34):
            if z % 3 != 0:
                m.put(post, x, -2, z, "chain" if z % 2 else "chain_dark")
    m.shade_bottoms()
    m.write("ChainZonePost")


def coral_snare():
    """
    Gwil's Coral Snare: a ring of living coral 5 m across - branches bent inward like closing fingers, aquamarine
    Focus-lit tips. Low (under 1 m), so it reads as a trap on the ground, not an obstacle.
    """
    m = Model()
    m.box(("Handle_0",), -1, 0, -1, 0, 0, 0, "coral_dark")
    ring = ("Coral_0",)
    branches = 14
    for index in range(branches):
        angle = 2.0 * math.pi * index / branches
        for step in range(7):
            # Each branch rises from the ring and bends toward the middle.
            radius = 24 - step * 1.6
            x = int(round(math.cos(angle) * radius))
            y = int(round(math.sin(angle) * radius))
            z = 1 + min(step, 5)
            m.box(ring, x - 1, x, y - 1, y, z, z, ["coral", "coral_dark", "coral_light"])
        tip_x = int(round(math.cos(angle) * 13))
        tip_y = int(round(math.sin(angle) * 13))
        m.box(("CoralGlow_0",), tip_x, tip_x, tip_y, tip_y, 7, 7, "focus_glow")
    # The base ring on the ground.
    for index in range(72):
        angle = 2.0 * math.pi * index / 72
        x = int(round(math.cos(angle) * 25))
        y = int(round(math.sin(angle) * 25))
        m.put(ring, x, y, 1, "coral_dark")
    m.shade_bottoms()
    m.write("CoralSnare")


# ---------------------------------------------------------------------------------------------
# Frida (GDD 12.4, 13.6, 18.7): placeholder of a hero, listed in the tracker sheet ART REPLACEMENT. The project owner makes
# the hero models; until there is one this keeps the proportions and the bone names, so the final model drops in. A
# cleansing priestess in a long robe and a veil, a small bell glowing where her heart was. 5.8 m (58 voxels).
# ---------------------------------------------------------------------------------------------

def frida():
    m = Model()
    robe = ["veil_white", "veil_white", "veil_grey"]
    trim = ["pale_gold", "pale_gold", "gold_dark"]
    skin = ["skin_pale", "skin_pale", "skin_shade"]
    dress = (BODY, "Dress_0")
    legs(m, 2, 5, (-4, 2, 0, 2), (-2, 1, 3, 15), (-2, 2, 16, 25), "soot", "veil_grey", "veil_grey")

    # The robe widens toward the ground and hides the legs.
    for z in range(1, 31):
        half = 6 + (30 - z) // 3
        m.box(dress, -half - 1, half, -half // 2 - 2, half // 2 + 2, z, z, robe)
    m.band(1, 2, trim, only={dress})

    m.box(PELVIS, -7, 6, -4, 3, 31, 33, robe)
    m.box(ABS, -6, 5, -3, 2, 34, 37, robe)
    m.box(CHEST, -7, 6, -4, 3, 38, 47, robe)
    m.box(NECK, -2, 1, -2, 1, 48, 49, skin)
    m.box(HEAD, -4, 3, -4, 3, 50, 57, skin)
    # The veil over the head and down the back.
    m.box(HEAD, -5, 4, -2, 4, 50, 58, robe)
    m.box(HEAD, -5, 4, -5, 4, 56, 58, robe)
    m.box(HEAD, -3, 2, -5, -5, 51, 55, skin)
    m.box((BODY, "HeadGlow_0"), -2, -2, -6, -6, 53, 53, "grace_glow")
    m.box((BODY, "HeadGlow_0"), 1, 1, -6, -6, 53, 53, "grace_glow")
    m.box((BODY, "Cloak_0"), -8, 7, 4, 5, 26, 47, robe)
    m.band(26, 27, trim, only={(BODY, "Cloak_0")})

    # The bell in place of the heart.
    m.box((BODY, "ChestGlow_0"), -2, 1, -5, -5, 42, 45, "grace_glow")
    m.box((BODY, "Chest_1"), -3, 2, -5, -5, 41, 41, trim)
    m.box((BODY, "Chest_1"), -1, 0, -5, -5, 46, 47, trim)

    # Wide sleeves in the T-pose, bare hands.
    arms(m, (8, 16, -2, 1, 43, 46), (17, 24, -3, 2, 42, 47), (25, 29, -2, 1, 43, 46), robe, skin)
    m.shade_bottoms()
    m.write(r"Frida\Priestess", HERO_ROOT, "CharacterFridaPriestess")


def frida_oriss():
    """Oriss, the censer: it hangs from its ring on a thin chain; the ring is the grip."""
    m = Model()
    m.box(("Handle_0",), -1, 0, -1, 0, 24, 26, "pale_gold")
    m.box(("Chain_0",), 0, 0, 0, 0, 9, 23, ["chain", "chain_dark"])
    m.box(("Body_0",), -2, 1, -2, 1, 8, 8, "gold_dark")
    m.box(("Body_0",), -4, 3, -4, 3, 2, 7, ["pale_gold", "gold_dark"])
    m.box(("Body_0",), -2, 1, -2, 1, 0, 1, "gold_dark")
    m.box(("Glow_0",), -3, 2, -5, -5, 4, 5, "grace_glow")
    m.box(("Glow_0",), -5, -5, -3, 2, 4, 5, "grace_glow")
    m.write(r"Frida\Priestess", HERO_ROOT, "CharacterFridaPriestessCenserOriss")


def frida_ashel():
    """Ashel, the small bell of ash: held by the handle on top, the mouth down."""
    m = Model()
    m.box(("Handle_0",), -1, 0, -1, 0, 11, 15, "gold_dark")
    for z in range(0, 11):
        half = 2 + (10 - z) // 3
        m.box(("Body_0",), -half - 1, half, -half - 1, half, z, z, ["ash", "ash", "ash_dark"])
    m.band(0, 1, ["pale_gold", "gold_dark"])
    m.box(("Glow_0",), -1, 0, -1, 0, -1, -1, "grace_glow")
    m.write(r"Frida\Priestess", HERO_ROOT, "CharacterFridaPriestessBellAshel")


# =============================================================================================
# Archive of the Nameless (Mnemora; GDD 15.9: contracts, names, seals, traps of knowledge, hidden paths). Placeholders.
# =============================================================================================

def page_stack(m, path, x0, x1, y0, y1, z0, z1):
    """A block of pages: parchment with dark lines of text on its faces."""
    m.box(path, x0, x1, y0, y1, z0, z1, ["parchment", "parchment", "parchment_light", "parchment_dark"])
    for z in range(z0 + 1, z1, 2):
        for x in range(x0 + 1, x1, 3):
            if (x + z) % 4:
                m.put(path, x, y0, z, "ink_light")


# Contract Bailiff (COMMONENEMY_50022, frontal pressure): a gaunt humanoid with an enormous book shield. 6.4 m.
# Weak point: the wax seal on its forehead.
def contract_bailiff():
    m = Model()
    coat = ["ink_blue", "ink_blue", "ink", "ink_light"]
    skin = ["silver_dark", "silver_dark", "ash_dark"]
    legs(m, 2, 5, (-4, 1, 0, 2), (-2, 1, 3, 18), (-2, 2, 19, 29), "ink", skin, coat)
    m.box(PELVIS, -6, 5, -3, 2, 30, 34, coat)
    m.box(PELVIS, -6, 5, -4, -4, 22, 33, coat)                                   # coat tails
    m.box(ABS, -5, 4, -3, 2, 35, 40, coat)
    m.box(CHEST, -7, 6, -4, 2, 41, 51, coat)
    m.band(48, 48, ["wax", "wax_dark"], only={CHEST})
    m.box(NECK, -1, 0, -2, 0, 52, 53, skin)
    m.box(HEAD, -3, 2, -4, 2, 54, 62, skin)
    m.box(HEAD, -4, 3, -3, 3, 60, 64, "ink")                                     # flat cap
    m.box((BODY, "HeadGlow_0"), -1, 0, -5, -5, 59, 60, "wax")                    # the debt seal on the forehead
    m.box((BODY, "HeadGlow_0"), -2, -2, -5, -5, 56, 56, "mnemora_glow")
    m.box((BODY, "HeadGlow_0"), 1, 1, -5, -5, 56, 56, "mnemora_glow")
    arms(m, (8, 14, -2, 1, 46, 49), (15, 22, -2, 1, 46, 49), (23, 26, -3, 2, 45, 50), coat, skin)
    # The book shield on the left forearm: a huge closed volume with a wax seal.
    page_stack(m, arm("L", "Forearm"), 14, 24, -6, -4, 30, 60)
    m.box(arm("L", "Forearm"), 13, 25, -7, -7, 29, 61, ["ink", "ink_blue"])
    m.box(arm("L", "ForearmGlow"), 18, 20, -8, -8, 43, 46, "wax")
    # A stamp in the right hand.
    m.box(arm("R", "Hand"), -30, -27, -2, 1, 46, 49, "silver")
    m.box(arm("R", "HandGlow"), -31, -31, -2, 1, 46, 49, "wax")
    m.shade_bottoms()
    m.write("ContractBailiff")


# Ink Scribe (COMMONENEMY_50023, ranged pressure): a slender scribe with a long quill. 6.8 m. Weak point: the inkwell on
# its chest.
def ink_scribe():
    m = Model()
    robe = ["ink", "ink_blue", "ink"]
    skin = ["silver", "silver_dark"]
    legs(m, 1, 3, (-3, 1, 0, 1), (-1, 1, 2, 22), (-2, 1, 23, 32), "ink", robe, robe)
    m.box(PELVIS, -5, 4, -3, 3, 22, 36, robe)                                    # long robe
    m.box(ABS, -4, 3, -2, 2, 37, 43, robe)
    m.box(CHEST, -5, 4, -3, 2, 44, 54, robe)
    m.box((BODY, "ChestGlow_0"), -1, 0, -4, -4, 47, 49, "ink_glow")              # inkwell
    m.box(NECK, -1, 0, -1, 0, 55, 57, skin)
    m.box(HEAD, -2, 1, -3, 1, 58, 65, skin)
    m.box(HEAD, -3, 2, -2, 2, 63, 68, robe)                                      # hood
    m.box((BODY, "HeadGlow_0"), -1, 0, -4, -4, 61, 61, "mnemora_glow")
    arms(m, (6, 12, -1, 1, 50, 52), (13, 21, -1, 1, 50, 52), (22, 25, -2, 2, 49, 53), robe, skin)
    # The quill in the right hand, as long as an arm, its tip glowing with ink.
    m.box(arm("R", "Hand"), -40, -26, 0, 0, 51, 51, "parchment_light")
    m.box(arm("R", "Hand"), -36, -30, -1, 1, 51, 51, "parchment")
    m.box(arm("R", "HandGlow"), -42, -41, 0, 0, 51, 51, "ink_glow")
    # A scroll unrolled from the left hand.
    page_stack(m, arm("L", "Hand"), 24, 26, -3, -3, 38, 50)
    m.shade_bottoms()
    m.write("InkScribe")


# Page Leech (COMMONENEMY_50024, status threat): a small flying page with teeth. It hangs 2 m up. Weak point: its mouth.
def page_leech():
    m = Model()
    legs(m, 1, 1, (-1, 0, 18, 19), (0, 0, 20, 21), (-1, 0, 22, 23), "parchment_dark", "parchment_dark", "parchment_dark")
    m.box(PELVIS, -2, 1, -1, 1, 22, 24, "parchment_dark")
    m.box(ABS, -2, 1, -1, 1, 25, 26, "parchment")
    page_stack(m, CHEST, -6, 5, -1, 0, 26, 36)                                   # the page itself
    m.box(CHEST, -6, 5, 1, 1, 26, 36, "parchment_dark")
    m.box(NECK, -1, 0, -1, 0, 37, 37, "parchment")
    m.box(HEAD, -4, 3, -3, 1, 37, 41, "parchment_light")
    m.box(HEAD, -3, 2, -4, -4, 37, 39, "ink")                                    # mouth
    for x in (-3, -1, 1):
        m.put(HEAD, x, -5, 39, "parchment_light")                               # teeth
        m.put(HEAD, x + 1, -5, 37, "parchment_light")
    m.box((BODY, "HeadGlow_0"), -2, -2, -4, -4, 40, 40, "ink_glow")
    m.box((BODY, "HeadGlow_0"), 1, 1, -4, -4, 40, 40, "ink_glow")
    # Torn page corners as wings.
    arms(m, (6, 9, 0, 0, 30, 35), (10, 13, 0, 0, 31, 34), (14, 15, 0, 0, 32, 33), "parchment", "parchment_dark")
    m.shade_bottoms()
    m.write("PageLeech")


# Index Hand (COMMONENEMY_50025, control): a crawling hand made of bookmarks. 2.6 m high, 7 m long. The fingers in
# front are the arms of the shared skeleton (like the Spark Hound's front legs), the wrist the hips. Weak point: the
# eye in its palm.
def index_hand():
    m = Model()
    tabs = ["wax", "parchment", "ink_blue", "silver", "parchment_light"]
    legs(m, 2, 5, (6, 11, 0, 2), (6, 9, 3, 9), (5, 9, 10, 15), "ink", tabs, tabs)
    m.box(PELVIS, -6, 5, 4, 12, 13, 20, ["silver_dark", "ink_blue"])             # wrist
    m.box(ABS, -7, 6, -3, 3, 14, 22, ["silver_dark", "silver"])
    m.box(CHEST, -8, 7, -10, -4, 13, 24, ["silver", "silver_dark"])              # palm
    m.box((BODY, "ChestGlow_0"), -2, 1, -11, -11, 17, 20, "mnemora_glow")       # the eye in the palm
    m.box(NECK, -2, 1, -12, -11, 20, 22, "silver_dark")
    m.box(HEAD, -3, 2, -16, -13, 19, 24, tabs)                                   # thumb
    # Bookmarks hanging from every finger.
    arms(m, (8, 13, -9, -6, 20, 23), (14, 20, -9, -6, 20, 23), (21, 26, -10, -5, 19, 24), tabs, ["ink", "wax"])
    for x in (12, 18, 24):
        m.box(arm("L", "Forearm") if x < 21 else arm("L", "Hand"), x, x, -7, -7, 14, 19, "wax")
        m.box(arm("R", "Forearm") if x < 21 else arm("R", "Hand"), -1 - x, -1 - x, -7, -7, 14, 19, "parchment_light")
    m.shade_bottoms()
    m.write("IndexHand")


# Editor of Names (ELITEENEMY_60011, control + status): a tall faceless archivist carrying scissors. 8.2 m, a gold elite
# band. Weak point: the blank face.
def editor_of_names():
    m = Model()
    robe = ["ink", "ink_blue", "ink_light"]
    legs(m, 2, 4, (-3, 1, 0, 1), (-1, 1, 2, 30), (-2, 1, 31, 42), "ink", robe, robe)
    m.box(PELVIS, -6, 5, -4, 4, 28, 46, robe)
    m.box(ABS, -5, 4, -3, 3, 47, 54, robe)
    m.box(CHEST, -7, 6, -4, 3, 55, 68, robe)
    m.band(66, 66, ["gold", "gold_dark"], only={CHEST})
    m.box(NECK, -1, 0, -1, 0, 69, 71, "silver_dark")
    m.box(HEAD, -3, 2, -3, 2, 72, 81, ["silver", "silver"])
    m.box((BODY, "HeadGlow_0"), -2, 1, -4, -4, 74, 79, "parchment_light")       # the blank face
    m.box(HEAD, -4, 3, -2, 3, 80, 82, "ink")
    arms(m, (8, 15, -2, 1, 63, 66), (16, 25, -2, 1, 63, 66), (26, 29, -3, 2, 62, 67), robe, "silver_dark")
    # Great scissors in the right hand, the blades open.
    m.box(arm("R", "Hand"), -46, -30, -1, 0, 66, 67, "silver")
    m.box(arm("R", "Hand"), -46, -30, -1, 0, 61, 62, "silver")
    m.box(arm("R", "Hand"), -33, -31, -1, 0, 62, 66, "silver_dark")
    m.box(arm("R", "HandGlow"), -47, -45, -1, 0, 63, 65, "ink_glow")
    # Cut-out name slips hanging from the belt.
    for x in (-5, -1, 3):
        page_stack(m, PELVIS, x, x + 1, -5, -5, 36, 44)
    m.shade_bottoms()
    m.write("EditorOfNames")


# Librarian of Oaths (ELITEENEMY_60012, support): a massive librarian carrying a book-chain. 8.8 m, very wide.
# Weak point: the oath book on its back.
def librarian_of_oaths():
    m = Model()
    robe = ["ink_blue", "ink_blue", "ink", "parchment_dark"]
    legs(m, 3, 9, (-6, 3, 0, 3), (-3, 2, 4, 20), (-3, 3, 21, 33), "ink", robe, robe)
    m.box(PELVIS, -11, 10, -5, 5, 30, 40, robe)
    m.box(ABS, -10, 9, -4, 4, 41, 50, robe)
    m.box(CHEST, -12, 11, -6, 5, 51, 70, robe)
    m.band(68, 69, ["gold", "gold_dark"], only={CHEST})
    page_stack(m, CHEST, -6, 5, 6, 8, 52, 68)                                    # the oath book on the back
    m.box((BODY, "ChestGlow_0"), -2, 1, 9, 9, 58, 62, "mnemora_glow")
    m.box(NECK, -2, 1, -2, 1, 71, 73, "silver_dark")
    m.box(HEAD, -5, 4, -5, 3, 74, 84, ["silver", "silver_dark"])
    m.box(HEAD, -5, 4, -6, -6, 76, 81, "parchment")                              # a mask of pages
    m.box((BODY, "HeadGlow_0"), -3, -2, -7, -7, 79, 79, "mnemora_glow")
    m.box((BODY, "HeadGlow_0"), 1, 2, -7, -7, 79, 79, "mnemora_glow")
    arms(m, (13, 21, -3, 2, 63, 68), (22, 31, -3, 2, 63, 68), (32, 37, -4, 3, 62, 69), robe, "silver_dark")
    # The book-chain: links of small volumes hanging from both hands.
    for z in range(40, 62, 4):
        page_stack(m, arm("L", "Hand"), 34, 36, -1, 0, z, z + 2)
        page_stack(m, arm("R", "Hand"), -37, -35, -1, 0, z, z + 2)
    m.shade_bottoms()
    m.write("LibrarianOfOaths")


# Sealed Witness (MINIBOSSENEMY_70006): a figure enclosed in a sarcophagus of pages. 11 m. It does not walk. Weak point:
# the face behind the slit of the sarcophagus.
def sealed_witness():
    m = Model()
    legs(m, 2, 6, (-4, 2, 0, 3), (-2, 1, 4, 24), (-2, 2, 25, 38), "ink", "silver_dark", "silver_dark")
    m.box(PELVIS, -8, 7, -4, 4, 36, 44, "silver_dark")
    m.box(ABS, -7, 6, -4, 4, 45, 54, "silver_dark")
    m.box(CHEST, -9, 8, -5, 4, 55, 74, "silver_dark")
    m.box(NECK, -2, 1, -2, 1, 75, 77, "silver_dark")
    m.box(HEAD, -5, 4, -5, 4, 78, 90, "silver")
    # The sarcophagus of pages around the body (on the chest and hips: it moves with them).
    page_stack(m, CHEST, -13, 12, -8, -6, 50, 104)
    page_stack(m, PELVIS, -13, 12, -8, -6, 20, 49)
    m.box(CHEST, -13, 12, 5, 7, 50, 104, ["parchment_dark", "parchment"])
    m.box(CHEST, -14, -13, -7, 6, 50, 104, ["parchment_dark", "ink_blue"])
    m.box(CHEST, 13, 14, -7, 6, 50, 104, ["parchment_dark", "ink_blue"])
    m.box(CHEST, -14, 14, -8, 7, 105, 108, ["wax", "wax_dark"])                  # wax lid
    m.box((BODY, "HeadGlow_0"), -3, 2, -9, -9, 83, 85, "mnemora_glow")          # the slit with the face behind it
    for z in (60, 72, 94):
        m.box((BODY, "ChestGlowSeal_0"), -2, 1, -9, -9, z, z + 2, "wax")
    arms(m, (10, 17, -2, 2, 68, 72), (18, 26, -2, 2, 68, 72), (27, 31, -3, 3, 67, 73), "silver_dark", "silver")
    m.shade_bottoms()
    m.write("SealedWitness")


# Judge of Unwritten Names (BOSSENEMY_80006): a faceless judge holding paper scales. 14 m. Weak point: the blank face.
def judge():
    m = Model()
    robe = ["ink", "ink", "ink_blue", "wax_dark"]
    legs(m, 3, 7, (-5, 3, 0, 3), (-3, 2, 4, 40), (-3, 3, 41, 58), "ink", robe, robe)
    m.box(PELVIS, -11, 10, -6, 6, 38, 64, robe)                                  # the judge's robe
    m.box(ABS, -9, 8, -5, 5, 65, 76, robe)
    m.box(CHEST, -12, 11, -6, 5, 77, 100, robe)
    m.box(CHEST, -12, 11, -7, -7, 88, 100, ["wax", "wax_dark"])                  # red stole
    m.band(98, 99, ["gold", "gold_dark"], only={CHEST})
    m.box(NECK, -2, 1, -2, 1, 101, 104, "silver_dark")
    m.box(HEAD, -5, 4, -5, 4, 105, 120, "silver")
    m.box((BODY, "HeadGlow_0"), -4, 3, -6, -6, 107, 117, "parchment_light")     # no face: a blank page
    m.box(HEAD, -7, 6, -4, 6, 118, 128, ["ink", "ink_blue"])                     # the high cap
    arms(m, (13, 22, -3, 2, 92, 97), (23, 34, -3, 2, 92, 97), (35, 40, -4, 3, 91, 98), robe, "silver")
    # Paper scales held in the left hand: a beam, two pans of pages.
    m.box(arm("L", "Hand"), 38, 39, -1, 0, 98, 112, "gold")
    m.box(arm("L", "Hand"), 28, 50, -1, 0, 112, 113, "gold")
    for x in (28, 49):
        m.box(arm("L", "Hand"), x, x, -1, 0, 100, 111, "silver_dark")
        page_stack(m, arm("L", "Hand"), x - 4, x + 4, -3, 2, 97, 99)
    m.box(arm("L", "HandGlow"), 38, 39, -2, -2, 113, 115, "ink_glow")
    # A gavel in the right hand.
    m.box(arm("R", "Hand"), -44, -41, -2, 1, 90, 106, ["ink", "wax_dark"])
    m.box(arm("R", "Hand"), -47, -38, -3, 2, 106, 111, ["ink_blue", "ink"])
    m.shade_bottoms()
    m.write("Judge")


# Contract: a scroll on a lectern with a wax seal (a phase anchor of the Sealed Witness). 3 m.
def contract(name="Contract", seal="wax", glow="mnemora_glow"):
    m = Model()
    post = ("Anchor_0",)
    m.box(post, -6, 5, -5, 4, 0, 2, ["ink", "ink_blue"])
    m.box(post, -2, 1, -2, 1, 3, 18, ["ink_blue", "ink"])
    m.box(post, -7, 6, -4, 3, 19, 21, ["ink", "ink_light"])
    page_stack(m, post, -6, 5, -3, -2, 22, 30)                                   # the scroll on the lectern
    m.box(post, -7, 6, -4, 3, 22, 23, "parchment_dark")
    m.box(post, -7, 6, -4, 3, 30, 31, "parchment_dark")
    m.box(post, -1, 0, -4, -4, 24, 27, seal)
    m.box(("AnchorGlow_0",), -1, 0, -5, -5, 25, 26, glow)
    m.shade_bottoms()
    m.write(name)


# The law seal: a stone tablet with a lit seal (the object of GDD 15.9 that suspends a law). 3.6 m.
def law_seal():
    m = Model()
    post = ("Anchor_0",)
    m.box(post, -6, 5, -4, 3, 0, 2, ["silver_dark", "ink"])
    m.box(post, -5, 4, -2, 1, 3, 34, ["silver", "silver_dark"])
    m.carve([post], lambda x, y, z: z <= 30 or abs(x + 0.5) <= 5.0 - (z - 30) * 1.2)
    for z in range(8, 28, 3):
        m.box(post, -3, 2, -3, -3, z, z, "ink_light")
    m.box(("AnchorGlow_0",), -2, 1, -3, -3, 29, 32, "ink_glow")
    m.shade_bottoms()
    m.write("LawSeal")


# Aspect of Ordis: Nameless Judgment (GUARDIANENEMY_90006): enormous scales assembled from masks and documents. 17 m,
# a static body. Heavy since 2026-11-08 (owner: "the model looks very thin"): a stepped plinth, a pillar 1.6 m thick, a
# beam a metre deep, broad pans. Weak point: the great mask at the pivot of the beam.
def ordis():
    m = Model()
    body = ("Body_0",)
    glow = ("BodyGlow_0",)
    # A stepped plinth of ink stone.
    m.box(body, -20, 19, -20, 19, 0, 6, ["ink", "ink_blue", "ink"])
    m.box(body, -15, 14, -15, 14, 7, 12, ["ink_blue", "ink_light"])
    m.box(body, -11, 10, -11, 10, 13, 18, ["silver_dark", "ink_blue"])
    # The pillar: thick, banded with gold, covered with documents and the masks of the judged.
    m.box(body, -8, 7, -8, 7, 19, 132, ["silver", "silver_dark", "silver"])
    for z0 in (34, 70, 106):
        m.box(body, -9, 8, -9, 8, z0, z0 + 3, ["gold", "gold_dark"])
    for (x0, z0) in ((-6, 44), (2, 52), (-5, 80), (1, 88), (-6, 116)):
        page_stack(m, body, x0, x0 + 4, -9, -9, z0, z0 + 8)
    for z in (24, 58, 94):
        mask_face(m, body, glow, -4, 3, -10, z, z + 9, eyes="mnemora_glow")
        m.box(body, 9, 9, -3, 2, z + 1, z + 8, ["mask", "mask_shade"])
        m.box(body, -10, -10, -3, 2, z + 1, z + 8, ["mask", "mask_shade"])
    m.box(body, -11, 10, -11, 10, 128, 136, ["gold", "gold_dark", "silver"])     # the collar under the beam
    # The beam: 13 m long and a metre deep, heavy caps at its ends.
    m.box(body, -64, 63, -5, 4, 137, 146, ["gold", "gold_dark", "silver"])
    for x0 in (-67, 58):
        m.box(body, x0, x0 + 8, -6, 5, 134, 149, ["gold_dark", "gold"])
    # Cords and pans heaped with documents and masks.
    for cx in (-58, 57):
        for y in (-6, 5):
            m.box(body, cx - 1, cx, y, y, 100, 136, ["silver_dark", "gold_dark"])
        m.box(body, cx - 12, cx + 11, -12, 11, 92, 95, ["gold", "gold_dark"])
        m.carve([body], lambda x, y, z, cx=cx: not (92 <= z <= 95 and abs(x - cx + 0.5) <= 12.5) or (x - cx + 0.5) ** 2 + (y + 0.5) ** 2 <= 12.5 ** 2)
        page_stack(m, body, cx - 9, cx + 8, -9, 8, 96, 102)
        m.carve([body], lambda x, y, z, cx=cx: not (96 <= z <= 102 and abs(x - cx + 0.5) <= 9.5 and abs(y + 0.5) <= 9.5)
                or (x - cx + 0.5) ** 2 + (y + 0.5) ** 2 <= (9.5 - (z - 96) * 0.9) ** 2)
        for (dx, dz) in ((-5, 101), (3, 102)):
            m.box(body, cx + dx, cx + dx + 2, -10, -10, dz - 1, dz + 2, ["mask", "mask_shade"])
    # The great mask at the pivot, set on a silver block.
    m.box(body, -9, 8, -12, -6, 148, 164, ["silver", "mask_shade"])
    mask_face(m, body, glow, -10, 9, -13, 147, 165, eyes="mnemora_glow")
    m.box(body, -6, 5, -6, 5, 165, 170, ["gold", "gold_dark"])                     # its crown
    m.shade_bottoms()
    m.write("Ordis")


def ordis_beacon():
    """
    Landmark pillar of the Aspect of Ordis (GDD 15.12: visible from afar): a silver socket and a pale glowing column,
    10 m tall like Tarvel's; the game stretches it upward. The Handle at the bottom puts the model origin on the ground.
    """
    m = Model()
    m.box(("Handle_0",), -1, 0, -1, 0, 0, 0, "silver_dark")
    m.box(("Socket_0",), -5, 4, -5, 4, 1, 2, ["silver", "silver_dark"])
    m.box(("BeaconGlow_0",), -3, 2, -3, 2, 3, 99, ["mnemora_glow", "mnemora_glow", "ink_glow"])
    m.write("OrdisBeacon")


# ---------------------------------------------------------------------------------------------
# Aspect of Lumar: Lens Without a Centre (GUARDIANENEMY_90003): an enormous living glass eye on a cracked glass ring.
# Its iris is a ring with no centre (the pupil wanders: the game lights it where it stands). 10.8 m.
# ---------------------------------------------------------------------------------------------

def lens_eye():
    m = Model()
    body = ("Body_0",)
    # The glass ring it rests on.
    m.box(body, -14, 13, -14, 13, 0, 2, ["glass_pale", "silicon_light"])
    m.carve([body], lambda x, y, z: z > 2 or (x + 0.5) ** 2 + (y + 0.5) ** 2 <= 14 ** 2)
    cz = 60
    radius = 47
    for z in range(cz - radius, cz + radius + 1):
        for y in range(-radius, radius + 1):
            for x in range(-radius, radius + 1):
                d = (x + 0.5) ** 2 + (y + 0.5) ** 2 + (z - cz + 0.5) ** 2
                if (radius - 2.2) ** 2 <= d <= radius ** 2:
                    vein = (x * 7 + z * 3 + y) % 23 == 0
                    m.put(body, x, y, z, "lens_vein" if vein else ("lens_white" if z > cz - 10 else "lens_shade"))
    # The iris on the front (-Y): a glowing ring with nothing in its middle.
    for z in range(cz - 22, cz + 23):
        for x in range(-22, 23):
            r = ((x + 0.5) ** 2 + (z - cz + 0.5) ** 2) ** 0.5
            if r <= 22:
                y = -int(((radius - 0.5) ** 2 - min(r, radius - 1) ** 2) ** 0.5)
                if 13 <= r <= 22:
                    m.put(("IrisGlow_0",), x, y - 1, z, "cyan_glow" if (int(r) + (x + z) // 4) % 3 else "mirage_glow")
                elif r < 13:
                    m.put(body, x, y, z, "obsidian")
    # Glass shards hanging round it.
    for index, (x, y, z) in enumerate(((-52, -10, 80), (50, -14, 90), (-46, 12, 30), (54, 8, 40), (0, -20, 112))):
        m.box(("ShardGlow_0",) if index % 2 else body, x - 2, x + 1, y - 1, y, z - 4, z + 3, ["glass_pale", "prism_white"])
    m.write("LensEye")


def lens_beacon():
    """The landmark of the Lens: a cyan column of light 10 m tall on a glass socket (stretched upward by the game)."""
    m = Model()
    m.box(("Handle_0",), -1, 0, -1, 0, 0, 0, "silicon_dark")
    m.box(("Socket_0",), -5, 4, -5, 4, 1, 2, ["glass_pale", "silicon_light"])
    m.box(("BeaconGlow_0",), -3, 2, -3, 2, 3, 99, ["cyan_glow", "cyan_glow", "mirage_glow"])
    m.write("LensBeacon")


# ---------------------------------------------------------------------------------------------
# Entropy Engine (Nar-Kael, DIMENSION_20010): machines of a broken law.
# ---------------------------------------------------------------------------------------------

# Piston of Lawlessness (COMMONENEMY_50034, frontal pressure): a short heavy mechanism with a piston for a right arm.
# 5 m. Weak point: the red pressure valve on its chest.
def piston_of_lawlessness():
    m = Model()
    hull = ["machine", "machine", "machine_dark", "machine_light"]
    legs(m, 3, 7, (-5, 2, 0, 3), (-3, 1, 4, 12), (-4, 2, 13, 20), "machine_dark", hull, hull)
    m.box(PELVIS, -9, 8, -5, 4, 18, 24, hull)
    m.box(ABS, -9, 8, -5, 4, 25, 30, hull)
    m.box(CHEST, -11, 10, -6, 5, 31, 44, hull)
    m.band(36, 36, ["rift_red", "machine_dark"], only={CHEST})
    m.box((BODY, "ChestGlow_0"), -2, 1, -7, -7, 38, 41, "rift_red")
    m.box(NECK, -1, 0, -1, 0, 45, 45, "machine_dark")
    m.box(HEAD, -3, 2, -4, 2, 46, 50, "machine_dark")
    m.box((BODY, "HeadGlow_0"), -2, 1, -5, -5, 48, 48, "glitch_magenta")
    arms(m, (12, 16, -3, 2, 36, 41), (17, 21, -3, 2, 36, 41), (22, 24, -3, 2, 36, 41), hull, "machine_dark")
    # The piston: a huge cylinder block on the right forearm with a ram.
    m.box(arm("R", "Forearm"), -26, -16, -6, 5, 33, 44, ["machine", "machine_dark"])
    m.box(arm("R", "Hand"), -34, -27, -4, 3, 35, 42, ["machine_light", "machine"])
    m.box(arm("R", "HandGlow"), -35, -35, -2, 1, 37, 40, "rift_red")
    m.shade_bottoms()
    m.write("PistonOfLawlessness")


# Glitch Archer (COMMONENEMY_50035, ranged pressure): a broken archer silhouette, its body cut into slices that sit a
# little off each other, a bow of light. 7 m. Weak point: the cyan core between its shoulders.
def glitch_archer():
    m = Model()
    body = ["void_light", "void", "void_light"]
    legs(m, 1, 3, (-3, 1, 0, 1), (-1, 1, 2, 24), (-2, 1, 25, 35), "void", body, body)
    for index, z0 in enumerate(range(36, 58, 4)):
        shift = (0, 1, -1, 1, 0, -1)[index]
        part = PELVIS if z0 < 40 else ABS if z0 < 46 else CHEST
        m.box(part, -5 + shift, 4 + shift, -2, 2, z0, z0 + 3, body)
        m.box((BODY, "ChestGlow_0"), 5 + shift, 5 + shift, -2, 2, z0, z0, "glitch_magenta")
        m.box((BODY, "ChestGlow_0"), -6 + shift, -6 + shift, -2, 2, z0 + 2, z0 + 2, "glitch_cyan")
    m.box((BODY, "ChestGlow_0"), -1, 0, -3, -3, 52, 54, "glitch_cyan")
    m.box(NECK, -1, 0, -1, 0, 60, 61, "void")
    m.box(HEAD, -2, 1, -3, 1, 62, 68, body)
    m.box(HEAD, -3, 0, -3, 1, 66, 68, "void")                                     # the head slipped aside
    m.box((BODY, "HeadGlow_0"), -1, 0, -4, -4, 65, 65, "glitch_magenta")
    arms(m, (6, 12, -1, 1, 53, 55), (13, 19, -1, 1, 53, 55), (20, 22, -2, 1, 52, 56), body, "void_light")
    # A bow of light in the left hand.
    for z in range(40, 71):
        x = 23 + int(round(3 * (1 - ((z - 55) / 15.0) ** 2)))
        m.put(arm("L", "HandGlow"), x, 0, z, "glitch_cyan")
    m.box(arm("L", "HandGlow"), 23, 23, 0, 0, 40, 70, "glitch_magenta")
    m.shade_bottoms()
    m.write("GlitchArcher")


# Recursive Bit (COMMONENEMY_50036, support): a small cubic parasite on four short legs, a core that copies itself.
# 2.6 m. Weak point: the core on its front.
def recursive_bit():
    m = Model()
    legs(m, 3, 4, (-3, 2, 0, 1), (-2, 1, 2, 5), (-2, 1, 6, 8), "void", "machine_dark", "machine_dark")
    m.box(PELVIS, -7, 6, -6, 5, 8, 12, ["void", "void_light"])
    m.box(ABS, -7, 6, -6, 5, 13, 16, ["void", "void_light"])
    m.box(CHEST, -7, 6, -6, 5, 17, 22, ["void", "void_light"])
    for x0, z0 in ((-7, 8), (4, 8), (-7, 19), (4, 19)):
        m.box(CHEST if z0 > 16 else PELVIS, x0, x0 + 2, -6, -6, z0, z0 + 2, "rift_violet")
    m.box((BODY, "ChestGlow_0"), -2, 1, -7, -7, 13, 17, "glitch_cyan")
    m.box(NECK, -1, 0, -1, 0, 23, 23, "void")
    m.box(HEAD, -3, 2, -3, 2, 24, 26, ["void_light", "rift_violet"])
    arms(m, (8, 9, -1, 0, 15, 16), (10, 11, -1, 0, 15, 16), (12, 12, -1, 0, 15, 16), "machine_dark", "rift_violet")
    m.shade_bottoms()
    m.write("RecursiveBit")


# Error Leech (COMMONENEMY_50037, status threat): a flat black-and-violet leech hanging low over the floor, a mouth of
# glitch light. 1.8 m high, 6 m long. Weak point: the mouth.
def error_leech():
    m = Model()
    legs(m, 1, 1, (-1, 0, 6, 7), (0, 0, 8, 9), (-1, 0, 10, 11), "void", "void", "void")
    m.box(PELVIS, -4, 3, -2, 12, 9, 13, ["void", "void_light"])                 # the long flat body trails behind
    m.box(ABS, -4, 3, -4, 1, 10, 14, ["void", "rift_violet"])
    m.box(CHEST, -5, 4, -8, -3, 10, 15, ["void", "void_light"])
    for y in range(-6, 13, 3):
        m.box(PELVIS if y > 1 else CHEST, -5, 4, y, y, 13, 13, "rift_violet")
    m.box(NECK, -1, 0, -9, -9, 12, 13, "void")
    m.box(HEAD, -4, 3, -13, -10, 10, 16, ["void", "void_light"])
    m.box((BODY, "HeadGlow_0"), -3, 2, -14, -14, 11, 14, "glitch_magenta")
    m.box((BODY, "HeadGlow_0"), -1, 0, -14, -14, 12, 13, "glitch_cyan")
    arms(m, (6, 8, -6, -6, 12, 13), (9, 11, -6, -6, 12, 13), (12, 13, -6, -6, 12, 13), "void_light", "rift_violet")
    m.shade_bottoms()
    m.write("ErrorLeech")


# Rulebreaker's Gear (ELITEENEMY_60017, space control): a large gear-knight; a great toothed gear stands upright on its
# back and turns the rules of the area. 9 m. Weak point: the hub of the gear (seen from behind and over the shoulders).
def rulebreakers_gear():
    m = Model()
    plate = ["machine", "machine_light", "machine_dark"]
    legs(m, 3, 8, (-6, 3, 0, 4), (-4, 2, 5, 30), (-4, 3, 31, 42), "machine_dark", plate, plate)
    m.box(PELVIS, -10, 9, -5, 4, 40, 48, plate)
    m.box(ABS, -9, 8, -4, 4, 49, 56, plate)
    m.box(CHEST, -12, 11, -6, 5, 57, 74, plate)
    m.band(64, 65, ["gold", "gold_dark"], only={CHEST})
    m.box(NECK, -2, 1, -2, 1, 75, 77, "machine_dark")
    m.box(HEAD, -4, 3, -5, 3, 78, 88, plate)
    m.box((BODY, "HeadGlow_0"), -3, 2, -6, -6, 82, 83, "rift_red")
    arms(m, (13, 20, -3, 2, 68, 73), (21, 28, -3, 2, 68, 73), (29, 33, -4, 3, 67, 74), plate, "machine_dark")
    # The great gear on the back: a ring with teeth, spokes and a glowing hub.
    import math as _math
    for z in range(36, 106):
        for x in range(-34, 35):
            r = ((x + 0.5) ** 2 + (z - 70.5) ** 2) ** 0.5
            a = _math.atan2(z - 70.5, x + 0.5)
            tooth = _math.cos(a * 16) > 0.3
            if 26 <= r <= 30 or (30 < r <= 33 and tooth) or (r < 26 and (abs(x + 0.5) < 1.5 or abs(z - 70.5) < 1.5)):
                m.put(CHEST, x, 8, z, "gold" if r > 27 else "gold_dark")
                m.put(CHEST, x, 9, z, "gold_dark")
            if r <= 4:
                m.put((BODY, "ChestGlow_0"), x, 10, z, "rift_violet")
    m.shade_bottoms()
    m.write("RulebreakersGear")


# Paradox Engineer (ELITEENEMY_60018, support): a slender figure with tools sticking out in every direction, a green
# repair emitter in its right hand. 8 m. Weak point: the emitter lens on its chest.
def paradox_engineer():
    m = Model()
    suit = ["machine_dark", "machine", "void_light"]
    legs(m, 1, 3, (-3, 1, 0, 1), (-1, 1, 2, 30), (-2, 1, 31, 42), "void", suit, suit)
    m.box(PELVIS, -4, 3, -2, 2, 42, 46, suit)
    m.box(ABS, -3, 2, -2, 2, 47, 53, suit)
    m.box(CHEST, -5, 4, -3, 3, 54, 66, suit)
    m.box((BODY, "ChestGlow_0"), -1, 0, -4, -4, 59, 61, "repair_glow")
    m.box(NECK, -1, 0, -1, 0, 67, 69, "void")
    m.box(HEAD, -2, 1, -3, 2, 70, 78, suit)
    m.box((BODY, "HeadGlow_0"), -2, 1, -4, -4, 74, 74, "repair_glow")
    # Tools in every direction: rods, a wrench, a drill.
    for (x0, x1, y0, y1, z0, z1, part) in ((4, 14, 3, 3, 60, 60, CHEST), (-15, -5, -3, -3, 63, 63, CHEST), (-1, 0, 4, 12, 64, 65, CHEST),
                                           (0, 0, -1, 0, 79, 86, HEAD), (3, 9, 2, 2, 50, 50, ABS), (-10, -4, -2, -2, 44, 44, PELVIS)):
        m.box(part, x0, x1, y0, y1, z0, z1, ["machine_light", "gold_dark"])
    m.box(CHEST, 13, 15, 2, 4, 59, 61, "gold")
    arms(m, (6, 12, -1, 1, 62, 64), (13, 19, -1, 1, 62, 64), (20, 22, -2, 1, 61, 65), suit, "machine_light")
    m.box(arm("R", "HandGlow"), -25, -23, -2, 1, 61, 65, "repair_glow")
    m.shade_bottoms()
    m.write("ParadoxEngineer")


# Inverted Mechanic (MINIBOSSENEMY_70009): a mechanic in a work apron with two huge wrench-arms; the game stands it
# upside down relative to the arena. 10.5 m. Weak point: the glowing gauge on its chest.
def inverted_mechanic():
    m = Model()
    overall = ["machine", "machine_dark", "rust"]
    legs(m, 3, 7, (-5, 3, 0, 3), (-3, 2, 4, 34), (-3, 3, 35, 48), "machine_dark", overall, overall)
    m.box(PELVIS, -10, 9, -5, 5, 46, 54, overall)
    m.box(ABS, -9, 8, -5, 5, 55, 62, overall)
    m.box(CHEST, -12, 11, -6, 5, 63, 82, overall)
    m.box(CHEST, -8, 7, -7, -7, 54, 80, ["leather", "leather_dark"])            # the apron
    m.box((BODY, "ChestGlow_0"), -2, 1, -8, -8, 72, 75, "glitch_cyan")
    m.box(NECK, -2, 1, -2, 1, 83, 85, "machine_dark")
    m.box(HEAD, -5, 4, -5, 4, 86, 98, ["machine_light", "machine"])
    m.box(HEAD, -7, 6, -6, 6, 98, 101, ["rust", "rust_dark"])                     # a flat work cap
    m.box((BODY, "HeadGlow_0"), -3, 2, -6, -6, 91, 92, "rift_red")
    arms(m, (13, 22, -3, 2, 76, 81), (23, 32, -3, 2, 76, 81), (33, 37, -4, 3, 75, 82), overall, "machine_dark")
    for side, sign in (("L", 1), ("R", -1)):
        x0, x1 = sorted((sign * 36, sign * 50))
        m.box(arm(side, "Hand"), x0, x1, -2, 1, 77, 80, ["machine_light", "machine"])
        jaw0, jaw1 = sorted((sign * 48, sign * 54))
        m.box(arm(side, "Hand"), jaw0, jaw1, -3, 2, 73, 84, ["machine_light", "machine"])
        m.box(arm(side, "Hand"), jaw0, jaw1, -3, 2, 77, 80, "void")
    m.shade_bottoms()
    m.write("InvertedMechanic")


# Entropy Engine Core (BOSSENEMY_80009): an enormous engine with several hearts - a block of pistons and pipes around
# three glowing heart chambers, a rift light on top. 14 m. Weak point: the chamber in the middle of its front.
def entropy_core():
    m = Model()
    body = ("Body_0",)
    m.box(body, -30, 29, -22, 21, 0, 8, ["machine_dark", "void_light"])           # the foundation
    m.box(body, -24, 23, -18, 17, 9, 110, ["machine", "machine_dark", "machine"])
    m.carve([body], lambda x, y, z: z < 9 or abs(x + 0.5) + abs(y + 0.5) * 0.4 < 30 - max(0, z - 80) * 0.35)
    for x in (-27, 26):
        m.box(body, x - 2, x + 2, -14, 13, 9, 96, ["machine_light", "machine"])   # pistons on the flanks
        m.box(body, x - 3, x + 3, -15, 14, 96, 100, "gold_dark")
    for z in (30, 60, 90):
        m.box(body, -25, 24, -19, -19, z, z + 1, ["gold", "gold_dark"])
    # Three heart chambers on the front: red, amber, violet.
    for (cx, cz, glow) in ((-12, 42, "heart_red"), (12, 42, "heart_amber"), (0, 72, "heart_violet")):
        for z in range(cz - 8, cz + 8):
            for x in range(cx - 8, cx + 8):
                u = (x + 0.5 - cx) / 7.0
                v = (cz - (z + 0.5)) / 7.0 * 1.05
                if (u * u + v * v - 1) ** 3 - u * u * v ** 3 <= 0:
                    m.put(("CoreGlow_0",), x, -20, z, glow)
                    m.put(body, x, -19, z, "void")
    m.box(("CoreGlow_0",), -3, 2, -3, 2, 111, 118, ["rift_red", "rift_violet"])
    m.shade_bottoms()
    m.write("EntropyCore")


def engine_heart(index, glow):
    """A heart of the Core torn out onto a stand (Law of Cause): its colour and the number of pips tell its order. 3.4 m."""
    m = Model()
    post = ("Anchor_0",)
    m.box(post, -6, 5, -6, 5, 0, 2, ["machine_dark", "void_light"])
    m.box(post, -1, 0, -1, 0, 3, 10, "machine")
    for z in range(11, 33):
        for x in range(-11, 11):
            u = (x + 0.5) / 10.0
            v = (22 - (z + 0.5)) / 10.0 * 1.05
            if (u * u + v * v - 1) ** 3 - u * u * v ** 3 <= 0:
                m.put(("AnchorGlow_0",), x, 0, z, glow)
                m.put(post, x, 1, z, "void")
    for pip in range(index):
        x = -2 * (index - 1) + pip * 4
        m.box(post, x - 1, x, -2, -1, 33, 34, "lens_white")
    m.write("EngineHeart%d" % index)


def repair_pylon():
    """A repair pylon of the Inverted Mechanic: a mast with a green emitter. 3.6 m."""
    m = Model()
    post = ("Anchor_0",)
    m.box(post, -5, 4, -5, 4, 0, 2, ["machine_dark", "void_light"])
    m.box(post, -2, 1, -2, 1, 3, 30, ["machine", "machine_light"])
    for z in (10, 20):
        m.box(post, -4, 3, -4, 3, z, z + 1, "gold_dark")
    m.box(("AnchorGlow_0",), -3, 2, -3, 2, 31, 35, "repair_glow")
    m.write("RepairPylon")


def law_form(index):
    """The Law That Never Existed: an empty silhouette with geometry breaking around it, one of three forms. 12 m."""
    m = Model()
    body = ("Body_0",)
    edge = ["void_light", "rift_violet"]
    if index == 1:
        # An empty human outline: only the edges of a tall figure.
        def figure(x, y, z):
            if z < 4:
                return abs(x) <= 10 and abs(y) <= 10
            head = (x + 0.5) ** 2 + (z - 104.5) ** 2 <= 9 ** 2 and abs(y) <= 3
            torso = abs(x + 0.5) <= 14 - max(0, 60 - z) * 0.12 and 30 <= z <= 92 and abs(y) <= 3
            legs_ = 4 <= z < 30 and (2 <= abs(x + 0.5) <= 9) and abs(y) <= 3
            return head or torso or legs_
        cells = {(x, y, z) for z in range(0, 115) for y in range(-3, 4) for x in range(-16, 17) if figure(x, y, z)}
        for (x, y, z) in cells:
            if any((x + dx, y, z + dz) not in cells for dx, dz in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                m.put(("FormGlow_0",) if (x + z) % 5 == 0 else body, x, y, z, "rift_violet" if (x + z) % 5 == 0 else "void_light")
    elif index == 2:
        # A hollow cube frame standing on a corner.
        for t in range(-30, 31):
            for a, b in ((-30, -30), (-30, 30), (30, -30), (30, 30)):
                for part in ((t, a, b), (a, t, b), (a, b, t)):
                    x, y, z = part
                    if t % 6:
                        m.put(body, x // 2, y // 2, z + 60, "void_light")
                    else:
                        m.put(("FormGlow_0",), x // 2, y // 2, z + 60, "glitch_cyan")
    else:
        # A broken ring standing upright, its pieces drifting apart.
        import math as _math
        for step in range(360):
            if step % 60 > 46:
                continue
            a = _math.radians(step)
            drift = (step // 60) % 2 * 3
            x = int(round(_math.cos(a) * (40 + drift)))
            z = 55 + int(round(_math.sin(a) * (40 + drift)))
            m.box(body, x - 2, x + 1, -2, 1, z - 2, z + 1, edge)
        m.box(("FormGlow_0",), -2, 1, -2, 1, 53, 56, "glitch_magenta")
    # Shards of broken geometry round every form.
    for (x, y, z) in ((-30, 6, 20), (28, -6, 40), (-24, -8, 96), (26, 8, 100), (0, 10, 5)):
        m.box(body, x - 1, x + 1, y - 1, y + 1, z - 1, z + 1, ["rift_red", "void_light", "machine_light"])
    m.write("LawForm%d" % index)


def law_beacon():
    """The landmark of the Law That Never Existed: a red-violet column of light (stretched upward by the game)."""
    m = Model()
    m.box(("Handle_0",), -1, 0, -1, 0, 0, 0, "void")
    m.box(("Socket_0",), -5, 4, -5, 4, 1, 2, ["void_light", "rift_violet"])
    m.box(("BeaconGlow_0",), -3, 2, -3, 2, 3, 99, ["rift_violet", "rift_red", "glitch_magenta"])
    m.write("LawBeacon")


# =============================================================================================
# River of Captured Faces (Mnemora; GDD 15.9: property theft, bridges, elites). A red river under narrow bridges, white
# masks taken from the fallen, wet dark skin, rope and steel. Placeholders.
# =============================================================================================

def mask_face(m, path, glow, x0, x1, y, z0, z1, eyes="river_glow"):
    """A white mask on the plane y (it reads from the front and the back): two glowing eye slits and a dark mouth."""
    m.box(path, x0, x1, y, y, z0, z1, ["mask", "mask", "mask_shade"])
    width, height = x1 - x0 + 1, z1 - z0 + 1
    eye = max(1, width // 6)
    top = z0 + (height * 2) // 3
    for ex in (x0 + width // 4, x1 - width // 4 - eye + 1):
        m.box(glow, ex, ex + eye - 1, y, y, top, top + max(0, height // 8 - 1), eyes)
    mouth = z0 + height // 4
    m.box(path, x0 + width // 3, x1 - width // 3, y, y, mouth, mouth, "river_dark")


# Face Thief (COMMONENEMY_50030, status threat): a slender humanoid with stolen masks hanging from its belt. 6.3 m.
# Weak point: the stolen mask over its face.
def face_thief():
    m = Model()
    coat = ["wet", "wet", "wet_light", "river_dark"]
    skin = ["wet_light", "wet"]
    legs(m, 1, 3, (-3, 1, 0, 1), (-1, 1, 2, 24), (-2, 1, 25, 33), "wet", skin, coat)
    m.box(PELVIS, -5, 4, -2, 2, 31, 35, coat)
    m.box(ABS, -4, 3, -2, 2, 36, 41, coat)
    m.box(CHEST, -5, 4, -3, 2, 42, 51, coat)
    m.band(49, 49, "rope", only={CHEST})
    m.box(NECK, -1, 0, -1, 0, 52, 53, skin)
    m.box(HEAD, -2, 1, -3, 1, 54, 61, skin)
    m.box(HEAD, -3, 2, -2, 2, 60, 63, ["river_dark", "river"])                   # hood
    mask_face(m, HEAD, (BODY, "HeadGlow_0"), -3, 2, -4, 54, 60)
    # Stolen masks on its belt, every one a different face.
    for x, z in ((-5, 30), (-2, 29), (1, 30), (4, 29)):
        m.box(PELVIS, x, x + 1, -3, -3, z, z + 2, ["mask", "mask_shade"])
        m.put(PELVIS, x, -3, z + 2, "river_dark")
    arms(m, (6, 12, -1, 1, 47, 49), (13, 21, -1, 1, 47, 49), (22, 24, -2, 2, 46, 50), coat, skin)
    # Long fingers that take what is not theirs.
    for z in (46, 48, 50):
        m.box(arm("L", "Hand"), 25, 28, -1, -1, z, z, "wet_light")
        m.box(arm("R", "Hand"), -29, -26, -1, -1, z, z, "wet_light")
    m.shade_bottoms()
    m.write("FaceThief")


# Bridge Butcher (COMMONENEMY_50031, frontal pressure): a broad butcher with a hook, a stained apron, a sack hood. 7 m.
# Weak point: the face behind the sack.
def bridge_butcher():
    m = Model()
    apron = ["river", "river_dark", "mask_shade", "river"]
    skin = ["wet", "wet_light"]
    legs(m, 3, 7, (-5, 2, 0, 3), (-3, 2, 4, 20), (-3, 3, 21, 31), "wet", skin, ["rope", "wet"])
    m.box(PELVIS, -9, 8, -5, 5, 28, 36, ["rope", "wet"])
    m.box(PELVIS, -8, 7, -6, -6, 16, 35, apron)                                   # the stained apron
    m.box(ABS, -9, 8, -5, 5, 37, 45, skin)
    m.box(CHEST, -11, 10, -6, 5, 46, 59, skin)
    m.box(CHEST, -8, 7, -7, -7, 40, 58, apron)
    m.box(NECK, -2, 1, -2, 1, 60, 61, skin)
    m.box(HEAD, -4, 3, -4, 3, 62, 70, ["mask_shade", "wet_light"])               # a sack hood
    mask_face(m, HEAD, (BODY, "HeadGlow_0"), -4, 3, -5, 62, 69)
    arms(m, (12, 19, -3, 2, 52, 57), (20, 28, -3, 2, 52, 57), (29, 33, -4, 3, 51, 58), skin, skin)
    # The hook in the right hand: a steel shaft and a hook bent forward.
    m.box(arm("R", "Hand"), -33, -32, -1, 0, 30, 68, ["steel", "rope"])
    m.box(arm("R", "Hand"), -33, -32, -6, -1, 30, 31, "steel")
    m.box(arm("R", "Hand"), -33, -32, -7, -6, 31, 36, "steel")
    m.box(arm("R", "HandGlow"), -33, -32, -7, -7, 37, 37, "river_glow")
    # Masks hung over its shoulders.
    for x in (-10, -6, 5, 9):
        m.box(CHEST, x, x + 1, -7, -7, 52, 54, ["mask", "mask_shade"])
    m.shade_bottoms()
    m.write("BridgeButcher")


# Masked Eel (COMMONENEMY_50032, ranged pressure): a long water silhouette standing up from its coiled tail, a mask for a
# face; it spits masks. 5.6 m. Weak point: the mask.
def masked_eel():
    m = Model()
    scales = ["wet", "wet", "river_dark", "wet_light"]
    # The tail: both legs are one coil under it.
    legs(m, 0, 4, (-6, 4, 0, 3), (-3, 3, 4, 14), (-3, 3, 15, 22), scales, scales, scales)
    m.box(PELVIS, -6, 5, -4, 4, 18, 26, scales)
    m.box(ABS, -5, 4, -3, 3, 27, 34, scales)
    m.box(CHEST, -5, 4, -3, 3, 35, 44, scales)
    m.box(CHEST, -1, 0, 4, 6, 26, 46, "river")                                    # the fin along its back
    m.box(NECK, -2, 1, -2, 2, 45, 46, scales)
    m.box(HEAD, -4, 3, -4, 3, 47, 54, scales)
    mask_face(m, HEAD, (BODY, "HeadGlow_0"), -4, 3, -5, 46, 53)
    m.box(HEAD, -1, 0, 4, 5, 50, 56, "river")                                      # head fin
    # Fins instead of arms.
    arms(m, (6, 9, -1, 1, 38, 40), (10, 13, -1, 1, 38, 40), (14, 16, -2, 2, 37, 41), scales, "river")
    m.shade_bottoms()
    m.write("MaskedEel")


# Sorrowful Ferryman (COMMONENEMY_50033, space control): a stooped boatman with a pole and a lantern. 6 m (the pole 8 m).
# Weak point: the face in the hood, with its glowing tear.
def sorrowful_ferryman():
    m = Model()
    cloak = ["wet", "wet", "river_dark", "wet_light"]
    legs(m, 2, 4, (-3, 1, 0, 1), (-1, 1, 2, 20), (-2, 2, 21, 28), "wet", cloak, cloak)
    m.box(PELVIS, -6, 5, -3, 3, 22, 32, cloak)
    m.box(ABS, -5, 4, -4, 2, 33, 39, cloak)
    # Stooped: the chest and the head lean forward.
    m.box(CHEST, -6, 5, -6, 1, 40, 49, cloak)
    m.box(NECK, -1, 0, -6, -4, 49, 50, cloak)
    m.box(HEAD, -3, 2, -9, -3, 50, 57, ["wet_light", "wet"])
    m.box(HEAD, -4, 3, -9, -2, 55, 59, ["river_dark", "wet"])                     # wide hood
    m.box(HEAD, -2, 1, -10, -10, 51, 55, "wet")                                    # the face in shadow
    m.box((BODY, "HeadGlow_0"), -2, -2, -10, -10, 54, 54, "tear_glow")
    m.box((BODY, "HeadGlow_0"), 1, 1, -10, -10, 54, 54, "tear_glow")
    m.box((BODY, "HeadGlow_0"), 1, 1, -10, -10, 51, 53, "tear_glow")              # a tear
    arms(m, (7, 12, -3, -1, 44, 46), (13, 20, -3, -1, 44, 46), (21, 24, -4, 0, 43, 47), cloak, "wet_light")
    # The pole in the right hand, longer than the boatman; a lantern hangs from its top.
    m.box(arm("R", "Hand"), -24, -23, -3, -2, 4, 80, ["rope", "wet_light", "rope"])
    m.box(arm("R", "Hand"), -26, -21, -3, -2, 74, 75, "rope")
    m.box(arm("R", "HandGlow"), -27, -26, -3, -2, 69, 72, "tear_glow")
    m.shade_bottoms()
    m.write("SorrowfulFerryman")


# Collector of Faces (ELITEENEMY_60015, support + status): a tall figure with a fan of masks on its back; the masks of the
# fallen join the fan. 8.6 m. Weak point: the pale mask in the middle of the fan, on its back.
def collector_of_faces():
    m = Model()
    robe = ["river_dark", "river", "river_dark", "wet"]
    legs(m, 2, 5, (-4, 1, 0, 2), (-2, 1, 3, 28), (-3, 2, 29, 40), "wet", robe, robe)
    m.box(PELVIS, -7, 6, -4, 4, 30, 44, robe)
    m.box(ABS, -6, 5, -3, 3, 45, 52, robe)
    m.box(CHEST, -8, 7, -4, 4, 53, 66, robe)
    m.band(64, 64, ["gold", "gold_dark"], only={CHEST})
    m.box(NECK, -1, 0, -1, 0, 67, 69, "wet_light")
    m.box(HEAD, -3, 2, -3, 2, 70, 79, ["mask_shade", "wet_light"])
    mask_face(m, HEAD, (BODY, "HeadGlow_0"), -3, 2, -4, 70, 77)
    m.box(HEAD, -4, 3, -2, 3, 78, 86, ["gold_dark", "river_dark"])               # a tall crown
    arms(m, (9, 16, -2, 1, 60, 63), (17, 25, -2, 1, 60, 63), (26, 29, -3, 2, 59, 64), robe, "wet_light")
    # The fan of masks on its back: a half ring of faces on a gold frame; the one in the middle glows pale.
    m.box(CHEST, -1, 0, 5, 6, 58, 80, "gold_dark")
    for index in range(9):
        a = math.radians(180.0 * index / 8.0)
        x = int(round(math.cos(a) * 18))
        z = 66 + int(round(math.sin(a) * 16))
        m.box(CHEST, min(0, x), max(0, x), 6, 6, z, z, "gold_dark")
        mask_face(m, CHEST, (BODY, "ChestGlow_0"), x - 2, x + 2, 7, z - 3, z + 3, eyes="tear_glow" if index == 4 else "river_glow")
    m.shade_bottoms()
    m.write("CollectorOfFaces")


# Duelist of the Red River (ELITEENEMY_60016, frontal pressure): a slender duelist with a long blade, a half mask and a
# red heart glowing through its breastplate. 7.6 m. Weak point: the heart.
def duelist_of_the_red_river():
    m = Model()
    coat = ["river", "river", "river_dark", "river_light"]
    skin = ["wet_light", "mask_shade"]
    legs(m, 1, 3, (-4, 1, 0, 1), (-1, 1, 2, 30), (-2, 1, 31, 40), "wet", ["wet", "wet_light"], coat)
    m.box(PELVIS, -5, 4, -3, 3, 32, 42, coat)
    m.box(PELVIS, -5, 4, 2, 4, 14, 41, coat)                                       # long coat tails behind
    m.box(ABS, -3, 2, -2, 2, 43, 49, coat)                                         # a narrow waist
    m.box(CHEST, -6, 5, -4, 3, 50, 62, coat)
    m.box(CHEST, -4, 3, -5, -5, 52, 61, ["river_dark", "wet"])                     # the breastplate
    m.box((BODY, "ChestGlow_0"), -1, 0, -5, -5, 56, 59, "river_glow")              # the red heart (weak point)
    m.box(NECK, -1, 0, -1, 0, 63, 64, skin)
    m.box(HEAD, -2, 1, -3, 1, 65, 73, skin)
    m.box(HEAD, -3, 2, -2, 2, 72, 76, ["river_dark", "river"])                     # a duelist's hat
    m.box(HEAD, -2, 1, -4, -4, 68, 71, "mask")                                     # half mask over the eyes
    arms(m, (7, 13, -1, 1, 57, 59), (14, 21, -1, 1, 57, 59), (22, 24, -2, 2, 56, 60), coat, skin)
    # The long blade in the right hand.
    m.box(arm("R", "Hand"), -27, -25, -2, 1, 56, 60, "gold_dark")                  # guard
    m.box(arm("R", "Hand"), -60, -28, -1, 0, 58, 58, "steel")
    m.box(arm("R", "HandGlow"), -64, -61, -1, 0, 58, 58, "river_glow")
    m.shade_bottoms()
    m.write("DuelistOfTheRedRiver")


# Masked Toll Collector (MINIBOSSENEMY_70008): an enormous bridge guardian with a face on its chest, a toll bowl and a
# gate bar; masks hang from its belt. 12 m. Weak point: the face on its chest.
def toll_collector():
    m = Model()
    stone = ["wet", "wet_light", "river_dark", "wet"]
    legs(m, 5, 12, (-8, 5, 0, 5), (-6, 4, 6, 30), (-6, 5, 31, 46), "wet", stone, stone)
    m.box(PELVIS, -15, 14, -8, 8, 42, 56, stone)
    m.box(ABS, -14, 13, -8, 8, 57, 66, stone)
    m.box(CHEST, -17, 16, -10, 9, 67, 98, stone)
    mask_face(m, CHEST, (BODY, "ChestGlow_0"), -9, 8, -11, 70, 88)                 # the face on its chest
    m.box(NECK, -3, 2, -3, 2, 99, 101, stone)
    m.box(HEAD, -5, 4, -5, 4, 102, 112, ["wet_light", "wet"])                     # a small blind head
    m.box(HEAD, -6, 5, -4, 5, 110, 116, ["river_dark", "gold_dark"])              # toll cap
    arms(m, (18, 28, -4, 3, 86, 94), (29, 40, -4, 3, 86, 94), (41, 47, -5, 4, 85, 95), stone, "wet_light")
    # A toll bowl in the left hand, a gate bar in the right.
    m.box(arm("L", "Hand"), 40, 50, -8, 5, 80, 84, ["gold", "gold_dark"])
    m.box(arm("L", "HandGlow"), 43, 47, -5, 2, 85, 85, "river_glow")
    m.box(arm("R", "Hand"), -46, -43, -2, 1, 40, 118, ["steel", "rope"])
    for x in (-13, -8, 6, 11):
        mask_face(m, PELVIS, (BODY, "PelvisGlow_0"), x - 2, x + 2, -9, 44, 50)
    m.shade_bottoms()
    m.write("TollCollector")


# Reflection of Gark: Borrowed Executioner (BOSSENEMY_80008): an executioner assembled from stolen faces - Gark's hood
# and apron, a great axe, faces sewn all over it. 13 m. Weak point: its own face, deep in the hood.
def borrowed_executioner():
    m = Model()
    hide = ["wet", "river_dark", "wet", "wet_light"]
    legs(m, 4, 9, (-6, 4, 0, 4), (-4, 3, 5, 40), (-4, 4, 41, 58), "wet", hide, hide)
    m.box(PELVIS, -12, 11, -6, 6, 52, 66, hide)
    m.box(PELVIS, -11, 10, -7, -7, 30, 64, ["river", "river_dark"])               # the executioner's apron
    m.box(ABS, -11, 10, -6, 6, 67, 78, hide)
    m.box(CHEST, -14, 13, -7, 6, 79, 104, hide)
    m.box(NECK, -2, 1, -2, 1, 105, 108, hide)
    m.box(HEAD, -6, 5, -6, 5, 109, 121, ["river_dark", "wet"])                    # the hood
    m.box(HEAD, -4, 3, -7, -7, 112, 120, "wet")
    m.box((BODY, "HeadGlow_0"), -3, -2, -7, -7, 117, 118, "river_glow")
    m.box((BODY, "HeadGlow_0"), 1, 2, -7, -7, 117, 118, "river_glow")
    m.box(HEAD, -7, 6, -5, 6, 122, 130, ["river_dark", "river"])                  # its point
    m.carve([HEAD], lambda x, y, z: z < 122 or abs(x + 0.5) <= 7.5 - (z - 122) * 0.8)
    # Stolen faces sewn all over its body.
    for (x, z) in ((-10, 84), (-4, 93), (4, 86), (9, 97), (-7, 72), (5, 71)):
        part = CHEST if z >= 79 else ABS
        mask_face(m, part, (BODY, "ChestGlow_0"), x - 2, x + 2, -8 if z >= 79 else -7, z - 3, z + 3)
    arms(m, (15, 25, -3, 3, 95, 101), (26, 38, -3, 3, 95, 101), (39, 44, -4, 4, 94, 102), hide, "wet_light")
    # The great axe in the right hand.
    m.box(arm("R", "Hand"), -44, -41, -2, 1, 60, 130, ["rope", "wet"])
    m.box(arm("R", "Hand"), -57, -45, -2, 1, 106, 128, ["steel", "steel", "mask_shade"])
    m.carve([arm("R", "Hand")], lambda x, y, z: x >= -44 or -45 - x <= 3 + (z - 106) * 0.45)
    m.box(arm("R", "HandGlow"), -58, -58, -1, 0, 112, 127, "river_glow")
    m.shade_bottoms()
    m.write("BorrowedExecutioner")


# A mask of the Toll Collector (its phase anchor): a white mask on a post of rope and wet wood. 3.4 m.
def toll_mask():
    m = Model()
    post = ("Anchor_0",)
    m.box(post, -5, 4, -5, 4, 0, 2, ["wet", "river_dark"])
    m.box(post, -1, 0, -1, 0, 3, 22, ["rope", "wet"])
    m.box(post, -6, 5, -1, 0, 18, 19, "rope")
    mask_face(m, post, ("AnchorGlow_0",), -5, 4, -2, 20, 33)
    m.write("TollMask")


# Aspect of Ordis: The River That Accuses (GUARDIANENEMY_90008): a column of red water rising from its pool, a great mask
# in it and two arms of water reaching for the accused. 15 m, a static body. Weak point: the mask.
def ordis_river():
    m = Model()
    body = ("Body_0",)
    glow = ("BodyGlow_0",)
    water = ["river", "river_dark", "river_light", "river"]
    for x in range(-26, 26):
        for y in range(-26, 26):
            if (x + 0.5) ** 2 + (y + 0.5) ** 2 <= 26 ** 2:
                for z in range(0, 5):
                    m.put(body, x, y, z, pick(["river_dark", "wet", "river"], x, y, z))
    # The column: a shell of water, wide at the base, swaying as it rises.
    for z in range(5, 152):
        radius = 15.0 - z * 0.04 + 1.6 * math.sin(z * 0.19)
        for x in range(-18, 18):
            for y in range(-18, 18):
                if radius - 2.5 < math.hypot(x + 0.5, y + 0.5) <= radius:
                    m.put(body, x, y, z, pick(water, x, y, z))
    # Streams running down the column in a slow spiral: it flows.
    for z in range(5, 152):
        radius = 15.0 - z * 0.04 + 1.6 * math.sin(z * 0.19)
        for k in range(8):
            a = math.radians(k * 45 + z * 1.5)
            x, y = int(math.floor(math.cos(a) * (radius - 0.5))), int(math.floor(math.sin(a) * (radius - 0.5)))
            if (x, y, z) in m.owner:
                m.put(body, x, y, z, "river_light" if k % 2 else "mask_shade")
    # The accusing face.
    m.box(body, -9, 8, -16, -8, 117, 141, water)
    mask_face(m, body, glow, -11, 10, -17, 116, 142)
    # Arms of water reaching forward, hands open.
    for side in (1, -1):
        for step in range(40):
            t = step / 39.0
            x = side * int(round(13 + t * 22))
            y = int(round(-4 - t * 20))
            z = int(round(100 - t * 40 + math.sin(t * math.pi) * 18))
            m.box(body, x - 3, x + 3, y - 3, y + 3, z - 3, z + 3, water)
        for finger in range(-2, 3):
            fx = side * (35 + finger * 2)
            m.box(body, fx, fx, -26, -24, 56, 62 - abs(finger), ["river_light", "river"])
    m.shade_bottoms()
    m.write("OrdisRiver")


def river_beacon():
    """The landmark of the River That Accuses: a red column of light (stretched upward by the game)."""
    m = Model()
    m.box(("Handle_0",), -1, 0, -1, 0, 0, 0, "river_dark")
    m.box(("Socket_0",), -5, 4, -5, 4, 1, 2, ["river", "river_dark"])
    m.box(("BeaconGlow_0",), -3, 2, -3, 2, 3, 99, ["river_glow", "river_glow", "tear_glow"])
    m.write("RiverBeacon")


# =============================================================================================
# Heart of the Rift (GDD 26.4-26.6): the finale. A dark heart of crystal split between the three worlds - Eydora's green
# veins, Mnemora's blue, Nar-Kael's violet - ringed by the pale gold of the Interworld and rooted in the ground.
# =============================================================================================

def rift_heart():
    m = Model()
    shell = ("Body_0",)
    glow = ("BodyGlow_0",)
    # Roots spreading over the ground and a twisted stem up to the heart's point.
    for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1), (1, 1), (-1, 1), (1, -1), (-1, -1)):
        for step in range(26):
            x = int(round(dx * (6 + step)))
            y = int(round(dy * (6 + step)))
            m.box(shell, x - 1, x + 1, y - 1, y + 1, 0, max(1, 9 - step // 3), ["wet", "heart_shell", "rope"])
    for z in range(0, 54):
        offset = int(round(2.0 * math.sin(z * 0.3)))
        m.box(shell, -4 + offset, 3 + offset, -4, 3, z, z, ["wet", "heart_shell", "rope"])
    # The heart: (u^2 + v^2 - 1)^3 - u^2 v^3 <= 0 with its lobes up, deep in the middle.
    radius, middle = 34.0, 84.0
    for z in range(48, 130):
        for x in range(-42, 42):
            u = (x + 0.5) / radius
            v = (z + 0.5 - middle) / radius
            if (u * u + v * v - 1) ** 3 - u * u * v ** 3 > 0:
                continue
            depth = 16.0 * max(0.25, 1.0 - 0.45 * (u * u + v * v))
            for y in range(-int(depth) - 1, int(depth) + 1):
                if abs(y + 0.5) <= depth:
                    m.put(shell, x, y, z, pick(["heart_shell", "heart_shell", "heart_shell_light"], x, y, z))
    # Veins of the three worlds on its faces: Nar-Kael on its right, Eydora on its left, Mnemora between them.
    for (x, y, z), path in list(m.owner.items()):
        if path != shell or z < 52 or (x + 2 * z) % 9:
            continue
        if (x, y - 1, z) in m.owner and (x, y + 1, z) in m.owner:
            continue
        color = "heart_violet" if x < -9 else "eydora_glow" if x > 8 else "mnemora_glow"
        m.put(glow, x, y, z, color)
    # The Interworld ring around it, studded with light.
    for step in range(0, 360, 2):
        a = math.radians(step)
        x = int(round(math.cos(a) * 44))
        y = int(round(math.sin(a) * 22))
        m.box(shell, x - 1, x, y - 1, y, 86, 87, ["gold", "gold_dark"])
        if step % 30 == 0:
            m.box(glow, x - 1, x, y - 1, y, 88, 88, "interworld_glow")
    # The core in its front (weak point).
    front = -17
    for z in range(74, 87):
        half = 5 - abs(z - 80) // 2
        m.box(glow, -half, half - 1, front, front, z, z, "interworld_glow")
    m.shade_bottoms()
    m.write("RiftHeart")


def heart_root():
    """A root of the Heart (its Eydora phase anchor): a twisted root with a green bud that grows back. 3.4 m."""
    m = Model()
    post = ("Anchor_0",)
    m.box(post, -7, 6, -7, 6, 0, 3, ["wet", "heart_shell"])
    for z in range(4, 30):
        offset = int(round(2.0 * math.sin(z * 0.4)))
        m.box(post, -2 + offset, 1 + offset, -2, 1, z, z, ["rope", "wet"])
    m.box(("AnchorGlow_0",), -3, 2, -3, 2, 30, 34, "eydora_glow")
    m.write("HeartRoot")


def heart_beacon():
    """The landmark of the Heart of the Rift: a column of the three worlds' light (stretched upward by the game)."""
    m = Model()
    m.box(("Handle_0",), -1, 0, -1, 0, 0, 0, "heart_shell")
    m.box(("Socket_0",), -5, 4, -5, 4, 1, 2, ["gold", "gold_dark"])
    m.box(("BeaconGlow_0",), -3, 2, -3, 2, 3, 99, ["interworld_glow", "eydora_glow", "mnemora_glow", "heart_violet"])
    m.write("HeartBeacon")


if __name__ == "__main__":
    # Only some models: EL_MODELS=FaceThief,RiftHeart (function names of this file, comma-separated).
    only = [name.strip() for name in os.environ.get("EL_MODELS", "").split(",") if name.strip()]
    if only:
        for name in only:
            globals()[name]()
        sys.exit(0)
    face_thief()
    bridge_butcher()
    masked_eel()
    sorrowful_ferryman()
    collector_of_faces()
    duelist_of_the_red_river()
    toll_collector()
    borrowed_executioner()
    toll_mask()
    ordis_river()
    river_beacon()
    rift_heart()
    heart_root()
    heart_beacon()
    lens_eye()
    lens_beacon()
    piston_of_lawlessness()
    glitch_archer()
    recursive_bit()
    error_leech()
    rulebreakers_gear()
    paradox_engineer()
    inverted_mechanic()
    entropy_core()
    engine_heart(1, "heart_red")
    engine_heart(2, "heart_amber")
    engine_heart(3, "heart_violet")
    repair_pylon()
    law_form(1)
    law_form(2)
    law_form(3)
    law_beacon()
    frida()
    frida_oriss()
    frida_ashel()
    contract_bailiff()
    ink_scribe()
    page_leech()
    index_hand()
    editor_of_names()
    librarian_of_oaths()
    sealed_witness()
    judge()
    contract()
    contract("FalseContract", seal="ink", glow="ink_glow")
    law_seal()
    ordis()
    ordis_beacon()
    architect()
    saint_parallax()
    prismatic_walker()
    terrace_needlecaster()
    mirror_seed()
    silicon_leaper()
    cartographer()
    obsidian_refractor()
    lumar_heart()
    lumar_beacon()
    amber_node()
    conductor()
    traffic_core()
    chain_zone_post()
    coral_snare()
    amber_bruiser()
    volt_spearman()
    signal_moth()
    street_spark_hound()
    terminal_warden()
    terminal()
    glass_line_sniper()
    anchor_acolyte()
    hook_executioner()
    harpoon_hook()
    tarvel()
    tarvel_beacon()
    talos_varlo()
    talos_hammer()
    chain_warden()
    chain_anchor()
    chain_herald()
    chain_worker()
    forge_overseer()
    furnace_shooter()
    spark_runner()
