"""
Creates (or recreates) the Afterform prototype content:
  - enemy and hero data assets (numbers from the old DTEL* tables and the GDD), enemy weak points,
  - example Return Tree nodes (RT_HANS_A01, RT_GWIL_A01) as ability sets,
  - Blueprint children of the C++ heroes (Hans, Gwil) and game mode,
  - simple colored materials for the second and third dimension,
  - the test arena map L_TestArena (the Forge of Heavenly Chains) with landmarks, a player start, hero pedestals and enemy
    spawners; its materials come from Utilities/CreateMaterials.py, its light and dressing from Utilities/ForgeLook.py.

Run it from the command line (the editor must be closed):
  UnrealEditor-Cmd.exe Afterform.uproject -run=pythonscript -script="<path>/Utilities/CreateTestContent.py" -unattended -nosplash
or from the editor: Tools -> Execute Python Script.
Running it again overwrites the assets it created.
"""

import math
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ForgeLook  # noqa: E402
import AbyssLook  # noqa: E402
import InterworldLook  # noqa: E402
import ForgeMap  # noqa: E402
import AmberMap  # noqa: E402
import SiliconMap  # noqa: E402
import ArchiveMap  # noqa: E402
import ArchiveRoster  # noqa: E402
import EntropyMap  # noqa: E402
import EntropyRoster  # noqa: E402
import HeartMap  # noqa: E402
import HeartRoster  # noqa: E402
import RiverMap  # noqa: E402
import RiverRoster  # noqa: E402
import CreateGameConfigs  # noqa: E402
import types  # noqa: E402

# GDD 5.6: 1 voxel = 10 cm, heroes are ~5.8 m tall. Distances below are written at human scale and multiplied by S.
S = 3.0

ROOT = "/Game/Afterform"
ART = ROOT + "/Art/Characters"
DATA_ENEMIES = ROOT + "/Data/Enemies"
DATA_HEROES = ROOT + "/Data/Heroes"
DATA_ABILITY_SETS = ROOT + "/Data/AbilitySets"
BLUEPRINTS = ROOT + "/Blueprints"
MATERIALS = ROOT + "/Materials"
MAP_PATH = ROOT + "/Maps/L_TestArena"
AMBER_MAP_PATH = ROOT + "/Maps/L_AmberMetropolis"
SILICON_MAP_PATH = ROOT + "/Maps/L_SiliconTerraces"
INTERWORLD_MAP_PATH = ROOT + "/Maps/L_Interworld"
ABYSS_MAP_PATH = ROOT + "/Maps/L_Abyss"

# Cards of the Circle of Embodiment (GDD 8.1): weapons, style, native dimension, Soul Form feature. From Afterform_GameData, sheet HEROES.
HERO_CARDS = {
    "Hans": ("Nesk", "final front, holding the blow, broken armor", "Forge of Heavenly Chains", "Dead Knight's Weight"),
    "Gwil": ("Kasken, Dexo", "scouting, weak point, final shot through the tide", "Coral Theater", "Spectral Pathfinder"),
    "Gark": ("Trion", "execution, guilt, another's face, a sentence passed on oneself", "River of Captured Faces", "Soul's Judgment"),
    "Lancer": ("Raito", "distance, spear line, holding the edge", "Forge of Heavenly Chains", "Spiritual Standard"),
    "Nemo": ("Vex, Spek", "overload, false target, a machine choosing sacrifice", "Silicon Terraces", "Emergency Cell"),
    "Rice": ("Lexon, Dikon, Sessil", "acrobatics, overheating, running across the electrical grid", "Amber Metropolis", "Spectral Aim"),
    "Spite": ("Moka, Kumo", "a joke against the system, trap, decoy, chaos", "Amber Metropolis", "Jester from the Void"),
    "Umas": ("Gibson, Lefo, Exima", "sniper position, one shot, false perspective", "Silicon Terraces", "Exima Soul"),
    "Callisto": ("Lasta, Morf, Jata, Firo, Dirp", "command, responsibility, a name cut from history", "Archive of the Nameless", "Command from the Void"),
    "Zart": ("Musta, Nori", "stabilizing an anomaly, controlling a hazardous zone, a sealed name", "Archive of the Nameless", "Warden Soul"),
    "Okin": ("Toria", "leadership, mechanical arm, holding a law through authority", "Entropy Engine", "Soul's Voice"),
    "Frida": ("Oriss, Ashel, Vela", "cleansing, accepting another's corruption, a bell in place of a heart", "Necropolis of the Ashen Bell Towers", "Soul's Blessing"),
}

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
asset_library = unreal.EditorAssetLibrary


def log(message):
    unreal.log("[AfterformContent] " + message)


def recreate_asset(name, folder, asset_class, factory):
    """Returns the existing asset with this path (its values get overwritten), or creates a new one."""
    path = folder + "/" + name
    if asset_library.does_asset_exist(path):
        existing = unreal.load_asset(path)
        if existing is not None and isinstance(existing, asset_class):
            return existing
        asset_library.delete_asset(path)
    asset = asset_tools.create_asset(name, folder, asset_class, factory)
    if asset is None:
        raise RuntimeError("Could not create " + path)
    return asset


def make_data_asset(name, folder, data_class):
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", data_class)
    return recreate_asset(name, folder, data_class, factory)


def set_struct(owner, property_name, values):
    """Reads a struct property, changes some fields, writes it back."""
    struct_value = owner.get_editor_property(property_name)
    for key, value in values.items():
        struct_value.set_editor_property(key, value)
    owner.set_editor_property(property_name, struct_value)
    return struct_value


# ---------------------------------------------------------------------------------------------
# Materials
# ---------------------------------------------------------------------------------------------

def make_color_material(name, color):
    base = unreal.load_asset("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")
    factory = unreal.MaterialInstanceConstantFactoryNew()
    material = recreate_asset(name, MATERIALS, unreal.MaterialInstanceConstant, factory)
    material.set_editor_property("parent", base)
    unreal.MaterialEditingLibrary.set_material_instance_vector_parameter_value(material, "Color", color)
    asset_library.save_loaded_asset(material)
    return material


def load_material(name):
    """A material made by Utilities/CreateMaterials.py."""
    material = unreal.load_asset(MATERIALS + "/" + name)
    if material is None:
        raise RuntimeError("Missing material " + name + ": run Utilities/CreateMaterials.py first")
    return material


# ---------------------------------------------------------------------------------------------
# Enemies (GDD 15, old DTELEnemyData: Forge of Heavenly Chains, DIM_102)
# ---------------------------------------------------------------------------------------------

def make_enemy(name, code, display_name, role, attributes, attack, aggro, preferred, color, scale, weak_point):
    enemy = make_data_asset(name, DATA_ENEMIES, unreal.EnemyData_AF)
    enemy.set_editor_property("enemy_code", code)
    enemy.set_editor_property("display_name", display_name)
    enemy.set_editor_property("role", role)
    enemy.set_editor_property("aggro_range", aggro)
    enemy.set_editor_property("preferred_distance", preferred)
    enemy.set_editor_property("body_color", color)
    enemy.set_editor_property("body_scale", scale)
    set_struct(enemy, "attributes", attributes)
    set_struct(enemy, "weak_point", weak_point)

    # Voxel model made by Utilities/MakeEnemyModels.py (folder and asset named after the data asset).
    model_name = name.replace("DA_Enemy", "")
    # Since 2026-11-08 the body is one Static Mesh with its parts as slots (Utilities/VoxToFbx.py); a character has sockets at
    # its joints, a prop (anchor, totem) has none and is set as static_model by its roster.
    path = "%s/Art/Enemies/%s/SM_%s" % (ROOT, model_name, model_name)
    model = unreal.load_asset(path) if asset_library.does_asset_exist(path) else None
    if model is None or not model.get_sockets_by_tag(""):
        model = None
        unreal.log_warning("[AfterformContent] No voxel body for " + name + ": run Utilities/VoxToFbx.py and Utilities/ImportVoxelModels.py")
    # The skeletal body moves in the game (rigid parts on bones); the Static Mesh is kept for painting weights.
    skeletal = "%s/Art/Enemies/%s/SK_%s" % (ROOT, model_name, model_name)
    enemy.set_editor_property("body_model", unreal.load_asset(skeletal) if model and asset_library.does_asset_exist(skeletal) else None)
    enemy.set_editor_property("static_body", model)

    attack = dict(attack)  # the caller may reuse the same dict for boss phases
    hit = attack.pop("hit")
    attack_struct = enemy.get_editor_property("attack")
    hit_struct = attack_struct.get_editor_property("hit")
    for key, value in hit.items():
        hit_struct.set_editor_property(key, value)
    attack_struct.set_editor_property("hit", hit_struct)
    for key, value in attack.items():
        attack_struct.set_editor_property(key, value)
    enemy.set_editor_property("attack", attack_struct)

    asset_library.save_loaded_asset(enemy)
    log("Enemy " + name)
    return enemy


def make_attack(values):
    """One enemy attack (FEnemyAttack_AF) from a dict; "hit" holds the damage values."""
    values = dict(values)
    hit = values.pop("hit")
    attack = unreal.EnemyAttack_AF()
    hit_struct = attack.get_editor_property("hit")
    for key, value in hit.items():
        hit_struct.set_editor_property(key, value)
    attack.set_editor_property("hit", hit_struct)
    for key, value in values.items():
        attack.set_editor_property(key, value)
    return attack


def weak_point(x, y, z, radius):
    """Weak point offset from the body center (X forward, Z up) and radius, in human-scale cm (GDD 14.14)."""
    return {"offset": unreal.Vector(x * S, y * S, z * S), "radius": radius * S}


def create_enemies():
    circle = unreal.TelegraphShape_AF.CIRCLE
    line = unreal.TelegraphShape_AF.LINE

    # Weak point: the cracked mask on the face.
    chain_worker = make_enemy(
        "DA_EnemyChainWorker", "ENEMY_001", "Chain Worker", unreal.EnemyRole_AF.FRONTLINE,
        {"max_health": 55.0, "max_posture": 40.0, "move_speed": 300.0 * S},
        {"hit": {"damage": 10.0, "posture_damage": 15.0}, "shape": circle, "size": 130.0 * S, "reach": 120.0 * S,
         "trigger_distance": 230.0 * S, "windup_time": 0.9, "recovery_time": 0.8, "cooldown": 1.4,
         "status_effect": unreal.StatusEffect_AF.WEAKENING, "status_buildup": 45.0},
        1800.0 * S, 0.0, unreal.LinearColor(0.5, 0.14, 0.1, 1.0), unreal.Vector(1.0, 1.0, 1.0),
        weak_point(18.0, 0.0, 70.0, 24.0))

    # Weak point: the furnace on its back (GDD 15: overheated armor). Flank it or let an ally mark it.
    forge_overseer = make_enemy(
        "DA_EnemyForgeOverseer", "ENEMY_005", "Forge Overseer", unreal.EnemyRole_AF.HEAVY_FRONTLINE,
        {"max_health": 85.0, "max_posture": 100.0, "move_speed": 220.0 * S, "damage_reduction": 0.1},
        {"hit": {"damage": 16.0, "posture_damage": 35.0}, "shape": line, "size": 90.0 * S, "reach": 360.0 * S,
         "trigger_distance": 320.0 * S, "windup_time": 1.4, "recovery_time": 1.2, "cooldown": 2.2,
         "status_effect": unreal.StatusEffect_AF.BURNING, "status_buildup": 110.0},
        1800.0 * S, 0.0, unreal.LinearColor(0.35, 0.08, 0.06, 1.0), unreal.Vector(1.6, 1.6, 1.2),
        weak_point(-62.0, 0.0, 35.0, 30.0))

    # Weak point: the glowing furnace in the chest.
    furnace_shooter = make_enemy(
        "DA_EnemyFurnaceShooter", "ENEMY_002", "Furnace Shooter", unreal.EnemyRole_AF.RANGED,
        {"max_health": 40.0, "max_posture": 30.0, "move_speed": 280.0 * S},
        {"hit": {"damage": 8.0, "posture_damage": 10.0}, "shape": line, "size": 30.0 * S, "reach": 1200.0 * S,
         "trigger_distance": 1300.0 * S, "windup_time": 0.8, "recovery_time": 0.6, "cooldown": 1.8,
         "projectile": True, "projectile_speed": 1300.0 * S, "projectile_radius": 28.0 * S,
         "status_effect": unreal.StatusEffect_AF.BURNING, "status_buildup": 55.0},
        2600.0 * S, 900.0 * S, unreal.LinearColor(0.75, 0.32, 0.06, 1.0), unreal.Vector(0.75, 0.75, 1.25),
        weak_point(28.0, 0.0, 30.0, 22.0))

    # Weak point: the spark core on top of its head.
    spark_runner = make_enemy(
        "DA_EnemySparkRunner", "ENEMY_003", "Spark Runner", unreal.EnemyRole_AF.FLANKER,
        {"max_health": 35.0, "max_posture": 25.0, "move_speed": 520.0 * S},
        {"hit": {"damage": 7.0, "posture_damage": 8.0}, "shape": circle, "size": 110.0 * S, "reach": 90.0 * S,
         "trigger_distance": 190.0 * S, "windup_time": 0.55, "recovery_time": 0.9, "cooldown": 1.2,
         "status_effect": unreal.StatusEffect_AF.BURNING, "status_buildup": 35.0},
        2200.0 * S, 0.0, unreal.LinearColor(0.9, 0.75, 0.15, 1.0), unreal.Vector(0.85, 0.85, 0.7),
        weak_point(0.0, 0.0, 52.0, 20.0))

    # Elite (ELITE_001, old DTELEnemyData: 150 health, 18 damage, "chain sweep and delayed ground marker"; GDD 15:
    # "elite control: a circular sweep and markers on the ground"). Weak point: the glowing lock-seal on the chest.
    chain_herald = make_enemy(
        "DA_EnemyChainHerald", "ELITE_001", "Chain Herald", unreal.EnemyRole_AF.AREA_CONTROL,
        {"max_health": 150.0, "max_posture": 120.0, "move_speed": 240.0 * S, "damage_reduction": 0.1},
        # Main attack: chain sweep all around the Herald. Weakens (chains of suppression).
        {"hit": {"damage": 18.0, "posture_damage": 30.0}, "shape": circle, "size": 260.0 * S, "reach": 0.0,
         "trigger_distance": 220.0 * S, "windup_time": 1.2, "recovery_time": 1.0, "cooldown": 1.4,
         "status_effect": unreal.StatusEffect_AF.WEAKENING, "status_buildup": 70.0},
        2400.0 * S, 0.0, unreal.LinearColor(0.45, 0.2, 0.1, 1.0), unreal.Vector(1.25, 1.25, 1.35),
        weak_point(30.0, 0.0, 55.0, 24.0))
    chain_herald.set_editor_property("elite", True)
    # Second attack: three delayed molten-chain markers, one under the hero and two around (step out of the circle).
    chain_herald.set_editor_property("extra_attacks", [make_attack(
        {"hit": {"damage": 12.0, "posture_damage": 12.0}, "shape": circle, "size": 110.0 * S, "reach": 0.0,
         "trigger_distance": 1600.0 * S, "windup_time": 1.5, "recovery_time": 0.6, "cooldown": 1.4,
         "placement": unreal.AttackPlacement_AF.ON_TARGETS, "marker_count": 3, "marker_scatter": 240.0 * S,
         "status_effect": unreal.StatusEffect_AF.BURNING, "status_buildup": 50.0})])
    asset_library.save_loaded_asset(chain_herald)

    # Support (COMMONENEMY_8, register: 45 health, 6 damage; GDD 15: protects a chain anchor or strengthens nearby
    # enemies). Chains up to three allies within 21 m: they take 30% less damage from hits until it dies.
    # It keeps behind them and throws small anchor bolts. Weak point: the floating anchor above its head.
    anchor_acolyte = make_enemy(
        "DA_EnemyAnchorAcolyte", "COMMONENEMY_8", "Anchor Acolyte", unreal.EnemyRole_AF.SUPPORT,
        {"max_health": 45.0, "max_posture": 30.0, "move_speed": 260.0 * S},
        {"hit": {"damage": 6.0, "posture_damage": 8.0}, "shape": line, "size": 25.0 * S, "reach": 1000.0 * S,
         "trigger_distance": 1100.0 * S, "windup_time": 1.0, "recovery_time": 0.8, "cooldown": 2.2,
         "projectile": True, "projectile_speed": 1100.0 * S, "projectile_radius": 22.0 * S},
        2400.0 * S, 700.0 * S, unreal.LinearColor(0.3, 0.32, 0.38, 1.0), unreal.Vector(0.9, 0.9, 0.95),
        weak_point(0.0, 0.0, 105.0, 20.0))
    anchor_acolyte.set_editor_property("support_aura_radius", 700.0 * S)
    anchor_acolyte.set_editor_property("support_aura_targets", 3)
    asset_library.save_loaded_asset(anchor_acolyte)

    hook_executioner = create_hook_executioner()
    chain_warden = create_warden()
    talos = create_talos()
    tarvel = create_tarvel()
    return (chain_worker, forge_overseer, furnace_shooter, spark_runner, chain_herald, chain_warden, talos, tarvel,
            anchor_acolyte, hook_executioner)


def create_hook_executioner():
    """
    Elite Celestial Hook-Executioner (ELITEENEMY_4; GDD 15: position control, grabs a player or ally and drags them
    toward the edge of a platform). A harpoon hook along a line drags the caught hero toward the nearest edge (over it
    if the edge is close: a fall); a cleaver sweep around it when heroes come close. Both cut: Bleeding.
    Weak point: the glowing chain winch on its chest.
    """
    circle = unreal.TelegraphShape_AF.CIRCLE
    line = unreal.TelegraphShape_AF.LINE
    bleeding = unreal.StatusEffect_AF.BLEEDING

    harpoon = {"hit": {"damage": 10.0, "posture_damage": 15.0}, "shape": line, "size": 50.0 * S, "reach": 1100.0 * S,
               "trigger_distance": 1050.0 * S, "windup_time": 1.5, "recovery_time": 1.4, "cooldown": 1.6,
               "status_effect": bleeding, "status_buildup": 70.0,
               "pull_strength": 6000.0, "drag_to_edge": True, "drag_distance": 700.0 * S}
    executioner = make_enemy(
        "DA_EnemyHookExecutioner", "ELITEENEMY_4", "Celestial Hook-Executioner", unreal.EnemyRole_AF.AREA_CONTROL,
        {"max_health": 170.0, "max_posture": 120.0, "move_speed": 230.0 * S, "damage_reduction": 0.1},
        harpoon, 1800.0 * S, 0.0, unreal.LinearColor(0.35, 0.18, 0.12, 1.0), unreal.Vector(1.1, 1.1, 1.48),
        weak_point(28.0, 0.0, 58.0, 20.0))
    executioner.set_editor_property("elite", True)
    executioner.set_editor_property("extra_attacks", [make_attack(
        {"hit": {"damage": 16.0, "posture_damage": 25.0}, "shape": circle, "size": 240.0 * S, "reach": 0.0,
         "trigger_distance": 230.0 * S, "windup_time": 1.1, "recovery_time": 1.0, "cooldown": 1.2,
         "status_effect": bleeding, "status_buildup": 60.0})])

    hook = unreal.WeaponModel_AF()
    hook.set_editor_property("mesh", unreal.load_asset(ROOT + "/Art/Enemies/HookExecutioner/SM_HarpoonHook"))
    hook.set_editor_property("bone", "hand_r")
    hook.set_editor_property("along_arm", True)
    executioner.set_editor_property("weapons", [hook] if hook.get_editor_property("mesh") else [])
    asset_library.save_loaded_asset(executioner)
    log("Elite " + executioner.get_name())
    return executioner


def create_talos():
    """
    Dimension boss Talos Varlo (content register BOSSENEMY_2; GDD 15: a gigantic suit of smith's armor with chains
    instead of muscles, alternates heavy strikes, fire zones and chain grabs). Phases: Forge Hammer, Chain Grip,
    Overheated Armor.
    """
    circle = unreal.TelegraphShape_AF.CIRCLE
    line = unreal.TelegraphShape_AF.LINE
    burning = unreal.StatusEffect_AF.BURNING

    hammer_blow = {"hit": {"damage": 34.0, "posture_damage": 45.0}, "shape": line, "size": 110.0 * S, "reach": 450.0 * S,
                   "trigger_distance": 420.0 * S, "windup_time": 1.8, "recovery_time": 2.2, "cooldown": 0.8,
                   "status_effect": burning, "status_buildup": 60.0}
    forge_slam = {"hit": {"damage": 28.0, "posture_damage": 40.0}, "shape": circle, "size": 260.0 * S, "reach": 120.0 * S,
                  "trigger_distance": 380.0 * S, "windup_time": 2.0, "recovery_time": 2.0, "cooldown": 0.8,
                  "status_effect": burning, "status_buildup": 50.0,
                  "leave_zone_seconds": 8.0, "leave_zone_radius": 200.0 * S, "leave_zone_effect": burning, "leave_zone_buildup": 45.0}
    chain_grab = {"hit": {"damage": 10.0, "posture_damage": 15.0}, "shape": line, "size": 45.0 * S, "reach": 1000.0 * S,
                  "trigger_distance": 1000.0 * S, "windup_time": 1.3, "recovery_time": 1.0, "cooldown": 0.6,
                  "pull_strength": 5000.0}
    burning_lines = {"hit": {"damage": 16.0, "posture_damage": 15.0}, "shape": line, "size": 50.0 * S, "reach": 1000.0 * S,
                     "trigger_distance": 1000.0 * S, "windup_time": 1.5, "recovery_time": 1.4, "cooldown": 0.8,
                     "placement": unreal.AttackPlacement_AF.RADIAL, "marker_count": 3,
                     "status_effect": burning, "status_buildup": 40.0,
                     "leave_zone_seconds": 7.0, "leave_zone_radius": 60.0 * S, "leave_zone_effect": burning, "leave_zone_buildup": 50.0}

    # Weak point: the furnace in the chest. Closed in the last phase until the furnaces overheat.
    talos = make_enemy(
        "DA_EnemyTalosVarlo", "BOSSENEMY_2", "Talos Varlo", unreal.EnemyRole_AF.BOSS,
        {"max_health": 1200.0, "max_posture": 500.0, "move_speed": 150.0 * S},
        hammer_blow, 1150.0 * S, 0.0, unreal.LinearColor(0.3, 0.2, 0.15, 1.0), unreal.Vector(2.4, 2.4, 2.53),
        weak_point(50.0, 0.0, 70.0, 30.0))

    # The forge hammer continues the right arm (hangs down while walking, rises overhead in the windup).
    hammer = unreal.WeaponModel_AF()
    hammer.set_editor_property("mesh", unreal.load_asset(ROOT + "/Art/Enemies/TalosVarlo/SM_TalosHammer"))
    hammer.set_editor_property("bone", "hand_r")
    hammer.set_editor_property("along_arm", True)
    talos.set_editor_property("weapons", [hammer] if hammer.get_editor_property("mesh") else [])

    armored = phase("Overheated Armor", 0.35, [hammer_blow, forge_slam, chain_grab])
    armored.set_editor_property("overheating_armor", True)
    armored.set_editor_property("armor_damage_reduction", 0.65)
    armored.set_editor_property("heat_per_attack", 34.0)
    armored.set_editor_property("overheat_window", 5.0)
    talos.set_editor_property("phases", [
        phase("Forge Hammer", 1.0, [hammer_blow, forge_slam]),
        phase("Chain Grip", 0.65, [chain_grab, burning_lines, hammer_blow]),
        armored,
    ])
    asset_library.save_loaded_asset(talos)
    log("Boss " + talos.get_name())
    return talos


def create_tarvel():
    """
    Dimension Guardian Aspect of Tarvel: Unbreakable Chain (content register GUARDIANENEMY_2; GDD 15: tests endurance,
    blocking, dodging and the ability to withstand pressure; breaks the player not through instant damage but by
    continuously forcing mistakes). It stands chained to its platform. Prototype rules (my interpretation of GDD 15):
      - Weight of the Chain: on its platform the heroes' posture (the stamina of blocking) recovers 3 times slower;
      - rhythms: series of quick strikes with low damage and heavy posture damage - too fast to dodge every one;
      - Re-forged Links: chain links make it invulnerable; broken, they re-forge when the exposure window passes.
    """
    circle = unreal.TelegraphShape_AF.CIRCLE
    line = unreal.TelegraphShape_AF.LINE
    weakening = unreal.StatusEffect_AF.WEAKENING

    def lash_rhythm(repeats, interval):
        """Chain lashes in front of it, one after another, each aimed again at the target."""
        return {"hit": {"damage": 8.0, "posture_damage": 24.0}, "shape": line, "size": 90.0 * S, "reach": 700.0 * S,
                "trigger_distance": 700.0 * S, "windup_time": 1.3, "recovery_time": 1.8, "cooldown": 0.8,
                "repeat_count": repeats, "repeat_interval": interval,
                "status_effect": weakening, "status_buildup": 20.0}

    binding_pull = {"hit": {"damage": 6.0, "posture_damage": 20.0}, "shape": line, "size": 45.0 * S, "reach": 1100.0 * S,
                    "trigger_distance": 1100.0 * S, "windup_time": 1.4, "recovery_time": 1.0, "cooldown": 0.6,
                    "pull_strength": 5000.0}
    weight_slam = {"hit": {"damage": 18.0, "posture_damage": 45.0}, "shape": circle, "size": 380.0 * S, "reach": 0.0,
                   "trigger_distance": 360.0 * S, "windup_time": 1.8, "recovery_time": 2.0, "cooldown": 0.8,
                   "status_effect": weakening, "status_buildup": 50.0}
    falling_links = {"hit": {"damage": 8.0, "posture_damage": 22.0}, "shape": circle, "size": 120.0 * S, "reach": 0.0,
                     "trigger_distance": 1150.0 * S, "windup_time": 1.4, "recovery_time": 1.2, "cooldown": 0.8,
                     "placement": unreal.AttackPlacement_AF.ON_TARGETS, "marker_count": 3, "marker_scatter": 260.0 * S,
                     "repeat_count": 2, "repeat_interval": 0.9}
    choir = {"hit": {"damage": 8.0, "posture_damage": 22.0}, "shape": line, "size": 70.0 * S, "reach": 1100.0 * S,
             "trigger_distance": 1150.0 * S, "windup_time": 1.4, "recovery_time": 1.6, "cooldown": 0.8,
             "placement": unreal.AttackPlacement_AF.RADIAL, "marker_count": 5, "repeat_count": 2, "repeat_interval": 1.0}

    # Re-forged chain links: like the Warden's anchors, but they rise again after every exposure window.
    link = make_enemy(
        "DA_EnemyTarvelLink", "GUARDIANENEMY_2_LINK", "Chain Link", unreal.EnemyRole_AF.SUPPORT,
        {"max_health": 45.0, "max_posture": 999.0, "move_speed": 0.0},
        {"hit": {"damage": 0.0, "posture_damage": 0.0}, "shape": circle, "size": 30.0, "reach": 0.0,
         "trigger_distance": 0.0, "windup_time": 1.0, "recovery_time": 1.0, "cooldown": 99.0},
        0.0, 0.0, unreal.LinearColor(0.6, 0.5, 0.25, 1.0), unreal.Vector(1.0, 1.0, 0.52),
        weak_point(0.0, 0.0, 10.0, 15.0))
    link.set_editor_property("static_model", unreal.load_asset(ROOT + "/Art/Enemies/ChainAnchor/SM_ChainAnchor"))
    asset_library.save_loaded_asset(link)

    # Weak point: the glowing celestial link in the chest, 12.8 m up.
    tarvel = make_enemy(
        "DA_EnemyTarvel", "GUARDIANENEMY_2", "Aspect of Tarvel: Unbreakable Chain", unreal.EnemyRole_AF.GUARDIAN,
        {"max_health": 1500.0, "max_posture": 600.0, "move_speed": 0.0, "damage_reduction": 0.1},
        lash_rhythm(3, 0.75), 1150.0 * S, 0.0, unreal.LinearColor(0.35, 0.33, 0.36, 1.0), unreal.Vector(3.0, 3.0, 3.28),
        weak_point(57.0, 0.0, 112.0, 35.0))
    tarvel.set_editor_property("stationary", True)
    tarvel.set_editor_property("chain_weight_aura", True)
    tarvel.set_editor_property("landmark_model", unreal.load_asset(ROOT + "/Art/Enemies/Tarvel/SM_TarvelBeacon"))
    # 10 m model x 12 = a pillar of light 120 m tall, 6 m wide (readable from the far side of the map).
    tarvel.set_editor_property("landmark_scale", unreal.Vector(6.0, 6.0, 12.0))

    links = phase("Re-forged Links", 0.66, [falling_links, lash_rhythm(3, 0.75), binding_pull], anchors=4,
                  anchor_data=link, anchor_distance=700.0 * S)
    links.set_editor_property("reforge_anchors", True)
    tarvel.set_editor_property("phases", [
        phase("The Chain Holds", 1.0, [lash_rhythm(3, 0.75), binding_pull, weight_slam]),
        links,
        phase("Unbreakable", 0.33, [lash_rhythm(5, 0.6), choir, weight_slam, binding_pull]),
    ])
    asset_library.save_loaded_asset(tarvel)
    log("Guardian " + tarvel.get_name())
    return tarvel


# ---------------------------------------------------------------------------------------------
# Amber Metropolis (GDD 15.9, DIMENSION_2): ranged pressure, terminals, electrical zones; primary status Shock.
# Numbers are prototype tuning (the content register has no numbers for this dimension yet).
# ---------------------------------------------------------------------------------------------

def create_amber_enemies():
    """The common and elite enemies of the Amber Metropolis. Returns them by name."""
    circle = unreal.TelegraphShape_AF.CIRCLE
    line = unreal.TelegraphShape_AF.LINE
    shock = unreal.StatusEffect_AF.SHOCK

    # Frontal pressure (COMMONENEMY_1: advances directly, performs a short charge, strikes with its body).
    # The charge is a line it rushes along; up close a short shoulder slam. Weak point: the amber core in the chest.
    bruiser = make_enemy(
        "DA_EnemyAmberBruiser", "COMMONENEMY_1", "Amber Bruiser", unreal.EnemyRole_AF.FRONTLINE,
        {"max_health": 70.0, "max_posture": 55.0, "move_speed": 300.0 * S, "damage_reduction": 0.05},
        {"hit": {"damage": 12.0, "posture_damage": 25.0}, "shape": line, "size": 70.0 * S, "reach": 420.0 * S,
         "trigger_distance": 450.0 * S, "windup_time": 1.1, "recovery_time": 1.1, "cooldown": 1.8, "charge_forward": True},
        1800.0 * S, 0.0, unreal.LinearColor(0.55, 0.36, 0.12, 1.0), unreal.Vector(1.5, 1.5, 1.05),
        weak_point(23.0, 0.0, 48.0, 22.0))
    bruiser.set_editor_property("extra_attacks", [make_attack(
        {"hit": {"damage": 9.0, "posture_damage": 18.0}, "shape": circle, "size": 120.0 * S, "reach": 110.0 * S,
         "trigger_distance": 200.0 * S, "windup_time": 0.8, "recovery_time": 0.9, "cooldown": 1.2})])
    asset_library.save_loaded_asset(bruiser)

    # Ranged pressure (COMMONENEMY_2: charges and releases a straight electrical line). Weak point: the chest coil.
    spearman = make_enemy(
        "DA_EnemyVoltSpearman", "COMMONENEMY_2", "Volt Spearman", unreal.EnemyRole_AF.RANGED,
        {"max_health": 40.0, "max_posture": 30.0, "move_speed": 280.0 * S},
        {"hit": {"damage": 9.0, "posture_damage": 10.0}, "shape": line, "size": 35.0 * S, "reach": 1300.0 * S,
         "trigger_distance": 1250.0 * S, "windup_time": 1.4, "recovery_time": 0.8, "cooldown": 2.2,
         "status_effect": shock, "status_buildup": 60.0},
        2600.0 * S, 1000.0 * S, unreal.LinearColor(0.22, 0.24, 0.26, 1.0), unreal.Vector(0.8, 0.8, 1.3),
        weak_point(17.0, 0.0, 50.0, 18.0))

    # Support (COMMONENEMY_3: marks the player, increasing ranged enemies' accuracy). The scan beam signals the hero:
    # shots lead the signaled hero and ranged windups are 25% shorter. Weak point: the screen core of its body.
    moth = make_enemy(
        "DA_EnemySignalMoth", "COMMONENEMY_3", "Signal Moth", unreal.EnemyRole_AF.SUPPORT,
        {"max_health": 25.0, "max_posture": 15.0, "move_speed": 400.0 * S},
        {"hit": {"damage": 3.0, "posture_damage": 0.0}, "shape": line, "size": 40.0 * S, "reach": 1000.0 * S,
         "trigger_distance": 1000.0 * S, "windup_time": 1.0, "recovery_time": 0.6, "cooldown": 3.0, "mark_seconds": 6.0},
        2600.0 * S, 900.0 * S, unreal.LinearColor(0.4, 0.5, 0.45, 1.0), unreal.Vector(0.8, 0.8, 0.8),
        weak_point(13.0, 0.0, 30.0, 16.0))

    # Status threat (COMMONENEMY_4: closes distance quickly and builds Shock). Weak point: the battery on its back.
    hound = make_enemy(
        "DA_EnemyStreetSparkHound", "COMMONENEMY_4", "Street Spark Hound", unreal.EnemyRole_AF.STATUS_THREAT,
        {"max_health": 30.0, "max_posture": 20.0, "move_speed": 560.0 * S},
        {"hit": {"damage": 6.0, "posture_damage": 8.0}, "shape": circle, "size": 100.0 * S, "reach": 90.0 * S,
         "trigger_distance": 180.0 * S, "windup_time": 0.5, "recovery_time": 0.8, "cooldown": 1.0,
         "status_effect": shock, "status_buildup": 45.0},
        2400.0 * S, 0.0, unreal.LinearColor(0.2, 0.22, 0.24, 1.0), unreal.Vector(0.95, 0.95, 0.6),
        weak_point(3.0, 0.0, 27.0, 20.0))

    # A terminal of the Terminal Warden: a stationary pillar; the first of a pair runs current to its partner.
    terminal = make_enemy(
        "DA_EnemyTerminal", "ELITEENEMY_1_TERMINAL", "Terminal", unreal.EnemyRole_AF.SUPPORT,
        {"max_health": 30.0, "max_posture": 999.0, "move_speed": 0.0},
        {"hit": {"damage": 10.0, "posture_damage": 10.0}, "shape": line, "size": 40.0 * S, "reach": 0.0,
         "trigger_distance": 2000.0 * S, "windup_time": 1.3, "recovery_time": 0.4, "cooldown": 1.2,
         "placement": unreal.AttackPlacement_AF.TO_PARTNER, "status_effect": shock, "status_buildup": 70.0},
        2000.0 * S, 0.0, unreal.LinearColor(0.25, 0.25, 0.27, 1.0), unreal.Vector(1.0, 1.0, 0.52),
        weak_point(0.0, 0.0, 30.0, 14.0))
    terminal.set_editor_property("stationary", True)
    terminal.set_editor_property("static_model", unreal.load_asset(ROOT + "/Art/Enemies/TerminalWarden/SM_Terminal"))
    asset_library.save_loaded_asset(terminal)

    # Elite space control (ELITEENEMY_1: places electrical terminals that create dangerous lines between them).
    # Shield bash up close; from range two terminals rise - one under the hero, one beside it - and the current runs
    # between them every few seconds until they are broken or shut down (18 s, at most 4). Weak point: the screen face.
    warden = make_enemy(
        "DA_EnemyTerminalWarden", "ELITEENEMY_1", "Terminal Warden", unreal.EnemyRole_AF.AREA_CONTROL,
        {"max_health": 180.0, "max_posture": 140.0, "move_speed": 220.0 * S, "damage_reduction": 0.15},
        {"hit": {"damage": 15.0, "posture_damage": 30.0}, "shape": line, "size": 90.0 * S, "reach": 330.0 * S,
         "trigger_distance": 320.0 * S, "windup_time": 1.2, "recovery_time": 1.0, "cooldown": 1.4},
        2400.0 * S, 0.0, unreal.LinearColor(0.45, 0.32, 0.18, 1.0), unreal.Vector(1.45, 1.45, 1.35),
        weak_point(27.0, 0.0, 115.0, 22.0))
    warden.set_editor_property("elite", True)
    warden.set_editor_property("extra_attacks", [make_attack(
        {"hit": {"damage": 6.0, "posture_damage": 6.0}, "shape": circle, "size": 60.0 * S, "reach": 0.0,
         "trigger_distance": 1500.0 * S, "windup_time": 1.0, "recovery_time": 0.8, "cooldown": 4.0,
         "placement": unreal.AttackPlacement_AF.ON_TARGETS, "marker_count": 2, "marker_scatter": 450.0 * S,
         "summon_data": terminal, "summon_lifetime": 18.0, "max_summons": 4})])
    asset_library.save_loaded_asset(warden)

    # Elite ranged pressure (ELITEENEMY_2: aims for a long time, its shot pierces cover along a thin line).
    # The thin line follows the target for 1.8 s, then locks for 0.8 s - the moment to step out. Lines ignore cover.
    # A rifle-butt sweep punishes heroes who come close. Weak point: the lens on its head.
    sniper = make_enemy(
        "DA_EnemyGlassLineSniper", "ELITEENEMY_2", "Glass-Line Sniper", unreal.EnemyRole_AF.RANGED,
        {"max_health": 120.0, "max_posture": 80.0, "move_speed": 240.0 * S, "damage_reduction": 0.05},
        {"hit": {"damage": 24.0, "posture_damage": 30.0}, "shape": line,
         "size": 15.0 * S, "reach": 2200.0 * S, "trigger_distance": 2000.0 * S, "windup_time": 2.6, "track_time": 1.8,
         "recovery_time": 1.4, "cooldown": 1.8, "status_effect": shock, "status_buildup": 50.0},
        2600.0 * S, 1500.0 * S, unreal.LinearColor(0.2, 0.21, 0.23, 1.0), unreal.Vector(0.8, 0.8, 1.6),
        weak_point(17.0, 0.0, 131.0, 18.0))
    sniper.set_editor_property("elite", True)
    # It holds its perch and only turns: the heroes have to come to it (or break its line with cover).
    sniper.set_editor_property("stationary", True)
    sniper.set_editor_property("extra_attacks", [make_attack(
        {"hit": {"damage": 10.0, "posture_damage": 20.0}, "shape": circle, "size": 160.0 * S, "reach": 0.0,
         "trigger_distance": 200.0 * S, "windup_time": 0.9, "recovery_time": 1.0, "cooldown": 1.5})])
    asset_library.save_loaded_asset(sniper)

    log("Amber Metropolis enemies")
    return {"bruiser": bruiser, "spearman": spearman, "moth": moth, "hound": hound, "terminal": terminal,
            "warden": warden, "sniper": sniper, "conductor": create_conductor(), "core": create_traffic_core(hound),
            "lumar": create_lumar()}


def create_silicon_enemies():
    """The common and elite enemies of the Silicon Terraces (GDD 15.9: range, mirages, reflections, positioning, false
    perspective; Distortion and Shock). Returns them by name."""
    circle = unreal.TelegraphShape_AF.CIRCLE
    line = unreal.TelegraphShape_AF.LINE
    shock = unreal.StatusEffect_AF.SHOCK
    distortion = unreal.StatusEffect_AF.DISTORTION

    # Frontal pressure with a false silhouette (COMMONENEMY_10: moves in a zigzag and leaves a false silhouette).
    # Every 3 s of a fight it leaves a decoy of itself (5 s, at most 2): it flickers, its warnings are pale violet and
    # deal nothing, any hit shatters it. A prism-blade sweep in front. Weak point: the cyan core of the glass head.
    walker = make_enemy(
        "DA_EnemyPrismaticWalker", "COMMONENEMY_10", "Prismatic Walker", unreal.EnemyRole_AF.FRONTLINE,
        {"max_health": 60.0, "max_posture": 45.0, "move_speed": 320.0 * S},
        {"hit": {"damage": 11.0, "posture_damage": 20.0}, "shape": circle, "size": 120.0 * S, "reach": 110.0 * S,
         "trigger_distance": 210.0 * S, "windup_time": 0.9, "recovery_time": 0.9, "cooldown": 1.3},
        1800.0 * S, 0.0, unreal.LinearColor(0.75, 0.65, 0.5, 1.0), unreal.Vector(1.1, 1.1, 1.05),
        weak_point(17.0, 0.0, 81.0, 18.0))
    walker.set_editor_property("decoy_interval", 3.0)
    walker.set_editor_property("decoy_lifetime", 5.0)
    walker.set_editor_property("max_decoys", 2)
    walker.set_editor_property("zigzag", True)
    asset_library.save_loaded_asset(walker)

    # Ranged pressure (COMMONENEMY_11: straight-line bursts that force changes in elevation). A volley of three needles
    # along one locked line; the needles fly level from its chest, so a hero on another terrace is above or below them.
    # Weak point: the glass needle magazine on the chest.
    needlecaster = make_enemy(
        "DA_EnemyTerraceNeedlecaster", "COMMONENEMY_11", "Terrace Needlecaster", unreal.EnemyRole_AF.RANGED,
        {"max_health": 40.0, "max_posture": 25.0, "move_speed": 260.0 * S},
        {"hit": {"damage": 5.0, "posture_damage": 6.0}, "shape": line, "size": 18.0 * S, "reach": 1400.0 * S,
         "trigger_distance": 1300.0 * S, "windup_time": 1.1, "recovery_time": 0.8, "cooldown": 2.4,
         "projectile": True, "projectile_speed": 1700.0 * S, "projectile_radius": 18.0 * S,
         "repeat_count": 2, "repeat_interval": 0.25, "status_effect": shock, "status_buildup": 15.0},
        2600.0 * S, 1100.0 * S, unreal.LinearColor(0.7, 0.62, 0.48, 1.0), unreal.Vector(0.75, 0.75, 1.35),
        weak_point(16.0, 0.0, 74.0, 16.0))

    # Support (COMMONENEMY_12: creates a weak copy of the nearest enemy). A flash of its crystal, then a glassy copy of
    # the nearest ally rises beside it: 35% health, half damage, 15 s, at most 2. Weak point: the violet core.
    seed = make_enemy(
        "DA_EnemyMirrorSeed", "COMMONENEMY_12", "Mirror Seed", unreal.EnemyRole_AF.SUPPORT,
        {"max_health": 25.0, "max_posture": 15.0, "move_speed": 300.0 * S},
        {"hit": {"damage": 3.0, "posture_damage": 0.0}, "shape": circle, "size": 90.0 * S, "reach": 0.0,
         "trigger_distance": 1800.0 * S, "windup_time": 1.2, "recovery_time": 0.8, "cooldown": 7.0,
         "copy_nearest_ally": True, "copy_health_scale": 0.35, "copy_damage_scale": 0.5,
         "summon_lifetime": 15.0, "max_summons": 2},
        2400.0 * S, 1000.0 * S, unreal.LinearColor(0.6, 0.75, 0.8, 1.0), unreal.Vector(0.7, 0.7, 0.68),
        weak_point(21.0, 0.0, 21.0, 16.0))

    # Status threat (COMMONENEMY_13: applies minor Distortion with its leap). A landing marker under the hero, the leap
    # lands when it fills. Weak point: the lit seams of its broad back.
    leaper = make_enemy(
        "DA_EnemySiliconLeaper", "COMMONENEMY_13", "Silicon Leaper", unreal.EnemyRole_AF.STATUS_THREAT,
        {"max_health": 30.0, "max_posture": 20.0, "move_speed": 480.0 * S},
        {"hit": {"damage": 7.0, "posture_damage": 10.0}, "shape": circle, "size": 110.0 * S, "reach": 0.0,
         "trigger_distance": 900.0 * S, "windup_time": 1.0, "recovery_time": 0.9, "cooldown": 2.0,
         "placement": unreal.AttackPlacement_AF.ON_TARGETS, "marker_count": 1, "leap": True, "leap_time": 0.5,
         "status_effect": distortion, "status_buildup": 40.0},
        2400.0 * S, 0.0, unreal.LinearColor(0.72, 0.6, 0.45, 1.0), unreal.Vector(1.1, 1.1, 0.45),
        weak_point(0.0, 0.0, 37.0, 22.0))

    # Elite space control (ELITEENEMY_5: draws false safe zones and real traps). The mirage map: a field 27 m across on
    # the hero with two safe islands - only the steady one is real. Traps: two markers that leave mirage zones (8 s,
    # Distortion). Weak point: the cyan lens under its hood.
    cartographer = make_enemy(
        "DA_EnemyCartographer", "ELITEENEMY_5", "Cartographer of Mirages", unreal.EnemyRole_AF.AREA_CONTROL,
        {"max_health": 150.0, "max_posture": 110.0, "move_speed": 230.0 * S, "damage_reduction": 0.1},
        {"hit": {"damage": 14.0, "posture_damage": 20.0}, "shape": circle, "size": 900.0 * S, "reach": 0.0,
         "trigger_distance": 1500.0 * S, "windup_time": 2.2, "recovery_time": 1.2, "cooldown": 3.5,
         "placement": unreal.AttackPlacement_AF.MIRAGE_FIELD, "island_radius": 220.0 * S, "false_islands": 1,
         "status_effect": distortion, "status_buildup": 70.0},
        2600.0 * S, 1000.0 * S, unreal.LinearColor(0.78, 0.68, 0.5, 1.0), unreal.Vector(1.0, 1.0, 1.55),
        weak_point(20.0, 0.0, 126.0, 18.0))
    cartographer.set_editor_property("elite", True)
    cartographer.set_editor_property("extra_attacks", [make_attack(
        {"hit": {"damage": 6.0, "posture_damage": 6.0}, "shape": circle, "size": 140.0 * S, "reach": 0.0,
         "trigger_distance": 1400.0 * S, "windup_time": 1.4, "recovery_time": 0.6, "cooldown": 2.5,
         "placement": unreal.AttackPlacement_AF.ON_TARGETS, "marker_count": 2, "marker_scatter": 300.0 * S,
         "leave_zone_seconds": 8.0, "leave_zone_radius": 160.0 * S, "leave_zone_effect": distortion,
         "leave_zone_buildup": 35.0})])
    asset_library.save_loaded_asset(cartographer)

    # Elite frontline + ranged counter (ELITEENEMY_6: reflects some ranged attacks and redirects them from the side).
    # Hero shots into the front of its shield (140 degrees) are caught, up to 3; then a line of them strikes from the
    # side of the hero, 8 damage per caught shot. A shield bash up close. Weak point: the crystals on its back.
    refractor = make_enemy(
        "DA_EnemyObsidianRefractor", "ELITEENEMY_6", "Obsidian Refractor", unreal.EnemyRole_AF.HEAVY_FRONTLINE,
        {"max_health": 200.0, "max_posture": 160.0, "move_speed": 210.0 * S, "damage_reduction": 0.15},
        {"hit": {"damage": 16.0, "posture_damage": 35.0}, "shape": line, "size": 100.0 * S, "reach": 300.0 * S,
         "trigger_distance": 300.0 * S, "windup_time": 1.2, "recovery_time": 1.1, "cooldown": 1.5},
        2400.0 * S, 0.0, unreal.LinearColor(0.15, 0.12, 0.2, 1.0), unreal.Vector(1.5, 1.5, 1.3),
        weak_point(-27.0, 0.0, 67.0, 24.0))
    refractor.set_editor_property("elite", True)
    refractor.set_editor_property("refract_arc", 140.0)
    refractor.set_editor_property("max_refract_charges", 3)
    refractor.set_editor_property("extra_attacks", [make_attack(
        {"hit": {"damage": 8.0, "posture_damage": 10.0}, "shape": line, "size": 45.0 * S, "reach": 1400.0 * S,
         "trigger_distance": 1600.0 * S, "windup_time": 1.3, "recovery_time": 0.9, "cooldown": 1.0,
         "placement": unreal.AttackPlacement_AF.FROM_SIDE, "refracted": True,
         "status_effect": shock, "status_buildup": 40.0})])
    asset_library.save_loaded_asset(refractor)

    log("Silicon Terraces enemies")
    return {"walker": walker, "needlecaster": needlecaster, "seed": seed, "leaper": leaper,
            "cartographer": cartographer, "refractor": refractor, "architect": create_architect(),
            "saint": create_saint()}


def terrace_phase(name, starts_below, attacks, mode, interval, warning, false_marks, shifts=0):
    """One phase of the Architect of False Steps with its terrace field mode (the field lies south of its dais)."""
    entry = phase(name, starts_below, attacks)
    entry.set_editor_property("terrace_mode", mode)
    entry.set_editor_property("terrace_field_offset", unreal.Vector(0.0, -1500.0 * S, -300.0 * S))
    entry.set_editor_property("terrace_interval", interval)
    entry.set_editor_property("terrace_warning", warning)
    entry.set_editor_property("terrace_false_marks", false_marks)
    entry.set_editor_property("terrace_shifts", shifts)
    entry.set_editor_property("terrace_damage", 14.0)
    entry.set_editor_property("terrace_distortion", 40.0)
    entry.set_editor_property("expose_window", 5.0)
    return entry


def create_architect():
    """
    Mini-boss Architect of False Steps (MINIBOSSENEMY_3; GDD 15.9: a many-armed builder of terraces - raises and lowers
    platforms, creates dangerous angles, changes engagement range). It stands on its dais north of a field of 5 x 4
    platforms at three heights (ATerraceField_AF). Phases: False Staircase (false steps flicker violet and strike),
    Terrace Fracture (platforms rise and sink a level after an amber warning), True Path (sealed; a hero at the end of
    the steady cyan path opens it). Weak point: the cyan level-crystal in its chest.
    """
    circle = unreal.TelegraphShape_AF.CIRCLE
    line = unreal.TelegraphShape_AF.LINE
    # A hammer blow along a line from the dais.
    hammer = {"hit": {"damage": 16.0, "posture_damage": 30.0}, "shape": line, "size": 50.0 * S, "reach": 1000.0 * S,
              "trigger_distance": 1100.0 * S, "windup_time": 1.3, "recovery_time": 1.0, "cooldown": 1.2}
    # Sandstone blocks thrown onto the heroes (ground markers).
    blocks = {"hit": {"damage": 12.0, "posture_damage": 15.0}, "shape": circle, "size": 110.0 * S, "reach": 0.0,
              "trigger_distance": 1600.0 * S, "windup_time": 1.5, "recovery_time": 0.6, "cooldown": 1.5,
              "placement": unreal.AttackPlacement_AF.ON_TARGETS, "marker_count": 3, "marker_scatter": 300.0 * S}
    # Dangerous angles: four rules laid out like spokes from the dais, the first at the target.
    angles = {"hit": {"damage": 14.0, "posture_damage": 20.0}, "shape": line, "size": 40.0 * S, "reach": 1100.0 * S,
              "trigger_distance": 1200.0 * S, "windup_time": 1.6, "recovery_time": 1.0, "cooldown": 1.8,
              "placement": unreal.AttackPlacement_AF.RADIAL, "marker_count": 4,
              "status_effect": unreal.StatusEffect_AF.DISTORTION, "status_buildup": 25.0}
    false_stairs, fracture, true_path = (unreal.TerraceMode_AF.FALSE_STAIRS, unreal.TerraceMode_AF.FRACTURE,
                                         unreal.TerraceMode_AF.TRUE_PATH)
    architect = make_enemy(
        "DA_EnemyArchitect", "MINIBOSSENEMY_3", "Architect of False Steps", unreal.EnemyRole_AF.MINI_BOSS,
        {"max_health": 700.0, "max_posture": 260.0, "move_speed": 0.0, "damage_reduction": 0.1},
        hammer, 2600.0 * S, 0.0, unreal.LinearColor(0.6, 0.5, 0.35, 1.0), unreal.Vector(1.9, 1.9, 1.9),
        weak_point(37.0, 0.0, 68.0, 22.0))
    architect.set_editor_property("stationary", True)
    architect.set_editor_property("phases", [
        terrace_phase("False Staircase", 1.0, [hammer, blocks], false_stairs, 7.0, 2.2, 3),
        terrace_phase("Terrace Fracture", 0.66, [hammer, blocks, angles], fracture, 6.0, 1.6, 2, shifts=4),
        terrace_phase("True Path", 0.33, [blocks, angles], true_path, 8.0, 3.0, 2),
    ])
    asset_library.save_loaded_asset(architect)
    log("Mini-boss " + architect.get_name())
    return architect


def parallax_phase(name, starts_below, attacks, projections, damage_scale, shuffle, look_real=False):
    """One phase of Saint Parallax with its projections."""
    entry = phase(name, starts_below, attacks)
    entry.set_editor_property("projections", projections)
    entry.set_editor_property("projection_damage_scale", damage_scale)
    entry.set_editor_property("projections_look_real", look_real)
    entry.set_editor_property("projection_shuffle_interval", shuffle)
    entry.set_editor_property("projection_ring_radius", 900.0 * S)
    return entry


def create_saint():
    """
    Dimension boss Saint Parallax (BOSSENEMY_3; GDD 15.9: a hovering figure of several displaced silhouettes, real attacks
    hidden among false projections). Its projections stand with it on a ring and show every attack it starts from their
    own places. Phases: One False Silhouette (one harmless projection, pale warnings), Multiple Projections (three, a
    quarter of the damage), Perspective Decomposition (four that look real - the shadow and the lit lens tell the Saint).
    Weak point: the central lens on its chest.
    """
    circle = unreal.TelegraphShape_AF.CIRCLE
    line = unreal.TelegraphShape_AF.LINE
    # The lens beam: a long line from the Saint to the hero.
    beam = {"hit": {"damage": 18.0, "posture_damage": 20.0}, "shape": line, "size": 60.0 * S, "reach": 1600.0 * S,
            "trigger_distance": 2000.0 * S, "windup_time": 1.5, "recovery_time": 1.0, "cooldown": 1.4,
            "status_effect": unreal.StatusEffect_AF.DISTORTION, "status_buildup": 30.0}
    # Glass shards falling onto the hero and around it.
    shards = {"hit": {"damage": 12.0, "posture_damage": 12.0}, "shape": circle, "size": 120.0 * S, "reach": 0.0,
              "trigger_distance": 2000.0 * S, "windup_time": 1.6, "recovery_time": 0.7, "cooldown": 1.6,
              "placement": unreal.AttackPlacement_AF.ON_TARGETS, "marker_count": 3, "marker_scatter": 350.0 * S}
    # The halo ring around itself, for heroes who come close.
    halo = {"hit": {"damage": 20.0, "posture_damage": 30.0}, "shape": circle, "size": 400.0 * S, "reach": 0.0,
            "trigger_distance": 450.0 * S, "windup_time": 1.6, "recovery_time": 1.0, "cooldown": 1.4}
    saint = make_enemy(
        "DA_EnemySaintParallax", "BOSSENEMY_3", "Saint Parallax", unreal.EnemyRole_AF.BOSS,
        {"max_health": 1400.0, "max_posture": 320.0, "move_speed": 0.0, "damage_reduction": 0.1},
        beam, 3000.0 * S, 0.0, unreal.LinearColor(0.75, 0.8, 0.85, 1.0), unreal.Vector(1.6, 1.6, 1.82),
        weak_point(30.0, 0.0, 72.0, 20.0))
    saint.set_editor_property("stationary", True)
    saint.set_editor_property("lens_light", True)
    saint.set_editor_property("phases", [
        parallax_phase("One False Silhouette", 1.0, [beam, shards], 1, 0.0, 12.0),
        parallax_phase("Multiple Projections", 0.66, [beam, shards, halo], 3, 0.25, 9.0),
        parallax_phase("Perspective Decomposition", 0.33, [beam, shards, halo], 4, 0.25, 6.0, look_real=True),
    ])
    asset_library.save_loaded_asset(saint)
    log("Boss " + saint.get_name())
    return saint


def create_lumar():
    """
    Dimension Guardian Aspect of Lumar: Amber Chain (GUARDIANENEMY_1; GDD 15.9: tests management of the hero resource,
    overloads abilities, punishes mindless repetition, forces the team to choose when to use ultimates, dashes and
    resource). Prototype rules (my interpretation): the Amber Domain - every action loads its key and a fully loaded key
    shorts out; Network Drain - three amber nodes seal the heart and the domain drinks the personal resource; Amber Chain
    - a cascade charges, damage slows it, an Awakening breaks it. Weak point: the turquoise core of the heart.
    """
    circle = unreal.TelegraphShape_AF.CIRCLE
    line = unreal.TelegraphShape_AF.LINE
    shock = unreal.StatusEffect_AF.SHOCK
    lash = {"hit": {"damage": 14.0, "posture_damage": 25.0}, "shape": line, "size": 70.0 * S, "reach": 1000.0 * S,
            "trigger_distance": 1050.0 * S, "windup_time": 1.3, "recovery_time": 1.2, "cooldown": 1.0,
            "status_effect": shock, "status_buildup": 30.0}
    pulse = {"hit": {"damage": 16.0, "posture_damage": 30.0}, "shape": circle, "size": 380.0 * S, "reach": 0.0,
             "trigger_distance": 380.0 * S, "windup_time": 1.6, "recovery_time": 1.4, "cooldown": 1.0}
    markers = {"hit": {"damage": 12.0, "posture_damage": 15.0}, "shape": circle, "size": 110.0 * S, "reach": 0.0,
               "trigger_distance": 1150.0 * S, "windup_time": 1.5, "recovery_time": 1.0, "cooldown": 1.0,
               "placement": unreal.AttackPlacement_AF.ON_TARGETS, "marker_count": 3, "marker_scatter": 280.0 * S,
               "status_effect": shock, "status_buildup": 40.0}
    radial = {"hit": {"damage": 14.0, "posture_damage": 20.0}, "shape": line, "size": 60.0 * S, "reach": 1100.0 * S,
              "trigger_distance": 1150.0 * S, "windup_time": 1.5, "recovery_time": 1.3, "cooldown": 1.0,
              "placement": unreal.AttackPlacement_AF.RADIAL, "marker_count": 6}

    node = make_enemy(
        "DA_EnemyLumarNode", "GUARDIANENEMY_1_NODE", "Amber Node", unreal.EnemyRole_AF.SUPPORT,
        {"max_health": 50.0, "max_posture": 999.0, "move_speed": 0.0},
        {"hit": {"damage": 0.0, "posture_damage": 0.0}, "shape": circle, "size": 30.0, "reach": 0.0,
         "trigger_distance": 0.0, "windup_time": 1.0, "recovery_time": 1.0, "cooldown": 99.0},
        0.0, 0.0, unreal.LinearColor(0.75, 0.45, 0.1, 1.0), unreal.Vector(1.0, 1.0, 0.52), weak_point(0.0, 0.0, 30.0, 15.0))
    node.set_editor_property("static_model", unreal.load_asset(ROOT + "/Art/Enemies/Lumar/SM_AmberNode"))
    asset_library.save_loaded_asset(node)

    def amber_phase(name, starts_below, attacks, overload, drain=0.0, cascade=0.0, anchors=0):
        entry = phase(name, starts_below, attacks, anchors=anchors, anchor_data=node if anchors else None, anchor_distance=700.0 * S)
        entry.set_editor_property("overload_scale", overload)
        entry.set_editor_property("resource_drain_per_second", drain)
        entry.set_editor_property("cascade_charge_time", cascade)
        entry.set_editor_property("cascade_damage", 30.0)
        return entry

    lumar = make_enemy(
        "DA_EnemyLumar", "GUARDIANENEMY_1", "Aspect of Lumar: Amber Chain", unreal.EnemyRole_AF.GUARDIAN,
        {"max_health": 1600.0, "max_posture": 650.0, "move_speed": 0.0, "damage_reduction": 0.1},
        lash, 1150.0 * S, 0.0, unreal.LinearColor(0.75, 0.45, 0.1, 1.0), unreal.Vector(3.0, 3.0, 3.0),
        weak_point(70.0, 0.0, 157.0, 35.0))
    lumar.set_editor_property("stationary", True)
    lumar.set_editor_property("amber_domain", True)
    lumar.set_editor_property("static_model", unreal.load_asset(ROOT + "/Art/Enemies/Lumar/SM_LumarHeart"))
    lumar.set_editor_property("landmark_model", unreal.load_asset(ROOT + "/Art/Enemies/Lumar/SM_LumarBeacon"))
    lumar.set_editor_property("landmark_scale", unreal.Vector(6.0, 6.0, 12.0))
    lumar.set_editor_property("phases", [
        amber_phase("Amber Pulse", 1.0, [lash, pulse, markers], 1.0),
        amber_phase("Network Drain", 0.66, [lash, markers, pulse], 1.3, drain=6.0, anchors=3),
        amber_phase("Amber Chain", 0.33, [lash, radial, pulse, markers], 1.6, cascade=16.0),
    ])
    asset_library.save_loaded_asset(lumar)
    log("Guardian " + lumar.get_name())
    return lumar


def lane_phase(name, starts_below, attacks, live, interval, warning, swap=False, false_lanes=0):
    """A phase of the Conductor: its attacks plus the rules of the signal lanes (ASignalLanes_AF) south of it."""
    entry = phase(name, starts_below, attacks)
    entry.set_editor_property("signal_lanes", True)
    entry.set_editor_property("lane_count", 8)
    entry.set_editor_property("live_lanes", live)
    entry.set_editor_property("false_lanes", false_lanes)
    entry.set_editor_property("swap_lanes", swap)
    entry.set_editor_property("lane_interval", interval)
    entry.set_editor_property("lane_warning", warning)
    # The field (108 x 108 m) starts at the Conductor's feet and runs south: every approach crosses the lanes.
    entry.set_editor_property("lane_field_offset", unreal.Vector(0.0, -1800.0 * S, 0.0))
    entry.set_editor_property("lane_field_size", unreal.Vector2D(3600.0 * S, 3600.0 * S))
    entry.set_editor_property("lane_damage_per_second", 10.0)
    entry.set_editor_property("lane_shock_per_second", 70.0)
    return entry


def create_conductor():
    """
    Mini-boss Conductor of the Thirteenth Line (MINIBOSSENEMY_1; GDD 15.9: controls the electrical routes of the combat
    area and changes which sections are safe; tests whether the player understands the Metropolis's signals).
    Phases: Route Marking (lanes warn amber, then go live), Schedule Change (live and safe lanes swap), Line Fault
    (false signals - dim flicker, dark posts - among the real ones). Weak point: the route lantern on its chest.
    """
    circle = unreal.TelegraphShape_AF.CIRCLE
    line = unreal.TelegraphShape_AF.LINE
    shock = unreal.StatusEffect_AF.SHOCK
    lash = {"hit": {"damage": 16.0, "posture_damage": 25.0}, "shape": line, "size": 70.0 * S, "reach": 900.0 * S,
            "trigger_distance": 950.0 * S, "windup_time": 1.3, "recovery_time": 1.2, "cooldown": 1.0,
            "status_effect": shock, "status_buildup": 40.0}
    baton = {"hit": {"damage": 12.0, "posture_damage": 15.0}, "shape": circle, "size": 110.0 * S, "reach": 0.0,
             "trigger_distance": 1500.0 * S, "windup_time": 1.6, "recovery_time": 1.0, "cooldown": 1.2,
             "placement": unreal.AttackPlacement_AF.ON_TARGETS, "marker_count": 2, "marker_scatter": 300.0 * S,
             "status_effect": shock, "status_buildup": 50.0}
    routes = {"hit": {"damage": 14.0, "posture_damage": 15.0}, "shape": line, "size": 50.0 * S, "reach": 1500.0 * S,
              "trigger_distance": 1500.0 * S, "windup_time": 1.6, "recovery_time": 1.2, "cooldown": 1.0,
              "placement": unreal.AttackPlacement_AF.RADIAL, "marker_count": 5, "status_effect": shock, "status_buildup": 40.0}
    conductor = make_enemy(
        "DA_EnemyConductor", "MINIBOSSENEMY_1", "Conductor of the Thirteenth Line", unreal.EnemyRole_AF.MINI_BOSS,
        {"max_health": 650.0, "max_posture": 320.0, "move_speed": 0.0},
        lash, 1800.0 * S, 0.0, unreal.LinearColor(0.22, 0.2, 0.18, 1.0), unreal.Vector(1.6, 1.6, 1.9),
        weak_point(17.0, 0.0, 68.0, 24.0))
    conductor.set_editor_property("stationary", True)
    conductor.set_editor_property("phases", [
        lane_phase("Route Marking", 1.0, [lash, baton], live=3, interval=6.5, warning=2.2),
        lane_phase("Schedule Change", 0.66, [lash, baton], live=4, interval=5.5, warning=2.0, swap=True),
        lane_phase("Line Fault", 0.33, [lash, baton, routes], live=3, interval=5.0, warning=2.0, false_lanes=2),
    ])
    asset_library.save_loaded_asset(conductor)
    log("Mini-boss " + conductor.get_name())
    return conductor


def signal_phase(name, starts_below, attacks, at_once, exposes=False):
    """A phase of the Mother Traffic Core: its attacks (each bound to a signal) and how the signals are lit."""
    entry = phase(name, starts_below, attacks)
    entry.set_editor_property("signals_at_once", at_once)
    entry.set_editor_property("signal_duration", 10.0 if at_once > 1 else 9.0)
    entry.set_editor_property("signal_exposes", exposes)
    entry.set_editor_property("expose_window", 6.0)
    return entry


def create_traffic_core(hound):
    """
    Dimension boss Mother Traffic Core (BOSSENEMY_1; GDD 15.9: a colossal hovering city node with traffic-light segments;
    red - movement is dangerous, yellow - projectiles and targeting lines, green - dash enemies and high-speed windows).
    Phases: Learning the Signals (one at a time, in order), Intersection (two at once), Network Overload (sealed;
    a signal completed cleanly opens the core). Weak point: the turquoise core between the lenses.
    """
    circle = unreal.TelegraphShape_AF.CIRCLE
    line = unreal.TelegraphShape_AF.LINE
    shock = unreal.StatusEffect_AF.SHOCK
    red, yellow, green = unreal.TrafficSignal_AF.RED, unreal.TrafficSignal_AF.YELLOW, unreal.TrafficSignal_AF.GREEN
    # Red: stop markers under the heroes - walk out of them, do not run.
    red_stop = {"hit": {"damage": 18.0, "posture_damage": 20.0}, "shape": circle, "size": 120.0 * S, "reach": 0.0,
                "trigger_distance": 1300.0 * S, "windup_time": 2.0, "recovery_time": 1.0, "cooldown": 1.0,
                "placement": unreal.AttackPlacement_AF.ON_TARGETS, "marker_count": 3, "marker_scatter": 350.0 * S,
                "required_signal": red}
    # Yellow: targeting lines from the core and reticles under the heroes.
    yellow_lines = {"hit": {"damage": 16.0, "posture_damage": 15.0}, "shape": line, "size": 45.0 * S, "reach": 1300.0 * S,
                    "trigger_distance": 1300.0 * S, "windup_time": 1.6, "recovery_time": 1.0, "cooldown": 1.0,
                    "placement": unreal.AttackPlacement_AF.RADIAL, "marker_count": 5,
                    "status_effect": shock, "status_buildup": 40.0, "required_signal": yellow}
    yellow_reticles = {"hit": {"damage": 12.0, "posture_damage": 10.0}, "shape": circle, "size": 90.0 * S, "reach": 0.0,
                       "trigger_distance": 1300.0 * S, "windup_time": 1.2, "recovery_time": 0.8, "cooldown": 1.0,
                       "placement": unreal.AttackPlacement_AF.ON_TARGETS, "marker_count": 2, "marker_scatter": 250.0 * S,
                       "status_effect": shock, "status_buildup": 40.0, "required_signal": yellow}
    # Green: dash enemies (Street Spark Hounds) and a fast headlight line.
    green_hounds = {"hit": {"damage": 6.0, "posture_damage": 6.0}, "shape": circle, "size": 70.0 * S, "reach": 0.0,
                    "trigger_distance": 1300.0 * S, "windup_time": 1.2, "recovery_time": 0.8, "cooldown": 5.0,
                    "placement": unreal.AttackPlacement_AF.ON_TARGETS, "marker_count": 2, "marker_scatter": 500.0 * S,
                    "summon_data": hound, "summon_lifetime": 30.0, "max_summons": 4, "required_signal": green}
    green_headlight = {"hit": {"damage": 20.0, "posture_damage": 25.0}, "shape": line, "size": 90.0 * S, "reach": 1300.0 * S,
                       "trigger_distance": 1300.0 * S, "windup_time": 1.0, "recovery_time": 1.0, "cooldown": 1.0,
                       "required_signal": green}
    attacks = [red_stop, yellow_lines, yellow_reticles, green_hounds, green_headlight]
    core = make_enemy(
        "DA_EnemyTrafficCore", "BOSSENEMY_1", "Mother Traffic Core", unreal.EnemyRole_AF.BOSS,
        {"max_health": 1300.0, "max_posture": 550.0, "move_speed": 0.0, "damage_reduction": 0.1},
        red_stop, 1150.0 * S, 0.0, unreal.LinearColor(0.3, 0.22, 0.12, 1.0), unreal.Vector(3.0, 3.0, 3.0),
        weak_point(70.0, 0.0, 133.0, 35.0))
    core.set_editor_property("stationary", True)
    core.set_editor_property("static_model", unreal.load_asset(ROOT + "/Art/Enemies/TrafficCore/SM_TrafficCore"))
    core.set_editor_property("phases", [
        signal_phase("Learning the Signals", 1.0, attacks, 1),
        signal_phase("Intersection", 0.66, attacks, 2),
        signal_phase("Network Overload", 0.33, attacks, 1, exposes=True),
    ])
    asset_library.save_loaded_asset(core)
    log("Boss " + core.get_name())
    return core


def phase(name, starts_below, attacks, anchors=0, anchor_data=None, anchor_distance=0.0, hazard_radius=0.0):
    """One boss phase (FBossPhase_AF)."""
    entry = unreal.BossPhase_AF()
    entry.set_editor_property("name", name)
    entry.set_editor_property("starts_below_health", starts_below)
    entry.set_editor_property("attacks", [make_attack(attack) for attack in attacks])
    entry.set_editor_property("anchor_count", anchors)
    entry.set_editor_property("anchor_data", anchor_data)
    entry.set_editor_property("anchor_distance", anchor_distance)
    entry.set_editor_property("hazard_radius", hazard_radius)
    entry.set_editor_property("hazard_effect", unreal.StatusEffect_AF.BURNING)
    entry.set_editor_property("hazard_buildup_per_second", 40.0)
    return entry


def create_warden():
    """
    Mini-boss Warden of the Celestial Chain (BOSS_001; GDD 15: a gigantic mask on a chain spine, tests movement,
    platforms, weak points and anchor cleansing). Three phases: Chain Corridor, Hooks and Anchors, Tension.
    """
    circle = unreal.TelegraphShape_AF.CIRCLE
    line = unreal.TelegraphShape_AF.LINE

    # Phase anchors: stationary enemies that keep the Warden invulnerable until they are broken.
    anchor = make_enemy(
        "DA_EnemyChainAnchor", "BOSS_001_ANCHOR", "Chain Anchor", unreal.EnemyRole_AF.SUPPORT,
        {"max_health": 45.0, "max_posture": 999.0, "move_speed": 0.0},
        {"hit": {"damage": 0.0, "posture_damage": 0.0}, "shape": circle, "size": 30.0, "reach": 0.0,
         "trigger_distance": 0.0, "windup_time": 1.0, "recovery_time": 1.0, "cooldown": 99.0},
        0.0, 0.0, unreal.LinearColor(0.3, 0.45, 0.6, 1.0), unreal.Vector(1.0, 1.0, 0.52),
        weak_point(0.0, 0.0, 10.0, 15.0))
    anchor.set_editor_property("static_model", unreal.load_asset(ROOT + "/Art/Enemies/ChainAnchor/SM_ChainAnchor"))
    asset_library.save_loaded_asset(anchor)

    sweep = {"hit": {"damage": 22.0, "posture_damage": 35.0}, "shape": circle, "size": 330.0 * S, "reach": 0.0,
             "trigger_distance": 320.0 * S, "windup_time": 1.3, "recovery_time": 1.6, "cooldown": 1.0,
             "status_effect": unreal.StatusEffect_AF.WEAKENING, "status_buildup": 60.0}

    def chain_lines(count, windup):
        """Chain corridors: lines from the Warden to the arena edge like wheel spokes, the first at the target."""
        return {"hit": {"damage": 16.0, "posture_damage": 20.0}, "shape": line, "size": 70.0 * S, "reach": 1100.0 * S,
                "trigger_distance": 1150.0 * S, "windup_time": windup, "recovery_time": 1.4, "cooldown": 1.0,
                "placement": unreal.AttackPlacement_AF.RADIAL, "marker_count": count}

    def hooks(count, windup):
        """Hooks falling from above onto the heroes (delayed ground markers)."""
        return {"hit": {"damage": 14.0, "posture_damage": 14.0}, "shape": circle, "size": 120.0 * S, "reach": 0.0,
                "trigger_distance": 1150.0 * S, "windup_time": windup, "recovery_time": 1.0, "cooldown": 0.8,
                "placement": unreal.AttackPlacement_AF.ON_TARGETS, "marker_count": count, "marker_scatter": 300.0 * S,
                "status_effect": unreal.StatusEffect_AF.BURNING, "status_buildup": 45.0}

    # Weak point: the glowing seal on the forehead of the mask, 13 m up (ranged heroes, GDD: "ranged weak points").
    warden = make_enemy(
        "DA_EnemyChainWarden", "BOSS_001", "Warden of the Celestial Chain", unreal.EnemyRole_AF.MINI_BOSS,
        {"max_health": 600.0, "max_posture": 300.0, "move_speed": 0.0},
        sweep, 1150.0 * S, 0.0, unreal.LinearColor(0.35, 0.3, 0.25, 1.0), unreal.Vector(2.0, 2.0, 2.4),
        weak_point(36.7, 0.0, 200.0, 30.0))
    warden.set_editor_property("stationary", True)
    warden.set_editor_property("phases", [
        phase("Chain Corridor", 1.0, [chain_lines(4, 1.6), sweep]),
        phase("Hooks and Anchors", 0.66, [hooks(4, 1.5), chain_lines(3, 1.6)], anchors=3, anchor_data=anchor,
              anchor_distance=750.0 * S),
        phase("Tension", 0.33, [chain_lines(6, 1.3), hooks(3, 1.3), sweep], hazard_radius=700.0 * S),
    ])
    asset_library.save_loaded_asset(warden)
    log("Mini-boss " + warden.get_name())
    return warden


# ---------------------------------------------------------------------------------------------
# Hans (GDD 12.4, 18.2)
# ---------------------------------------------------------------------------------------------

def make_node_set(name, tag):
    """Return Tree node as a small ability set that grants the node's tag."""
    node_set = make_data_asset(name, DATA_ABILITY_SETS, unreal.AbilitySet_AF)
    try:
        tags = unreal.GameplayTagContainer()
        tags.import_text('(GameplayTags=((TagName="' + tag + '")))')
        node_set.set_editor_property("granted_tags", tags)
    except Exception as error:
        unreal.log_warning("[AfterformContent] Set the tag " + tag + " on " + name + " by hand: " + str(error))
    asset_library.save_loaded_asset(node_set)
    return node_set


def load_art(path):
    """Loads an imported voxel asset (Utilities/ImportVoxelModels.py). Missing art keeps the placeholder look."""
    asset = unreal.load_asset(ART + "/" + path)
    if asset is None:
        unreal.log_warning("[AfterformContent] Missing " + ART + "/" + path + ": run Utilities/ImportVoxelModels.py first")
    return asset


def weapon(mesh_path, bone, offset, rest_rotation, keep_upright, long_axis=None, along_arm=False, swap=None):
    """
    One weapon carried by a voxel hero (FWeaponModel_AF). Offset is in the model's axes: X = left, Y = forward, Z = up.
    long_axis: the mesh axis along the weapon (unreal.WeaponAxis_AF, +Z when None); along_arm: the weapon continues the arm;
    swap: when it shows (unreal.WeaponSwap_AF, always when None).
    """
    entry = unreal.WeaponModel_AF()
    entry.set_editor_property("mesh", load_art(mesh_path))
    entry.set_editor_property("bone", bone)
    entry.set_editor_property("offset", offset)
    entry.set_editor_property("rest_rotation", rest_rotation)
    entry.set_editor_property("keep_upright", keep_upright)
    entry.set_editor_property("along_arm", along_arm)
    if long_axis is not None:
        entry.set_editor_property("long_axis", long_axis)
    if swap is not None:
        entry.set_editor_property("swap", swap)
    return entry


def set_model(hero, body_path, pose_style, weapons):
    hero.set_editor_property("body_model", load_art(body_path.replace("/SM_", "/SK_")))
    hero.set_editor_property("static_body", load_art(body_path))
    hero.set_editor_property("pose_style", pose_style)
    hero.set_editor_property("weapons", [entry for entry in weapons if entry.get_editor_property("mesh")])


# The Return Tree of each hero at the Obelisk (GDD 18.1; owner, 2026-11-12: every hero's tree has its own model):
# stone of the trunk, stone of the marks, height and girth (cm), how far the trunk winds (cm), how it leans, how the boughs
# rise, what crowns it. AObelisk_AF builds the tree of blocks from these numbers (UHeroData_AF::TreeLook).
TREE_LOOKS = {
    "Hans": ("MI_ChainIron", "MI_ForgeHotIron", 2300.0, 300.0, 0.0, 0.0, 0.55, "BLADES"),
    "Gwil": ("MI_LivingRoot", "MI_LivingCrystal", 2500.0, 230.0, 55.0, 0.10, 0.75, "STRANDS"),
    "Gark": ("MI_ObeliskStone", "MI_RiverRedGlow", 2100.0, 360.0, 0.0, 0.0, 0.30, "CAP"),
    "Lancer": ("MI_AbyssTower", "MI_RunicSeam", 3000.0, 200.0, 10.0, 0.0, 0.95, "BLADES"),
    "Nemo": ("MI_EntropyMachine", "MI_EntropyRedGlow", 2200.0, 260.0, 90.0, 0.0, 0.45, "RING"),
    "Rice": ("MI_AmberBronze", "MI_AmberGlowBlock", 2000.0, 250.0, 30.0, 0.16, 0.60, "RING"),
    "Spite": ("MI_AshBone", "MI_ChaosFracture", 2300.0, 220.0, 130.0, 0.22, 0.35, "STRANDS"),
    "Umas": ("MI_BetweenStone", "MI_SiliconCyanGlow", 2700.0, 210.0, 15.0, 0.05, 0.85, "NONE"),
    "Callisto": ("MI_ArchiveStone", "MI_MemoryGold", 2400.0, 320.0, 0.0, 0.0, 0.60, "CAP"),
    "Zart": ("MI_InterworldFloor", "MI_ArchiveSealGlow", 2200.0, 280.0, 45.0, 0.0, 0.50, "RING"),
    "Okin": ("MI_ForgeRust", "MI_MoltenCore", 2400.0, 300.0, 20.0, 0.28, 0.40, "BLADES"),
    "Frida": ("MI_FuneralIce", "MI_BellBronze", 2500.0, 240.0, 35.0, 0.08, 0.20, "STRANDS"),
}


# The hero's own look of the HUD (owner, 2026-11-16: every hero has an interface of its own theme, the rest is common):
# five tones from light to dark (0-255, as the screen shows them) and the rim around the heart (UHeroData_AF::HudTheme).
# The heart, the arc of health, the resource strip and the ability slots are drawn in them.
HUD_THEMES = {
    "Hans": ((244, 230, 196), (240, 164, 64), (186, 58, 40), (96, 26, 26), (34, 14, 16), "CHAIN"),
    "Gwil": ((246, 232, 210), (244, 132, 112), (46, 156, 156), (20, 72, 82), (10, 28, 34), "CORAL"),
    "Gark": ((236, 226, 214), (214, 70, 80), (118, 42, 62), (58, 24, 38), (20, 10, 16), "STITCHES"),
    "Lancer": ((250, 236, 200), (255, 146, 48), (200, 72, 30), (92, 30, 20), (30, 12, 10), "FLAME"),
    "Nemo": ((222, 242, 252), (96, 206, 244), (60, 96, 208), (32, 32, 104), (12, 12, 38), "MACHINE"),
    "Rice": ((252, 240, 200), (255, 196, 60), (212, 110, 30), (100, 48, 20), (34, 18, 10), "STUDS"),
    "Spite": ((240, 250, 220), (176, 222, 84), (176, 60, 150), (80, 30, 80), (26, 12, 30), "STITCHES"),
    "Umas": ((234, 240, 226), (150, 204, 222), (88, 122, 92), (44, 60, 46), (16, 22, 18), "PLAIN"),
    "Callisto": ((250, 240, 210), (238, 198, 92), (122, 82, 160), (56, 36, 88), (20, 14, 34), "STUDS"),
    "Zart": ((232, 238, 250), (172, 142, 250), (82, 72, 172), (38, 32, 90), (14, 12, 34), "STUDS"),
    "Okin": ((236, 232, 224), (222, 142, 82), (120, 110, 110), (60, 54, 56), (22, 20, 22), "MACHINE"),
    "Frida": ((250, 238, 206), (244, 194, 84), (150, 104, 70), (74, 48, 38), (30, 20, 18), "FLAME"),
}


# Existing health emblems used to seed the hero assets. Colors are already linear, as the HUD used them.
HEALTH_EMBLEMS = {
    "Hans": ("VitalHans", "Knight's Heart", (0.78, 0.08, 0.1), False),
    "Gwil": ("VitalGwil", "Coral Heart", (0.95, 0.42, 0.32), False),
    "Gark": ("VitalGarkScar", "Scarred Heart", (0.55, 0.08, 0.1), False),
    "Lancer": ("VitalLancerHeart", "Dragon Heart", (0.92, 0.38, 0.1), False),
    "Nemo": ("VitalNemo", "Power Core", (0.25, 0.82, 0.95), True),
    "Rice": ("VitalRiceHeart", "Hot Heart", (0.92, 0.32, 0.12), False),
    "Spite": ("VitalSpiteHeart", "Clockwork Heart", (0.88, 0.16, 0.42), False),
    "Umas": ("VitalUmas", "Lungs", (0.92, 0.48, 0.56), False),
    "Zart": ("VitalZartHeart", "Sealed Heart", (0.22, 0.78, 0.64), True),
    "Callisto": ("VitalCallistoHeart", "Gilded Heart", (0.95, 0.72, 0.28), False),
    "Okin": ("VitalOkin", "Gear Heart", (0.72, 0.2, 0.2), True),
    "Frida": ("VitalFridaFlame", "Inner Flame", (0.98, 0.78, 0.36), False),
}


def set_health_emblem(hero, name):
    """Seeds a hero's health emblem with its existing icon, localized title, color and arc cut."""
    key, title, color, straight = HEALTH_EMBLEMS[name]
    set_struct(hero, "health_emblem", {
        "icon": "Vital" + name, "title": unreal.NSLOCTEXT("AfterformHUD", key, title),
        "color": unreal.LinearColor(*color, 1.0), "straight": straight,
    })


def set_hud_theme(hero, name):
    """Writes the hero's own look of the HUD into its data."""
    light, bright, middle, deep, dark, rim = HUD_THEMES[name]

    def tone(rgb):
        # The table holds the tones as the screen shows them; the HUD's canvas takes linear colors and turns them back.
        def linear(value):
            value /= 255.0
            return value / 12.92 if value <= 0.04045 else ((value + 0.055) / 1.055) ** 2.4
        return unreal.LinearColor(linear(rgb[0]), linear(rgb[1]), linear(rgb[2]), 1.0)

    set_struct(hero, "hud_theme", {
        "themed": True, "light": tone(light), "bright": tone(bright), "middle": tone(middle), "deep": tone(deep),
        "dark": tone(dark), "rim": getattr(unreal.HudRim_AF, rim),
    })


def set_tree_look(hero, name):
    """Writes the look of the hero's Return Tree into its data."""
    trunk, marks, height, girth, wind, lean, rise, crown = TREE_LOOKS[name]
    set_struct(hero, "tree_look", {
        "trunk": unreal.load_asset(MATERIALS + "/" + trunk), "marks": unreal.load_asset(MATERIALS + "/" + marks),
        "height": height, "girth": girth, "wind": wind, "lean": lean, "rise": rise,
        "crown": getattr(unreal.TreeCrown_AF, crown),
    })


def create_hans():
    # Example Return Tree node: RT_HANS_A01 "Nesk Returned".
    make_node_set("DA_AbilitySetHansA01", "ReturnTree.Hans.A01")

    hans = make_data_asset("DA_HeroHans", DATA_HEROES, unreal.HeroData_AF)
    set_tree_look(hans, "Hans")
    set_hud_theme(hans, "Hans")
    set_health_emblem(hans, "Hans")
    hans.set_editor_property("hero_code", "HERO_001")
    hans.set_editor_property("display_name", "Hans")
    hans.set_editor_property("role", "Heavy swordsman: blocking, frontline pressure, broken armor")
    hans.set_editor_property("resource_name", "Resolve")
    hans.set_editor_property("resource_color", unreal.LinearColor(1.0, 0.55, 0.15, 1.0))
    hans.set_editor_property("body_color", unreal.LinearColor(0.32, 0.4, 0.48, 1.0))
    set_struct(hans, "attributes", {
        "max_health": 120.0, "max_posture": 100.0, "max_resource": 100.0, "start_resource": 0.0,
        "block_reduction": 0.8, "move_speed": 560.0 * S,
    })

    # Voxel model (Utilities/VoxToGltf.py + Utilities/ImportVoxelModels.py) and the greatsword Nesk in the right hand,
    # carried forward and up (blade = mesh +Z, Roll 60).
    set_model(hans, "Hans/SM_Hans", unreal.VoxelPoseStyle_AF.SWORD, [
        weapon("Hans/SM_Nesk", "hand_r", unreal.Vector(-20.0, 0.0, -5.0), unreal.Rotator(roll=60.0, pitch=0.0, yaw=0.0), False, long_axis=unreal.WeaponAxis_AF.PLUS_X),
    ])
    asset_library.save_loaded_asset(hans)
    log("Hero Hans")
    return hans


# ---------------------------------------------------------------------------------------------
# Gwil (GDD 12.4, 13.2, 18.3)
# ---------------------------------------------------------------------------------------------

def create_gwil():
    # Example Return Tree node: RT_GWIL_A01 "Kasken Returned".
    make_node_set("DA_AbilitySetGwilA01", "ReturnTree.Gwil.A01")

    gwil = make_data_asset("DA_HeroGwil", DATA_HEROES, unreal.HeroData_AF)
    set_tree_look(gwil, "Gwil")
    set_hud_theme(gwil, "Gwil")
    set_health_emblem(gwil, "Gwil")
    gwil.set_editor_property("hero_code", "HERO_002")
    gwil.set_editor_property("display_name", "Gwil")
    gwil.set_editor_property("role", "Scout archer: weak points, ranged pressure")
    gwil.set_editor_property("resource_name", "Focus")
    gwil.set_editor_property("resource_color", unreal.LinearColor(0.25, 1.0, 0.75, 1.0))
    gwil.set_editor_property("body_color", unreal.LinearColor(0.2, 0.4, 0.34, 1.0))
    set_struct(gwil, "attributes", {
        "max_health": 90.0, "max_posture": 70.0, "max_resource": 100.0, "start_resource": 20.0,
        "block_reduction": 0.0, "move_speed": 640.0 * S,
    })

    # Bow Kasken stays upright in the left hand with the string toward Gwil (Yaw 180);
    # quiver Dexo hangs diagonally on the back of the chest.
    set_model(gwil, "Gwil/SM_Gwil", unreal.VoxelPoseStyle_AF.BOW, [
        weapon("Gwil/SM_Kasken", "hand_l", unreal.Vector(20.0, 0.0, 0.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0), True),
        weapon("Gwil/SM_Dexo", "spine_02", unreal.Vector(0.0, -90.0, 50.0), unreal.Rotator(roll=0.0, pitch=35.0, yaw=0.0), False),
    ])
    gwil.set_editor_property("projectile_model", load_art("Gwil/SM_KaskenArrow"))
    asset_library.save_loaded_asset(gwil)
    log("Hero Gwil")
    return gwil


# ---------------------------------------------------------------------------------------------
# Gark (GDD 12.4, 13.4, 18.5) and Lancer (GDD 12.4, 13.7, 18.8)
# ---------------------------------------------------------------------------------------------

def create_gark():
    gark = make_data_asset("DA_HeroGark", DATA_HEROES, unreal.HeroData_AF)
    set_tree_look(gark, "Gark")
    set_hud_theme(gark, "Gark")
    set_health_emblem(gark, "Gark")
    gark.set_editor_property("hero_code", "CHARACTER_4")
    gark.set_editor_property("display_name", "Gark")
    gark.set_editor_property("role", "Executioner: finishing wounded targets")
    gark.set_editor_property("resource_name", "Sentence")
    gark.set_editor_property("resource_color", unreal.LinearColor(0.86, 0.18, 0.38, 1.0))
    gark.set_editor_property("body_color", unreal.LinearColor(0.3, 0.16, 0.32, 1.0))
    set_struct(gark, "attributes", {
        "max_health": 130.0, "max_posture": 110.0, "max_resource": 100.0, "start_resource": 0.0,
        "block_reduction": 0.6, "move_speed": 520.0 * S,
    })
    # The great poleaxe Trion in the right hand, carried like Nesk: forward and up (Roll 60), held at the middle.
    set_model(gark, "Gark/SM_Gark", unreal.VoxelPoseStyle_AF.SWORD, [
        weapon("Gark/SM_Trion", "hand_r", unreal.Vector(-20.0, 0.0, -5.0), unreal.Rotator(roll=14.0, pitch=0.0, yaw=0.0), False, long_axis=unreal.WeaponAxis_AF.PLUS_X),
    ])
    asset_library.save_loaded_asset(gark)
    log("Hero Gark")
    return gark


def create_lancer():
    lancer = make_data_asset("DA_HeroLancer", DATA_HEROES, unreal.HeroData_AF)
    set_tree_look(lancer, "Lancer")
    set_hud_theme(lancer, "Lancer")
    set_health_emblem(lancer, "Lancer")
    lancer.set_editor_property("hero_code", "CHARACTER_7")
    lancer.set_editor_property("display_name", "Lancer")
    lancer.set_editor_property("role", "Spearman: linear pressure, range control")
    lancer.set_editor_property("resource_name", "Impulse")
    lancer.set_editor_property("resource_color", unreal.LinearColor(0.45, 0.8, 1.0, 1.0))
    lancer.set_editor_property("body_color", unreal.LinearColor(0.22, 0.3, 0.4, 1.0))
    set_struct(lancer, "attributes", {
        "max_health": 100.0, "max_posture": 85.0, "max_resource": 100.0, "start_resource": 0.0,
        "block_reduction": 0.5, "move_speed": 600.0 * S,
    })
    # The spear Raito upright at the right side, leaning a little forward (Roll 20).
    set_model(lancer, "Lancer/SM_Lancer", unreal.VoxelPoseStyle_AF.SPEAR, [
        weapon("Lancer/SM_Raito", "hand_r", unreal.Vector(-15.0, 0.0, 0.0), unreal.Rotator(roll=20.0, pitch=0.0, yaw=0.0), False, long_axis=unreal.WeaponAxis_AF.PLUS_X),
    ])
    asset_library.save_loaded_asset(lancer)
    log("Hero Lancer")
    return lancer


# ---------------------------------------------------------------------------------------------
# Nemo (GDD 12.4, 13.5, 18.6) and Rice (GDD 12.4, 13.8, 18.9)
# ---------------------------------------------------------------------------------------------

def create_nemo():
    nemo = make_data_asset("DA_HeroNemo", DATA_HEROES, unreal.HeroData_AF)
    set_tree_look(nemo, "Nemo")
    set_hud_theme(nemo, "Nemo")
    set_health_emblem(nemo, "Nemo")
    nemo.set_editor_property("hero_code", "CHARACTER_5")
    nemo.set_editor_property("display_name", "Nemo")
    nemo.set_editor_property("role", "Hybrid robot: blaster and saber, false targets")
    nemo.set_editor_property("resource_name", "Energy Cells")
    nemo.set_editor_property("resource_color", unreal.LinearColor(1.0, 0.18, 0.12, 1.0))
    nemo.set_editor_property("body_color", unreal.LinearColor(0.32, 0.3, 0.3, 1.0))
    set_struct(nemo, "attributes", {
        "max_health": 105.0, "max_posture": 90.0, "max_resource": 5.0, "start_resource": 1.0,
        "block_reduction": 0.6, "move_speed": 600.0 * S,
    })
    # The saber Spek in the right hand, carried forward and up like Nesk (its blade is the mesh +X); the blaster Vex in the
    # left hand continues the forearm (its barrel is the mesh +X).
    set_model(nemo, "Nemo/SM_Nemo", unreal.VoxelPoseStyle_AF.HYBRID, [
        weapon("Nemo/SM_Spek", "hand_r", unreal.Vector(-15.0, 0.0, -5.0), unreal.Rotator(roll=60.0, pitch=0.0, yaw=0.0), False,
               unreal.WeaponAxis_AF.PLUS_X),
        weapon("Nemo/SM_Vex", "hand_l", unreal.Vector(15.0, 0.0, 0.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=-90.0), False,
               unreal.WeaponAxis_AF.PLUS_X, True),
    ])
    asset_library.save_loaded_asset(nemo)
    log("Hero Nemo")
    return nemo


def create_rice():
    rice = make_data_asset("DA_HeroRice", DATA_HEROES, unreal.HeroData_AF)
    set_tree_look(rice, "Rice")
    set_hud_theme(rice, "Rice")
    set_health_emblem(rice, "Rice")
    rice.set_editor_property("hero_code", "CHARACTER_8")
    rice.set_editor_property("display_name", "Rice")
    rice.set_editor_property("role", "Acrobat gunslinger: two pistols, heat control, air mobility")
    rice.set_editor_property("resource_name", "Heat")
    rice.set_editor_property("resource_color", unreal.LinearColor(1.0, 0.62, 0.15, 1.0))
    rice.set_editor_property("body_color", unreal.LinearColor(0.45, 0.3, 0.2, 1.0))
    set_struct(rice, "attributes", {
        "max_health": 85.0, "max_posture": 65.0, "max_resource": 100.0, "start_resource": 0.0,
        "block_reduction": 0.0, "move_speed": 660.0 * S,
    })
    # Lexon in the right hand, Dikon in the left: the barrels (mesh -Y) continue the forearms. The jetpack Sessil sits
    # on the back of the chest.
    set_model(rice, "Rice/SM_Rice", unreal.VoxelPoseStyle_AF.AKIMBO, [
        weapon("Rice/SM_Lexon", "hand_r", unreal.Vector(-12.0, 0.0, 0.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0), False,
               unreal.WeaponAxis_AF.PLUS_X, True),
        weapon("Rice/SM_Deacon", "hand_l", unreal.Vector(12.0, 0.0, 0.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0), False,
               unreal.WeaponAxis_AF.PLUS_X, True),
        weapon("Rice/SM_Cessil", "spine_02", unreal.Vector(0.0, -70.0, 10.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0), False),
    ])
    asset_library.save_loaded_asset(rice)
    log("Hero Rice")
    return rice


# ---------------------------------------------------------------------------------------------
# Spite (GDD 12.4, 13.9, 18.10) and Umas (GDD 12.4, 13.10, 18.11)
# ---------------------------------------------------------------------------------------------

def create_spite():
    spite = make_data_asset("DA_HeroSpite", DATA_HEROES, unreal.HeroData_AF)
    set_tree_look(spite, "Spite")
    set_hud_theme(spite, "Spite")
    set_health_emblem(spite, "Spite")
    spite.set_editor_property("hero_code", "CHARACTER_9")
    spite.set_editor_property("display_name", "Spite")
    spite.set_editor_property("role", "Jester: traps, chaos, decoys")
    spite.set_editor_property("resource_name", "Trick")
    spite.set_editor_property("resource_color", unreal.LinearColor(0.8, 0.45, 1.0, 1.0))
    spite.set_editor_property("body_color", unreal.LinearColor(0.42, 0.2, 0.4, 1.0))
    set_struct(spite, "attributes", {
        "max_health": 90.0, "max_posture": 70.0, "max_resource": 5.0, "start_resource": 0.0,
        "block_reduction": 0.0, "move_speed": 640.0 * S,
    })
    # The grenade Kumo in the right hand; the bag Moka at the left hip, its broad side along the leg.
    set_model(spite, "Spite/SM_Spite", unreal.VoxelPoseStyle_AF.THROWER, [
        weapon("Spite/SM_Kumo", "hand_r", unreal.Vector(-15.0, 0.0, 0.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0), False),
        weapon("Spite/SM_Moka", "pelvis", unreal.Vector(55.0, 0.0, -40.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=90.0), False),
    ])
    asset_library.save_loaded_asset(spite)
    log("Hero Spite")
    return spite


def create_umas():
    umas = make_data_asset("DA_HeroUmas", DATA_HEROES, unreal.HeroData_AF)
    set_tree_look(umas, "Umas")
    set_hud_theme(umas, "Umas")
    set_health_emblem(umas, "Umas")
    umas.set_editor_property("hero_code", "CHARACTER_10")
    umas.set_editor_property("display_name", "Umas")
    umas.set_editor_property("role", "Sniper: position setup, long-range execution")
    umas.set_editor_property("resource_name", "Breath")
    umas.set_editor_property("resource_color", unreal.LinearColor(0.55, 0.9, 0.85, 1.0))
    umas.set_editor_property("body_color", unreal.LinearColor(0.24, 0.3, 0.24, 1.0))
    set_struct(umas, "attributes", {
        "max_health": 90.0, "max_posture": 75.0, "max_resource": 100.0, "start_resource": 0.0,
        "block_reduction": 0.0, "move_speed": 580.0 * S,
    })
    # The rifle Lefo continues the right forearm (its barrel is the mesh +X); the bag Gibson on the back, the drone Exima
    # hovers level over the shoulders whatever the body does.
    set_model(umas, "Umas/SM_Umas", unreal.VoxelPoseStyle_AF.RIFLE, [
        weapon("Umas/SM_Lefo", "hand_r", unreal.Vector(-15.0, 0.0, 0.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=-90.0), False,
               unreal.WeaponAxis_AF.PLUS_X, True),
        weapon("Umas/SM_Gibson", "spine_02", unreal.Vector(0.0, -60.0, -20.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0), False),
        weapon("Umas/SM_Exima", "spine_02", unreal.Vector(0.0, -170.0, 230.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0), True),
    ])
    asset_library.save_loaded_asset(umas)
    log("Hero Umas")
    return umas


# ---------------------------------------------------------------------------------------------
# Callisto (GDD 12.4, 13.3, 18.4) and Zart (GDD 12.4, 13.16, 18.17)
# ---------------------------------------------------------------------------------------------

def create_callisto():
    callisto = make_data_asset("DA_HeroCallisto", DATA_HEROES, unreal.HeroData_AF)
    set_tree_look(callisto, "Callisto")
    set_hud_theme(callisto, "Callisto")
    set_health_emblem(callisto, "Callisto")
    callisto.set_editor_property("hero_code", "CHARACTER_3")
    callisto.set_editor_property("display_name", "Callisto")
    callisto.set_editor_property("role", "Hybrid commander: orders, marks, team windows")
    callisto.set_editor_property("resource_name", "Command")
    callisto.set_editor_property("resource_color", unreal.LinearColor(0.95, 0.72, 0.28, 1.0))
    callisto.set_editor_property("body_color", unreal.LinearColor(0.4, 0.16, 0.2, 1.0))
    set_struct(callisto, "attributes", {
        "max_health": 110.0, "max_posture": 100.0, "max_resource": 5.0, "start_resource": 1.0,
        "block_reduction": 0.7, "move_speed": 580.0 * S,
    })
    no_turn = unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0)
    # His two real hands hold the halberd Lasta and the shield Dirp (level, its emblem, the mesh -Y, forward). The four
    # hands floating behind his back hold the rest: the rapier Jata and the sphere Firo at the shoulders, the banner Morf
    # between the two at his neck. For the heavy blow Jata moves to the right hand in place of Lasta.
    set_model(callisto, "Callisto/SM_Callisto", unreal.VoxelPoseStyle_AF.COMMANDER, [
        weapon("Callisto/SM_Lasta", "hand_r", unreal.Vector(-15.0, 0.0, 0.0), unreal.Rotator(roll=20.0, pitch=0.0, yaw=0.0), False,
               unreal.WeaponAxis_AF.PLUS_X, swap=unreal.WeaponSwap_AF.HIDDEN_IN_HEAVY),
        weapon("Callisto/SM_Dirp", "hand_l", unreal.Vector(25.0, 0.0, 0.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0), True),
        weapon("Callisto/SM_Jata", "float_r1", unreal.Vector(0.0, 0.0, 0.0), no_turn, False,
               unreal.WeaponAxis_AF.PLUS_X, swap=unreal.WeaponSwap_AF.HIDDEN_IN_HEAVY),
        weapon("Callisto/SM_Jata", "hand_r", unreal.Vector(-15.0, 0.0, 0.0), no_turn, False, unreal.WeaponAxis_AF.PLUS_X, along_arm=True,
               swap=unreal.WeaponSwap_AF.ONLY_IN_HEAVY),
        weapon("Callisto/SM_Morf", "float_l2", unreal.Vector(-25.0, 0.0, 0.0), no_turn, False),
        weapon("Callisto/SM_Firo", "float_l1", unreal.Vector(0.0, 0.0, 35.0), no_turn, True),
    ])
    asset_library.save_loaded_asset(callisto)
    log("Hero Callisto")
    return callisto


def create_zart():
    zart = make_data_asset("DA_HeroZart", DATA_HEROES, unreal.HeroData_AF)
    set_tree_look(zart, "Zart")
    set_hud_theme(zart, "Zart")
    set_health_emblem(zart, "Zart")
    zart.set_editor_property("hero_code", "CHARACTER_16")
    zart.set_editor_property("display_name", "Zart")
    zart.set_editor_property("role", "Anomaly caretaker: stabilization, hazard control")
    zart.set_editor_property("resource_name", "Stability")
    zart.set_editor_property("resource_color", unreal.LinearColor(0.85, 0.8, 0.5, 1.0))
    zart.set_editor_property("body_color", unreal.LinearColor(0.3, 0.26, 0.2, 1.0))
    set_struct(zart, "attributes", {
        "max_health": 115.0, "max_posture": 95.0, "max_resource": 5.0, "start_resource": 0.0,
        "block_reduction": 0.6, "move_speed": 540.0 * S,
    })
    # The pole Nori (along the mesh +X) upright at the right side; the great backpack Musta on the back.
    set_model(zart, "Zart/SM_Zart", unreal.VoxelPoseStyle_AF.STAFF, [
        weapon("Zart/SM_Nori", "hand_r", unreal.Vector(-15.0, 0.0, 0.0), unreal.Rotator(roll=20.0, pitch=0.0, yaw=0.0), False,
               unreal.WeaponAxis_AF.PLUS_X),
        weapon("Zart/SM_Musta", "spine_02", unreal.Vector(0.0, -130.0, 0.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0), False),
    ])
    asset_library.save_loaded_asset(zart)
    log("Hero Zart")
    return zart


# ---------------------------------------------------------------------------------------------
# Okin (GDD 12.4, 13.26, 18.27) and Frida (GDD 12.4, 13.6, 18.7)
# ---------------------------------------------------------------------------------------------

def create_okin():
    okin = make_data_asset("DA_HeroOkin", DATA_HEROES, unreal.HeroData_AF)
    set_tree_look(okin, "Okin")
    set_hud_theme(okin, "Okin")
    set_health_emblem(okin, "Okin")
    okin.set_editor_property("hero_code", "CHARACTER_26")
    okin.set_editor_property("display_name", "Okin")
    okin.set_editor_property("role", "Leader: mechanical arm, team pressure")
    okin.set_editor_property("resource_name", "Authority")
    okin.set_editor_property("resource_color", unreal.LinearColor(0.9, 0.3, 0.2, 1.0))
    okin.set_editor_property("body_color", unreal.LinearColor(0.72, 0.68, 0.64, 1.0))
    set_struct(okin, "attributes", {
        "max_health": 125.0, "max_posture": 120.0, "max_resource": 100.0, "start_resource": 0.0,
        "block_reduction": 0.6, "move_speed": 520.0 * S,
    })
    # Toria is his left arm, part of the model: he carries nothing.
    set_model(okin, "Okin/SM_Okin", unreal.VoxelPoseStyle_AF.MECH_ARM, [])
    asset_library.save_loaded_asset(okin)
    log("Hero Okin")
    return okin


def create_frida():
    frida = make_data_asset("DA_HeroFrida", DATA_HEROES, unreal.HeroData_AF)
    set_tree_look(frida, "Frida")
    set_hud_theme(frida, "Frida")
    set_health_emblem(frida, "Frida")
    frida.set_editor_property("hero_code", "CHARACTER_6")
    frida.set_editor_property("display_name", "Frida")
    frida.set_editor_property("role", "Cleansing priestess: protection, status counterplay")
    frida.set_editor_property("resource_name", "Grace")
    frida.set_editor_property("resource_color", unreal.LinearColor(0.95, 0.85, 0.55, 1.0))
    frida.set_editor_property("body_color", unreal.LinearColor(0.82, 0.8, 0.74, 1.0))
    set_struct(frida, "attributes", {
        "max_health": 95.0, "max_posture": 80.0, "max_resource": 5.0, "start_resource": 1.0,
        "block_reduction": 0.5, "move_speed": 580.0 * S,
    })
    # The censer Oriss hangs from the right hand, the bell Ashel from the left: both stay upright whatever the arm does.
    no_turn = unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0)
    set_model(frida, "Frida/SM_Frida", unreal.VoxelPoseStyle_AF.CENSER, [
        weapon("Frida/SM_Oriss", "hand_r", unreal.Vector(-20.0, 0.0, -30.0), no_turn, True),
        weapon("Frida/SM_Ashel", "hand_l", unreal.Vector(20.0, 0.0, -30.0), no_turn, True),
    ])
    asset_library.save_loaded_asset(frida)
    log("Hero Frida")
    return frida


# ---------------------------------------------------------------------------------------------
# Blueprints
# ---------------------------------------------------------------------------------------------

def make_blueprint(name, folder, parent_class):
    factory = unreal.BlueprintFactory()
    factory.set_editor_property("parent_class", parent_class)
    blueprint = recreate_asset(name, folder, unreal.Blueprint, factory)
    unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
    return blueprint


def make_hero_blueprint(name, parent_class, hero_data):
    blueprint = make_blueprint(name, BLUEPRINTS + "/Characters", parent_class)
    defaults = unreal.get_default_object(blueprint.generated_class())
    defaults.set_editor_property("hero_data", hero_data)
    unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
    asset_library.save_loaded_asset(blueprint)
    return blueprint


def create_blueprints(hans, gwil, gark, lancer, nemo, rice, spite, umas, callisto, zart, okin, frida):
    hero_blueprint = make_hero_blueprint("BP_HeroHans", unreal.HeroCharacter_AF, hans)
    gwil_blueprint = make_hero_blueprint("BP_HeroGwil", unreal.GwilCharacter_AF, gwil)
    gark_blueprint = make_hero_blueprint("BP_HeroGark", unreal.GarkCharacter_AF, gark)
    lancer_blueprint = make_hero_blueprint("BP_HeroLancer", unreal.LancerCharacter_AF, lancer)
    nemo_blueprint = make_hero_blueprint("BP_HeroNemo", unreal.NemoCharacter_AF, nemo)
    rice_blueprint = make_hero_blueprint("BP_HeroRice", unreal.RiceCharacter_AF, rice)
    spite_blueprint = make_hero_blueprint("BP_HeroSpite", unreal.SpiteCharacter_AF, spite)
    umas_blueprint = make_hero_blueprint("BP_HeroUmas", unreal.UmasCharacter_AF, umas)
    callisto_blueprint = make_hero_blueprint("BP_HeroCallisto", unreal.CallistoCharacter_AF, callisto)
    zart_blueprint = make_hero_blueprint("BP_HeroZart", unreal.ZartCharacter_AF, zart)
    okin_blueprint = make_hero_blueprint("BP_HeroOkin", unreal.OkinCharacter_AF, okin)
    frida_blueprint = make_hero_blueprint("BP_HeroFrida", unreal.FridaCharacter_AF, frida)

    enemy_blueprint = make_blueprint("BP_Enemy", BLUEPRINTS + "/Enemies", unreal.EnemyCharacter_AF)
    asset_library.save_loaded_asset(enemy_blueprint)

    mode_blueprint = make_blueprint("BP_GameMode", BLUEPRINTS + "/Core", unreal.GameMode_AF)
    mode_defaults = unreal.get_default_object(mode_blueprint.generated_class())
    mode_defaults.set_editor_property("default_pawn_class", hero_blueprint.generated_class())
    unreal.BlueprintEditorLibrary.compile_blueprint(mode_blueprint)
    asset_library.save_loaded_asset(mode_blueprint)

    log("Blueprints created")
    heroes = (hero_blueprint, gwil_blueprint, gark_blueprint, lancer_blueprint, nemo_blueprint, rice_blueprint, spite_blueprint, umas_blueprint,
              callisto_blueprint, zart_blueprint, okin_blueprint, frida_blueprint)
    return heroes, enemy_blueprint, mode_blueprint


def make_hero_pedestals(hero_blueprints, y):
    """
    The hero pedestals in a row at Y (human scale, like the maps' V()): Hans and Gwil in the middle, Gark and Lancer
    outside them, then Nemo and Rice, Spite and Umas, Callisto and Zart, Okin and Frida at the ends.
    """
    hans_blueprint, gwil_blueprint, gark_blueprint, lancer_blueprint, nemo_blueprint, rice_blueprint, spite_blueprint, umas_blueprint, \
        callisto_blueprint, zart_blueprint, okin_blueprint, frida_blueprint = hero_blueprints
    for x, blueprint, name, color in ((-450.0, hans_blueprint, "Hans", unreal.LinearColor(1.0, 0.55, 0.15, 1.0)),
                                      (450.0, gwil_blueprint, "Gwil", unreal.LinearColor(0.25, 1.0, 0.75, 1.0)),
                                      (-900.0, gark_blueprint, "Gark", unreal.LinearColor(0.86, 0.18, 0.38, 1.0)),
                                      (900.0, lancer_blueprint, "Lancer", unreal.LinearColor(0.45, 0.8, 1.0, 1.0)),
                                      (-1350.0, nemo_blueprint, "Nemo", unreal.LinearColor(1.0, 0.18, 0.12, 1.0)),
                                      (1350.0, rice_blueprint, "Rice", unreal.LinearColor(1.0, 0.62, 0.15, 1.0)),
                                      (-1800.0, spite_blueprint, "Spite", unreal.LinearColor(0.8, 0.45, 1.0, 1.0)),
                                      (1800.0, umas_blueprint, "Umas", unreal.LinearColor(0.55, 0.9, 0.85, 1.0)),
                                      (-2250.0, callisto_blueprint, "Callisto", unreal.LinearColor(0.95, 0.72, 0.28, 1.0)),
                                      (2250.0, zart_blueprint, "Zart", unreal.LinearColor(0.85, 0.8, 0.5, 1.0)),
                                      (-2700.0, okin_blueprint, "Okin", unreal.LinearColor(0.9, 0.3, 0.2, 1.0)),
                                      (2700.0, frida_blueprint, "Frida", unreal.LinearColor(0.95, 0.85, 0.55, 1.0))):
        make_hero_pedestal(unreal.Vector(x * S, y * S, 0.0), blueprint, name, color)


# ---------------------------------------------------------------------------------------------
# Test arena
# ---------------------------------------------------------------------------------------------

def spawn(actor_class, location, rotation=None):
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    return actors.spawn_actor_from_class(actor_class, location, rotation or unreal.Rotator(0.0, 0.0, 0.0))


def spawn_block(mesh, material, location, scale, label, rotation=None):
    actor = spawn(unreal.StaticMeshActor, location, rotation)
    component = actor.static_mesh_component
    component.set_static_mesh(mesh)
    component.set_material(0, material)
    actor.set_actor_scale3d(scale)
    actor.set_actor_label(label)
    return actor


def make_spawner(location, entries, radius, label, enemy_class):
    spawner = spawn(unreal.EnemySpawner_AF, location)
    wave = []
    for data, count in entries:
        entry = unreal.SpawnEntry_AF()
        entry.set_editor_property("enemy_data", data)
        entry.set_editor_property("count", count)
        wave.append(entry)
    spawner.set_editor_property("wave", wave)
    spawner.set_editor_property("spawn_radius", radius)
    spawner.set_editor_property("enemy_class", enemy_class)
    spawner.set_actor_label(label)
    return spawner


def make_hero_pedestal(location, hero_blueprint, hero_name, color, rotation=None, shell=False):
    pedestal = spawn(unreal.HeroSwitchPoint_AF, location, rotation)
    pedestal.set_editor_property("hero_class", hero_blueprint.generated_class())
    pedestal.set_editor_property("hero_name", hero_name)
    pedestal.set_editor_property("crystal_color", color)
    pedestal.set_editor_property("show_shell", shell)
    pedestal.set_actor_label("HeroPedestal" + hero_name)
    return pedestal


def fill_hero_cards():
    """Writes the cards of the Circle of Embodiment into the hero data."""
    for name, (weapons, style, dimension, soul) in HERO_CARDS.items():
        data = unreal.load_asset(DATA_HEROES + "/DA_Hero" + name)
        data.set_editor_property("weapon_names", weapons)
        data.set_editor_property("style", style)
        data.set_editor_property("native_dimension", dimension)
        data.set_editor_property("soul_feature", soul)
        asset_library.save_loaded_asset(data)


def create_echo_dummy():
    """Echo dummy of the Trial Ground (GDD 8.1): the echo of a Chain Worker that stands still and only takes hits."""
    never = {"hit": {"damage": 0.0, "posture_damage": 0.0}, "shape": unreal.TelegraphShape_AF.CIRCLE, "size": 100.0, "reach": 0.0,
             "trigger_distance": 0.0, "windup_time": 1.0, "recovery_time": 1.0, "cooldown": 60.0}
    dummy = make_enemy("DA_EnemyEchoDummy", "ENEMY_ECHO", "Echo Dummy", unreal.EnemyRole_AF.FRONTLINE,
                       {"max_health": 100000.0, "max_posture": 100000.0, "move_speed": 0.0}, never, 0.0, 0.0,
                       unreal.LinearColor(0.3, 0.8, 0.75, 1.0), unreal.Vector(1.0, 1.0, 1.0), weak_point(18.0, 0.0, 70.0, 24.0))
    dummy.set_editor_property("body_model", unreal.load_asset(ROOT + "/Art/Enemies/ChainWorker/SK_ChainWorker"))
    dummy.set_editor_property("static_body", unreal.load_asset(ROOT + "/Art/Enemies/ChainWorker/SM_ChainWorker"))
    dummy.set_editor_property("echo_dummy", True)
    asset_library.save_loaded_asset(dummy)
    return dummy


def create_interworld_map(dummy, hero_blueprints, enemy_blueprint, mode_blueprint):
    """The Abode of Echoes (GDD 8.1): the look comes from Utilities/InterworldLook.py, the working parts are placed here. Distances in meters."""
    level_subsystem = open_clean_map(INTERWORLD_MAP_PATH)
    InterworldLook.dress_interworld()

    def M(x, y, z=0.0):
        return unreal.Vector(x * 100.0, y * 100.0, z * 100.0)

    # The player wakes on the Arrival ground in the south, looking north at the Well.
    start = spawn(unreal.PlayerStart, M(0.0, -100.0, 3.2), unreal.Rotator(roll=0.0, pitch=0.0, yaw=90.0))
    start.set_actor_label("PlayerStart")

    # The heroes rest about the place (owner, 2026-11-12: no pedestals): each at a spot of its own, in a pose of its own,
    # turned to what it watches. A player who comes up and presses Interact goes into the hero.
    names = ("Hans", "Gwil", "Gark", "Lancer", "Nemo", "Rice", "Spite", "Umas", "Callisto", "Zart", "Okin", "Frida")
    colors = ((1.0, 0.55, 0.15), (0.25, 1.0, 0.75), (0.86, 0.18, 0.38), (0.45, 0.8, 1.0), (1.0, 0.18, 0.12), (1.0, 0.62, 0.15),
              (0.8, 0.45, 1.0), (0.55, 0.9, 0.85), (0.95, 0.72, 0.28), (0.85, 0.8, 0.5), (0.9, 0.3, 0.2), (0.95, 0.85, 0.55))
    # (x, y, pose, what it looks at)
    places = ((-13.0, -84.0, "HubKneel", (0.0, -100.0)), (14.0, -82.0, "HubWatch", (0.0, 0.0)),
              (-36.0, -24.0, "HubSit", (0.0, 0.0)), (36.0, -26.0, "HubLean", (0.0, -60.0)),
              (-42.0, 20.0, "", (-104.0, 0.0)), (40.0, 24.0, "HubSit", (0.0, 0.0)),
              (-13.0, 91.0, "HubLean", (0.0, 100.0)), (12.0, 90.0, "HubKneel", (0.0, 100.0)),
              (-11.0, 112.0, "HubWatch", (0.0, 200.0)), (12.0, 110.0, "HubSit", (0.0, 100.0)),
              (-80.0, 13.0, "", (-104.0, 0.0)), (80.0, -13.0, "HubKneel", (104.0, 0.0)))
    for index, name in enumerate(names):
        x, y, pose, (look_x, look_y) = places[index]
        yaw = math.degrees(math.atan2(look_y - y, look_x - x))
        color = unreal.LinearColor(colors[index][0], colors[index][1], colors[index][2], 1.0)
        resident = make_hero_pedestal(M(x, y), hero_blueprints[index], name, color, unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw))
        resident.set_editor_property("resident", True)
        resident.set_editor_property("rest_pose", pose)
        resident.set_editor_property("use_radius", 520.0)
        resident.set_actor_label("Resident" + name)

    for x, y, text in ((104.0, -24.0, "Return Tree: press the use key at the trunk"), (-104.0, -22.0, "Trial Ground: echo dummies"),
                       (0.0, -26.0, "The Well: stand on its seal to begin the attempt")):
        label = spawn(unreal.HubLabel_AF, M(x, y, 7.0))
        label.set_editor_property("label_text", text)
        label.set_actor_label("Label" + str(int(x)) + "_" + str(int(y)))

    # Echo dummies in a line on the Trial Ground; nobody fights here unless they want to.
    for index in range(3):
        make_spawner(M(-116.0, -12.0 + index * 12.0), [(dummy, 1)], 0.0, "SpawnerEchoDummy" + str(index), enemy_blueprint.generated_class())

    # The Well in the middle: falling into it starts the run (in co-op, once everyone stands by it). Everywhere else the
    # place only gives the hero back; the fall zone lies close under the island, so the mist under it is in sight.
    edge = spawn(unreal.ImmersionEdge_AF, M(0.0, 0.0, -22.0))
    edge.set_editor_property("extent", unreal.Vector(1700.0, 1700.0, 700.0))
    edge.set_editor_property("ready_spot", unreal.Vector(0.0, 0.0, 600.0))
    edge.set_editor_property("wait_spot", unreal.Vector(0.0, -2700.0, 400.0))
    edge.set_editor_property("obelisk_spot", unreal.Vector(10400.0, 0.0, 0.0))
    edge.set_editor_property("resume_spot", unreal.Vector(-3000.0, 4000.0, 0.0))
    edge.set_editor_property("finale_spot", unreal.Vector(3000.0, 4000.0, 0.0))
    edge.set_actor_label("ImmersionEdge")
    abyss = spawn(unreal.FallZone_AF, M(0.0, 0.0, -68.0))
    abyss.set_editor_property("extent", unreal.Vector(60000.0, 60000.0, 2000.0))
    abyss.set_editor_property("harmless", True)
    abyss.set_actor_label("HarmlessAbyss")

    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    world.get_world_settings().set_editor_property("default_game_mode", mode_blueprint.generated_class())
    level_subsystem.save_current_level()
    log("Map " + INTERWORLD_MAP_PATH)


def make_goal(location, yaw, elite, boss):
    """The goal of a dimension (GDD 9.1): the elite, or the boss in the culmination. The exits gather at this place, facing the player start."""
    goal = spawn(unreal.DimensionGoal_AF, location, unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw))
    goal.set_editor_property("elite_enemy", elite)
    goal.set_editor_property("boss_enemy", boss)
    goal.set_actor_label("DimensionGoal")
    return goal


def create_abyss_map(mode_blueprint):
    """The Abyss of Broken Forms (GDD 8.2): heroes start 300 m above the floor. The floor and the portals come from the seed at run time."""
    level_subsystem = open_clean_map(ABYSS_MAP_PATH)
    AbyssLook.dress_abyss()
    for index, (x, y) in enumerate(((-300.0, -300.0), (300.0, -300.0), (-300.0, 300.0), (300.0, 300.0))):
        start = spawn(unreal.PlayerStart, unreal.Vector(x, y, 30000.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=90.0))
        start.set_actor_label("PlayerStart" + str(index))
    director = spawn(unreal.AbyssDirector_AF, unreal.Vector(0.0, 0.0, 0.0))
    director.set_actor_label("AbyssDirector")

    # After the landing a fall only brings the hero back.
    # Deep under the floor (2026-11-09): a hero who walks off the way sees the fall before the void sets them down again.
    abyss = spawn(unreal.FallZone_AF, unreal.Vector(0.0, 0.0, -22000.0))
    abyss.set_editor_property("extent", unreal.Vector(80000.0, 80000.0, 2000.0))
    abyss.set_editor_property("harmless", True)
    abyss.set_actor_label("HarmlessAbyss")

    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    world.get_world_settings().set_editor_property("default_game_mode", mode_blueprint.generated_class())
    level_subsystem.save_current_level()
    log("Map " + ABYSS_MAP_PATH)


def create_map(enemies, hero_blueprints, enemy_blueprint, mode_blueprint):
    level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if asset_library.does_asset_exist(MAP_PATH):
        # Reuse the map: remove everything this script placed before, then place it again.
        if not level_subsystem.load_level(MAP_PATH):
            raise RuntimeError("Could not load the map " + MAP_PATH)
        for actor in actor_subsystem.get_all_level_actors():
            if not isinstance(actor, (unreal.WorldSettings, unreal.Brush)):
                actor_subsystem.destroy_actor(actor)
    elif not level_subsystem.new_level(MAP_PATH):
        raise RuntimeError("Could not create the map " + MAP_PATH)

    cube = unreal.load_asset("/Engine/BasicShapes/Cube.Cube")
    cylinder = unreal.load_asset("/Engine/BasicShapes/Cylinder.Cylinder")
    floor_material = load_material("MI_ForgeFloor")
    stone_material = load_material("MI_ChainIron")
    rune_material = load_material("MI_MemoryGold")
    rift_material = load_material("MI_ForgeHotIron")

    def V(x, y, z):
        """Human-scale position or size, converted to the GDD scale."""
        return unreal.Vector(x * S, y * S, z * S)

    # Ground: an 80 x 80 m stone plate at human scale (240 x 240 m at the GDD scale). Its thickness stays 1 m.
    spawn_block(cube, floor_material, unreal.Vector(0.0, 0.0, -50.0), unreal.Vector(80.0 * S, 80.0 * S, 1.0), "Floor")

    # Landmarks visible from far away (GDD 4.6): a tall central obelisk and broken pillars.
    spawn_block(cylinder, stone_material, V(0.0, 900.0, 600.0), V(3.0, 3.0, 12.0), "ObeliskOfReturn")
    spawn_block(cube, rune_material, V(0.0, 900.0, 1250.0), V(1.2, 1.2, 1.2), "ObeliskRune", unreal.Rotator(roll=45.0, pitch=45.0, yaw=0.0))
    pillars = [(1800.0, 1200.0, 6.0), (-1600.0, -900.0, 4.0), (900.0, -1900.0, 7.0), (-2200.0, 1700.0, 5.0),
               (2600.0, -800.0, 3.0), (-600.0, 2600.0, 6.0), (3200.0, 2400.0, 8.0), (-3000.0, -2600.0, 7.0)]
    for index, (x, y, height) in enumerate(pillars):
        spawn_block(cylinder, stone_material, V(x, y, height * 50.0), V(1.6, 1.6, height), "Pillar" + str(index))

    # Low cover walls and a red rift line marking the danger side of the arena.
    spawn_block(cube, stone_material, V(1200.0, -400.0, 60.0), V(4.0, 0.6, 1.2), "CoverWall0", unreal.Rotator(roll=0.0, pitch=0.0, yaw=30.0))
    spawn_block(cube, stone_material, V(-1100.0, 600.0, 60.0), V(4.0, 0.6, 1.2), "CoverWall1", unreal.Rotator(roll=0.0, pitch=0.0, yaw=-20.0))
    spawn_block(cube, rift_material, unreal.Vector(-2400.0 * S, 0.0, 2.0), unreal.Vector(0.4 * S, 30.0 * S, 0.05), "RiftLine")

    # Raised platform for vertical movement (the step needs a jump).
    spawn_block(cube, stone_material, V(-2600.0, -1600.0, 100.0), V(6.0, 6.0, 2.0), "Platform")
    spawn_block(cube, stone_material, V(-2050.0, -1600.0, 40.0), V(2.0, 3.0, 0.8), "PlatformStep")

    # Climbing course next to the start (Space in front of an obstacle climbs it, every hero can):
    # a low crate (2.4 m), a tall crate (4.5 m), a thin fence (4 m high, 0.6 m thick: vaulted over)
    # and a wall that is too high to climb (8 m), so the limit is easy to see.
    crate_material = load_material("MI_ForgeRust")
    spawn_block(cube, crate_material, V(300.0, 250.0, 40.0), V(1.0, 1.0, 0.8), "CrateLow")
    spawn_block(cube, crate_material, V(650.0, 300.0, 75.0), V(1.2, 1.2, 1.5), "CrateTall")
    spawn_block(cube, stone_material, V(-500.0, 300.0, 200.0 / 3.0), V(5.0, 0.2, 4.0 / 3.0), "Fence")
    spawn_block(cube, stone_material, V(-500.0, 800.0, 400.0 / 3.0), V(3.0, 1.0, 8.0 / 3.0), "WallTooHigh")

    # Hazardous zone (GDD 14.20): a toxic slag vent. Standing in it builds up Poison; leaving it is the counterplay.
    vent = spawn(unreal.StatusZone_AF, V(1600.0, -1400.0, 1.0))
    vent.set_editor_property("effect", unreal.StatusEffect_AF.POISON)
    vent.set_editor_property("buildup_per_second", 45.0)
    vent.set_editor_property("radius", 300.0 * S)
    vent.set_actor_label("ToxicVent")

    # Light, sky, furnaces, fire seams and chains of the Forge.
    ForgeLook.dress_forge()

    start = spawn(unreal.PlayerStart, V(0.0, -300.0, 120.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=90.0))
    start.set_actor_label("PlayerStart")

    # Hero pedestals on both sides of the start: stand next to one and press F to switch heroes.
    make_hero_pedestals(hero_blueprints, -250.0)

    (chain_worker, forge_overseer, furnace_shooter, spark_runner, chain_herald, chain_warden, talos, tarvel,
     anchor_acolyte, hook_executioner) = enemies
    make_spawner(V(0.0, 2200.0, 0.0), [(chain_worker, 3)], 450.0 * S, "SpawnerFrontline", enemy_blueprint.generated_class())
    # The Anchor Acolyte chains the heavy group together: break it first.
    make_spawner(V(2600.0, 600.0, 0.0), [(forge_overseer, 1), (furnace_shooter, 2), (anchor_acolyte, 1)], 600.0 * S,
                 "SpawnerHeavyAndRanged", enemy_blueprint.generated_class())
    # The Hook-Executioner waits 12 m from the west edge of the ground: whoever it hooks near the edge goes over it.
    make_spawner(V(-3600.0, 400.0, 0.0), [(hook_executioner, 1)], 50.0 * S, "SpawnerHookExecutioner", enemy_blueprint.generated_class())

    # The abyss under the whole area: falling off the ground costs 15% health and returns the hero to the last ground.
    abyss = spawn(unreal.FallZone_AF, unreal.Vector(0.0, 0.0, -2600.0))
    abyss.set_editor_property("extent", unreal.Vector(60000.0, 60000.0, 2000.0))
    abyss.set_actor_label("Abyss")
    make_spawner(V(-1800.0, 2200.0, 0.0), [(spark_runner, 3)], 400.0 * S, "SpawnerFlankers", enemy_blueprint.generated_class())
    # The elite stands apart, far from the start, so the player chooses when to take it on.
    make_spawner(V(2400.0, 2800.0, 0.0), [(chain_herald, 1)], 50.0 * S, "SpawnerElite", enemy_blueprint.generated_class())

    # Boss arena in the far corner (GDD 15: the Warden tests movement, platforms, weak points, anchors):
    # a dark round floor 66 m across, standing stones on its edge, and three platforms (2.4 m) near the Warden -
    # islands that stay safe when the middle of the arena catches fire in the last phase.
    boss_center = (2800.0, -2800.0)
    boss_floor = load_material("MI_ForgeArenaFloor")
    spawn_block(cylinder, boss_floor, V(boss_center[0], boss_center[1], 1.0), V(22.0, 22.0, 0.02), "BossArenaFloor")
    for index in range(12):
        angle = math.radians(index * 30.0 + 15.0)
        x = boss_center[0] + math.cos(angle) * 1140.0
        y = boss_center[1] + math.sin(angle) * 1140.0
        spawn_block(cube, stone_material, V(x, y, 80.0), V(0.9, 0.9, 1.6), "BossArenaStone" + str(index),
                    unreal.Rotator(roll=0.0, pitch=0.0, yaw=index * 30.0))
    for index in range(3):
        angle = math.radians(index * 120.0 + 60.0)
        x = boss_center[0] + math.cos(angle) * 233.0
        y = boss_center[1] + math.sin(angle) * 233.0
        spawn_block(cube, crate_material, V(x, y, 40.0), V(1.4, 1.4, 0.8), "BossIsland" + str(index))
    make_spawner(V(boss_center[0], boss_center[1], 0.0), [(chain_warden, 1)], 0.0, "SpawnerBoss", enemy_blueprint.generated_class())

    # Arena of the dimension boss Talos Varlo in the opposite corner: a scorched floor 66 m across ringed by
    # forge stones. One of the old pillars stands inside it - cover against the chain grabs.
    talos_center = (-2850.0, -2850.0)
    forge_floor = load_material("MI_ForgeArenaFloor")
    spawn_block(cylinder, forge_floor, V(talos_center[0], talos_center[1], 1.0), V(22.0, 22.0, 0.02), "TalosArenaFloor")
    for index in range(10):
        angle = math.radians(index * 36.0)
        x = talos_center[0] + math.cos(angle) * 1140.0
        y = talos_center[1] + math.sin(angle) * 1140.0
        spawn_block(cube, rift_material, V(x, y, 60.0), V(1.0, 1.0, 1.2), "TalosArenaStone" + str(index),
                    unreal.Rotator(roll=0.0, pitch=0.0, yaw=index * 36.0))
    make_spawner(V(talos_center[0], talos_center[1], 0.0), [(talos, 1)], 0.0, "SpawnerTalos", enemy_blueprint.generated_class())

    # Platform of the Dimension Guardian Aspect of Tarvel beyond the north edge (GDD 15.12: few common enemies, the
    # Guardian changes how the whole area reads): a ground extension 40 x 30 m, a pale chain-gold floor 66 m across,
    # chain posts on its edge. Its pillar of light is seen from the start, straight ahead.
    tarvel_center = (0.0, 5500.0)
    spawn_block(cube, floor_material, V(0.0, 5450.0, -50.0 / S), unreal.Vector(44.0 * S, 31.0 * S, 1.0), "GuardianGround")
    chain_floor = load_material("MI_ForgeChainGold")
    spawn_block(cylinder, chain_floor, V(tarvel_center[0], tarvel_center[1], 1.0), V(22.0, 22.0, 0.02), "GuardianArenaFloor")
    for index in range(16):
        angle = math.radians(index * 22.5)
        x = tarvel_center[0] + math.cos(angle) * 1140.0
        y = tarvel_center[1] + math.sin(angle) * 1140.0
        spawn_block(cylinder, stone_material, V(x, y, 150.0), V(0.5, 0.5, 3.0), "GuardianChainPost" + str(index))
    make_spawner(V(tarvel_center[0], tarvel_center[1], 0.0), [(tarvel, 1)], 0.0, "SpawnerGuardian", enemy_blueprint.generated_class())

    # During a run: the elite is the goal, Talos Varlo the culmination; the exits gather on the open ground north of the start.
    make_goal(unreal.Vector(3000.0, 4800.0, 0.0), -90.0, chain_herald, talos)

    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    world.get_world_settings().set_editor_property("default_game_mode", mode_blueprint.generated_class())

    level_subsystem.save_current_level()
    log("Map " + MAP_PATH)


def open_clean_map(path):
    """Loads a map this script made before and removes what it placed, or creates the map."""
    level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if asset_library.does_asset_exist(path):
        if not level_subsystem.load_level(path):
            raise RuntimeError("Could not load the map " + path)
        for actor in actor_subsystem.get_all_level_actors():
            if not isinstance(actor, (unreal.WorldSettings, unreal.Brush)):
                actor_subsystem.destroy_actor(actor)
    elif not level_subsystem.new_level(path):
        raise RuntimeError("Could not create the map " + path)
    return level_subsystem


def create_amber_map(amber, hero_blueprints, enemy_blueprint, mode_blueprint):
    """
    L_AmberMetropolis (GDD 15.9: ranged pressure, terminals, electrical zones, urban networks; GDD 5: dark bronze,
    amber, graphite, electric turquoise): a city plaza 70 x 70 m (human scale) between amber blocks that give cover
    from the shooters, turquoise conductive veins on the floor, a live-wire puddle (Shock zone) and two grounding rods
    (drain Shock: the counterplay of GDD 14.13). The Glass-Line Sniper stands on a raised platform at the far end.
    """
    level_subsystem = open_clean_map(AMBER_MAP_PATH)
    cube = unreal.load_asset("/Engine/BasicShapes/Cube.Cube")
    cylinder = unreal.load_asset("/Engine/BasicShapes/Cylinder.Cylinder")
    pavement = make_color_material("MI_AmberPavement", unreal.LinearColor(0.07, 0.06, 0.05, 1.0))
    graphite = make_color_material("MI_AmberGraphite", unreal.LinearColor(0.1, 0.1, 0.11, 1.0))
    amber_block = make_color_material("MI_AmberBlock", unreal.LinearColor(0.75, 0.38, 0.06, 1.0))
    bronze = make_color_material("MI_AmberBronze", unreal.LinearColor(0.22, 0.13, 0.06, 1.0))
    vein = make_color_material("MI_AmberVein", unreal.LinearColor(0.05, 0.75, 0.62, 1.0))
    earth = make_color_material("MI_AmberGroundRod", unreal.LinearColor(0.35, 0.3, 0.2, 1.0))

    def V(x, y, z):
        """Human-scale position or size, converted to the GDD scale."""
        return unreal.Vector(x * S, y * S, z * S)

    spawn_block(cube, pavement, unreal.Vector(0.0, 0.0, -50.0), unreal.Vector(70.0 * S, 70.0 * S, 1.0), "Plaza")

    # Amber blocks (buildings of the city network): tall, readable from afar, and cover against the long lines.
    blocks = [(-2200.0, -800.0, 6.0, 4.0, 9.0), (2300.0, -600.0, 5.0, 5.0, 7.0), (-900.0, 1300.0, 4.0, 3.0, 5.0),
              (1100.0, 900.0, 3.0, 6.0, 6.0), (-2600.0, 2400.0, 5.0, 5.0, 12.0), (2700.0, 2500.0, 6.0, 4.0, 10.0),
              (300.0, -1500.0, 3.0, 2.0, 3.0)]
    for index, (x, y, width, depth, height) in enumerate(blocks):
        spawn_block(cube, amber_block if index % 2 == 0 else graphite, V(x, y, height * 50.0), V(width, depth, height), "AmberBlock" + str(index))
        spawn_block(cube, bronze, V(x, y, height * 100.0 + 15.0), V(width + 0.4, depth + 0.4, 0.3), "AmberBlockCap" + str(index))

    # Conductive veins: turquoise strips across the plaza (the urban network; GDD 5 "conductive veins").
    for index, (x, y, length, yaw) in enumerate([(0.0, 0.0, 60.0, 0.0), (0.0, 600.0, 60.0, 90.0), (-1500.0, -1800.0, 25.0, 45.0)]):
        spawn_block(cube, vein, unreal.Vector(x * S, y * S, 2.0), unreal.Vector(length * S, 0.15 * S, 0.03), "ConductiveVein" + str(index),
                    unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw))

    # A live-wire puddle: standing in it builds up Shock.
    puddle = spawn(unreal.StatusZone_AF, V(1000.0, -1700.0, 1.0))
    puddle.set_editor_property("effect", unreal.StatusEffect_AF.SHOCK)
    puddle.set_editor_property("buildup_per_second", 50.0)
    puddle.set_editor_property("radius", 250.0 * S)
    puddle.set_actor_label("LiveWirePuddle")

    # Grounding rods: a stone rod on an earth disc that drains Shock (stand there to shake it off).
    for index, (x, y) in enumerate([(-1300.0, 300.0), (1500.0, 1700.0)]):
        rod = spawn(unreal.StatusZone_AF, V(x, y, 1.0))
        rod.set_editor_property("effect", unreal.StatusEffect_AF.SHOCK)
        rod.set_editor_property("drains", True)
        rod.set_editor_property("buildup_per_second", 120.0)
        rod.set_editor_property("radius", 220.0 * S)
        rod.set_actor_label("GroundingRod" + str(index))
        spawn_block(cylinder, earth, V(x, y, 150.0), V(0.5, 0.5, 3.0), "GroundingRodPost" + str(index))

    # The Sniper's perch at the far end: 9 m up, reached by a step.
    spawn_block(cube, graphite, V(0.0, 3000.0, 150.0), V(6.0, 6.0, 3.0), "SniperPerch")
    spawn_block(cube, bronze, V(0.0, 2600.0, 50.0), V(3.0, 2.0, 1.0), "SniperPerchStep")

    # Warm amber sun, turquoise-tinted haze.
    # Low evening sun from behind the start (the plaza is lit toward the player's view), a dim graphite haze.
    sun = spawn(unreal.DirectionalLight, unreal.Vector(0.0, 0.0, 6000.0), unreal.Rotator(roll=0.0, pitch=-25.0, yaw=65.0))
    sun.light_component.set_editor_property("intensity", 2.6)
    sun.light_component.set_editor_property("light_color", unreal.Color(255, 186, 112, 255))
    sun.light_component.set_editor_property("atmosphere_sun_light", True)
    sky_light = spawn(unreal.SkyLight, unreal.Vector(0.0, 0.0, 1000.0))
    sky_light.light_component.set_editor_property("real_time_capture", True)
    sky_light.light_component.set_editor_property("intensity", 0.55)
    spawn(unreal.SkyAtmosphere, unreal.Vector(0.0, 0.0, 0.0))
    fog = spawn(unreal.ExponentialHeightFog, unreal.Vector(0.0, 0.0, 0.0))
    fog.component.set_editor_property("fog_density", 0.02)
    fog.component.set_editor_property("fog_inscattering_luminance", unreal.LinearColor(0.025, 0.028, 0.03, 1.0))

    start = spawn(unreal.PlayerStart, V(0.0, -2800.0, 120.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=90.0))
    start.set_actor_label("PlayerStart")
    make_hero_pedestals(hero_blueprints, -2750.0)

    enemy_class = enemy_blueprint.generated_class()
    make_spawner(V(400.0, -300.0, 0.0), [(amber["bruiser"], 2)], 350.0 * S, "SpawnerBruisers", enemy_class)
    make_spawner(V(-1600.0, 700.0, 0.0), [(amber["hound"], 3)], 300.0 * S, "SpawnerSparkHounds", enemy_class)
    # The Signal Moth flies with the Spearmen: it signals the hero, they shoot sooner and lead the hero.
    make_spawner(V(1900.0, 1300.0, 0.0), [(amber["spearman"], 2), (amber["moth"], 1)], 400.0 * S, "SpawnerSignalLine", enemy_class)
    make_spawner(V(-1900.0, 1900.0, 0.0), [(amber["warden"], 1)], 50.0 * S, "SpawnerTerminalWarden", enemy_class)
    make_spawner(V(0.0, 3000.0, 300.0), [(amber["sniper"], 1)], 0.0, "SpawnerGlassLineSniper", enemy_class)

    # The Thirteenth Line beyond the east edge (GDD 15.9, mini-boss): a street 126 x 120 m. The Conductor stands at its
    # north end; its signal lanes cover the street south of it, so every approach crosses them.
    spawn_block(cube, pavement, V(5600.0, 0.0, -50.0 / S), unreal.Vector(42.0 * S, 40.0 * S, 1.0), "ThirteenthLineStreet")
    for index, x in enumerate((3900.0, 7300.0)):
        spawn_block(cube, graphite, V(x, 1900.0, 300.0), V(2.0, 2.0, 6.0), "ThirteenthLineTower" + str(index))
        spawn_block(cube, vein, V(x, 1900.0, 610.0), V(2.2, 2.2, 0.2), "ThirteenthLineTowerVein" + str(index))
    make_spawner(V(5600.0, 1700.0, 0.0), [(amber["conductor"], 1)], 0.0, "SpawnerConductor", enemy_class)

    # The arena of the Mother Traffic Core beyond the west edge (GDD 15.9, boss): a round intersection 66 m across ringed
    # by traffic-light poles; the core hangs over its middle.
    spawn_block(cube, pavement, V(-5700.0, 0.0, -50.0 / S), unreal.Vector(44.0 * S, 44.0 * S, 1.0), "IntersectionGround")
    spawn_block(cylinder, bronze, V(-5700.0, 0.0, 1.0), V(22.0, 22.0, 0.02), "IntersectionFloor")
    lamp_colors = [make_color_material("MI_TrafficLamp" + name, color) for name, color in
                   (("Red", unreal.LinearColor(0.8, 0.05, 0.03, 1.0)), ("Yellow", unreal.LinearColor(0.85, 0.6, 0.05, 1.0)),
                    ("Green", unreal.LinearColor(0.1, 0.75, 0.2, 1.0)))]
    for index in range(12):
        angle = math.radians(index * 30.0 + 15.0)
        x = -5700.0 + math.cos(angle) * 1140.0
        y = math.sin(angle) * 1140.0
        spawn_block(cylinder, graphite, V(x, y, 200.0), V(0.4, 0.4, 4.0), "TrafficPole" + str(index))
        spawn_block(cube, lamp_colors[index % 3], V(x, y, 420.0), V(0.9, 0.9, 0.9), "TrafficPoleLamp" + str(index))
    make_spawner(V(-5700.0, 0.0, 0.0), [(amber["core"], 1)], 0.0, "SpawnerTrafficCore", enemy_class)

    # The domain of the Aspect of Lumar beyond the north edge (GDD 15.12: a Guardian is a landmark and changes how the
    # area reads): an amber floor 66 m across ringed by network pylons; the heart hangs over its middle, its pillar of
    # amber light is seen from the start.
    spawn_block(cube, pavement, V(0.0, 5800.0, -50.0 / S), unreal.Vector(46.0 * S, 46.0 * S, 1.0), "AmberDomainGround")
    spawn_block(cylinder, make_color_material("MI_AmberDomainFloor", unreal.LinearColor(0.2, 0.11, 0.03, 1.0)),
                V(0.0, 5800.0, 1.0), V(22.0, 22.0, 0.02), "AmberDomainFloor")
    for index in range(10):
        angle = math.radians(index * 36.0)
        x = math.cos(angle) * 1140.0
        y = 5800.0 + math.sin(angle) * 1140.0
        spawn_block(cylinder, graphite, V(x, y, 250.0), V(0.5, 0.5, 5.0), "AmberPylon" + str(index))
        spawn_block(cube, amber_block, V(x, y, 520.0), V(1.0, 1.0, 0.6), "AmberPylonCap" + str(index))
    make_spawner(V(0.0, 5800.0, 0.0), [(amber["lumar"], 1)], 0.0, "SpawnerLumar", enemy_class)

    # During a run: the Terminal Warden is the goal, Mother Traffic Core the culmination.
    make_goal(unreal.Vector(0.0, -6000.0, 0.0), -90.0, amber["warden"], amber["core"])

    abyss = spawn(unreal.FallZone_AF, unreal.Vector(0.0, 0.0, -2600.0))
    abyss.set_editor_property("extent", unreal.Vector(60000.0, 60000.0, 2000.0))
    abyss.set_actor_label("Abyss")

    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    world.get_world_settings().set_editor_property("default_game_mode", mode_blueprint.generated_class())
    level_subsystem.save_current_level()
    log("Map " + AMBER_MAP_PATH)


def create_silicon_map(silicon, hero_blueprints, enemy_blueprint, mode_blueprint):
    """
    L_SiliconTerraces (GDD 15.9: range, mirages, reflections, positioning and false perspective on multi-level terrain;
    GDD 5: sandstone, glass, pale silicon, cold cyan and mirage purple): three terraces stepping up to the north - the
    sand floor (0 m), a middle terrace (2 m) and an upper terrace (4 m), joined by ramps. Their faces are cover: the
    Needlecasters' level needles cannot reach a hero on another terrace. Glass plates and prism pillars, a mirage field
    (a Distortion zone) and a rift stabilizer (drains Distortion: the counterplay of GDD 14.13).
    """
    level_subsystem = open_clean_map(SILICON_MAP_PATH)
    cube = unreal.load_asset("/Engine/BasicShapes/Cube.Cube")
    cylinder = unreal.load_asset("/Engine/BasicShapes/Cylinder.Cylinder")
    sand = make_color_material("MI_SiliconSand", unreal.LinearColor(0.42, 0.34, 0.22, 1.0))
    sandstone = make_color_material("MI_SiliconSandstone", unreal.LinearColor(0.55, 0.45, 0.3, 1.0))
    silicon_stone = make_color_material("MI_SiliconPale", unreal.LinearColor(0.5, 0.53, 0.58, 1.0))
    glass = make_color_material("MI_SiliconGlass", unreal.LinearColor(0.35, 0.6, 0.68, 1.0))
    cyan = make_color_material("MI_SiliconCyan", unreal.LinearColor(0.15, 0.85, 0.95, 1.0))
    mirage = make_color_material("MI_SiliconMirage", unreal.LinearColor(0.5, 0.25, 0.85, 1.0))
    stabilizer = make_color_material("MI_SiliconStabilizer", unreal.LinearColor(0.85, 0.97, 1.0, 1.0))

    def V(x, y, z):
        """Human-scale position or size, converted to the GDD scale."""
        return unreal.Vector(x * S, y * S, z * S)

    # The terraces: the sand floor in the south, then two steps of 2 m to the north. Each step's face is a wall.
    spawn_block(cube, sand, V(0.0, -1500.0, -50.0), V(70.0, 40.0, 1.0), "SandFloor")
    spawn_block(cube, sandstone, V(0.0, 1250.0, 100.0), V(70.0, 15.0, 2.0), "TerraceMiddle")
    spawn_block(cube, silicon_stone, V(0.0, 2750.0, 200.0), V(70.0, 15.0, 4.0), "TerraceUpper")
    for index, (y, z) in enumerate([(500.0, 200.0), (2000.0, 400.0)]):
        spawn_block(cube, cyan, V(0.0, y - 2.0, z - 3.0), V(70.0, 0.1, 0.06), "TerraceEdgeLight" + str(index))

    # Ramps (6 m long, 18 degrees) up each face, two per step; the walls between them are the cover.
    rise_angle = math.degrees(math.atan2(200.0, 600.0))
    for step, (y_top, z_top) in enumerate([(500.0, 200.0), (2000.0, 400.0)]):
        for side, x in enumerate((-2200.0, 2200.0) if step == 0 else (-1100.0, 1100.0)):
            spawn_block(cube, sandstone, V(x, y_top - 300.0, z_top - 100.0 - 14.0), V(6.32, 4.0, 0.3),
                        "Ramp%d_%d" % (step, side), unreal.Rotator(roll=0.0, pitch=rise_angle, yaw=90.0))

    # Glass plates (reflections) and prism pillars: tall, thin, readable from afar, and cover for the shooters.
    plates = [(-1400.0, -1800.0, 0.0, 30.0), (1200.0, -600.0, 0.0, -20.0), (-600.0, 1100.0, 200.0, 70.0),
              (1700.0, 2600.0, 400.0, 10.0), (-2300.0, 2500.0, 400.0, -40.0)]
    for index, (x, y, z, yaw) in enumerate(plates):
        spawn_block(cube, glass, V(x, y, z + 250.0), V(4.0, 0.25, 5.0), "GlassPlate" + str(index),
                    unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw))
        spawn_block(cube, cyan, V(x, y, z + 505.0), V(4.1, 0.3, 0.1), "GlassPlateTop" + str(index),
                    unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw))
    for index, (x, y, z, height) in enumerate([(-3000.0, -500.0, 0.0, 9.0), (3000.0, -2400.0, 0.0, 7.0),
                                               (2900.0, 1400.0, 200.0, 8.0), (-2900.0, 3200.0, 400.0, 11.0)]):
        spawn_block(cube, silicon_stone, V(x, y, z + height * 50.0), V(1.6, 1.6, height), "PrismPillar" + str(index),
                    unreal.Rotator(roll=0.0, pitch=0.0, yaw=45.0))
        spawn_block(cube, mirage, V(x, y, z + height * 100.0 + 40.0), V(1.0, 1.0, 0.8), "PrismPillarTip" + str(index),
                    unreal.Rotator(roll=0.0, pitch=0.0, yaw=45.0))

    # A mirage field on the sand: standing in it builds up Distortion.
    field = spawn(unreal.StatusZone_AF, V(-2200.0, -2000.0, 1.0))
    field.set_editor_property("effect", unreal.StatusEffect_AF.DISTORTION)
    field.set_editor_property("buildup_per_second", 35.0)
    field.set_editor_property("radius", 250.0 * S)
    field.set_actor_label("MirageField")

    # A rift stabilizer: a white-cyan crystal post that drains Distortion around it.
    for index, (x, y, z) in enumerate([(-1300.0, -400.0, 0.0), (1500.0, 1500.0, 200.0)]):
        post = spawn(unreal.StatusZone_AF, V(x, y, z + 1.0))
        post.set_editor_property("effect", unreal.StatusEffect_AF.DISTORTION)
        post.set_editor_property("drains", True)
        post.set_editor_property("buildup_per_second", 120.0)
        post.set_editor_property("radius", 220.0 * S)
        post.set_actor_label("RiftStabilizer" + str(index))
        spawn_block(cylinder, stabilizer, V(x, y, z + 150.0), V(0.5, 0.5, 3.0), "RiftStabilizerPost" + str(index))

    # Cold high sun, pale sky, a faint violet haze (mirages).
    sun = spawn(unreal.DirectionalLight, unreal.Vector(0.0, 0.0, 6000.0), unreal.Rotator(roll=0.0, pitch=-38.0, yaw=70.0))
    sun.light_component.set_editor_property("intensity", 3.2)
    sun.light_component.set_editor_property("light_color", unreal.Color(236, 244, 255, 255))
    sun.light_component.set_editor_property("atmosphere_sun_light", True)
    sky_light = spawn(unreal.SkyLight, unreal.Vector(0.0, 0.0, 1000.0))
    sky_light.light_component.set_editor_property("real_time_capture", True)
    sky_light.light_component.set_editor_property("intensity", 0.7)
    spawn(unreal.SkyAtmosphere, unreal.Vector(0.0, 0.0, 0.0))
    fog = spawn(unreal.ExponentialHeightFog, unreal.Vector(0.0, 0.0, 0.0))
    fog.component.set_editor_property("fog_density", 0.015)
    fog.component.set_editor_property("fog_inscattering_luminance", unreal.LinearColor(0.04, 0.035, 0.06, 1.0))

    start = spawn(unreal.PlayerStart, V(0.0, -3200.0, 120.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=90.0))
    start.set_actor_label("PlayerStart")
    make_hero_pedestals(hero_blueprints, -3150.0)

    enemy_class = enemy_blueprint.generated_class()
    make_spawner(V(-600.0, -900.0, 0.0), [(silicon["walker"], 2)], 350.0 * S, "SpawnerPrismaticWalkers", enemy_class)
    make_spawner(V(1600.0, -200.0, 0.0), [(silicon["leaper"], 3)], 300.0 * S, "SpawnerSiliconLeapers", enemy_class)
    # The Mirror Seed keeps to the Needlecasters on the middle terrace: it reflects them.
    make_spawner(V(0.0, 1300.0, 200.0), [(silicon["needlecaster"], 2), (silicon["seed"], 1)], 450.0 * S,
                 "SpawnerTerraceNeedles", enemy_class)
    make_spawner(V(-1800.0, 2800.0, 400.0), [(silicon["cartographer"], 1)], 0.0, "SpawnerCartographer", enemy_class)
    make_spawner(V(2300.0, -1500.0, 0.0), [(silicon["refractor"], 1)], 0.0, "SpawnerObsidianRefractor", enemy_class)

    # The workshop of the Architect of False Steps beyond the east edge (GDD 15.9, mini-boss): a sandstone floor reached
    # by a bridge, the Architect's dais (9 m high) in the north, and south of it the place where its terrace field of
    # 5 x 4 platforms rises when the fight starts.
    spawn_block(cube, sandstone, V(4250.0, -500.0, -50.0), V(15.0, 10.0, 1.0), "WorkshopBridge")
    spawn_block(cube, sand, V(7000.0, -400.0, -50.0), V(40.0, 42.0, 1.0), "WorkshopFloor")
    spawn_block(cube, silicon_stone, V(7000.0, 1000.0, 150.0), V(15.0, 10.0, 3.0), "ArchitectDais")
    spawn_block(cube, cyan, V(7000.0, 500.0, 296.0), V(15.0, 0.2, 0.1), "ArchitectDaisEdge")
    for index, x in enumerate((5600.0, 8400.0)):
        spawn_block(cube, silicon_stone, V(x, 1300.0, 600.0), V(1.4, 1.4, 12.0), "WorkshopScaffold" + str(index))
        spawn_block(cube, cyan, V(x, 1300.0, 1210.0), V(1.6, 1.6, 0.2), "WorkshopScaffoldTop" + str(index))
    make_spawner(V(7000.0, 1000.0, 300.0), [(silicon["architect"], 1)], 0.0, "SpawnerArchitect", enemy_class)

    # The hall of Saint Parallax beyond the west edge (GDD 15.9, boss): a round glass-and-silicon floor 56 m across;
    # the Saint and its projections hover on a ring around its middle. Prism pillars around the edge.
    spawn_block(cube, sandstone, V(-3850.0, -500.0, -50.0), V(7.0, 10.0, 1.0), "ParallaxBridge")
    spawn_block(cylinder, silicon_stone, V(-7000.0, -500.0, -50.0), V(56.0, 56.0, 1.0), "ParallaxFloor")
    spawn_block(cylinder, glass, V(-7000.0, -500.0, 1.0), V(18.0, 18.0, 0.02), "ParallaxRing")
    for index in range(8):
        angle = math.radians(index * 45.0 + 22.5)
        x = -7000.0 + math.cos(angle) * 2500.0
        y = -500.0 + math.sin(angle) * 2500.0
        spawn_block(cube, glass, V(x, y, 400.0), V(1.2, 1.2, 8.0), "ParallaxPillar" + str(index),
                    unreal.Rotator(roll=0.0, pitch=0.0, yaw=45.0))
        spawn_block(cube, mirage, V(x, y, 840.0), V(0.9, 0.9, 0.8), "ParallaxPillarTip" + str(index),
                    unreal.Rotator(roll=0.0, pitch=0.0, yaw=45.0))
    make_spawner(V(-7000.0, -500.0, 0.0), [(silicon["saint"], 1)], 0.0, "SpawnerSaintParallax", enemy_class)

    # During a run: the Cartographer of Mirages is the goal, Saint Parallax the culmination.
    make_goal(unreal.Vector(0.0, -5000.0, 0.0), -90.0, silicon["cartographer"], silicon["saint"])

    abyss = spawn(unreal.FallZone_AF, unreal.Vector(0.0, 0.0, -2600.0))
    abyss.set_editor_property("extent", unreal.Vector(60000.0, 60000.0, 2000.0))
    abyss.set_actor_label("Abyss")

    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    world.get_world_settings().set_editor_property("default_game_mode", mode_blueprint.generated_class())
    level_subsystem.save_current_level()
    log("Map " + SILICON_MAP_PATH)


def main():
    # The config assets of the Data layer that are not tied to a hero or an enemy (the reward economy).
    CreateGameConfigs.create_economy()
    CreateGameConfigs.create_artifacts()
    CreateGameConfigs.create_dimensions()
    CreateGameConfigs.create_achievements()
    CreateGameConfigs.create_route()
    CreateGameConfigs.create_statuses()
    enemies = create_enemies()
    amber = create_amber_enemies()
    silicon = create_silicon_enemies()
    # The Archive of the Nameless (Utilities/ArchiveRoster.py gets the shared helpers of this script).
    roster = types.SimpleNamespace(S=S, ROOT=ROOT, make_enemy=make_enemy, make_attack=make_attack, weak_point=weak_point,
                                   phase=phase, save=asset_library.save_loaded_asset, log=log)
    ArchiveRoster.create(roster)
    # The Guardian of the Silicon Terraces and the Entropy Engine (Utilities/EntropyRoster.py).
    EntropyRoster.create_lens(roster)
    EntropyRoster.create(roster)
    # The River of Captured Faces and the Heart of the Rift (Utilities/RiverRoster.py, Utilities/HeartRoster.py; 2026-11-08).
    RiverRoster.create(roster)
    HeartRoster.create(roster)
    hans = create_hans()
    gwil = create_gwil()
    gark = create_gark()
    lancer = create_lancer()
    nemo = create_nemo()
    rice = create_rice()
    spite = create_spite()
    umas = create_umas()
    callisto = create_callisto()
    zart = create_zart()
    okin = create_okin()
    frida = create_frida()
    hero_blueprints, enemy_blueprint, mode_blueprint = create_blueprints(hans, gwil, gark, lancer, nemo, rice, spite, umas, callisto, zart, okin, frida)
    create_map(enemies, hero_blueprints, enemy_blueprint, mode_blueprint)
    create_amber_map(amber, hero_blueprints, enemy_blueprint, mode_blueprint)
    create_silicon_map(silicon, hero_blueprints, enemy_blueprint, mode_blueprint)
    fill_hero_cards()
    create_interworld_map(create_echo_dummy(), hero_blueprints, enemy_blueprint, mode_blueprint)
    create_abyss_map(mode_blueprint)
    # The Forge of Heavenly Chains as a dimension of a run (L_Forge, Utilities/ForgeMap.py).
    ForgeMap.build()
    # The Amber Metropolis and the Silicon Terraces as dimensions of a run (L_Amber, L_Silicon).
    AmberMap.build()
    SiliconMap.build()
    # The Archive of the Nameless (L_Archive).
    ArchiveMap.build()
    # The Entropy Engine (L_Entropy).
    EntropyMap.build()
    # The River of Captured Faces (L_River) and the Heart of the Rift (L_Heart).
    RiverMap.build()
    HeartMap.build()
    # Texts written here have no localization key: give them one, or the Russian game shows them in English (LOC-02).
    unreal.SystemLibrary.execute_console_command(None, "Afterform.Loc.KeyAssetTexts")
    log("Done")


# Only when run as the script itself: other scripts import this file for its tables and helpers (an import used to
# rebuild all the content).
if __name__ == "__main__":
    main()
