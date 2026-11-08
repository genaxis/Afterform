"""
The Silicon Terraces as a dimension of a run (owner's order of 2026-11-07: "make the other dimensions"): map L_ELSilicon,
about 410 x 385 m (GDD 25.7) instead of the test terraces L_ELSiliconTerraces (they stay for the tests).

Terraces step up to the north over the abyss (GDD 15.9: range, mirages, reflections, positioning and false perspective
on multi-level terrain; ArtData PALETTES: sandstone, glass, pale silicon, cold cyan, mirage purple). Every place has one
idea:
  Sand Floor (south, 0 m): the start, a mirage field (Distortion) and a rift stabilizer; Prismatic Walkers.
  Glass Gardens (south-east, 0 m): glass plates that hide and reflect, the Obsidian Refractor.
  Middle Terrace (6 m): the Needlecasters with the Mirror Seed; its face is cover, ramps climb it.
  Prism Steps (west): floating stones rising to the upper terrace, a route by jumps; Silicon Leapers wait under them.
  Upper Terrace (12 m): the goal, the Cartographer of Mirages; the exits gather here.
  The Architect's Workshop (north-east): the mini-boss Architect of False Steps on its dais; its terrace field rises
    on the open floor south of it.
  The Hall of Parallax (north-west): Saint Parallax and its projections on a glass ring.
  The Lens (north, 18 m): the Guardian, Aspect of Lumar: Lens Without a Center, on an open glass floor.

Blocks are placeholders for the environment kit (tracker sheet ART REPLACEMENT). Distances are meters of the GDD scale.
Run in the editor (editor closed), after Tools/CreateTestContent.py made the enemies:
  UnrealEditor-Cmd.exe Afterform.uproject -run=pythonscript -script="<path>/Tools/SiliconMap.py" -unattended -nosplash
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

MAP_PATH = "/Game/Afterform/Maps/L_ELSilicon"

# Ground: name, middle (x, y), size (x, y), height of the top (m).
ISLANDS = (
    ("SandFloor", (0.0, -140.0), (160.0, 90.0), 0.0),
    ("MiddleTerrace", (0.0, -50.0), (200.0, 90.0), 6.0),
    ("UpperTerrace", (0.0, 35.0), (180.0, 80.0), 12.0),
    ("GlassGardens", (140.0, -90.0), (80.0, 110.0), 0.0),
    ("ArchitectsWorkshop", (150.0, 135.0), (120.0, 130.0), 12.0),
    ("HallOfParallax", (-145.0, 130.0), (130.0, 130.0), 12.0),
    ("TheLens", (0.0, 165.0), (110.0, 90.0), 18.0),
)

# Ramps and bridges: start, end (x, y, z), width.
BRIDGES = (
    ((-45.0, -120.0, 0.0), (-45.0, -92.0, 6.0), 12.0),   # Sand - Middle, west ramp
    ((45.0, -120.0, 0.0), (45.0, -92.0, 6.0), 12.0),     # Sand - Middle, east ramp
    ((-20.0, -30.0, 6.0), (-20.0, -2.0, 12.0), 12.0),    # Middle - Upper, west ramp
    ((60.0, -30.0, 6.0), (60.0, -2.0, 12.0), 12.0),      # Middle - Upper, east ramp
    ((78.0, -138.0, 0.0), (102.0, -138.0, 0.0), 12.0),   # Sand - Glass Gardens
    ((118.0, -50.0, 0.0), (95.0, -50.0, 6.0), 10.0),     # Glass Gardens - Middle (up)
    ((85.0, 50.0, 12.0), (112.0, 80.0, 12.0), 12.0),     # Upper - Workshop
    ((-85.0, 50.0, 12.0), (-112.0, 80.0, 12.0), 12.0),   # Upper - Hall
    ((0.0, 72.0, 12.0), (0.0, 123.0, 18.0), 14.0),       # Upper - the Lens (up)
)

# The Prism Steps: floating stones from the sand to the upper terrace (x, y, top height); a route by jumps.
STEPS = ((-92.0, -150.0, 2.0), (-112.0, -128.0, 4.0), (-124.0, -100.0, 6.0), (-120.0, -70.0, 8.0), (-108.0, -42.0, 10.0), (-96.0, -14.0, 12.0))

# Glass plates (reflections, cover): (x, y, ground, yaw, width).
PLATES = ((-30.0, -160.0, 0.0, 30.0, 12.0), (20.0, -130.0, 0.0, -20.0, 10.0), (120.0, -120.0, 0.0, 0.0, 14.0), (150.0, -95.0, 0.0, 60.0, 12.0),
          (130.0, -65.0, 0.0, -30.0, 12.0), (165.0, -130.0, 0.0, 90.0, 10.0), (-60.0, -60.0, 6.0, 70.0, 12.0), (20.0, -70.0, 6.0, 10.0, 10.0),
          (40.0, 40.0, 12.0, -40.0, 12.0), (-60.0, 25.0, 12.0, 20.0, 10.0))

# Prism pillars, landmarks seen from afar: (x, y, ground, height).
PILLARS = ((-75.0, -180.0, 0.0, 27.0), (75.0, -175.0, 0.0, 21.0), (175.0, -40.0, 0.0, 30.0), (-85.0, 70.0, 12.0, 33.0), (85.0, -5.0, 12.0, 24.0))

# Cold high light, a violet fill (the mirages), a pale sky.
LIGHT = {"sun_rotation": unreal.Rotator(roll=0.0, pitch=-40.0, yaw=70.0), "sun_intensity": 3.4, "sun_color": unreal.Color(r=236, g=244, b=255, a=255),
         "fill_rotation": unreal.Rotator(roll=0.0, pitch=-18.0, yaw=-120.0), "fill_intensity": 0.5, "fill_color": unreal.Color(r=170, g=130, b=255, a=255),
         "sky_intensity": 7.0, "fog_density": 0.003, "fog_falloff": 0.08, "fog_color": unreal.LinearColor(0.07, 0.06, 0.1, 1.0), "fog_start": 6000.0,
         "exposure": 1.2}


def build():
    levels = AmberMap.clean_map(MAP_PATH)
    cube = unreal.load_asset("/Engine/BasicShapes/Cube.Cube")
    cylinder = unreal.load_asset("/Engine/BasicShapes/Cylinder.Cylinder")
    sphere = unreal.load_asset("/Engine/BasicShapes/Sphere.Sphere")
    sand = look.load("MI_ELSiliconSandFloor")
    terrace = look.load("MI_ELSiliconTerraceStone")
    pale = look.load("MI_ELSiliconPaleStone")
    cyan = look.load("MI_ELSiliconCyanGlow")
    mirage = look.load("MI_ELSiliconMirageGlow")
    glass = look.load("MI_ELSiliconGlassPlate")
    arena = look.load("MI_ELSiliconArenaFloor")

    look.place_lights(LIGHT)
    look.place_sky(sphere, "MI_ELSkySilicon")

    # ---------- Ground ----------
    for name, middle, size, height in ISLANDS:
        kit.island(cube, sand if height <= 0.0 else terrace, pale, name, middle, size, height)
    for index, (start, end, width) in enumerate(BRIDGES):
        kit.walkway(cube, terrace, pale, start, end, width, "Ramp" + str(index))
    for index, (x, y, top) in enumerate(STEPS):
        look.block(cube, pale, kit.M(x, y, top - 1.5), unreal.Vector(14.0, 14.0, 3.0), "PrismStep" + str(index))
        look.block(cube, cyan, kit.M(x, y, top + 0.02), unreal.Vector(10.0, 10.0, 0.04), "PrismStepGlow" + str(index), solid=False)
    # Cyan light along the faces of the terraces: the edges read from below.
    for index, (y, z, width) in enumerate(((-95.0, 6.0, 200.0), (-5.0, 12.0, 180.0))):
        look.block(cube, cyan, kit.M(0.0, y - 0.4, z - 0.3), unreal.Vector(width, 0.3, 0.3), "TerraceEdgeLight" + str(index), solid=False)

    # ---------- Glass plates, prism pillars ----------
    for index, (x, y, ground, yaw, width) in enumerate(PLATES):
        rotation = unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw)
        look.block(cube, glass, kit.M(x, y, ground + 7.5), unreal.Vector(width, 0.8, 15.0), "GlassPlate" + str(index), rotation)
        look.block(cube, cyan, kit.M(x, y, ground + 15.2), unreal.Vector(width + 0.3, 1.0, 0.4), "GlassPlateTop" + str(index), rotation, solid=False)
    for index, (x, y, ground, height) in enumerate(PILLARS):
        rotation = unreal.Rotator(roll=0.0, pitch=0.0, yaw=45.0)
        look.block(cube, pale, kit.M(x, y, ground + height * 0.5), unreal.Vector(5.0, 5.0, height), "PrismPillar" + str(index), rotation)
        look.block(cube, mirage, kit.M(x, y, ground + height + 1.5), unreal.Vector(3.0, 3.0, 3.0), "PrismPillarTip" + str(index), rotation, solid=False)

    # ---------- Distortion: a mirage field and its counterplay, rift stabilizers ----------
    for index, (x, y, z, radius) in enumerate(((-40.0, -155.0, 0.0, 12.0), (150.0, -100.0, 0.0, 9.0))):
        field = look.place(unreal.ELStatusZone, kit.M(x, y, z + 0.1))
        field.set_editor_property("effect", unreal.ELStatusEffect.DISTORTION)
        field.set_editor_property("buildup_per_second", 35.0)
        field.set_editor_property("radius", radius * 100.0)
        field.set_actor_label("MirageField" + str(index))
        look.block(cylinder, mirage, kit.M(x, y, z + 0.04), unreal.Vector(radius * 2.0, radius * 2.0, 0.05), "MirageFieldFloor" + str(index), solid=False)
    for index, (x, y, z) in enumerate(((-15.0, -120.0, 0.0), (40.0, -60.0, 6.0), (110.0, -140.0, 0.0))):
        post = look.place(unreal.ELStatusZone, kit.M(x, y, z + 0.1))
        post.set_editor_property("effect", unreal.ELStatusEffect.DISTORTION)
        post.set_editor_property("drains", True)
        post.set_editor_property("buildup_per_second", 120.0)
        post.set_editor_property("radius", 650.0)
        post.set_actor_label("RiftStabilizer" + str(index))
        look.block(cylinder, look.load("MI_ELSiliconStabilizer") if unreal.EditorAssetLibrary.does_asset_exist(look.MATERIALS + "MI_ELSiliconStabilizer") else cyan,
                   kit.M(x, y, z + 4.5), unreal.Vector(1.5, 1.5, 9.0), "RiftStabilizerPost" + str(index))

    # ---------- The start ----------
    start = look.place(unreal.PlayerStart, kit.M(0.0, -172.0, 3.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=90.0))
    start.set_actor_label("PlayerStart")

    # ---------- Arenas ----------
    # The Workshop: the Architect's dais (9 m) in the north; the terrace field rises on the open floor south of it.
    look.block(cube, pale, kit.M(150.0, 177.0, 16.5), unreal.Vector(45.0, 30.0, 9.0), "ArchitectDais")
    look.block(cube, cyan, kit.M(150.0, 161.8, 20.9), unreal.Vector(45.0, 0.6, 0.3), "ArchitectDaisEdge", solid=False)
    look.block(cube, arena, kit.M(150.0, 125.0, 12.02), unreal.Vector(80.0, 64.0, 0.04), "WorkshopFieldFloor", solid=False)
    for index, x in enumerate((108.0, 192.0)):
        look.block(cube, pale, kit.M(x, 180.0, 30.0), unreal.Vector(4.2, 4.2, 36.0), "WorkshopScaffold" + str(index))
        look.block(cube, cyan, kit.M(x, 180.0, 48.3), unreal.Vector(4.8, 4.8, 0.6), "WorkshopScaffoldTop" + str(index), solid=False)
    # The Hall of Parallax: a glass ring 54 m across in the middle of a pale floor, prism pillars around it.
    look.block(cylinder, arena, kit.M(-145.0, 130.0, 12.02), unreal.Vector(110.0, 110.0, 0.04), "ParallaxFloor", solid=False)
    look.block(cylinder, glass, kit.M(-145.0, 130.0, 12.05), unreal.Vector(54.0, 54.0, 0.06), "ParallaxRing", solid=False)
    for index in range(8):
        angle = math.radians(index * 45.0 + 22.5)
        x = -145.0 + math.cos(angle) * 58.0
        y = 130.0 + math.sin(angle) * 58.0
        look.block(cube, glass, kit.M(x, y, 24.0), unreal.Vector(3.6, 3.6, 24.0), "ParallaxPillar" + str(index), unreal.Rotator(roll=0.0, pitch=0.0, yaw=45.0))
        look.block(cube, mirage, kit.M(x, y, 37.2), unreal.Vector(2.7, 2.7, 2.4), "ParallaxPillarTip" + str(index), unreal.Rotator(roll=0.0, pitch=0.0, yaw=45.0), solid=False)

    # ---------- Enemies ----------
    enemy_class = unreal.load_asset(kit.BLUEPRINTS + "/Enemies/BP_ELEnemy").generated_class()
    walker, needlecaster, seed, leaper = kit.enemy("DA_ELEnemyPrismaticWalker"), kit.enemy("DA_ELEnemyTerraceNeedlecaster"), kit.enemy("DA_ELEnemyMirrorSeed"), kit.enemy("DA_ELEnemySiliconLeaper")
    cartographer, refractor = kit.enemy("DA_ELEnemyCartographer"), kit.enemy("DA_ELEnemyObsidianRefractor")
    architect, saint, lens = kit.enemy("DA_ELEnemyArchitect"), kit.enemy("DA_ELEnemySaintParallax"), kit.enemy("DA_ELEnemyLens")
    kit.spawner(kit.M(30.0, -125.0, 0.0), [(walker, 2)], 10.0, "SpawnerSandWalkers", enemy_class)
    kit.spawner(kit.M(150.0, -115.0, 0.0), [(refractor, 1)], 1.0, "SpawnerGardenRefractor", enemy_class)
    kit.spawner(kit.M(140.0, -60.0, 0.0), [(walker, 2)], 8.0, "SpawnerGardenWalkers", enemy_class)
    kit.spawner(kit.M(0.0, -55.0, 6.0), [(needlecaster, 2), (seed, 1)], 14.0, "SpawnerTerraceNeedles", enemy_class)
    kit.spawner(kit.M(-75.0, -60.0, 6.0), [(leaper, 3)], 10.0, "SpawnerLeapers", enemy_class)
    kit.spawner(kit.M(30.0, 40.0, 12.0), [(needlecaster, 1), (walker, 1)], 10.0, "SpawnerUpperEscort", enemy_class)
    kit.spawner(kit.M(-40.0, 55.0, 12.0), [(cartographer, 1)], 1.0, "SpawnerCartographer", enemy_class)
    kit.spawner(kit.M(150.0, 177.0, 21.2), [(architect, 1)], 0.0, "SpawnerArchitect", enemy_class)
    kit.spawner(kit.M(-145.0, 130.0, 12.0), [(saint, 1)], 0.0, "SpawnerSaintParallax", enemy_class)
    # The Guardian: the Lens Without a Center on its open glass floor north of the upper terrace; two prism pillars
    # stand far to its sides, the floor is clear for its false eyes (ring 33 m).
    kit.spawner(kit.M(0.0, 172.0, 18.0), [(lens, 1)], 0.0, "SpawnerLens", enemy_class)
    look.block(cylinder, glass, kit.M(0.0, 168.0, 18.05), unreal.Vector(80.0, 80.0, 0.06), "LensFloor", solid=False)
    for index, x in enumerate((-50.0, 50.0)):
        look.block(cube, pale, kit.M(x, 195.0, 34.0), unreal.Vector(4.0, 4.0, 32.0), "LensPillar" + str(index), unreal.Rotator(roll=0.0, pitch=0.0, yaw=45.0))
        look.block(cube, cyan, kit.M(x, 195.0, 50.6), unreal.Vector(4.6, 4.6, 1.0), "LensPillarTop" + str(index), unreal.Rotator(roll=0.0, pitch=0.0, yaw=45.0), solid=False)

    # ---------- The goal: the Cartographer, or Saint Parallax in the culmination; exits on the upper terrace ----------
    goal = look.place(unreal.ELDimensionGoal, kit.M(0.0, 50.0, 12.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=-90.0))
    goal.set_editor_property("elite_enemy", cartographer)
    goal.set_editor_property("boss_enemy", saint)
    goal.set_actor_label("DimensionGoal")

    # ---------- Dressing (2026-11-08) and the event of an Event portal ----------
    dressing.dress(cube, ISLANDS, BRIDGES, terrace, cyan, mirage, pale, [(150.0, 135.0, 36.0), (-145.0, 130.0, 36.0), (0.0, 172.0, 36.0)], 1109,
                   unreal.Color(r=150, g=230, b=255, a=255), lights=((0.0, -50.0, 20.0, 24000.0, 60.0), (0.0, 35.0, 26.0, 24000.0, 55.0)))
    dressing.place_event(kit.M(-55.0, -150.0, 0.0), 0.0, [walker, leaper], enemy_class)

    abyss = look.place(unreal.ELFallZone, kit.M(0.0, 0.0, -50.0))
    abyss.set_editor_property("extent", unreal.Vector(60000.0, 60000.0, 2000.0))
    abyss.set_actor_label("Abyss")

    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    mode = unreal.load_asset(kit.BLUEPRINTS + "/Core/BP_ELGameMode")
    world.get_world_settings().set_editor_property("default_game_mode", mode.generated_class())
    levels.save_current_level()
    unreal.log("[AfterformSilicon] Map " + MAP_PATH)


if __name__ == "__main__":
    build()
