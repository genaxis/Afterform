"""
The Forge of Heavenly Chains as a dimension of a run (task LVL-03, owner's order of 2026-11-07: "make the dimensions,
start with the Forge"): map L_ELForge, an open zone of about 350 x 380 m (GDD 25.7) instead of the test arena.

Islands of forged iron hang over the abyss under the Heavenly Chains, joined by iron bridges (GDD 15.9: chains,
anchors, forge heat). Every place has one idea:
  Landing (south): the start, 20-40 s of calm (GDD 25.7), the whole zone ahead.
  Anvil Plain (middle): the Great Anchor (landmark seen from everywhere), packs of Chain Workers and Spark Runners,
    the toxic slag vent, cover.
  Slag Pits (west, 6 m lower): furnaces, burning ground, the heavy camp with the Anchor Acolyte, the Hook-Executioner
    at the edge.
  Chain Bridge (east): the mini-boss Warden of the Celestial Chain on its own island (GDD 15.10: a bridge, a chain node).
  Chain Node (north, 4 m higher): the goal, the elite Chain Herald with its escort; the exits gather here.
  Great Furnace (north-west): the arena of the dimension boss Talos Varlo, the culmination of an attempt.
  Guardian's Ring (north-east): the Aspect of Tarvel, a pillar of light seen from the start.

Blocks are placeholders for the environment kit of the 2D-3D artist (task MOD-06, tracker sheet ART REPLACEMENT).
Light and fog are those of ForgeLook.py (ArtData, sheet LIGHT). Distances below are meters of the GDD scale.

Run in the editor (editor closed), after Tools/CreateTestContent.py made the enemies and blueprints:
  UnrealEditor-Cmd.exe Afterform.uproject -run=pythonscript -script="<path>/Tools/ForgeMap.py" -unattended -nosplash
CreateTestContent.py calls build() itself at its end.
"""

import math
import os
import sys

import unreal

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import ForgeLook as look  # noqa: E402

MAP_PATH = "/Game/Afterform/Maps/L_ELForge"
ROOT = "/Game/Afterform"
DATA_ENEMIES = ROOT + "/Data/Enemies/"
BLUEPRINTS = ROOT + "/Blueprints"

# Islands: name, middle (x, y), size (x, y), height of the top, all in meters.
ISLANDS = (
    ("Landing", (0.0, -165.0), (80.0, 60.0), 0.0),
    ("AnvilPlain", (0.0, -40.0), (150.0, 120.0), 0.0),
    ("SlagPits", (-140.0, -10.0), (90.0, 110.0), -6.0),
    ("ChainBridgeIsland", (140.0, 35.0), (100.0, 96.0), 0.0),
    ("ChainNode", (0.0, 105.0), (120.0, 70.0), 4.0),
    ("GreatFurnace", (-120.0, 162.0), (100.0, 96.0), 4.0),
    ("GuardiansRing", (125.0, 168.0), (84.0, 86.0), 4.0),
)

# Bridges between islands: start (x, y, z), end (x, y, z), width; meters. A slope means a ramp.
BRIDGES = (
    ((0.0, -136.0, 0.0), (0.0, -99.0, 0.0), 14.0),       # Landing - Anvil Plain
    ((-74.0, -30.0, 0.0), (-96.0, -30.0, -6.0), 12.0),   # Anvil Plain - Slag Pits (down)
    ((74.0, 10.0, 0.0), (96.0, 10.0, 0.0), 10.0),        # Anvil Plain - Chain Bridge island
    ((0.0, 19.0, 0.0), (0.0, 71.0, 4.0), 16.0),          # Anvil Plain - Chain Node (up)
    ((-60.0, 125.0, 4.0), (-75.0, 140.0, 4.0), 10.0),    # Chain Node - Great Furnace
    ((60.0, 125.0, 4.0), (86.0, 150.0, 4.0), 10.0),      # Chain Node - Guardian's Ring
    ((140.0, 79.0, 0.0), (135.0, 126.0, 4.0), 9.0),      # Chain Bridge island - Guardian's Ring (the long way round)
    ((-140.0, 44.0, -6.0), (-128.0, 121.0, 4.0), 10.0),  # Slag Pits - Great Furnace (a climb)
)

# A broken bridge: a shortcut with a gap to jump (6 m; a running jump clears about 20 m).
SHORTCUT = (((-40.0, -100.0, 0.0), (-62.0, -125.0, 0.0)), ((-68.0, -132.0, 0.0), (-92.0, -150.0, 0.0)))
SHORTCUT_LEDGE = ("SlagLedge", (-105.0, -160.0), (30.0, 22.0), 0.0)

# Furnaces: (x, y, height of the ground, turn of the mouth): warm pools of light and landmarks.
# Never on an arena: a boss fights on open ground (owner, 2026-11-07: "the bosses stand inside objects").
FURNACES = ((-178.0, 20.0, -6.0, 0.0), (-170.0, -55.0, -6.0, 20.0), (-120.0, 214.0, 4.0, -90.0), (40.0, 132.0, 4.0, -90.0),
            (70.0, -90.0, 0.0, 150.0), (192.0, 75.0, 0.0, 180.0))

# Big chains down from the sky: (x, y, height of the ground, links).
# Off the arenas too: on island corners, over the gaps and on the Great Anchor.
CHAINS = ((0.0, -25.0, 60.0, 22), (-162.0, 120.0, 4.0, 18), (162.0, 128.0, 4.0, 18), (-140.0, -10.0, -6.0, 16),
          (185.0, -8.0, 0.0, 16), (60.0, -110.0, 0.0, 14), (-60.0, 60.0, 0.0, 14))


def M(x, y, z=0.0):
    """A point in meters as an engine vector (cm)."""
    return unreal.Vector(x * 100.0, y * 100.0, z * 100.0)


def enemy(name):
    data = unreal.load_asset(DATA_ENEMIES + name)
    if data is None:
        raise RuntimeError("Missing " + name + ": run Tools/CreateTestContent.py first")
    return data


def island(cube, top, iron, name, middle, size, height):
    """Iron ground with a cliff under it (a placeholder for the artist's kit)."""
    look.block(cube, top, M(middle[0], middle[1], height - 0.5), unreal.Vector(size[0], size[1], 1.0), name)
    look.block(cube, iron, M(middle[0], middle[1], height - 13.0), unreal.Vector(size[0] - 4.0, size[1] - 4.0, 24.0), name + "Cliff")


def walkway(cube, top, iron, start, end, width, label):
    """A straight bridge or ramp from start to end (meters), with low rails a hero can see but not fall through by accident."""
    dx, dy, dz = end[0] - start[0], end[1] - start[1], end[2] - start[2]
    flat = math.hypot(dx, dy)
    length = math.sqrt(flat * flat + dz * dz) + 2.0
    yaw = math.degrees(math.atan2(dy, dx))
    pitch = math.degrees(math.atan2(dz, flat))
    middle = ((start[0] + end[0]) * 0.5, (start[1] + end[1]) * 0.5, (start[2] + end[2]) * 0.5)
    rotation = unreal.Rotator(roll=0.0, pitch=pitch, yaw=yaw)
    look.block(cube, top, M(middle[0], middle[1], middle[2] - 0.5), unreal.Vector(length, width, 1.0), label, rotation)
    look.block(cube, iron, M(middle[0], middle[1], middle[2] - 3.0), unreal.Vector(length, width * 0.6, 4.0), label + "Beam", rotation)
    side = (-math.sin(math.radians(yaw)), math.cos(math.radians(yaw)))
    for index, offset in enumerate((-1.0, 1.0)):
        x = middle[0] + side[0] * offset * (width * 0.5 - 0.4)
        y = middle[1] + side[1] * offset * (width * 0.5 - 0.4)
        look.block(cube, iron, M(x, y, middle[2] + 0.6), unreal.Vector(length, 0.6, 1.2), label + "Rail" + str(index), rotation)


def furnace(cube, cylinder, index, x, y, z, turn):
    """A furnace of black iron with a molten mouth and a chimney (ForgeLook.place_furnace on any ground height)."""
    iron = look.load("MI_ELChainIron")
    hot = look.load("MI_ELForgeHotIron")
    rotation = unreal.Rotator(roll=0.0, pitch=0.0, yaw=turn)
    forward = unreal.Vector(math.cos(math.radians(turn)), math.sin(math.radians(turn)), 0.0)
    base = M(x, y, z)
    label = "Furnace" + str(index)
    look.block(cube, iron, base + unreal.Vector(0.0, 0.0, 1200.0), unreal.Vector(20.0, 24.0, 24.0), label, rotation)
    look.block(cube, look.load("MI_ELMoltenCore"), base + forward * 1005.0 + unreal.Vector(0.0, 0.0, 500.0), unreal.Vector(0.2, 13.0, 10.0), label + "Mouth", rotation, solid=False)
    look.block(cube, hot, base + unreal.Vector(0.0, 0.0, 2500.0), unreal.Vector(23.0, 27.0, 1.5), label + "Rim", rotation)
    look.block(cylinder, iron, base + unreal.Vector(0.0, 0.0, 4200.0), unreal.Vector(8.0, 8.0, 32.0), label + "Chimney")
    look.block(cylinder, hot, base + unreal.Vector(0.0, 0.0, 5800.0), unreal.Vector(9.0, 9.0, 1.5), label + "ChimneyTop")
    light = look.place(unreal.PointLight, base + forward * 1700.0 + unreal.Vector(0.0, 0.0, 700.0))
    component = light.point_light_component
    component.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    component.set_editor_property("intensity", look.FURNACE_LIGHT_INTENSITY)
    component.set_editor_property("attenuation_radius", look.FURNACE_LIGHT_RADIUS)
    component.set_editor_property("light_color", look.FURNACE_LIGHT_COLOR)
    component.set_editor_property("cast_shadows", False)


def chain(cube, index, x, y, z, links):
    """A Heavenly Chain: links turned 90 degrees to each other, rising from the ground into the smoke."""
    iron = look.load("MI_ELChainIron")
    for link in range(links):
        look.block(cube, iron, M(x, y, z + 3.0 + link * 6.2), unreal.Vector(1.8, 4.5, 7.5), "Chain%dLink%d" % (index, link),
                   unreal.Rotator(roll=0.0, pitch=0.0, yaw=(link % 2) * 90.0 + index * 17.0), solid=False)


def spawner(location, entries, radius, label, enemy_class):
    """A place enemies stand at (radius in meters)."""
    point = look.place(unreal.ELEnemySpawner, location)
    wave = []
    for data, count in entries:
        entry = unreal.ELSpawnEntry()
        entry.set_editor_property("enemy_data", data)
        entry.set_editor_property("count", count)
        wave.append(entry)
    point.set_editor_property("wave", wave)
    point.set_editor_property("spawn_radius", radius * 100.0)
    point.set_editor_property("enemy_class", enemy_class)
    point.set_actor_label(label)
    return point


def ring(cube, cylinder, material, floor, middle, z, label, posts, post_size, post_height):
    """An arena: a floor disc 66 m across and stones or posts on its edge."""
    look.block(cylinder, floor, M(middle[0], middle[1], z + 0.01), unreal.Vector(66.0, 66.0, 0.02), label + "Floor")
    for index in range(posts):
        angle = math.radians(index * 360.0 / posts + 15.0)
        x = middle[0] + math.cos(angle) * 34.0
        y = middle[1] + math.sin(angle) * 34.0
        look.block(cube if post_size > 1.0 else cylinder, material, M(x, y, z + post_height * 0.5), unreal.Vector(post_size, post_size, post_height),
                   label + "Post" + str(index), unreal.Rotator(roll=0.0, pitch=0.0, yaw=index * 360.0 / posts))


def clean_map():
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = look.actors()
    if unreal.EditorAssetLibrary.does_asset_exist(MAP_PATH):
        if not levels.load_level(MAP_PATH):
            raise RuntimeError("Could not load " + MAP_PATH)
        for actor in actors.get_all_level_actors():
            if not isinstance(actor, (unreal.WorldSettings, unreal.Brush)):
                actors.destroy_actor(actor)
    elif not levels.new_level(MAP_PATH):
        raise RuntimeError("Could not create " + MAP_PATH)
    return levels


def build():
    levels = clean_map()
    cube = unreal.load_asset("/Engine/BasicShapes/Cube.Cube")
    cylinder = unreal.load_asset("/Engine/BasicShapes/Cylinder.Cylinder")
    sphere = unreal.load_asset("/Engine/BasicShapes/Sphere.Sphere")
    floor = look.load("MI_ELForgeFloor")
    iron = look.load("MI_ELChainIron")
    rust = look.load("MI_ELForgeRust")
    hot = look.load("MI_ELForgeHotIron")
    gold = look.load("MI_ELMemoryGold")
    arena_floor = look.load("MI_ELForgeArenaFloor")
    chain_gold = look.load("MI_ELForgeChainGold")
    molten = look.load("MI_ELMoltenCore")

    # ---------- Light, sky, smoke (ArtData, sheet LIGHT) ----------
    look.place_lights(look.LIGHT)
    look.place_sky(sphere)

    # ---------- Ground: islands, bridges, the broken shortcut ----------
    for name, middle, size, height in ISLANDS:
        island(cube, floor, iron, name, middle, size, height)
    island(cube, floor, iron, *SHORTCUT_LEDGE)
    for index, (start, end, width) in enumerate(BRIDGES):
        walkway(cube, floor, iron, start, end, width, "Bridge" + str(index))
    for index, (start, end) in enumerate(SHORTCUT):
        walkway(cube, rust, iron, start, end, 8.0, "BrokenBridge" + str(index))

    # ---------- Landmarks (GDD 4.6): the Great Anchor in the middle, chains from the sky, furnaces ----------
    look.block(cylinder, iron, M(0.0, -25.0, 30.0), unreal.Vector(14.0, 14.0, 60.0), "GreatAnchor")
    look.block(cylinder, hot, M(0.0, -25.0, 61.0), unreal.Vector(16.0, 16.0, 2.0), "GreatAnchorCollar")
    look.block(cube, gold, M(0.0, -25.0, 66.0), unreal.Vector(5.0, 5.0, 5.0), "GreatAnchorRune", unreal.Rotator(roll=45.0, pitch=45.0, yaw=0.0))
    for index, (x, y, z, links) in enumerate(CHAINS):
        chain(cube, index, x, y, z, links)
    for index, (x, y, z, turn) in enumerate(FURNACES):
        furnace(cube, cylinder, index, x, y, z, turn)

    # ---------- Landing: the start, a calm place that shows the way ----------
    look.block(cube, rust, M(-25.0, -175.0, 2.0), unreal.Vector(6.0, 6.0, 4.0), "LandingCrate0")
    look.block(cube, rust, M(28.0, -160.0, 1.5), unreal.Vector(4.0, 8.0, 3.0), "LandingCrate1")
    look.block(cube, iron, M(0.0, -192.0, 8.0), unreal.Vector(30.0, 3.0, 16.0), "LandingWall")
    start = look.place(unreal.PlayerStart, M(0.0, -172.0, 3.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=90.0))
    start.set_actor_label("PlayerStart")

    # ---------- Anvil Plain: open fighting ground with cover around the Great Anchor ----------
    for index, (x, y, yaw, length) in enumerate(((-30.0, -70.0, 20.0, 14.0), (35.0, -55.0, -30.0, 12.0), (-45.0, -5.0, 70.0, 10.0),
                                                 (45.0, 0.0, 10.0, 16.0), (15.0, -85.0, 90.0, 8.0))):
        look.block(cube, iron, M(x, y, 1.5), unreal.Vector(length, 1.8, 3.0), "Cover" + str(index), unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw))
    for index, (x, y, size, height) in enumerate(((-55.0, -80.0, 6.0, 4.5), (55.0, -30.0, 5.0, 2.4), (-20.0, 10.0, 7.0, 6.0))):
        look.block(cube, rust, M(x, y, height * 0.5), unreal.Vector(size, size, height), "Anvil" + str(index))
    vent = look.place(unreal.ELStatusZone, M(30.0, -20.0, 0.1))
    vent.set_editor_property("effect", unreal.ELStatusEffect.POISON)
    vent.set_editor_property("buildup_per_second", 45.0)
    vent.set_editor_property("radius", 900.0)
    vent.set_actor_label("ToxicVent")
    look.block(cylinder, look.load("MI_ELForgeRust"), M(30.0, -20.0, 0.05), unreal.Vector(18.0, 18.0, 0.1), "ToxicVentFloor", solid=False)

    # ---------- Slag Pits: burning ground by the furnaces, raised posts for the shooters ----------
    for index, (x, y) in enumerate(((-165.0, 15.0), (-158.0, -48.0))):
        fire = look.place(unreal.ELStatusZone, M(x, y, -5.9))
        fire.set_editor_property("effect", unreal.ELStatusEffect.BURNING)
        fire.set_editor_property("buildup_per_second", 55.0)
        fire.set_editor_property("radius", 1000.0)
        fire.set_actor_label("SlagFire" + str(index))
        look.block(cylinder, molten, M(x, y, -5.95), unreal.Vector(20.0, 20.0, 0.05), "SlagFireFloor" + str(index), solid=False)
    for index, (x, y) in enumerate(((-120.0, 30.0), (-115.0, -40.0))):
        look.block(cube, iron, M(x, y, -4.0), unreal.Vector(10.0, 10.0, 4.0), "ShooterPost" + str(index))
        look.block(cube, iron, M(x + 7.0, y, -5.0), unreal.Vector(4.0, 6.0, 2.0), "ShooterStep" + str(index))

    # ---------- Chain Node: the goal stands on a raised forge with anvils for cover ----------
    look.block(cube, hot, M(0.0, 112.0, 4.6), unreal.Vector(30.0, 18.0, 1.2), "NodeForge")
    for index, (x, y) in enumerate(((-35.0, 95.0), (38.0, 100.0), (-20.0, 128.0), (22.0, 130.0))):
        look.block(cube, rust, M(x, y, 6.0), unreal.Vector(5.0, 5.0, 4.0), "NodeAnvil" + str(index))

    # ---------- Arenas ----------
    ring(cube, cylinder, iron, arena_floor, (140.0, 35.0), 0.0, "WardenArena", 12, 2.7, 4.8)
    for index in range(3):
        angle = math.radians(index * 120.0 + 60.0)
        look.block(cube, rust, M(140.0 + math.cos(angle) * 18.0, 35.0 + math.sin(angle) * 18.0, 1.2), unreal.Vector(4.2, 4.2, 2.4), "WardenIsland" + str(index))
    ring(cube, cylinder, hot, arena_floor, (-120.0, 160.0), 4.0, "TalosArena", 10, 3.0, 3.6)
    look.block(cylinder, iron, M(-98.0, 176.0, 12.0), unreal.Vector(4.8, 4.8, 16.0), "TalosPillar")
    ring(cube, cylinder, iron, chain_gold, (125.0, 168.0), 4.0, "GuardianRing", 16, 0.9, 9.0)

    # ---------- Enemies (GDD 25.7: elite camps, a mini-boss, packs; nothing at the start) ----------
    enemy_class = unreal.load_asset(BLUEPRINTS + "/Enemies/BP_ELEnemy").generated_class()
    worker, overseer, shooter, runner = enemy("DA_ELEnemyChainWorker"), enemy("DA_ELEnemyForgeOverseer"), enemy("DA_ELEnemyFurnaceShooter"), enemy("DA_ELEnemySparkRunner")
    herald, acolyte, hook = enemy("DA_ELEnemyChainHerald"), enemy("DA_ELEnemyAnchorAcolyte"), enemy("DA_ELEnemyHookExecutioner")
    warden, talos, tarvel = enemy("DA_ELEnemyChainWarden"), enemy("DA_ELEnemyTalosVarlo"), enemy("DA_ELEnemyTarvel")
    spawner(M(-20.0, -70.0, 0.0), [(worker, 3)], 12.0, "SpawnerPlainWorkers", enemy_class)
    spawner(M(40.0, -5.0, 0.0), [(runner, 3)], 10.0, "SpawnerPlainRunners", enemy_class)
    spawner(M(-50.0, 0.0, 0.0), [(overseer, 1), (shooter, 2)], 14.0, "SpawnerPlainHeavy", enemy_class)
    spawner(M(-135.0, 0.0, -6.0), [(overseer, 1), (shooter, 2), (acolyte, 1)], 16.0, "SpawnerSlagCamp", enemy_class)
    spawner(M(-178.0, -20.0, -6.0), [(hook, 1)], 1.0, "SpawnerSlagEdge", enemy_class)
    spawner(M(95.0, 0.0, 0.0), [(worker, 2), (runner, 1)], 10.0, "SpawnerBridgeGuard", enemy_class)
    spawner(M(140.0, 35.0, 0.0), [(warden, 1)], 0.0, "SpawnerWarden", enemy_class)
    spawner(M(-18.0, 98.0, 4.0), [(worker, 2), (shooter, 1)], 10.0, "SpawnerNodeEscort", enemy_class)
    spawner(M(10.0, 118.0, 5.8), [(herald, 1)], 1.0, "SpawnerNodeHerald", enemy_class)
    spawner(M(-120.0, 160.0, 4.0), [(talos, 1)], 0.0, "SpawnerTalos", enemy_class)
    spawner(M(125.0, 168.0, 4.0), [(tarvel, 1)], 0.0, "SpawnerGuardian", enemy_class)

    # ---------- The goal: the Herald, or Talos Varlo in the culmination; the exits gather at the Chain Node ----------
    goal = look.place(unreal.ELDimensionGoal, M(0.0, 92.0, 4.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=-90.0))
    goal.set_editor_property("elite_enemy", herald)
    goal.set_editor_property("boss_enemy", talos)
    goal.set_actor_label("DimensionGoal")

    # ---------- The abyss under the islands: a fall costs 15% health and returns the hero to the last ground ----------
    # ---------- Dressing (2026-11-08) and the event of an Event portal ----------
    import MapDressing as dressing
    dressing.dress(cube, ISLANDS, BRIDGES, iron, hot, molten, iron, [(140.0, 35.0, 36.0), (-120.0, 160.0, 36.0), (125.0, 168.0, 36.0)], 1107,
                   unreal.Color(r=255, g=140, b=70, a=255), lights=((0.0, -40.0, 18.0, 26000.0, 60.0), (0.0, 105.0, 22.0, 24000.0, 50.0)))
    dressing.place_event(M(55.0, -85.0, 0.0), 0.0, [worker, runner], enemy_class)

    abyss = look.place(unreal.ELFallZone, M(0.0, 0.0, -50.0))
    abyss.set_editor_property("extent", unreal.Vector(60000.0, 60000.0, 2000.0))
    abyss.set_actor_label("Abyss")

    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    mode = unreal.load_asset(BLUEPRINTS + "/Core/BP_ELGameMode")
    world.get_world_settings().set_editor_property("default_game_mode", mode.generated_class())
    levels.save_current_level()
    unreal.log("[AfterformForge] Map " + MAP_PATH)


if __name__ == "__main__":
    build()
