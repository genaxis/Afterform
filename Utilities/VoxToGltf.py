"""
Converts Afterform MagicaVoxel models into glTF binary files (.glb) that Unreal imports directly.

  python -I Utilities/VoxToGltf.py            converts every model listed in MODELS below into Content/../Intermediate/VoxelExport

Rules (GDD 5.6):
  - 1 voxel = 10 cm (0.1 m in glTF).
  - Appearance comes from the merged model in the Merge folder (the ground truth of the art bible).
  - The named parts of the Source model (Head_0, Forearm_L_0, Hip_R_0...) decide which bone each voxel follows.
    Heroes therefore become rigid skeletal meshes: every body part moves with one bone, like a jointed figure.
  - Weapons become static meshes with their origin at the handle, so they can be attached to a hand bone.
  - Parts whose name contains "Glow" are emissive: the vertex color alpha is 255 there, 0 elsewhere.

Axes: MagicaVoxel models face -Y with Z up. glTF faces +Z with Y up. Unreal's importer converts glTF to its own axes.
"""

import json
import math
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from VoxReader import read_vox  # noqa: E402
import QubicleFiles as qubicle  # noqa: E402

import ProjectPaths  # noqa: E402
PROJECT = ProjectPaths.PROJECT
ASSET_ROOT = os.path.join(ProjectPaths.ASSETS_SOURCE, "MagicaVoxel")
OUTPUT = os.path.join(PROJECT, "Intermediate", "VoxelExport")

# One voxel in glTF meters.
VOXEL_METERS = 0.1

# Every model the game uses: output name, folder, file base name, kind ("character" or "weapon").
MODELS = [
    ("SK_Hans", r"Characters\Hans\Knight", "CharacterHansKnight", "character"),
    ("SM_Nesk", r"Characters\Hans\Knight", "CharacterHansKnightGreatSwordNask", "weapon"),
    ("SK_Gwil", r"Characters\Gwil\Archer", "CharacterGwilArcher", "character"),
    ("SM_Kasken", r"Characters\Gwil\Archer", "CharacterGwilArcherBowCascade", "weapon"),
    ("SM_KaskenArrow", r"Characters\Gwil\Archer", "CharacterGwilArcherBowCascadeArrow", "weapon"),
    ("SM_Dexo", r"Characters\Gwil\Archer", "CharacterGwilArcherQuiverDexo", "weapon"),
    ("SK_Gark", r"Characters\Gark\Executioner", "CharacterGarkExecutioner", "character"),
    ("SM_Trion", r"Characters\Gark\Executioner", "CharacterGarkExecutionerGreatPoleaxeTrion", "weapon"),
    ("SK_Lancer", r"Characters\Lancer\Spearman", "CharacterLancerSpearman", "character"),
    ("SM_Raito", r"Characters\Lancer\Spearman", "CharacterLancerSpearmanSpearRaito", "weapon"),
    # Lancer's Awakening: the dragon diving along the line (a static model).
    ("SM_LancerDragon", r"Characters\Lancer\Spearman", "CharacterLancerSpearmanDragonLevel1", "weapon"),
    ("SK_Nemo", r"Characters\Nemo\Robot", "CharacterNemoRobot", "character"),
    ("SM_Vex", r"Characters\Nemo\Robot", "CharacterNemoRobotBlasterVex", "weapon"),
    ("SM_Spek", r"Characters\Nemo\Robot", "CharacterNemoRobotSaberSpeck", "weapon"),
    ("SK_Rice", r"Characters\Rice\Akimbo", "CharacterRiceAkimbo", "character"),
    ("SM_Lexon", r"Characters\Rice\Akimbo", "CharacterRiceAkimboPistolLexon", "weapon"),
    ("SM_Deacon", r"Characters\Rice\Akimbo", "CharacterRiceAkimboPistolDeacon", "weapon"),
    ("SM_Cessil", r"Characters\Rice\Akimbo", "CharacterRiceAkimboJetpackCessil", "weapon"),
    ("SK_Spite", r"Characters\Spite\Jester", "CharacterSpiteJester", "character"),
    ("SM_Moka", r"Characters\Spite\Jester", "CharacterSpiteJesterBagMoka", "weapon"),
    ("SM_Kumo", r"Characters\Spite\Jester", "CharacterSpiteJesterGrenadeKumo", "weapon"),
    ("SK_Umas", r"Characters\Umas\Sniper", "CharacterUmasSniper", "character"),
    ("SM_Lefo", r"Characters\Umas\Sniper", "CharacterUmasSniperSniperRifleLefo", "weapon"),
    ("SM_Gibson", r"Characters\Umas\Sniper", "CharacterUmasSniperBagGibson", "weapon"),
    ("SM_Exima", r"Characters\Umas\Sniper", "CharacterUmasSniperDroneExima", "weapon"),
    ("SK_Callisto", r"Characters\Callisto\Prince", "CharacterCallistoPrince", "character"),
    ("SM_Lasta", r"Characters\Callisto\Prince", "CharacterCallistoPrinceHalberdLasta", "weapon"),
    ("SM_Jata", r"Characters\Callisto\Prince", "CharacterCallistoPrinceRapierJata", "weapon"),
    ("SM_Dirp", r"Characters\Callisto\Prince", "CharacterCallistoPrinceShieldDirp", "weapon"),
    ("SM_Morf", r"Characters\Callisto\Prince", "CharacterCallistoPrinceBannerMorf", "weapon"),
    ("SM_Firo", r"Characters\Callisto\Prince", "CharacterCallistoPrinceSphereFiro", "weapon"),
    ("SK_Zart", r"Characters\Zart\Caretaker", "CharacterZartCaretaker", "character"),
    ("SM_Nori", r"Characters\Zart\Caretaker", "CharacterZartCaretakerPoleNori", "weapon"),
    ("SM_Musta", r"Characters\Zart\Caretaker", "CharacterZartCaretakerBackpackMusta", "weapon"),
    ("SM_MustaCarpet", r"Characters\Zart\Caretaker", "CharacterZartCaretakerBackpackMustaCarpet", "weapon"),
    # Okin has one arm, the mechanical arm Toria: no weapon models. Frida is a placeholder (Utilities/MakeEnemyModels.py).
    ("SK_Okin", r"Characters\Okin\Leader", "CharacterOkinLeader", "character"),
    ("SK_Frida", r"Characters\Frida\Priestess", "CharacterFridaPriestess", "character"),
    ("SM_Oriss", r"Characters\Frida\Priestess", "CharacterFridaPriestessCenserOriss", "weapon"),
    ("SM_Ashel", r"Characters\Frida\Priestess", "CharacterFridaPriestessBellAshel", "weapon"),
    # Enemies made by Utilities/MakeEnemyModels.py.
    ("SK_ChainWorker", r"Enemies\ChainWorker", "EnemyChainWorker", "character"),
    ("SK_ForgeOverseer", r"Enemies\ForgeOverseer", "EnemyForgeOverseer", "character"),
    ("SK_FurnaceShooter", r"Enemies\FurnaceShooter", "EnemyFurnaceShooter", "character"),
    ("SK_SparkRunner", r"Enemies\SparkRunner", "EnemySparkRunner", "character"),
    ("SK_ChainHerald", r"Enemies\ChainHerald", "EnemyChainHerald", "character"),
    ("SK_ChainWarden", r"Enemies\ChainWarden", "EnemyChainWarden", "character"),
    ("SM_ChainAnchor", r"Enemies\ChainAnchor", "EnemyChainAnchor", "weapon"),
    ("SK_ContractBailiff", r"Enemies\ContractBailiff", "EnemyContractBailiff", "character"),
    ("SK_InkScribe", r"Enemies\InkScribe", "EnemyInkScribe", "character"),
    ("SK_PageLeech", r"Enemies\PageLeech", "EnemyPageLeech", "character"),
    ("SK_IndexHand", r"Enemies\IndexHand", "EnemyIndexHand", "character"),
    ("SK_EditorOfNames", r"Enemies\EditorOfNames", "EnemyEditorOfNames", "character"),
    ("SK_LibrarianOfOaths", r"Enemies\LibrarianOfOaths", "EnemyLibrarianOfOaths", "character"),
    ("SK_SealedWitness", r"Enemies\SealedWitness", "EnemySealedWitness", "character"),
    ("SK_Judge", r"Enemies\Judge", "EnemyJudge", "character"),
    ("SM_Contract", r"Enemies\Contract", "EnemyContract", "weapon"),
    ("SM_FalseContract", r"Enemies\FalseContract", "EnemyFalseContract", "weapon"),
    ("SM_LawSeal", r"Enemies\LawSeal", "EnemyLawSeal", "weapon"),
    ("SM_Ordis", r"Enemies\Ordis", "EnemyOrdis", "weapon"),
    ("SM_OrdisBeacon", r"Enemies\OrdisBeacon", "EnemyOrdisBeacon", "weapon"),
    ("SM_LensEye", r"Enemies\LensEye", "EnemyLensEye", "weapon"),
    ("SM_LensBeacon", r"Enemies\LensBeacon", "EnemyLensBeacon", "weapon"),
    ("SK_PistonOfLawlessness", r"Enemies\PistonOfLawlessness", "EnemyPistonOfLawlessness", "character"),
    ("SK_GlitchArcher", r"Enemies\GlitchArcher", "EnemyGlitchArcher", "character"),
    ("SK_RecursiveBit", r"Enemies\RecursiveBit", "EnemyRecursiveBit", "character"),
    ("SK_ErrorLeech", r"Enemies\ErrorLeech", "EnemyErrorLeech", "character"),
    ("SK_RulebreakersGear", r"Enemies\RulebreakersGear", "EnemyRulebreakersGear", "character"),
    ("SK_ParadoxEngineer", r"Enemies\ParadoxEngineer", "EnemyParadoxEngineer", "character"),
    ("SK_InvertedMechanic", r"Enemies\InvertedMechanic", "EnemyInvertedMechanic", "character"),
    ("SM_EntropyCore", r"Enemies\EntropyCore", "EnemyEntropyCore", "weapon"),
    ("SM_EngineHeart1", r"Enemies\EngineHeart1", "EnemyEngineHeart1", "weapon"),
    ("SM_EngineHeart2", r"Enemies\EngineHeart2", "EnemyEngineHeart2", "weapon"),
    ("SM_EngineHeart3", r"Enemies\EngineHeart3", "EnemyEngineHeart3", "weapon"),
    ("SM_RepairPylon", r"Enemies\RepairPylon", "EnemyRepairPylon", "weapon"),
    ("SM_LawForm1", r"Enemies\LawForm1", "EnemyLawForm1", "weapon"),
    ("SM_LawForm2", r"Enemies\LawForm2", "EnemyLawForm2", "weapon"),
    ("SM_LawForm3", r"Enemies\LawForm3", "EnemyLawForm3", "weapon"),
    ("SM_LawBeacon", r"Enemies\LawBeacon", "EnemyLawBeacon", "weapon"),
    # River of Captured Faces (2026-11-08).
    ("SK_FaceThief", r"Enemies\FaceThief", "EnemyFaceThief", "character"),
    ("SK_BridgeButcher", r"Enemies\BridgeButcher", "EnemyBridgeButcher", "character"),
    ("SK_MaskedEel", r"Enemies\MaskedEel", "EnemyMaskedEel", "character"),
    ("SK_SorrowfulFerryman", r"Enemies\SorrowfulFerryman", "EnemySorrowfulFerryman", "character"),
    ("SK_CollectorOfFaces", r"Enemies\CollectorOfFaces", "EnemyCollectorOfFaces", "character"),
    ("SK_DuelistOfTheRedRiver", r"Enemies\DuelistOfTheRedRiver", "EnemyDuelistOfTheRedRiver", "character"),
    ("SK_TollCollector", r"Enemies\TollCollector", "EnemyTollCollector", "character"),
    ("SK_BorrowedExecutioner", r"Enemies\BorrowedExecutioner", "EnemyBorrowedExecutioner", "character"),
    ("SM_TollMask", r"Enemies\TollMask", "EnemyTollMask", "weapon"),
    ("SM_OrdisRiver", r"Enemies\OrdisRiver", "EnemyOrdisRiver", "weapon"),
    ("SM_RiverBeacon", r"Enemies\RiverBeacon", "EnemyRiverBeacon", "weapon"),
    # Heart of the Rift (2026-11-08).
    ("SM_RiftHeart", r"Enemies\RiftHeart", "EnemyRiftHeart", "weapon"),
    ("SM_HeartRoot", r"Enemies\HeartRoot", "EnemyHeartRoot", "weapon"),
    ("SM_HeartBeacon", r"Enemies\HeartBeacon", "EnemyHeartBeacon", "weapon"),
    ("SK_TalosVarlo", r"Enemies\TalosVarlo", "EnemyTalosVarlo", "character"),
    ("SM_TalosHammer", r"Enemies\TalosHammer", "EnemyTalosHammer", "weapon"),
    ("SK_Tarvel", r"Enemies\Tarvel", "EnemyTarvel", "character"),
    ("SM_TarvelBeacon", r"Enemies\TarvelBeacon", "EnemyTarvelBeacon", "weapon"),
    ("SK_AnchorAcolyte", r"Enemies\AnchorAcolyte", "EnemyAnchorAcolyte", "character"),
    ("SK_HookExecutioner", r"Enemies\HookExecutioner", "EnemyHookExecutioner", "character"),
    ("SM_HarpoonHook", r"Enemies\HarpoonHook", "EnemyHarpoonHook", "weapon"),
    # Amber Metropolis.
    ("SK_AmberBruiser", r"Enemies\AmberBruiser", "EnemyAmberBruiser", "character"),
    ("SK_VoltSpearman", r"Enemies\VoltSpearman", "EnemyVoltSpearman", "character"),
    ("SK_SignalMoth", r"Enemies\SignalMoth", "EnemySignalMoth", "character"),
    ("SK_StreetSparkHound", r"Enemies\StreetSparkHound", "EnemyStreetSparkHound", "character"),
    ("SK_TerminalWarden", r"Enemies\TerminalWarden", "EnemyTerminalWarden", "character"),
    ("SM_Terminal", r"Enemies\Terminal", "EnemyTerminal", "weapon"),
    ("SK_GlassLineSniper", r"Enemies\GlassLineSniper", "EnemyGlassLineSniper", "character"),
    ("SK_Conductor", r"Enemies\Conductor", "EnemyConductor", "character"),
    ("SM_TrafficCore", r"Enemies\TrafficCore", "EnemyTrafficCore", "weapon"),
    ("SM_LumarHeart", r"Enemies\LumarHeart", "EnemyLumarHeart", "weapon"),
    ("SM_LumarBeacon", r"Enemies\LumarBeacon", "EnemyLumarBeacon", "weapon"),
    ("SM_AmberNode", r"Enemies\AmberNode", "EnemyAmberNode", "weapon"),
    # Silicon Terraces.
    ("SK_PrismaticWalker", r"Enemies\PrismaticWalker", "EnemyPrismaticWalker", "character"),
    ("SK_TerraceNeedlecaster", r"Enemies\TerraceNeedlecaster", "EnemyTerraceNeedlecaster", "character"),
    ("SK_MirrorSeed", r"Enemies\MirrorSeed", "EnemyMirrorSeed", "character"),
    ("SK_SiliconLeaper", r"Enemies\SiliconLeaper", "EnemySiliconLeaper", "character"),
    ("SK_Cartographer", r"Enemies\Cartographer", "EnemyCartographer", "character"),
    ("SK_ObsidianRefractor", r"Enemies\ObsidianRefractor", "EnemyObsidianRefractor", "character"),
    ("SK_Architect", r"Enemies\Architect", "EnemyArchitect", "character"),
    ("SK_SaintParallax", r"Enemies\SaintParallax", "EnemySaintParallax", "character"),
    # Hero ability effects (made by Utilities/MakeEnemyModels.py too).
    ("SM_ChainZonePost", r"Enemies\ChainZonePost", "EnemyChainZonePost", "weapon"),
    ("SM_CoralSnare", r"Enemies\CoralSnare", "EnemyCoralSnare", "weapon"),
]

# Grip point (voxel corner units of the Merge model) of weapons whose Source has no "Handle" part: Spek is held at its
# hilt (the -X end, the blade runs to +X), Vex at the chamber under the barrel.
GRIPS = {
    "SM_Spek": (-16.5, 1.5, 3.5),
    "SM_Vex": (-4.0, 0.5, 4.5),
    "SM_Lefo": (-12.0, 0.0, 4.0),
    "SM_Lasta": (0.0, 1.0, 26.0),
}

# Finger bones, Mannequin order. The thumb is found by its direction, the others by their place from front to back.
FINGER_NAMES = ("thumb", "index", "middle", "ring", "pinky")


def _make_bone_parents():
    """
    Bone hierarchy of every character: bone -> parent, in hierarchy order. One bone per anatomical part of the
    Source model (Unreal Mannequin-like names), plus bones for big clothing. Bones without voxels are skipped.
    """
    parents = {
        "root": None,
        "pelvis": "root",
        "spine_01": "pelvis",
        "spine_02": "spine_01",
        "neck_01": "spine_02",
        "head": "neck_01",
        "crest": "head",
        "cloak": "spine_02",
        "skirt": "pelvis",
    }
    for side in ("l", "r"):
        parents["upperarm_" + side] = "spine_02"
        parents["lowerarm_" + side] = "upperarm_" + side
        parents["hand_" + side] = "lowerarm_" + side
        for finger in FINGER_NAMES:
            parents["%s_01_%s" % (finger, side)] = "hand_" + side
            parents["%s_02_%s" % (finger, side)] = "%s_01_%s" % (finger, side)
        parents["thigh_" + side] = "pelvis"
        parents["calf_" + side] = "thigh_" + side
        parents["foot_" + side] = "calf_" + side
        parents["ball_" + side] = "foot_" + side
        # Callisto's floating hands behind his back (the second and third pair of his Source model).
        for pair in (1, 2):
            parents["float_%s%d" % (side, pair)] = "spine_02"
    return parents


BONE_PARENTS = _make_bone_parents()

# Names of loose cloth parts (no bone of their own): what of them is next to a leg follows the hips instead.
LOOSE_CLOTH = ("mantle", "stola", "cape", "cloth", "robe", "tabard", "apron", "coat")

# Bones of the legs: loose cloth never follows them.
LEG_BONES = {"thigh_l", "thigh_r", "calf_l", "calf_r", "foot_l", "foot_r", "ball_l", "ball_r"}

DIRECTIONS = [(1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0), (0, 0, 1), (0, 0, -1)]


# ---------------------------------------------------------------------------------------------
# Parts -> bones
# ---------------------------------------------------------------------------------------------

def side_of(path):
    """'l' / 'r' from the group names (Arm_L_0, Leg_R_0...). Finger names cannot be trusted: some are mislabeled."""
    for name in path:
        lowered = name.lower()
        for prefix in ("arm_", "leg_", "legguards_"):
            if lowered.startswith(prefix + "l"):
                return "l"
            if lowered.startswith(prefix + "r"):
                return "r"
    return None


def _trailing_number(name):
    """'ProximalPhalange_L_3' -> 3 (the finger index of the Source model)."""
    digits = ""
    for character in reversed(name):
        if character.isdigit():
            digits = character + digits
        elif digits:
            break
    return int(digits) if digits else 0


def core_bone_for_path(path):
    """
    Bone of a part that owns a bone (body parts and big clothing), or None.
    Only these parts decide where joints are and which way bones point.
    A part whose own name says nothing (Nemo's shoulder is a group "Shoulder_L" of "Metal" and "Orb") takes the bone of
    the nearest named group above it.
    """
    names = [name.lower() for name in path]
    for depth in range(len(names), 0, -1):
        bone = _core_bone_for_leaf(path[:depth], names[:depth])
        if bone:
            return bone
    return None


def _core_bone_for_leaf(path, names):
    """Bone of the part named by the last element of path, or None."""
    leaf = names[-1] if names else ""
    side = side_of(path)
    joined = "/".join(names)

    # Big clothing groups get their own bone so they can sway later (cloth, secondary motion).
    if "crest" in joined:
        return "crest"
    if "cloak" in joined:
        return "cloak"
    if "dress" in joined:
        return "skirt"

    if leaf.startswith("head"):
        return "head"
    if leaf.startswith("neck"):
        return "neck_01"
    if leaf.startswith("chest"):
        return "spine_02"
    if leaf.startswith("abs"):
        return "spine_01"
    if leaf.startswith("pelvis"):
        return "pelvis"
    if side and any(name.startswith("arm_") for name in names):
        # Arm_L_1, Arm_R_2...: an extra hand with no arm, floating free: all of it, fingers too, is one rigid bone.
        pair = next((name[-1] for name in names if name.startswith("arm_") and name[-1] in "12"), None)
        if pair:
            return "float_%s%s" % (side, pair)
        # A forearm saved under its arm's name (Callisto's right arm: Arm_R_0 inside Arm_R_0).
        if sum(1 for name in names if name.startswith("arm_")) >= 2:
            return "lowerarm_" + side
        if leaf.startswith("shoulder"):
            return "upperarm_" + side
        if leaf.startswith("forearm"):
            return "lowerarm_" + side
        if leaf.startswith("hand"):
            return "hand_" + side
        if leaf.startswith("proximalphalange"):
            return "finger_%d_01_%s" % (min(_trailing_number(leaf), 4), side)
        if leaf.startswith("distalphalange"):
            return "finger_%d_02_%s" % (min(_trailing_number(leaf), 4), side)
    if side and any(name.startswith("leg_") for name in names):
        if leaf.startswith("hip"):
            return "thigh_" + side
        if leaf.startswith("shin"):
            return "calf_" + side
        if leaf.startswith("forefoot"):
            return "ball_" + side
        if leaf.startswith("foot"):
            return "foot_" + side
    return None


def bone_for_path(path):
    """Bone a part follows: its own bone, the head for masks, None = the nearest bone (armor plates, gems, knives)."""
    core = core_bone_for_path(path)
    if core:
        return core

    joined = "/".join(name.lower() for name in path)
    if "allhead" in joined or "mask" in joined:
        return "head"
    return None


def assign_bones(merged, source):
    """Returns position -> bone for every voxel of the merged model."""
    source_bone = {}
    for position, path in source.part_path.items():
        bone = bone_for_path(path)
        if bone:
            source_bone[position] = bone

    def nearest_body_bone(position, limit=6):
        x, y, z = position
        for radius in range(0, limit + 1):
            best = None
            for dx in range(-radius, radius + 1):
                for dy in range(-radius, radius + 1):
                    for dz in range(-radius, radius + 1):
                        if max(abs(dx), abs(dy), abs(dz)) != radius:
                            continue
                        bone = source_bone.get((x + dx, y + dy, z + dz))
                        if bone:
                            distance = dx * dx + dy * dy + dz * dz
                            if not best or distance < best[0]:
                                best = (distance, bone)
            if best:
                return best[1]
        return "pelvis"

    result = {}
    for position in merged.voxels:
        path = source.part_path.get(position)
        bone = bone_for_path(path) if path else None
        if not bone:
            bone = nearest_body_bone(position)
            # Loose cloth (Gark's mantle and stola, capes, Nemo's cloth): voxels by the legs hang from the hips (the skirt
            # bone), never from a thigh or a shin, or the cloth tears apart as the legs move (owner's remark of 2026-11-07).
            # A belt sits on the pelvis whole.
            joined = "/".join(name.lower() for name in path) if path else ""
            if any(word in joined for word in LOOSE_CLOTH) and bone in LEG_BONES:
                bone = "skirt"
            elif "belt" in joined:
                bone = "pelvis"
        result[position] = bone
    return pair_finger_segments(result)


def pair_finger_segments(bone_of):
    """
    The Source models number proximal and distal phalanges independently, so distal N is not always on finger N.
    Each distal segment is renamed after the proximal segment it touches most, so finger_N_02 always continues finger_N_01.
    """
    for side in ("l", "r"):
        proximal = {f: {p for p, b in bone_of.items() if b == "finger_%d_01_%s" % (f, side)} for f in range(5)}
        distal = {f: {p for p, b in bone_of.items() if b == "finger_%d_02_%s" % (f, side)} for f in range(5)}
        renames = {}
        taken = set()
        for d_index, d_voxels in distal.items():
            best = None
            for p_index, p_voxels in proximal.items():
                if p_index in taken or not p_voxels:
                    continue
                touching = sum(1 for (x, y, z) in d_voxels for (dx, dy, dz) in DIRECTIONS if (x + dx, y + dy, z + dz) in p_voxels)
                if touching and (not best or touching > best[0]):
                    best = (touching, p_index)
            if best:
                taken.add(best[1])
                renames["finger_%d_02_%s" % (d_index, side)] = "finger_%d_02_%s" % (best[1], side)
        bone_of = {p: renames.get(b, b) for p, b in bone_of.items()}

        # Name the fingers: the thumb grows toward the front (-Y), the other four are ordered from front to back.
        fingers = []
        for f in range(5):
            first = [p for p, b in bone_of.items() if b == "finger_%d_01_%s" % (f, side)]
            second = [p for p, b in bone_of.items() if b == "finger_%d_02_%s" % (f, side)]
            if first:
                start = _centroid(first)
                end = _centroid(second) if second else start
                fingers.append((f, -(end[1] - start[1]), -start[1]))
        if not fingers:
            continue
        thumb = max(fingers, key=lambda item: item[1])[0]
        others = [item[0] for item in sorted((item for item in fingers if item[0] != thumb), key=lambda item: -item[2])]
        order = [thumb] + others
        names = {}
        for slot, f in enumerate(order):
            names["finger_%d_01_%s" % (f, side)] = "%s_01_%s" % (FINGER_NAMES[slot], side)
            names["finger_%d_02_%s" % (f, side)] = "%s_02_%s" % (FINGER_NAMES[slot], side)
        bone_of = {p: names.get(b, b) for p, b in bone_of.items()}
    return bone_of


def name_unnamed_parts(source):
    """
    Some Source models have parts without names, only layers (Head, Chest, Arms, Legs). Every such part ("~Arms#40") is
    given the anatomical name a named model would have, from its layer and its place in the T-pose (the model faces -Y,
    so its left is +X): Head layer - neck (lowest) and head; Chest layer - pelvis, abs, chest from the bottom up; Legs -
    hip, shin, then foot (back) and forefoot (front) per side; Arms - shoulder, forearm, hand outward, then the tiny
    finger segments: the two most forward ones are the thumb, the others proximal (inner) and distal (outer).
    """
    from VoxReader import UNNAMED_PREFIX
    parts = {}
    for position, path in source.part_path.items():
        if path and path[-1].startswith(UNNAMED_PREFIX):
            parts.setdefault(path[-1], []).append(position)
    if not parts:
        return

    def layer_of(name):
        return name[len(UNNAMED_PREFIX):].split("#")[0].lower()

    centers = {name: _centroid(voxels) for name, voxels in parts.items()}
    body_x = _centroid([p for name, voxels in parts.items() if layer_of(name) in ("chest", "head") for p in voxels])[0]
    names = {}

    def by_height(layer):
        return sorted((n for n in parts if layer_of(n) == layer), key=lambda n: centers[n][2])

    head = by_height("head")
    for index, name in enumerate(head):
        names[name] = ("AllNeck_0", "Neck_0") if index == 0 and len(head) > 1 else ("AllHead_0", "Head_0")
    chest = by_height("chest")
    body_names = {1: ["Chest_0"], 2: ["Abs_0", "Chest_0"]}.get(len(chest), ["Pelvis_0", "Abs_0"] + ["Chest_0"] * max(1, len(chest) - 2))
    for index, name in enumerate(chest):
        names[name] = ("Body_0", body_names[min(index, len(body_names) - 1)])

    for side, sign in (("L", 1.0), ("R", -1.0)):
        legs = [n for n in parts if layer_of(n) == "legs" and (centers[n][0] - body_x) * sign > 0]
        legs.sort(key=lambda n: -centers[n][2])
        for index, name in enumerate(legs[:2]):
            names[name] = ("Legs_0", "Leg_%s_0" % side, ("Hip_%s_0" if index == 0 else "Shin_%s_0") % side)
        feet = sorted(legs[2:], key=lambda n: centers[n][1])
        for index, name in enumerate(feet):
            names[name] = ("Legs_0", "Leg_%s_0" % side, ("Forefoot_%s_0" if index == 0 and len(feet) > 1 else "Foot_%s_0") % side)

        arms = [n for n in parts if layer_of(n) == "arms" and (centers[n][0] - body_x) * sign > 0]
        big = sorted((n for n in arms if len(parts[n]) > 6), key=lambda n: abs(centers[n][0] - body_x))
        for index, name in enumerate(big):
            leaf = ("Shoulder_%s_0", "Forearm_%s_0", "Hand_%s_0")[min(index, 2)] % side
            names[name] = ("Arms_0", "Arm_%s_0" % side) + (("Wrist_%s_0" % side,) if index >= 2 else ()) + (leaf,)
        fingers = [n for n in arms if len(parts[n]) <= 6]
        if big and fingers:
            hand = centers[big[-1]]
            thumb = sorted(fingers, key=lambda n: centers[n][1])[:2]
            thumb.sort(key=lambda n: abs(centers[n][1] - hand[1]))
            others = [n for n in fingers if n not in thumb]
            others.sort(key=lambda n: abs(centers[n][0] - body_x))
            half = len(others) // 2
            proximal = sorted(others[:half], key=lambda n: centers[n][1])
            distal = sorted(others[half:], key=lambda n: centers[n][1])
            wrist = ("Arms_0", "Arm_%s_0" % side, "Wrist_%s_0" % side)
            for index, name in enumerate(thumb):
                kind = "ProximalPhalange" if index == 0 else "DistalPhalange"
                names[name] = wrist + ("%s_%s_0" % (kind, side),)
            for index, name in enumerate(proximal):
                names[name] = wrist + ("ProximalPhalange_%s_%d" % (side, index + 1),)
            for index, name in enumerate(distal):
                names[name] = wrist + ("DistalPhalange_%s_%d" % (side, index + 1),)

    for position, path in list(source.part_path.items()):
        if path and path[-1] in names:
            source.part_path[position] = path[:-1] + names[path[-1]]
    print("   named %d unnamed parts by their layer and place" % len(names))


def name_lone_arm(source):
    """
    A one-armed hero (Okin) has a single group Arm_0 with no side in its name. It takes the side it stands on in the
    T-pose (the model faces -Y, so its left is +X), and the bones of that arm follow the usual names.
    """
    arm = [p for p, path in source.part_path.items() if path and "Arm_0" in path]
    body = [p for p, path in source.part_path.items() if path and any(n.startswith(("Chest", "Abs", "Pelvis")) for n in path)]
    if not arm or not body:
        return
    name = "Arm_L_0" if _centroid(arm)[0] > _centroid(body)[0] else "Arm_R_0"
    for position, path in list(source.part_path.items()):
        if path and "Arm_0" in path:
            source.part_path[position] = tuple(name if n == "Arm_0" else n for n in path)


def emissive_positions(merged, source):
    """
    Merged voxels painted with a color used by a Glow part of the source model.
    Colors are compared instead of positions because the merged model was edited after merging.
    """
    glow_colors = {source.palette[c][:3] for p, c in source.voxels.items() if any("glow" in name.lower() for name in source.part_path.get(p, ()))}
    other_colors = {source.palette[c][:3] for p, c in source.voxels.items() if not any("glow" in name.lower() for name in source.part_path.get(p, ()))}
    # A color also used by ordinary parts is not a glow color.
    glow_colors -= other_colors
    return {p for p, c in merged.voxels.items() if merged.palette[c][:3] in glow_colors}


def core_voxels(merged, source):
    """position -> bone for merged voxels that belong to anatomical parts (used to place joints)."""
    result = {}
    for position in merged.voxels:
        path = source.part_path.get(position)
        bone = core_bone_for_path(path) if path else None
        if bone:
            result[position] = bone
    return result


# ---------------------------------------------------------------------------------------------
# Joints
# ---------------------------------------------------------------------------------------------

def box(positions):
    xs = [p[0] for p in positions]
    ys = [p[1] for p in positions]
    zs = [p[2] for p in positions]
    return (min(xs), min(ys), min(zs)), (max(xs) + 1, max(ys) + 1, max(zs) + 1)


def _sub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def _cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def _dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def _normalize(a):
    length = math.sqrt(_dot(a, a))
    return (a[0] / length, a[1] / length, a[2] / length) if length > 1e-6 else (0.0, 0.0, 0.0)


def _centroid(positions):
    count = float(len(positions))
    return (sum(p[0] for p in positions) / count + 0.5, sum(p[1] for p in positions) / count + 0.5, sum(p[2] for p in positions) / count + 0.5)


def compute_skeleton(bone_of):
    """
    Joint position and orientation of every bone (MagicaVoxel axes, voxel corner units), from the parts that own bones.

    - A joint sits where the part touches its parent part (the centre of their shared faces), like a real hinge.
      Parts that do not touch their parent fall back to the end of the part closest to the parent's joint.
    - Each bone's X axis points along its part (from the joint toward the part's centre), like Unreal's Mannequin;
      its Z axis leans toward the character's front. Root and pelvis keep the model axes.
    Returns {bone: (joint, (x_axis, y_axis, z_axis))}.
    """
    voxels_of = {}
    for position, bone in bone_of.items():
        voxels_of.setdefault(bone, set()).add(position)

    present = [bone for bone in BONE_PARENTS if bone in voxels_of or bone == "root"]

    def owner_parent(bone):
        parent = BONE_PARENTS[bone]
        while parent and parent not in voxels_of and parent != "root":
            parent = BONE_PARENTS[parent]
        return parent

    pelvis = voxels_of.get("pelvis")
    pelvis_center = _centroid(pelvis) if pelvis else (0.0, 0.0, 0.0)
    joints = {"root": (pelvis_center[0], pelvis_center[1], 0.0)}
    if pelvis:
        joints["pelvis"] = pelvis_center

    for bone in present:
        if bone in joints:
            continue
        parent = owner_parent(bone)
        mine = voxels_of[bone]
        parent_voxels = voxels_of.get(parent, set())

        # Shared faces between the part and its parent part.
        contacts = []
        for position in mine:
            for direction in DIRECTIONS:
                neighbor = (position[0] + direction[0], position[1] + direction[1], position[2] + direction[2])
                if neighbor in parent_voxels:
                    contacts.append((position[0] + 0.5 + direction[0] * 0.5, position[1] + 0.5 + direction[1] * 0.5, position[2] + 0.5 + direction[2] * 0.5))
        if contacts:
            count = float(len(contacts))
            joints[bone] = (sum(c[0] for c in contacts) / count, sum(c[1] for c in contacts) / count, sum(c[2] for c in contacts) / count)
        else:
            # No contact (a gap in the model): use the voxel of the part closest to the parent's joint.
            anchor = joints.get(parent, pelvis_center)
            closest = min(mine, key=lambda p: _dot(_sub((p[0] + 0.5, p[1] + 0.5, p[2] + 0.5), anchor), _sub((p[0] + 0.5, p[1] + 0.5, p[2] + 0.5), anchor)))
            joints[bone] = (closest[0] + 0.5, closest[1] + 0.5, closest[2] + 0.5)

    front = (0.0, -1.0, 0.0)
    up = (0.0, 0.0, 1.0)
    skeleton = {}
    for bone in present:
        joint = joints[bone]
        if bone in ("root", "pelvis"):
            skeleton[bone] = (joint, ((1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, 0.0, 1.0)))
            continue
        x_axis = _normalize(_sub(_centroid(voxels_of[bone]), joint))
        if x_axis == (0.0, 0.0, 0.0):
            x_axis = up
        hint = front if abs(_dot(x_axis, front)) < 0.9 else up
        y_axis = _normalize(_cross(hint, x_axis))
        z_axis = _cross(x_axis, y_axis)
        skeleton[bone] = (joint, (x_axis, y_axis, z_axis))
    return skeleton


# ---------------------------------------------------------------------------------------------
# Mesh building
# ---------------------------------------------------------------------------------------------

def to_gltf(position):
    """MagicaVoxel voxel coordinates -> glTF meters (front -Y becomes +Z, Z up becomes Y up)."""
    x, y, z = position
    return (x * VOXEL_METERS, z * VOXEL_METERS, -y * VOXEL_METERS)


def face_corners(position, direction):
    """Four corners of one voxel face, counter-clockwise seen from outside."""
    x, y, z = position
    dx, dy, dz = direction
    axis = 0 if dx else (1 if dy else 2)
    positive = (dx + dy + dz) > 0
    u = (axis + 1) % 3
    v = (axis + 2) % 3
    base = [x, y, z]
    if positive:
        base[axis] += 1
    corners = []
    for cu, cv in ((0, 0), (1, 0), (1, 1), (0, 1)):
        corner = list(base)
        corner[u] += cu
        corner[v] += cv
        corners.append(tuple(corner))
    # (u, v) order is counter-clockwise when looking against +axis; flip for the negative side.
    if not positive:
        corners.reverse()
    return corners


def bones_after_edit(edited, part_of, bone_of, joint_index):
    """
    The bone of every voxel of a model edited in Qubicle: the bone its matrix is named after (Head -> head). A matrix
    with another name keeps the bone the .vox had at that place, or takes the bone of the nearest voxel that has one.
    """
    result = {}
    loose = []
    for position in edited.voxels:
        bone = part_of(position).lower()
        if bone not in joint_index:
            bone = bone_of.get(position)
        if bone in joint_index:
            result[position] = bone
        else:
            loose.append(position)
    known = list(result.items())
    for position in loose:
        result[position] = min(known, key=lambda item: sum((item[0][i] - position[i]) ** 2 for i in range(3)))[1] if known else "root"
    return result


def build_mesh(model, bone_of, glowing, origin, joint_index):
    """Exposed faces of every voxel. A face between two different bones is kept, so joints never show holes."""
    positions, normals, colors, joints, indices = [], [], [], [], []
    voxels = model.voxels
    for position, color_index in voxels.items():
        bone = bone_of.get(position) if bone_of else None
        # The palette is sRGB. Unreal's glTF importer converts COLOR_0 from sRGB itself (contrary to the glTF spec),
        # so the palette values are written unchanged; converting here would darken every color twice.
        r, g, b, _a = model.palette[color_index]
        color = (r, g, b, 255 if position in glowing else 0)
        for direction in DIRECTIONS:
            neighbor = (position[0] + direction[0], position[1] + direction[1], position[2] + direction[2])
            if neighbor in voxels and (not bone_of or bone_of.get(neighbor) == bone):
                continue
            first = len(positions)
            for corner in face_corners(position, direction):
                local = (corner[0] - origin[0], corner[1] - origin[1], corner[2] - origin[2])
                positions.append(to_gltf(local))
                normals.append(to_gltf(direction))
                colors.append(color)
                joints.append(joint_index.get(bone, 0) if bone_of else 0)
            indices.extend((first, first + 1, first + 2, first, first + 2, first + 3))
    # to_gltf scales normals by the voxel size; normalize them back.
    normals = [(n[0] / VOXEL_METERS, n[1] / VOXEL_METERS, n[2] / VOXEL_METERS) for n in normals]
    return positions, normals, colors, joints, indices


# ---------------------------------------------------------------------------------------------
# glTF writing
# ---------------------------------------------------------------------------------------------

class GltfBuilder:
    def __init__(self):
        self.buffer = bytearray()
        self.views = []
        self.accessors = []

    def add(self, data, component, count, kind, target=None, minmax=None, normalized=False):
        while len(self.buffer) % 4:
            self.buffer.append(0)
        view = {"buffer": 0, "byteOffset": len(self.buffer), "byteLength": len(data)}
        if target:
            view["target"] = target
        self.buffer.extend(data)
        self.views.append(view)
        accessor = {"bufferView": len(self.views) - 1, "componentType": component, "count": count, "type": kind}
        if normalized:
            accessor["normalized"] = True
        if minmax:
            accessor["min"], accessor["max"] = minmax
        self.accessors.append(accessor)
        return len(self.accessors) - 1


FLOAT, UBYTE, UINT = 5126, 5121, 5125
ARRAY_BUFFER, EMENT_BUFFER_AF = 34962, 34963


def _quat_from_axes(x_axis, y_axis, z_axis):
    """Quaternion (x, y, z, w) of the rotation whose matrix columns are the given axes."""
    m00, m10, m20 = x_axis
    m01, m11, m21 = y_axis
    m02, m12, m22 = z_axis
    trace = m00 + m11 + m22
    if trace > 0.0:
        s = math.sqrt(trace + 1.0) * 2.0
        return ((m21 - m12) / s, (m02 - m20) / s, (m10 - m01) / s, 0.25 * s)
    if m00 > m11 and m00 > m22:
        s = math.sqrt(1.0 + m00 - m11 - m22) * 2.0
        return (0.25 * s, (m01 + m10) / s, (m02 + m20) / s, (m21 - m12) / s)
    if m11 > m22:
        s = math.sqrt(1.0 + m11 - m00 - m22) * 2.0
        return ((m01 + m10) / s, 0.25 * s, (m12 + m21) / s, (m02 - m20) / s)
    s = math.sqrt(1.0 + m22 - m00 - m11) * 2.0
    return ((m02 + m20) / s, (m12 + m21) / s, 0.25 * s, (m10 - m01) / s)


def _to_local(parent_axes, vector):
    """Expresses a vector given in model space in the frame whose axes are parent_axes."""
    return tuple(_dot(axis, vector) for axis in parent_axes)


def write_glb(path, mesh, joint_names=None, joint_positions=None, joint_parents=None, joint_axes=None):
    positions, normals, colors, joints, indices = mesh
    builder = GltfBuilder()
    minmax = ([min(p[i] for p in positions) for i in range(3)], [max(p[i] for p in positions) for i in range(3)])
    attributes = {
        "POSITION": builder.add(struct.pack("<" + "f" * len(positions) * 3, *[c for p in positions for c in p]), FLOAT, len(positions), "VEC3", ARRAY_BUFFER, minmax),
        "NORMAL": builder.add(struct.pack("<" + "f" * len(normals) * 3, *[c for n in normals for c in n]), FLOAT, len(normals), "VEC3", ARRAY_BUFFER),
        # Float colors (0..1) are the format every glTF importer reads.
        "COLOR_0": builder.add(struct.pack("<" + "f" * len(colors) * 4, *[c / 255.0 for color in colors for c in color]), FLOAT, len(colors), "VEC4", ARRAY_BUFFER),
    }

    nodes = [{"name": os.path.splitext(os.path.basename(path))[0], "mesh": 0}]
    gltf = {"asset": {"version": "2.0", "generator": "Afterform VoxToGltf"}, "scene": 0}
    if joint_names:
        attributes["JOINTS_0"] = builder.add(bytes(c for j in joints for c in (j, 0, 0, 0)), UBYTE, len(joints), "VEC4", ARRAY_BUFFER)
        attributes["WEIGHTS_0"] = builder.add(struct.pack("<" + "f" * len(joints) * 4, *[w for _ in joints for w in (1.0, 0.0, 0.0, 0.0)]), FLOAT, len(joints), "VEC4", ARRAY_BUFFER)

        # Each joint: translation and rotation relative to its parent; the inverse bind matrix undoes the joint's model transform.
        first_joint = len(nodes)
        inverse_bind = []
        identity = ((1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, 0.0, 1.0))
        for index, name in enumerate(joint_names):
            parent = joint_parents[index]
            position = joint_positions[index]
            axes = joint_axes[index]
            parent_axes = joint_axes[parent] if parent >= 0 else identity
            parent_position = joint_positions[parent] if parent >= 0 else (0.0, 0.0, 0.0)
            local_translation = _to_local(parent_axes, _sub(position, parent_position))
            local_axes = tuple(_to_local(parent_axes, axis) for axis in axes)
            node = {"name": name, "translation": list(local_translation), "rotation": list(_quat_from_axes(*local_axes))}
            children = [first_joint + child for child, p in enumerate(joint_parents) if p == index]
            if children:
                node["children"] = children
            nodes.append(node)

            # Inverse of [R | p] is [R^T | -R^T p] (column-major for glTF).
            x_axis, y_axis, z_axis = axes
            moved = (-_dot(x_axis, position), -_dot(y_axis, position), -_dot(z_axis, position))
            inverse_bind.extend([x_axis[0], y_axis[0], z_axis[0], 0.0,
                                 x_axis[1], y_axis[1], z_axis[1], 0.0,
                                 x_axis[2], y_axis[2], z_axis[2], 0.0,
                                 moved[0], moved[1], moved[2], 1.0])
        bind_accessor = builder.add(struct.pack("<" + "f" * len(inverse_bind), *inverse_bind), FLOAT, len(joint_names), "MAT4")
        gltf["skins"] = [{"joints": list(range(first_joint, first_joint + len(joint_names))), "inverseBindMatrices": bind_accessor, "skeleton": first_joint}]
        nodes[0]["skin"] = 0
        gltf["scenes"] = [{"nodes": [0, first_joint]}]
    else:
        gltf["scenes"] = [{"nodes": [0]}]

    index_accessor = builder.add(struct.pack("<" + "I" * len(indices), *indices), UINT, len(indices), "SCALAR", EMENT_BUFFER_AF)
    gltf["nodes"] = nodes
    gltf["meshes"] = [{"name": nodes[0]["name"], "primitives": [{"attributes": attributes, "indices": index_accessor, "material": 0}]}]
    gltf["materials"] = [{"name": "M_Voxel", "pbrMetallicRoughness": {"baseColorFactor": [1, 1, 1, 1], "metallicFactor": 0.0, "roughnessFactor": 0.9}}]
    gltf["accessors"] = builder.accessors
    gltf["bufferViews"] = builder.views
    gltf["buffers"] = [{"byteLength": len(builder.buffer)}]

    json_bytes = json.dumps(gltf, separators=(",", ":")).encode("utf-8")
    while len(json_bytes) % 4:
        json_bytes += b" "
    while len(builder.buffer) % 4:
        builder.buffer.append(0)
    total = 12 + 8 + len(json_bytes) + 8 + len(builder.buffer)
    with open(path, "wb") as file:
        file.write(struct.pack("<III", 0x46546C67, 2, total))
        file.write(struct.pack("<II", len(json_bytes), 0x4E4F534A))
        file.write(json_bytes)
        file.write(struct.pack("<II", len(builder.buffer), 0x004E4942))
        file.write(builder.buffer)


# ---------------------------------------------------------------------------------------------
# Models
# ---------------------------------------------------------------------------------------------

def convert(name, folder, base, kind):
    # The merged look is "<base>_Merge.vox" (some models are saved as "<base>_Model.vox").
    merged_path = os.path.join(ASSET_ROOT, folder, "Merge", base + "_Merge.vox")
    if not os.path.exists(merged_path):
        merged_path = os.path.join(ASSET_ROOT, folder, "Merge", base + "_Model.vox")
    merged = read_vox(merged_path)
    source = read_vox(os.path.join(ASSET_ROOT, folder, "Source", base + "_Source.vox"))
    if kind == "character":
        name_unnamed_parts(source)
        name_lone_arm(source)
    glowing = emissive_positions(merged, source)
    (x0, y0, z0), (x1, y1, z1) = merged.bounds()
    info = {"name": name, "voxels": len(merged.voxels), "size_voxels": [x1 - x0 + 1, y1 - y0 + 1, z1 - z0 + 1]}

    if kind == "character":
        bone_of = assign_bones(merged, source)
        skeleton = compute_skeleton(bone_of)
        # The model origin is the root joint: between the feet, on the ground.
        origin = skeleton["root"][0]
        names = [bone for bone in BONE_PARENTS if bone in skeleton]

        def parent_index(bone):
            parent = BONE_PARENTS[bone]
            while parent and parent not in skeleton:
                parent = BONE_PARENTS[parent]
            return names.index(parent) if parent else -1

        def axis_to_gltf(axis):
            return (axis[0], axis[2], -axis[1])

        parents = [parent_index(bone) for bone in names]
        positions = [to_gltf(_sub(skeleton[bone][0], origin)) for bone in names]
        axes = [tuple(axis_to_gltf(axis) for axis in skeleton[bone][1]) for bone in names]
        joint_index = {bone: i for i, bone in enumerate(names)}
        # The owner's Qubicle edits (Assets/Source/Qubicle, see Utilities/VoxToFbx.py): the look changes, the joints above
        # stay those of the .vox.
        short = name[3:] if name[:3] in ("SK_", "SM_") else name
        vox_bones = bone_of
        edited, part_of, lit = qubicle.with_edits(short, merged, lambda p: qubicle.part_label(vox_bones.get(p, "root")), glowing)
        if edited is not merged:
            bone_of = bones_after_edit(edited, part_of, vox_bones, joint_index)
            merged, glowing = edited, lit
            info["voxels"] = len(merged.voxels)
            info["edited_in_qubicle"] = [os.path.basename(path) for path in qubicle.edits(short)]
        mesh = build_mesh(merged, bone_of, glowing, origin, joint_index)
        write_glb(os.path.join(OUTPUT, name + ".glb"), mesh, names, positions, parents, axes)
        info["bones"] = {bone: [round(c * 100.0, 1) for c in positions[i]] for i, bone in enumerate(names)}
    else:
        # Weapons: origin at the center of the handle (or the center of the model when there is no handle). Weapons
        # without a handle part have their grip given by hand (GRIPS).
        handle = [p for p, path in source.part_path.items() if any("handle" in n.lower() for n in path) and p in merged.voxels]
        b = box(handle) if handle else box(list(merged.voxels))
        origin = GRIPS.get(name, tuple((b[0][i] + b[1][i]) / 2.0 for i in range(3)))
        mesh = build_mesh(merged, None, glowing, origin, {})
        write_glb(os.path.join(OUTPUT, name + ".glb"), mesh)
        info["origin_voxels"] = origin

    info["triangles"] = len(mesh[4]) // 3
    info["emissive_voxels"] = len(glowing)
    return info


def main():
    os.makedirs(OUTPUT, exist_ok=True)
    # Optional names on the command line convert only those models (python -I Utilities/VoxToGltf.py SK_Lancer SM_Raito).
    wanted = set(sys.argv[1:])
    report = [convert(*model) for model in MODELS if not wanted or model[0] in wanted]
    with open(os.path.join(OUTPUT, "VoxelExport.json"), "w", encoding="utf-8") as file:
        json.dump(report, file, indent=2)
    for info in report:
        print(info["name"], info["size_voxels"], "triangles", info["triangles"], "emissive", info["emissive_voxels"])
        if "bones" in info:
            for bone, position in info["bones"].items():
                print("   ", bone, position)


if __name__ == "__main__":
    main()
