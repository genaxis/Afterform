"""
The Archive of the Nameless as a dimension of a run (owner's order of 2026-11-07): map L_ELArchive, about 420 x 400 m
(GDD 25.7), world Mnemora.

Archive towers, contracts, hidden paths, names on walls (ArtData PALETTES: parchment, ink, stone dust; accents red
seals and blue archival light). The fight here is about reading the conditions (GDD 15.9). Every place has one idea:
  Reading Hall (south, 0 m): the start, ink pools (Weakening); Contract Bailiffs and Ink Scribes.
  The Stacks (south-east, 0 m): aisles between shelf walls with glowing names; Page Leeches and Index Hands come out
    of the aisles, so the corridors decide where the fight is.
  Hidden Pages (west): faint floating pages rising from the hall to the upper gallery, a route by jumps.
  Index Terrace (6 m): the Librarian of Oaths and the Bailiffs it binds; ramps climb its face.
  Upper Gallery (12 m): the goal, the Editor of Names; the exits gather here.
  The Witness's Crypt (north-east, 12 m): the Sealed Witness and its contracts on an open ring.
  The Courtroom (north-west, 12 m): the Judge of Unwritten Names; the bench of the court stands outside the ring.
  The Scales (north, 18 m): the Aspect of Ordis; its pillar of light is seen from the start.
Arenas stay clear of props: shelves, towers and benches stand outside the rings.

Blocks are placeholders for the environment kit (tracker sheet ART REPLACEMENT). Distances are meters of the GDD scale.
Run in the editor (editor closed), after Tools/CreateTestContent.py made the enemies:
  UnrealEditor-Cmd.exe Afterform.uproject -run=pythonscript -script="<path>/Tools/ArchiveMap.py" -unattended -nosplash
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

MAP_PATH = "/Game/Afterform/Maps/L_ELArchive"

# Ground: name, middle (x, y), size (x, y), height of the top (m).
ISLANDS = (
    ("ReadingHall", (0.0, -140.0), (160.0, 90.0), 0.0),
    ("IndexTerrace", (0.0, -50.0), (200.0, 90.0), 6.0),
    ("UpperGallery", (0.0, 35.0), (180.0, 80.0), 12.0),
    ("TheStacks", (140.0, -90.0), (80.0, 110.0), 0.0),
    ("WitnessCrypt", (150.0, 135.0), (120.0, 130.0), 12.0),
    ("Courtroom", (-145.0, 130.0), (130.0, 130.0), 12.0),
    ("TheScales", (0.0, 165.0), (110.0, 90.0), 18.0),
)

# Ramps and bridges: start, end (x, y, z), width.
BRIDGES = (
    ((-45.0, -120.0, 0.0), (-45.0, -92.0, 6.0), 12.0),   # Hall - Index Terrace, west ramp
    ((45.0, -120.0, 0.0), (45.0, -92.0, 6.0), 12.0),     # Hall - Index Terrace, east ramp
    ((-20.0, -30.0, 6.0), (-20.0, -2.0, 12.0), 12.0),    # Index Terrace - Gallery, west ramp
    ((60.0, -30.0, 6.0), (60.0, -2.0, 12.0), 12.0),      # Index Terrace - Gallery, east ramp
    ((78.0, -138.0, 0.0), (102.0, -138.0, 0.0), 12.0),   # Hall - Stacks
    ((118.0, -40.0, 0.0), (95.0, -40.0, 6.0), 10.0),     # Stacks - Index Terrace (up)
    ((85.0, 50.0, 12.0), (112.0, 80.0, 12.0), 12.0),     # Gallery - Crypt
    ((-85.0, 50.0, 12.0), (-112.0, 80.0, 12.0), 12.0),   # Gallery - Courtroom
    ((0.0, 72.0, 12.0), (0.0, 123.0, 18.0), 14.0),       # Gallery - Scales
)

# Hidden Pages: faint floating pages from the hall to the gallery (x, y, top height); a route by jumps.
PAGES = ((-92.0, -150.0, 2.0), (-112.0, -128.0, 4.0), (-124.0, -100.0, 6.0), (-120.0, -70.0, 8.0), (-108.0, -42.0, 10.0), (-96.0, -14.0, 12.0))

# Shelf walls of the Stacks (x; they run along y from -125 to -60) and the heights of their glowing name lines.
SHELVES = (120.0, 138.0, 156.0, 174.0)
NAME_LINES = (3.5, 8.0, 12.5)

# Archive towers, landmarks seen from afar: (x, y, ground, height); a red seal burns on each top.
TOWERS = ((-75.0, -180.0, 0.0, 36.0), (75.0, -178.0, 0.0, 28.0), (172.0, -40.0, 0.0, 42.0), (-88.0, 72.0, 12.0, 34.0), (88.0, -2.0, 12.0, 26.0))

# Reading desks in the hall: cover and the look of an archive (x, y, yaw).
DESKS = ((-20.0, -160.0, 0.0), (25.0, -150.0, 90.0), (-55.0, -125.0, 30.0), (55.0, -165.0, -20.0), (0.0, -120.0, 0.0))

# Dim cool light from high windows, a red fill (the seals), a dark sky with dust.
LIGHT = {"sun_rotation": unreal.Rotator(roll=0.0, pitch=-38.0, yaw=60.0), "sun_intensity": 2.6, "sun_color": unreal.Color(r=214, g=228, b=255, a=255),
         "fill_rotation": unreal.Rotator(roll=0.0, pitch=-15.0, yaw=-130.0), "fill_intensity": 0.35, "fill_color": unreal.Color(r=255, g=96, b=80, a=255),
         "sky_intensity": 5.0, "fog_density": 0.004, "fog_falloff": 0.08, "fog_color": unreal.LinearColor(0.05, 0.055, 0.08, 1.0), "fog_start": 5000.0,
         "exposure": 1.3}


def build():
    levels = AmberMap.clean_map(MAP_PATH)
    cube = unreal.load_asset("/Engine/BasicShapes/Cube.Cube")
    cylinder = unreal.load_asset("/Engine/BasicShapes/Cylinder.Cylinder")
    sphere = unreal.load_asset("/Engine/BasicShapes/Sphere.Sphere")
    floor = look.load("MI_ELArchiveFloor")
    stone = look.load("MI_ELArchiveStone")
    parchment = look.load("MI_ELArchiveParchment")
    blue = look.load("MI_ELArchiveBlueGlow")
    seal = look.load("MI_ELArchiveSealGlow")
    ink = look.load("MI_ELArchiveInk")
    arena = look.load("MI_ELArchiveArenaFloor")

    look.place_lights(LIGHT)
    look.place_sky(sphere, "MI_ELSkyArchive")

    # ---------- Ground ----------
    for name, middle, size, height in ISLANDS:
        kit.island(cube, floor, stone, name, middle, size, height)
    for index, (start, end, width) in enumerate(BRIDGES):
        kit.walkway(cube, floor, stone, start, end, width, "Ramp" + str(index))
    for index, (x, y, top) in enumerate(PAGES):
        look.block(cube, parchment, kit.M(x, y, top - 0.6), unreal.Vector(12.0, 9.0, 1.2), "HiddenPage" + str(index),
                   unreal.Rotator(roll=0.0, pitch=0.0, yaw=index * 23.0))
        look.block(cube, blue, kit.M(x, y, top + 0.02), unreal.Vector(8.0, 0.4, 0.04), "HiddenPageLine" + str(index),
                   unreal.Rotator(roll=0.0, pitch=0.0, yaw=index * 23.0), solid=False)
    # Blue light along the faces of the terraces: the edges read from below.
    for index, (y, z, width) in enumerate(((-95.0, 6.0, 200.0), (-5.0, 12.0, 180.0), (120.0, 18.0, 110.0))):
        look.block(cube, blue, kit.M(0.0, y - 0.4, z - 0.3), unreal.Vector(width, 0.3, 0.3), "TerraceEdgeLight" + str(index), solid=False)

    # ---------- The Stacks: shelf walls with names glowing on both faces ----------
    for index, x in enumerate(SHELVES):
        look.block(cube, stone, kit.M(x, -92.5, 9.0), unreal.Vector(3.0, 65.0, 18.0), "Shelf" + str(index))
        look.block(cube, parchment, kit.M(x, -92.5, 18.3), unreal.Vector(3.6, 66.0, 0.6), "ShelfTop" + str(index))
        for line, height in enumerate(NAME_LINES):
            for side in (-1.0, 1.0):
                look.block(cube, blue, kit.M(x + side * 1.55, -92.5, height), unreal.Vector(0.1, 60.0, 0.25),
                           "ShelfNames%d_%d_%d" % (index, line, int(side > 0)), solid=False)

    # ---------- Archive towers, reading desks ----------
    for index, (x, y, ground, height) in enumerate(TOWERS):
        look.block(cube, stone, kit.M(x, y, ground + height * 0.5), unreal.Vector(7.0, 7.0, height), "ArchiveTower" + str(index))
        look.block(cube, parchment, kit.M(x, y, ground + height * 0.62), unreal.Vector(7.6, 7.6, height * 0.2), "ArchiveTowerPages" + str(index))
        look.block(cube, seal, kit.M(x, y, ground + height + 1.0), unreal.Vector(3.0, 3.0, 2.0), "ArchiveTowerSeal" + str(index), solid=False)
    for index, (x, y, yaw) in enumerate(DESKS):
        rotation = unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw)
        look.block(cube, ink, kit.M(x, y, 1.6), unreal.Vector(10.0, 4.0, 3.2), "ReadingDesk" + str(index), rotation)
        look.block(cube, parchment, kit.M(x, y, 3.3), unreal.Vector(8.0, 3.0, 0.2), "ReadingDeskPages" + str(index), rotation, solid=False)

    # ---------- Weakening: ink pools ----------
    for index, (x, y, z, radius) in enumerate(((-40.0, -150.0, 0.0, 10.0), (-60.0, -40.0, 6.0, 8.0))):
        pool = look.place(unreal.ELStatusZone, kit.M(x, y, z + 0.1))
        pool.set_editor_property("effect", unreal.ELStatusEffect.WEAKENING)
        pool.set_editor_property("buildup_per_second", 30.0)
        pool.set_editor_property("radius", radius * 100.0)
        pool.set_actor_label("InkPool" + str(index))
        look.block(cylinder, ink, kit.M(x, y, z + 0.04), unreal.Vector(radius * 2.0, radius * 2.0, 0.05), "InkPoolFloor" + str(index), solid=False)

    # ---------- The start ----------
    start = look.place(unreal.PlayerStart, kit.M(0.0, -172.0, 3.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=90.0))
    start.set_actor_label("PlayerStart")

    # ---------- Arenas (rings 66 m across: contracts and seals stand 22-24 m from the boss, inside the ring) ----------
    kit.ring(cube, cylinder, parchment, arena, (150.0, 135.0), 12.0, "CryptRing", 8, 3.0, 9.0)
    kit.ring(cube, cylinder, stone, arena, (-145.0, 125.0), 12.0, "CourtRing", 10, 2.5, 12.0)
    # The bench of the court beyond the north edge of the ring, a red seal over it.
    look.block(cube, ink, kit.M(-145.0, 180.0, 15.0), unreal.Vector(50.0, 10.0, 6.0), "CourtBench")
    look.block(cube, seal, kit.M(-145.0, 180.0, 22.0), unreal.Vector(6.0, 1.0, 6.0), "CourtSeal", solid=False)
    # The Scales: an open floor in front of Ordis; two pillars stand far to the sides.
    look.block(cube, arena, kit.M(0.0, 165.0, 18.02), unreal.Vector(92.0, 72.0, 0.04), "ScalesFloor", solid=False)
    for index, x in enumerate((-46.0, 46.0)):
        look.block(cube, stone, kit.M(x, 195.0, 34.0), unreal.Vector(4.0, 4.0, 32.0), "ScalesPillar" + str(index))
        look.block(cube, blue, kit.M(x, 195.0, 50.4), unreal.Vector(4.6, 4.6, 0.8), "ScalesPillarTop" + str(index), solid=False)

    # ---------- Enemies ----------
    enemy_class = unreal.load_asset(kit.BLUEPRINTS + "/Enemies/BP_ELEnemy").generated_class()
    bailiff, scribe, leech, hand = (kit.enemy("DA_ELEnemyContractBailiff"), kit.enemy("DA_ELEnemyInkScribe"),
                                    kit.enemy("DA_ELEnemyPageLeech"), kit.enemy("DA_ELEnemyIndexHand"))
    editor, librarian = kit.enemy("DA_ELEnemyEditorOfNames"), kit.enemy("DA_ELEnemyLibrarianOfOaths")
    witness, judge, ordis = kit.enemy("DA_ELEnemySealedWitness"), kit.enemy("DA_ELEnemyJudge"), kit.enemy("DA_ELEnemyOrdis")
    kit.spawner(kit.M(30.0, -130.0, 0.0), [(bailiff, 2), (scribe, 1)], 10.0, "SpawnerHallBailiffs", enemy_class)
    kit.spawner(kit.M(-30.0, -105.0, 0.0), [(scribe, 2)], 8.0, "SpawnerHallScribes", enemy_class)
    kit.spawner(kit.M(129.0, -92.0, 0.0), [(leech, 3)], 6.0, "SpawnerStacksLeeches", enemy_class)
    kit.spawner(kit.M(147.0, -92.0, 0.0), [(hand, 2)], 6.0, "SpawnerStacksHands", enemy_class)
    kit.spawner(kit.M(165.0, -92.0, 0.0), [(leech, 2), (hand, 1)], 6.0, "SpawnerStacksMixed", enemy_class)
    kit.spawner(kit.M(0.0, -55.0, 6.0), [(librarian, 1), (bailiff, 2)], 12.0, "SpawnerLibrarian", enemy_class)
    kit.spawner(kit.M(30.0, 40.0, 12.0), [(scribe, 1), (hand, 1)], 10.0, "SpawnerGalleryEscort", enemy_class)
    kit.spawner(kit.M(-40.0, 55.0, 12.0), [(editor, 1)], 1.0, "SpawnerEditor", enemy_class)
    kit.spawner(kit.M(150.0, 135.0, 12.0), [(witness, 1)], 0.0, "SpawnerWitness", enemy_class)
    kit.spawner(kit.M(-145.0, 125.0, 12.0), [(judge, 1)], 0.0, "SpawnerJudge", enemy_class)
    kit.spawner(kit.M(0.0, 172.0, 18.0), [(ordis, 1)], 0.0, "SpawnerOrdis", enemy_class)

    # ---------- The goal: the Editor of Names, or the Judge in the culmination; exits on the upper gallery ----------
    goal = look.place(unreal.ELDimensionGoal, kit.M(0.0, 50.0, 12.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=-90.0))
    goal.set_editor_property("elite_enemy", editor)
    goal.set_editor_property("boss_enemy", judge)
    goal.set_actor_label("DimensionGoal")

    # ---------- Dressing (2026-11-08) and the event of an Event portal ----------
    dressing.dress(cube, ISLANDS, BRIDGES, stone, blue, seal, stone, [(150.0, 135.0, 36.0), (-145.0, 125.0, 36.0), (0.0, 172.0, 36.0)], 1110,
                   unreal.Color(r=170, g=200, b=255, a=255), lights=((0.0, -50.0, 20.0, 24000.0, 60.0), (0.0, 35.0, 26.0, 24000.0, 55.0)))
    dressing.place_event(kit.M(60.0, -165.0, 0.0), 0.0, [bailiff, leech], enemy_class)

    abyss = look.place(unreal.ELFallZone, kit.M(0.0, 0.0, -50.0))
    abyss.set_editor_property("extent", unreal.Vector(60000.0, 60000.0, 2000.0))
    abyss.set_actor_label("Abyss")

    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    mode = unreal.load_asset(kit.BLUEPRINTS + "/Core/BP_ELGameMode")
    world.get_world_settings().set_editor_property("default_game_mode", mode.generated_class())
    levels.save_current_level()
    unreal.log("[AfterformArchive] Map " + MAP_PATH)


if __name__ == "__main__":
    build()
