"""
The Amber Metropolis as a dimension of a run (owner's order of 2026-11-07: "make the other dimensions"): map L_ELAmber,
an open city of about 360 x 370 m (GDD 25.7) instead of the test plaza L_ELAmberMetropolis (it stays for the tests).

Districts stand on islands over the abyss; the gaps between them are the city's rifts, crossed by bridges and an
elevated line (GDD 15.9: ranged pressure, terminals, electrical zones, urban networks; ArtData PALETTES: dark bronze,
amber, graphite, electric turquoise, conductive veins). Every place has one idea:
  Terminal Square (south): the start, calm, the avenue ahead.
  Signal Avenue (middle): a long street between amber towers - Bruisers, Spearmen with the Signal Moth, a live-wire
    puddle; the Glass-Line Sniper watches it from its perch at the north end.
  Spark Market (west, across a rift): stalls, Shock puddles, Street Spark Hounds, a grounding rod.
  The Thirteenth Line (east, over the elevated line): the mini-boss Conductor at the north end of a long street; its
    signal lanes cover the street.
  Terminal Hub (north, 3 m higher): the goal, the Terminal Warden with its terminals and escort; the exits gather here.
  Central Intersection (north-west): the Mother Traffic Core over a round crossing ringed by traffic poles.
  Amber Domain (north-east): the Aspect of Lumar; its pillar of light is seen from the start.

Blocks are placeholders for the environment kit (tracker sheet ART REPLACEMENT). Distances are meters of the GDD scale.
Run in the editor (editor closed), after Tools/CreateTestContent.py made the enemies:
  UnrealEditor-Cmd.exe Afterform.uproject -run=pythonscript -script="<path>/Tools/AmberMap.py" -unattended -nosplash
CreateTestContent.py calls build() itself.
"""

import math
import os
import sys

import unreal

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import ForgeLook as look  # noqa: E402
import ForgeMap as kit  # noqa: E402
import MapDressing as dressing  # noqa: E402

MAP_PATH = "/Game/Afterform/Maps/L_ELAmber"

# Districts: name, middle (x, y), size (x, y), height of the top (m).
ISLANDS = (
    ("TerminalSquare", (0.0, -160.0), (90.0, 60.0), 0.0),
    ("SignalAvenue", (0.0, -55.0), (70.0, 150.0), 0.0),
    ("SparkMarket", (-118.0, -60.0), (110.0, 110.0), 0.0),
    ("ThirteenthLine", (128.0, -40.0), (110.0, 124.0), 0.0),
    ("TerminalHub", (0.0, 88.0), (120.0, 84.0), 3.0),
    ("CentralIntersection", (-122.0, 152.0), (100.0, 100.0), 3.0),
    ("AmberDomain", (126.0, 156.0), (100.0, 100.0), 3.0),
)

# Bridges over the rifts: start, end (x, y, z), width.
BRIDGES = (
    ((-36.0, -95.0, 0.0), (-62.0, -95.0, 0.0), 12.0),     # Avenue - Market, south
    ((-36.0, -25.0, 0.0), (-62.0, -25.0, 0.0), 12.0),     # Avenue - Market, north
    ((36.0, -60.0, 0.0), (74.0, -60.0, 0.0), 14.0),       # Avenue - Thirteenth Line (the elevated line runs over it)
    ((0.0, 19.0, 0.0), (0.0, 47.0, 3.0), 22.0),           # Avenue - Hub (up)
    ((-61.0, 120.0, 3.0), (-71.0, 125.0, 3.0), 12.0),     # Hub - Intersection
    ((61.0, 120.0, 3.0), (77.0, 125.0, 3.0), 12.0),       # Hub - Domain
    ((-118.0, -4.0, 0.0), (-122.0, 103.0, 3.0), 10.0),    # Market - Intersection (the long climb)
    ((128.0, 22.0, 0.0), (126.0, 107.0, 3.0), 10.0),      # Thirteenth Line - Domain
)

# Towers: (x, y, width, depth, height, glow): amber towers with lit windows, dark bronze ones without.
TOWERS = (
    # Signal Avenue, both sides.
    (-28.0, -110.0, 12.0, 16.0, 38.0, True), (28.0, -100.0, 12.0, 20.0, 30.0, False), (-28.0, -60.0, 12.0, 14.0, 22.0, False),
    (28.0, -45.0, 12.0, 14.0, 44.0, True), (-28.0, -5.0, 12.0, 16.0, 30.0, True), (28.0, 5.0, 12.0, 12.0, 18.0, False),
    # Spark Market edges.
    (-165.0, -100.0, 14.0, 20.0, 34.0, True), (-165.0, -20.0, 14.0, 24.0, 26.0, False), (-110.0, -110.0, 30.0, 10.0, 16.0, False),
    # The Thirteenth Line: two rows of towers along the street.
    (78.0, -90.0, 10.0, 18.0, 30.0, False), (178.0, -90.0, 10.0, 18.0, 36.0, True), (78.0, 0.0, 10.0, 16.0, 40.0, True),
    (178.0, 0.0, 10.0, 16.0, 28.0, False),
    # Terminal Hub, the far side.
    (-45.0, 122.0, 20.0, 10.0, 26.0, True), (45.0, 122.0, 20.0, 10.0, 34.0, False),
)

# Market stalls (low cover): (x, y, yaw).
STALLS = ((-130.0, -40.0, 0.0), (-100.0, -70.0, 90.0), (-145.0, -75.0, 30.0), (-90.0, -30.0, 0.0), (-125.0, 0.0, -20.0))

# Conductive veins across the streets: (x, y, z, length, yaw).
VEINS = ((0.0, -60.0, 0.0, 140.0, 90.0), (-6.0, -60.0, 0.0, 140.0, 90.0), (128.0, -45.0, 0.0, 110.0, 90.0), (-118.0, -60.0, 0.0, 90.0, 0.0),
         (0.0, 88.0, 3.0, 100.0, 0.0))

# Street lamps: warm pools along the avenue and the line (x, y, z).
LAMPS = ((-15.0, -120.0, 0.0), (15.0, -80.0, 0.0), (-15.0, -30.0, 0.0), (15.0, 10.0, 0.0), (110.0, -70.0, 0.0), (150.0, -20.0, 0.0),
         (-118.0, -60.0, 0.0), (0.0, 100.0, 3.0))

# The light of the city: a low amber evening sun from behind the start, a turquoise fill from the conduits.
LIGHT = {"sun_rotation": unreal.Rotator(roll=0.0, pitch=-24.0, yaw=70.0), "sun_intensity": 2.8, "sun_color": unreal.Color(r=255, g=184, b=112, a=255),
         "fill_rotation": unreal.Rotator(roll=0.0, pitch=-15.0, yaw=-110.0), "fill_intensity": 0.5, "fill_color": unreal.Color(r=90, g=220, b=210, a=255),
         "sky_intensity": 5.0, "fog_density": 0.004, "fog_falloff": 0.12, "fog_color": unreal.LinearColor(0.05, 0.035, 0.02, 1.0), "fog_start": 5000.0,
         "exposure": 1.5}


def clean_map(path):
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = look.actors()
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        if not levels.load_level(path):
            raise RuntimeError("Could not load " + path)
        for actor in actors.get_all_level_actors():
            if not isinstance(actor, (unreal.WorldSettings, unreal.Brush)):
                actors.destroy_actor(actor)
    elif not levels.new_level(path):
        raise RuntimeError("Could not create " + path)
    return levels


def lamp(cube, cylinder, index, x, y, z, metal, glow):
    look.block(cylinder, metal, kit.M(x, y, z + 6.0), unreal.Vector(0.6, 0.6, 12.0), "Lamp%d" % index)
    look.block(cube, glow, kit.M(x, y, z + 12.5), unreal.Vector(1.6, 1.6, 1.0), "Lamp%dHead" % index, solid=False)
    light = look.place(unreal.PointLight, kit.M(x, y, z + 11.0))
    component = light.point_light_component
    component.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    component.set_editor_property("intensity", 9000.0)
    component.set_editor_property("attenuation_radius", 3200.0)
    component.set_editor_property("light_color", unreal.Color(r=255, g=170, b=80, a=255))
    component.set_editor_property("cast_shadows", False)


def build():
    levels = clean_map(MAP_PATH)
    cube = unreal.load_asset("/Engine/BasicShapes/Cube.Cube")
    cylinder = unreal.load_asset("/Engine/BasicShapes/Cylinder.Cylinder")
    sphere = unreal.load_asset("/Engine/BasicShapes/Sphere.Sphere")
    street = look.load("MI_ELAmberStreet")
    tower = look.load("MI_ELAmberTower")
    glow_block = look.load("MI_ELAmberGlowBlock")
    conduit = look.load("MI_ELAmberConduit")
    bronze = look.load("MI_ELAmberBronzeMetal")
    arena = look.load("MI_ELAmberArenaFloor")
    rods = look.load("MI_ELAmberGroundRod") if unreal.EditorAssetLibrary.does_asset_exist(look.MATERIALS + "MI_ELAmberGroundRod") else bronze
    lamps = [look.load("MI_ELTrafficLamp" + name) for name in ("Red", "Yellow", "Green")]

    look.place_lights(LIGHT)
    look.place_sky(sphere, "MI_ELSkyAmber")

    # ---------- Ground: districts, rifts, bridges ----------
    for name, middle, size, height in ISLANDS:
        kit.island(cube, street, bronze, name, middle, size, height)
    for index, (start, end, width) in enumerate(BRIDGES):
        kit.walkway(cube, street, bronze, start, end, width, "Bridge" + str(index))
    # The elevated line over the bridge to the Thirteenth Line: pillars and a beam of bronze, a landmark of the city.
    for index, x in enumerate((20.0, 55.0, 90.0)):
        look.block(cube, bronze, kit.M(x, -72.0, 7.0), unreal.Vector(3.0, 3.0, 14.0), "LinePillar" + str(index))
    look.block(cube, bronze, kit.M(55.0, -72.0, 15.0), unreal.Vector(90.0, 6.0, 2.0), "ElevatedLine")
    look.block(cube, conduit, kit.M(55.0, -72.0, 16.1), unreal.Vector(90.0, 0.6, 0.2), "ElevatedLineConduit", solid=False)

    # ---------- Towers, stalls, veins, lamps ----------
    for index, (x, y, width, depth, height, lit) in enumerate(TOWERS):
        ground = 3.0 if y > 40.0 else 0.0
        look.block(cube, glow_block if lit else tower, kit.M(x, y, ground + height * 0.5), unreal.Vector(width, depth, height), "Tower" + str(index))
        look.block(cube, bronze, kit.M(x, y, ground + height + 0.4), unreal.Vector(width + 1.2, depth + 1.2, 0.8), "TowerCap" + str(index))
    for index, (x, y, yaw) in enumerate(STALLS):
        look.block(cube, bronze, kit.M(x, y, 1.5), unreal.Vector(10.0, 4.0, 3.0), "Stall" + str(index), unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw))
        look.block(cube, glow_block, kit.M(x, y, 4.0), unreal.Vector(11.0, 5.0, 0.4), "StallAwning" + str(index), unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw))
    for index, (x, y, z, length, yaw) in enumerate(VEINS):
        look.block(cube, conduit, kit.M(x, y, z + 0.03), unreal.Vector(length, 0.6, 0.06), "ConductiveVein" + str(index),
                   unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw), solid=False)
    for index, (x, y, z) in enumerate(LAMPS):
        lamp(cube, cylinder, index, x, y, z, bronze, glow_block)

    # ---------- Electrical zones (GDD 14.13: a source and a counterplay) ----------
    for index, (x, y, z, radius) in enumerate(((10.0, -40.0, 0.0, 7.0), (-125.0, -85.0, 0.0, 9.0), (-95.0, -10.0, 0.0, 7.0))):
        puddle = look.place(unreal.ELStatusZone, kit.M(x, y, z + 0.1))
        puddle.set_editor_property("effect", unreal.ELStatusEffect.SHOCK)
        puddle.set_editor_property("buildup_per_second", 50.0)
        puddle.set_editor_property("radius", radius * 100.0)
        puddle.set_actor_label("LiveWirePuddle" + str(index))
        look.block(cylinder, conduit, kit.M(x, y, z + 0.04), unreal.Vector(radius * 2.0, radius * 2.0, 0.05), "LiveWirePuddleFloor" + str(index), solid=False)
    for index, (x, y, z) in enumerate(((-140.0, -40.0, 0.0), (-30.0, 95.0, 3.0), (100.0, -70.0, 0.0))):
        rod = look.place(unreal.ELStatusZone, kit.M(x, y, z + 0.1))
        rod.set_editor_property("effect", unreal.ELStatusEffect.SHOCK)
        rod.set_editor_property("drains", True)
        rod.set_editor_property("buildup_per_second", 120.0)
        rod.set_editor_property("radius", 650.0)
        rod.set_actor_label("GroundingRod" + str(index))
        look.block(cylinder, rods, kit.M(x, y, z + 4.5), unreal.Vector(1.5, 1.5, 9.0), "GroundingRodPost" + str(index))

    # ---------- The start ----------
    look.block(cube, tower, kit.M(-30.0, -182.0, 8.0), unreal.Vector(24.0, 8.0, 16.0), "SquareTerminal0")
    look.block(cube, glow_block, kit.M(30.0, -182.0, 6.0), unreal.Vector(20.0, 8.0, 12.0), "SquareTerminal1")
    start = look.place(unreal.PlayerStart, kit.M(0.0, -172.0, 3.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=90.0))
    start.set_actor_label("PlayerStart")

    # ---------- The Sniper's perch on the hub, over the north end of the avenue: 9 m up, a ramp from the hub ----------
    look.block(cube, bronze, kit.M(38.0, 60.0, 7.5), unreal.Vector(16.0, 14.0, 9.0), "SniperPerch")
    kit.walkway(cube, street, bronze, (38.0, 84.0, 3.0), (38.0, 67.5, 12.0), 6.0, "SniperRamp")

    # ---------- Arenas ----------
    # The Thirteenth Line: the street itself is the arena; its north end is the Conductor's.
    look.block(cube, arena, kit.M(128.0, -45.0, 0.02), unreal.Vector(70.0, 100.0, 0.04), "ThirteenthLineFloor", solid=False)
    # The crossing of the Mother Traffic Core: a round floor 66 m across ringed by traffic poles.
    look.block(cylinder, arena, kit.M(-122.0, 152.0, 3.01), unreal.Vector(66.0, 66.0, 0.02), "IntersectionFloor")
    for index in range(12):
        angle = math.radians(index * 30.0 + 15.0)
        x = -122.0 + math.cos(angle) * 36.0
        y = 152.0 + math.sin(angle) * 36.0
        look.block(cylinder, bronze, kit.M(x, y, 9.0), unreal.Vector(1.2, 1.2, 12.0), "TrafficPole" + str(index))
        look.block(cube, lamps[index % 3], kit.M(x, y, 15.5), unreal.Vector(2.4, 2.4, 2.4), "TrafficPoleLamp" + str(index))
    # The Amber Domain: an amber floor 66 m across, network pylons on its edge.
    look.block(cylinder, look.load("MI_ELAmberDomainFloor") if unreal.EditorAssetLibrary.does_asset_exist(look.MATERIALS + "MI_ELAmberDomainFloor") else arena,
               kit.M(126.0, 156.0, 3.01), unreal.Vector(66.0, 66.0, 0.02), "AmberDomainFloor")
    for index in range(10):
        angle = math.radians(index * 36.0)
        x = 126.0 + math.cos(angle) * 37.0
        y = 156.0 + math.sin(angle) * 37.0
        look.block(cylinder, tower, kit.M(x, y, 10.5), unreal.Vector(1.5, 1.5, 15.0), "AmberPylon" + str(index))
        look.block(cube, glow_block, kit.M(x, y, 18.6), unreal.Vector(3.0, 3.0, 1.8), "AmberPylonCap" + str(index))

    # ---------- Enemies ----------
    enemy_class = unreal.load_asset(kit.BLUEPRINTS + "/Enemies/BP_ELEnemy").generated_class()
    bruiser, spearman, moth, hound = kit.enemy("DA_ELEnemyAmberBruiser"), kit.enemy("DA_ELEnemyVoltSpearman"), kit.enemy("DA_ELEnemySignalMoth"), kit.enemy("DA_ELEnemyStreetSparkHound")
    warden, sniper = kit.enemy("DA_ELEnemyTerminalWarden"), kit.enemy("DA_ELEnemyGlassLineSniper")
    conductor, core, lumar = kit.enemy("DA_ELEnemyConductor"), kit.enemy("DA_ELEnemyTrafficCore"), kit.enemy("DA_ELEnemyLumar")
    kit.spawner(kit.M(0.0, -75.0, 0.0), [(bruiser, 2)], 10.0, "SpawnerAvenueBruisers", enemy_class)
    kit.spawner(kit.M(8.0, -15.0, 0.0), [(spearman, 2), (moth, 1)], 12.0, "SpawnerSignalLine", enemy_class)
    kit.spawner(kit.M(38.0, 60.0, 12.2), [(sniper, 1)], 0.0, "SpawnerGlassLineSniper", enemy_class)
    kit.spawner(kit.M(-118.0, -45.0, 0.0), [(hound, 3)], 12.0, "SpawnerMarketHounds", enemy_class)
    kit.spawner(kit.M(-140.0, -95.0, 0.0), [(bruiser, 1), (spearman, 1)], 10.0, "SpawnerMarketCorner", enemy_class)
    kit.spawner(kit.M(105.0, -85.0, 0.0), [(bruiser, 1), (hound, 2)], 10.0, "SpawnerLineGuard", enemy_class)
    kit.spawner(kit.M(128.0, -5.0, 0.0), [(conductor, 1)], 0.0, "SpawnerConductor", enemy_class)
    kit.spawner(kit.M(-28.0, 75.0, 3.0), [(spearman, 1), (bruiser, 1)], 10.0, "SpawnerHubEscort", enemy_class)
    kit.spawner(kit.M(10.0, 105.0, 3.0), [(warden, 1)], 1.0, "SpawnerTerminalWarden", enemy_class)
    kit.spawner(kit.M(-122.0, 152.0, 3.0), [(core, 1)], 0.0, "SpawnerTrafficCore", enemy_class)
    kit.spawner(kit.M(126.0, 156.0, 3.0), [(lumar, 1)], 0.0, "SpawnerLumar", enemy_class)

    # ---------- The goal: the Terminal Warden, or the Traffic Core in the culmination; exits at the hub ----------
    goal = look.place(unreal.ELDimensionGoal, kit.M(0.0, 70.0, 3.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=-90.0))
    goal.set_editor_property("elite_enemy", warden)
    goal.set_editor_property("boss_enemy", core)
    goal.set_actor_label("DimensionGoal")

    # ---------- Dressing (2026-11-08) and the event of an Event portal ----------
    dressing.dress(cube, ISLANDS, BRIDGES, tower, glow_block, conduit, tower, [(128.0, -5.0, 36.0), (-122.0, 152.0, 36.0), (126.0, 156.0, 36.0)], 1108,
                   unreal.Color(r=255, g=170, b=80, a=255), lights=((0.0, -55.0, 18.0, 24000.0, 60.0), (0.0, 88.0, 20.0, 24000.0, 55.0)))
    dressing.place_event(kit.M(32.0, -150.0, 0.0), 0.0, [bruiser, hound], enemy_class)

    abyss = look.place(unreal.ELFallZone, kit.M(0.0, 0.0, -50.0))
    abyss.set_editor_property("extent", unreal.Vector(60000.0, 60000.0, 2000.0))
    abyss.set_actor_label("Abyss")

    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    mode = unreal.load_asset(kit.BLUEPRINTS + "/Core/BP_ELGameMode")
    world.get_world_settings().set_editor_property("default_game_mode", mode.generated_class())
    levels.save_current_level()
    unreal.log("[AfterformAmber] Map " + MAP_PATH)


if __name__ == "__main__":
    build()
