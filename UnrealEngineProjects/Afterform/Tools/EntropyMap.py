"""
The Entropy Engine as a dimension of a run (owner's order of 2026-11-08): map L_ELEntropy, about 420 x 400 m (GDD 25.7),
world Nar-Kael - the violation of the laws of form: geometry is unstable, space fractures, colours shift, while the
fight stays fair (ArtData PALETTES: black metal, dark graphite; red, cyan and purple; entropy mechanisms, changing rules,
spatial modifiers). Every place has one idea:
  Arrival Platform (south, 0 m): the start under hanging torn slabs; Pistons of Lawlessness and Glitch Archers.
  Shifted Halls (south-east, 0 m): columns hang upside down from nothing; Error Leeches and Recursive Bits.
  Fault Steps (west): broken slabs floating up to the upper deck, a route by jumps.
  Assembly Deck (6 m): the Paradox Engineer mending its Pistons.
  Upper Deck (12 m): the goal, the Rulebreaker's Gear (its rules reach the whole deck); the exits gather here.
  Inverted Workshop (north-east, 12 m): the Inverted Mechanic on an open ring.
  Core Hall (north-west, 12 m): the Entropy Engine Core and the ring of its hearts.
  The Void Stage (north, 18 m): The Law That Never Existed; its pillar of light is seen from the start.
Arenas stay clear of props: the torn geometry hangs outside the rings.

Blocks are placeholders for the environment kit (tracker sheet ART REPLACEMENT). Distances are meters of the GDD scale.
Run in the editor (editor closed), after Tools/CreateTestContent.py made the enemies:
  UnrealEditor-Cmd.exe Afterform.uproject -run=pythonscript -script="<path>/Tools/EntropyMap.py" -unattended -nosplash
CreateTestContent.py calls build() itself.
"""

import os
import sys

import unreal

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import AmberMap  # noqa: E402
import ForgeLook as look  # noqa: E402
import ForgeMap as kit  # noqa: E402
import MapDressing as dressing  # noqa: E402

MAP_PATH = "/Game/Afterform/Maps/L_ELEntropy"

# Ground: name, middle (x, y), size (x, y), height of the top (m).
ISLANDS = (
    ("ArrivalPlatform", (0.0, -140.0), (160.0, 90.0), 0.0),
    ("AssemblyDeck", (0.0, -50.0), (200.0, 90.0), 6.0),
    ("UpperDeck", (0.0, 35.0), (180.0, 80.0), 12.0),
    ("ShiftedHalls", (140.0, -90.0), (80.0, 110.0), 0.0),
    ("InvertedWorkshop", (150.0, 135.0), (120.0, 130.0), 12.0),
    ("CoreHall", (-145.0, 130.0), (130.0, 130.0), 12.0),
    ("VoidStage", (0.0, 165.0), (110.0, 90.0), 18.0),
)

# Ramps and bridges: start, end (x, y, z), width.
BRIDGES = (
    ((-45.0, -120.0, 0.0), (-45.0, -92.0, 6.0), 12.0),
    ((45.0, -120.0, 0.0), (45.0, -92.0, 6.0), 12.0),
    ((-20.0, -30.0, 6.0), (-20.0, -2.0, 12.0), 12.0),
    ((60.0, -30.0, 6.0), (60.0, -2.0, 12.0), 12.0),
    ((78.0, -138.0, 0.0), (102.0, -138.0, 0.0), 12.0),
    ((118.0, -40.0, 0.0), (95.0, -40.0, 6.0), 10.0),
    ((85.0, 50.0, 12.0), (112.0, 80.0, 12.0), 12.0),
    ((-85.0, 50.0, 12.0), (-112.0, 80.0, 12.0), 12.0),
    ((0.0, 72.0, 12.0), (0.0, 123.0, 18.0), 14.0),
)

# Fault Steps: broken slabs from the platform to the upper deck (x, y, top height, tilt of the slab).
STEPS = ((-92.0, -150.0, 2.0, 8.0), (-112.0, -128.0, 4.0, -6.0), (-124.0, -100.0, 6.0, 10.0), (-120.0, -70.0, 8.0, -8.0),
         (-108.0, -42.0, 10.0, 6.0), (-96.0, -14.0, 12.0, -4.0))

# Columns hanging upside down from nothing over the Shifted Halls: (x, y, bottom height, length).
HANGING = ((118.0, -120.0, 16.0, 14.0), (160.0, -118.0, 20.0, 12.0), (124.0, -62.0, 18.0, 16.0), (166.0, -70.0, 14.0, 12.0),
           (142.0, -92.0, 24.0, 10.0))

# Torn slabs floating at angles over the area: (x, y, height, size, yaw, pitch, roll).
TORN = ((-40.0, -170.0, 22.0, 14.0, 20.0, 25.0, 10.0), (50.0, -160.0, 26.0, 18.0, -30.0, -15.0, 35.0),
        (-70.0, -60.0, 30.0, 12.0, 45.0, 30.0, -20.0), (90.0, -10.0, 34.0, 16.0, 10.0, -35.0, 15.0),
        (-60.0, 80.0, 40.0, 14.0, -20.0, 20.0, 40.0), (70.0, 90.0, 44.0, 12.0, 60.0, -25.0, -30.0),
        (190.0, 40.0, 30.0, 16.0, 30.0, 40.0, 0.0), (-200.0, 40.0, 34.0, 14.0, -40.0, -30.0, 20.0))

# Rift tears: thin glowing slits standing in the air (x, y, ground, height, yaw); red or violet.
TEARS = ((-75.0, -180.0, 0.0, 30.0, 20.0), (75.0, -178.0, 0.0, 24.0, -30.0), (172.0, -40.0, 0.0, 36.0, 70.0),
         (-88.0, 72.0, 12.0, 28.0, 10.0), (88.0, -2.0, 12.0, 22.0, -60.0))

LIGHT = {"sun_rotation": unreal.Rotator(roll=0.0, pitch=-42.0, yaw=40.0), "sun_intensity": 2.4, "sun_color": unreal.Color(r=230, g=210, b=255, a=255),
         "fill_rotation": unreal.Rotator(roll=0.0, pitch=-12.0, yaw=-140.0), "fill_intensity": 0.55, "fill_color": unreal.Color(r=255, g=40, b=110, a=255),
         "sky_intensity": 4.0, "fog_density": 0.005, "fog_falloff": 0.07, "fog_color": unreal.LinearColor(0.06, 0.02, 0.07, 1.0), "fog_start": 4500.0,
         "exposure": 1.4}


def build():
    levels = AmberMap.clean_map(MAP_PATH)
    cube = unreal.load_asset("/Engine/BasicShapes/Cube.Cube")
    cylinder = unreal.load_asset("/Engine/BasicShapes/Cylinder.Cylinder")
    sphere = unreal.load_asset("/Engine/BasicShapes/Sphere.Sphere")
    floor = look.load("MI_ELEntropyFloor")
    machine = look.load("MI_ELEntropyMachine")
    violet = look.load("MI_ELEntropyRiftGlow")
    red = look.load("MI_ELEntropyRedGlow")
    cyan = look.load("MI_ELEntropyCyanGlow")
    arena = look.load("MI_ELEntropyArenaFloor")

    look.place_lights(LIGHT)
    look.place_sky(sphere, "MI_ELSkyEntropy")

    # ---------- Ground ----------
    for name, middle, size, height in ISLANDS:
        kit.island(cube, floor, machine, name, middle, size, height)
    for index, (start, end, width) in enumerate(BRIDGES):
        kit.walkway(cube, floor, machine, start, end, width, "Ramp" + str(index))
    for index, (x, y, top, tilt) in enumerate(STEPS):
        rotation = unreal.Rotator(roll=tilt * 0.3, pitch=0.0, yaw=index * 31.0)
        look.block(cube, machine, kit.M(x, y, top - 1.0), unreal.Vector(12.0, 10.0, 2.0), "FaultStep" + str(index), rotation)
        look.block(cube, cyan, kit.M(x, y, top + 0.02), unreal.Vector(9.0, 0.4, 0.04), "FaultStepLine" + str(index), rotation, solid=False)
    for index, (y, z, width) in enumerate(((-95.0, 6.0, 200.0), (-5.0, 12.0, 180.0), (120.0, 18.0, 110.0))):
        look.block(cube, violet, kit.M(0.0, y - 0.4, z - 0.3), unreal.Vector(width, 0.3, 0.3), "DeckEdgeLight" + str(index), solid=False)

    # ---------- Torn geometry ----------
    for index, (x, y, bottom, length) in enumerate(HANGING):
        look.block(cube, machine, kit.M(x, y, bottom + length * 0.5), unreal.Vector(5.0, 5.0, length), "HangingColumn" + str(index))
        look.block(cube, red, kit.M(x, y, bottom - 0.5), unreal.Vector(5.6, 5.6, 1.0), "HangingColumnEnd" + str(index), solid=False)
    for index, (x, y, z, size, yaw, pitch, roll) in enumerate(TORN):
        rotation = unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw)
        look.block(cube, machine, kit.M(x, y, z), unreal.Vector(size, size * 0.7, 1.5), "TornSlab" + str(index), rotation, solid=False)
        look.block(cube, violet, kit.M(x, y, z), unreal.Vector(size + 0.4, 0.3, 1.7), "TornSlabSeam" + str(index), rotation, solid=False)
    for index, (x, y, ground, height, yaw) in enumerate(TEARS):
        rotation = unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw)
        look.block(cube, red if index % 2 else violet, kit.M(x, y, ground + height * 0.5 + 2.0), unreal.Vector(0.5, 3.0, height), "RiftTear" + str(index), rotation, solid=False)

    # ---------- Distortion: glitch pools ----------
    for index, (x, y, z, radius) in enumerate(((-40.0, -150.0, 0.0, 10.0), (150.0, -138.0, 0.0, 7.0), (-60.0, -40.0, 6.0, 8.0))):
        pool = look.place(unreal.ELStatusZone, kit.M(x, y, z + 0.1))
        pool.set_editor_property("effect", unreal.ELStatusEffect.DISTORTION)
        pool.set_editor_property("buildup_per_second", 30.0)
        pool.set_editor_property("radius", radius * 100.0)
        pool.set_actor_label("GlitchPool" + str(index))
        look.block(cylinder, cyan, kit.M(x, y, z + 0.04), unreal.Vector(radius * 2.0, radius * 2.0, 0.05), "GlitchPoolFloor" + str(index), solid=False)

    start = look.place(unreal.PlayerStart, kit.M(0.0, -172.0, 3.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=90.0))
    start.set_actor_label("PlayerStart")

    # ---------- Arenas ----------
    kit.ring(cube, cylinder, machine, arena, (150.0, 135.0), 12.0, "WorkshopRing", 8, 3.0, 10.0)
    kit.ring(cube, cylinder, machine, arena, (-145.0, 125.0), 12.0, "CoreRing", 10, 2.5, 14.0)
    look.block(cube, arena, kit.M(0.0, 165.0, 18.02), unreal.Vector(92.0, 72.0, 0.04), "VoidStageFloor", solid=False)
    for index, x in enumerate((-46.0, 46.0)):
        # Two pillars beside the stage, one standing and one hanging upside down from the sky.
        if index == 0:
            look.block(cube, machine, kit.M(x, 195.0, 34.0), unreal.Vector(4.0, 4.0, 32.0), "VoidPillar" + str(index))
        else:
            look.block(cube, machine, kit.M(x, 195.0, 58.0), unreal.Vector(4.0, 4.0, 32.0), "VoidPillar" + str(index))
        look.block(cube, red, kit.M(x, 195.0, 50.4 if index == 0 else 41.6), unreal.Vector(4.6, 4.6, 0.8), "VoidPillarEnd" + str(index), solid=False)

    # ---------- Enemies ----------
    enemy_class = unreal.load_asset(kit.BLUEPRINTS + "/Enemies/BP_ELEnemy").generated_class()
    piston, archer, bit, leech = (kit.enemy("DA_ELEnemyPistonOfLawlessness"), kit.enemy("DA_ELEnemyGlitchArcher"),
                                  kit.enemy("DA_ELEnemyRecursiveBit"), kit.enemy("DA_ELEnemyErrorLeech"))
    gear, engineer = kit.enemy("DA_ELEnemyRulebreakersGear"), kit.enemy("DA_ELEnemyParadoxEngineer")
    mechanic, core, law = kit.enemy("DA_ELEnemyInvertedMechanic"), kit.enemy("DA_ELEnemyEntropyCore"), kit.enemy("DA_ELEnemyLawThatNeverExisted")
    kit.spawner(kit.M(30.0, -130.0, 0.0), [(piston, 2), (archer, 1)], 10.0, "SpawnerArrivalPistons", enemy_class)
    kit.spawner(kit.M(-30.0, -105.0, 0.0), [(archer, 2)], 8.0, "SpawnerArrivalArchers", enemy_class)
    kit.spawner(kit.M(129.0, -95.0, 0.0), [(leech, 3)], 6.0, "SpawnerHallsLeeches", enemy_class)
    kit.spawner(kit.M(155.0, -75.0, 0.0), [(bit, 2)], 6.0, "SpawnerHallsBits", enemy_class)
    kit.spawner(kit.M(0.0, -55.0, 6.0), [(engineer, 1), (piston, 2)], 12.0, "SpawnerEngineer", enemy_class)
    kit.spawner(kit.M(30.0, 40.0, 12.0), [(archer, 1), (bit, 1)], 10.0, "SpawnerDeckEscort", enemy_class)
    kit.spawner(kit.M(-40.0, 55.0, 12.0), [(gear, 1)], 1.0, "SpawnerGear", enemy_class)
    kit.spawner(kit.M(150.0, 135.0, 12.0), [(mechanic, 1)], 0.0, "SpawnerMechanic", enemy_class)
    kit.spawner(kit.M(-145.0, 125.0, 12.0), [(core, 1)], 0.0, "SpawnerCore", enemy_class)
    kit.spawner(kit.M(0.0, 172.0, 18.0), [(law, 1)], 0.0, "SpawnerLaw", enemy_class)

    # ---------- The goal: the Rulebreaker's Gear, or the Core in the culmination ----------
    goal = look.place(unreal.ELDimensionGoal, kit.M(0.0, 50.0, 12.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=-90.0))
    goal.set_editor_property("elite_enemy", gear)
    goal.set_editor_property("boss_enemy", core)
    goal.set_actor_label("DimensionGoal")

    # ---------- Dressing (2026-11-08) and the event of an Event portal ----------
    dressing.dress(cube, ISLANDS, BRIDGES, machine, violet, red, machine, [(150.0, 135.0, 36.0), (-145.0, 125.0, 36.0), (0.0, 172.0, 36.0)], 1111,
                   unreal.Color(r=200, g=90, b=255, a=255), lights=((0.0, -50.0, 20.0, 24000.0, 60.0), (0.0, 35.0, 26.0, 24000.0, 55.0)))
    dressing.place_event(kit.M(60.0, -165.0, 0.0), 0.0, [piston, leech], enemy_class)

    abyss = look.place(unreal.ELFallZone, kit.M(0.0, 0.0, -50.0))
    abyss.set_editor_property("extent", unreal.Vector(60000.0, 60000.0, 2000.0))
    abyss.set_actor_label("Abyss")

    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    mode = unreal.load_asset(kit.BLUEPRINTS + "/Core/BP_ELGameMode")
    world.get_world_settings().set_editor_property("default_game_mode", mode.generated_class())
    levels.save_current_level()
    unreal.log("[AfterformEntropy] Map " + MAP_PATH)


if __name__ == "__main__":
    build()
