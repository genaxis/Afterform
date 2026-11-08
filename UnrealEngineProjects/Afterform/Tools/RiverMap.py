"""
The River of Captured Faces as a dimension of a run (2026-11-08): map L_ELRiver, about 420 x 400 m (GDD 25.7), world
Mnemora - property theft, bridges and elites. A red river runs under narrow bridges between islands of wet stone; the
masks of the fallen hang on posts along the ways. Every place has one idea:
  Landing Pier (south, 0 m): the start; Face Thieves and a Masked Eel.
  Butcher's Bridges: two narrow bridges north across the river; Bridge Butchers hold their far ends.
  Ferry Crossing (south-east): a long bridge 6 m wide over open water; the Sorrowful Ferrymen sweep heroes off it.
  Market of Masks (4 m): the Collector of Faces among commons (kill them away from it); the goal and the exits.
  Duelist's Pier (west, 4 m): the Duelist of the Red River alone on a wide pier.
  Toll Bridge (north-east, 8 m): the Masked Toll Collector on a wide bridge platform.
  Execution Platform (north-west, 8 m): Reflection of Gark: Borrowed Executioner.
  The Accusing Pool (north, 12 m): Aspect of Ordis: The River That Accuses; its pillar of light is seen from the start.
Arenas stay clear of props. The river is a glowing plane under everything: falling into it is a fall (AELFallZone).

Blocks are placeholders for the environment kit (tracker sheet ART REPLACEMENT). Distances are meters of the GDD scale.
Run in the editor (editor closed), after Tools/CreateTestContent.py made the enemies:
  UnrealEditor-Cmd.exe Afterform.uproject -run=pythonscript -script="<path>/Tools/RiverMap.py" -unattended -nosplash
CreateTestContent.py calls build() itself.
"""

import math
import os
import sys

import unreal

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import AmberMap  # noqa: E402
import ForgeLook as look  # noqa: E402
import ForgeMap as kit  # noqa: E402
import MapDressing as dressing  # noqa: E402

MAP_PATH = "/Game/Afterform/Maps/L_ELRiver"

# Ground: name, middle (x, y), size (x, y), height of the top (m).
ISLANDS = (
    ("LandingPier", (0.0, -160.0), (110.0, 60.0), 0.0),
    ("ButchersRest", (0.0, -70.0), (90.0, 40.0), 2.0),
    ("MarketOfMasks", (0.0, 20.0), (170.0, 90.0), 4.0),
    ("FerryLanding", (150.0, -90.0), (70.0, 70.0), 0.0),
    ("DuelistsPier", (-150.0, -40.0), (80.0, 90.0), 4.0),
    ("TollBridge", (150.0, 125.0), (110.0, 120.0), 8.0),
    ("ExecutionPlatform", (-145.0, 125.0), (120.0, 120.0), 8.0),
    ("AccusingPool", (0.0, 165.0), (110.0, 80.0), 12.0),
)

# Bridges: start, end (x, y, z), width. The river's bridges are narrow on purpose.
BRIDGES = (
    ((-30.0, -130.0, 0.0), (-30.0, -90.0, 2.0), 7.0),     # Butcher's Bridge, west
    ((30.0, -130.0, 0.0), (30.0, -90.0, 2.0), 7.0),       # Butcher's Bridge, east
    ((0.0, -50.0, 2.0), (0.0, -25.0, 4.0), 10.0),         # Butcher's Rest - Market (up)
    ((55.0, -160.0, 0.0), (115.0, -100.0, 0.0), 6.0),     # Ferry Crossing: long and narrow
    ((150.0, -55.0, 0.0), (85.0, 0.0, 4.0), 8.0),         # Ferry Landing - Market (up)
    ((-85.0, 10.0, 4.0), (-110.0, -10.0, 4.0), 8.0),      # Market - Duelist's Pier
    ((85.0, 50.0, 4.0), (110.0, 75.0, 8.0), 10.0),        # Market - Toll Bridge (up)
    ((-85.0, 50.0, 4.0), (-105.0, 75.0, 8.0), 10.0),      # Market - Execution Platform (up)
    ((0.0, 65.0, 4.0), (0.0, 125.0, 12.0), 12.0),         # Market - Accusing Pool (up)
)

# Posts with masks of the fallen beside the ways: (x, y, ground). Their faces glow pale.
MASK_POSTS = ((-36.0, -125.0, 0.0), (-24.0, -95.0, 2.0), (36.0, -125.0, 0.0), (24.0, -95.0, 2.0), (62.0, -150.0, 0.0), (92.0, -122.0, 0.0),
              (108.0, -106.0, 0.0), (-80.0, 60.0, 4.0), (80.0, 60.0, 4.0), (-8.0, 80.0, 6.0), (8.0, 100.0, 8.0), (-60.0, -20.0, 4.0), (60.0, -20.0, 4.0))

# Market stalls of masks (x, y, yaw): cover in the market, a stall of white faces on each.
STALLS = ((-55.0, 5.0, 0.0), (-30.0, 45.0, 90.0), (40.0, 40.0, 20.0), (55.0, -5.0, -15.0))

# Currents of the river: glowing streaks on the water (x, y, length, yaw).
CURRENTS = ((-80.0, -110.0, 120.0, 80.0), (60.0, -40.0, 160.0, 95.0), (-60.0, 90.0, 140.0, 85.0), (110.0, 40.0, 120.0, 100.0),
            (-120.0, -140.0, 90.0, 70.0), (200.0, -10.0, 150.0, 90.0), (-200.0, 40.0, 150.0, 92.0), (40.0, -110.0, 80.0, 88.0))

# Dim red light from the river below, a cold pale sun through the mist.
LIGHT = {"sun_rotation": unreal.Rotator(roll=0.0, pitch=-35.0, yaw=50.0), "sun_intensity": 2.2, "sun_color": unreal.Color(r=214, g=226, b=255, a=255),
         "fill_rotation": unreal.Rotator(roll=0.0, pitch=25.0, yaw=-120.0), "fill_intensity": 0.6, "fill_color": unreal.Color(r=255, g=60, b=70, a=255),
         "sky_intensity": 4.5, "fog_density": 0.005, "fog_falloff": 0.07, "fog_color": unreal.LinearColor(0.08, 0.03, 0.04, 1.0), "fog_start": 4500.0,
         "exposure": 1.35}


def build():
    levels = AmberMap.clean_map(MAP_PATH)
    cube = unreal.load_asset("/Engine/BasicShapes/Cube.Cube")
    cylinder = unreal.load_asset("/Engine/BasicShapes/Cylinder.Cylinder")
    sphere = unreal.load_asset("/Engine/BasicShapes/Sphere.Sphere")
    floor = look.load("MI_ELRiverFloor")
    stone = look.load("MI_ELRiverStone")
    water = look.load("MI_ELRiverWater")
    red = look.load("MI_ELRiverRedGlow")
    pale = look.load("MI_ELRiverMaskGlow")
    rope = look.load("MI_ELRiverRope")
    arena = look.load("MI_ELRiverArenaFloor")

    look.place_lights(LIGHT)
    look.place_sky(sphere, "MI_ELSkyRiver")

    # ---------- Ground and the river ----------
    for name, middle, size, height in ISLANDS:
        kit.island(cube, floor, stone, name, middle, size, height)
    for index, (start, end, width) in enumerate(BRIDGES):
        kit.walkway(cube, floor, rope, start, end, width, "Bridge" + str(index))
    look.block(cube, water, kit.M(0.0, 0.0, -10.0), unreal.Vector(1100.0, 1100.0, 0.2), "RiverSurface", solid=False)
    for index, (x, y, length, yaw) in enumerate(CURRENTS):
        look.block(cube, red, kit.M(x, y, -9.85), unreal.Vector(length, 0.8, 0.05), "RiverCurrent" + str(index),
                   unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw), solid=False)

    # ---------- Masks of the fallen ----------
    for index, (x, y, ground) in enumerate(MASK_POSTS):
        look.block(cube, rope, kit.M(x, y, ground + 3.0), unreal.Vector(0.6, 0.6, 6.0), "MaskPost" + str(index), solid=False)
        look.block(cube, pale, kit.M(x, y - 0.4, ground + 5.2), unreal.Vector(1.6, 0.25, 2.0), "MaskPostFace" + str(index), solid=False)
    for index, (x, y, yaw) in enumerate(STALLS):
        rotation = unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw)
        look.block(cube, stone, kit.M(x, y, 5.0), unreal.Vector(10.0, 4.0, 2.0), "MaskStall" + str(index), rotation)
        look.block(cube, rope, kit.M(x, y, 8.6), unreal.Vector(11.0, 5.0, 0.3), "MaskStallRoof" + str(index), rotation, solid=False)
        look.block(cube, pale, kit.M(x, y, 6.3), unreal.Vector(8.0, 0.3, 0.8), "MaskStallFaces" + str(index), rotation, solid=False)

    start = look.place(unreal.PlayerStart, kit.M(0.0, -172.0, 3.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=90.0))
    start.set_actor_label("PlayerStart")

    # ---------- Arenas ----------
    kit.ring(cube, cylinder, stone, arena, (150.0, 125.0), 8.0, "TollRing", 8, 3.0, 10.0)
    kit.ring(cube, cylinder, rope, arena, (-145.0, 125.0), 8.0, "ExecutionRing", 10, 2.5, 13.0)
    look.block(cylinder, water, kit.M(0.0, 172.0, 12.03), unreal.Vector(60.0, 60.0, 0.04), "AccusingPoolWater", solid=False)
    look.block(cylinder, red, kit.M(0.0, 172.0, 12.05), unreal.Vector(62.0, 62.0, 0.02), "AccusingPoolRim", solid=False)

    # ---------- Enemies ----------
    enemy_class = unreal.load_asset(kit.BLUEPRINTS + "/Enemies/BP_ELEnemy").generated_class()
    thief, butcher, eel, ferryman = (kit.enemy("DA_ELEnemyFaceThief"), kit.enemy("DA_ELEnemyBridgeButcher"),
                                     kit.enemy("DA_ELEnemyMaskedEel"), kit.enemy("DA_ELEnemySorrowfulFerryman"))
    collector, duelist = kit.enemy("DA_ELEnemyCollectorOfFaces"), kit.enemy("DA_ELEnemyDuelistOfTheRedRiver")
    tollkeeper, executioner, river = (kit.enemy("DA_ELEnemyTollCollector"), kit.enemy("DA_ELEnemyBorrowedExecutioner"),
                                      kit.enemy("DA_ELEnemyOrdisRiver"))
    kit.spawner(kit.M(30.0, -145.0, 0.0), [(thief, 2), (eel, 1)], 8.0, "SpawnerPierThieves", enemy_class)
    kit.spawner(kit.M(-30.0, -80.0, 2.0), [(butcher, 1)], 1.0, "SpawnerButcherWest", enemy_class)
    kit.spawner(kit.M(30.0, -80.0, 2.0), [(butcher, 1), (eel, 1)], 4.0, "SpawnerButcherEast", enemy_class)
    kit.spawner(kit.M(150.0, -95.0, 0.0), [(ferryman, 2)], 8.0, "SpawnerFerrymen", enemy_class)
    kit.spawner(kit.M(30.0, 15.0, 4.0), [(thief, 1), (butcher, 1)], 10.0, "SpawnerMarketEscort", enemy_class)
    kit.spawner(kit.M(60.0, 45.0, 4.0), [(eel, 2)], 8.0, "SpawnerMarketEels", enemy_class)
    kit.spawner(kit.M(-40.0, 40.0, 4.0), [(collector, 1)], 1.0, "SpawnerCollector", enemy_class)
    kit.spawner(kit.M(-150.0, -40.0, 4.0), [(duelist, 1)], 1.0, "SpawnerDuelist", enemy_class)
    kit.spawner(kit.M(150.0, 125.0, 8.0), [(tollkeeper, 1)], 0.0, "SpawnerTollCollector", enemy_class)
    kit.spawner(kit.M(-145.0, 125.0, 8.0), [(executioner, 1)], 0.0, "SpawnerExecutioner", enemy_class)
    kit.spawner(kit.M(0.0, 172.0, 12.0), [(river, 1)], 0.0, "SpawnerRiverThatAccuses", enemy_class)

    # ---------- The goal: the Collector of Faces, or the Borrowed Executioner in the culmination ----------
    goal = look.place(unreal.ELDimensionGoal, kit.M(0.0, 30.0, 4.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=-90.0))
    goal.set_editor_property("elite_enemy", collector)
    goal.set_editor_property("boss_enemy", executioner)
    goal.set_actor_label("DimensionGoal")

    # ---------- Dressing and the event of an Event portal ----------
    dressing.dress(cube, ISLANDS, BRIDGES, stone, red, pale, stone,
                   [(150.0, 125.0, 36.0), (-145.0, 125.0, 36.0), (0.0, 172.0, 36.0)], 2009, unreal.Color(r=255, g=70, b=80, a=255),
                   lights=((0.0, 20.0, 22.0, 26000.0, 70.0), (0.0, 168.0, 30.0, 30000.0, 60.0), (150.0, 125.0, 26.0, 22000.0, 50.0),
                           (-145.0, 125.0, 26.0, 22000.0, 50.0)))
    dressing.place_event(kit.M(-40.0, -176.0, 0.0), 0.0, [thief, butcher], enemy_class)

    abyss = look.place(unreal.ELFallZone, kit.M(0.0, 0.0, -50.0))
    abyss.set_editor_property("extent", unreal.Vector(60000.0, 60000.0, 2000.0))
    abyss.set_actor_label("Abyss")

    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    mode = unreal.load_asset(kit.BLUEPRINTS + "/Core/BP_ELGameMode")
    world.get_world_settings().set_editor_property("default_game_mode", mode.generated_class())
    levels.save_current_level()
    unreal.log("[AfterformRiver] Map " + MAP_PATH)


if __name__ == "__main__":
    build()
