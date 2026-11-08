"""
The Heart of the Rift (GDD 26.4-26.6): map L_ELHeart, the finale, entered from the Interworld once three Guardians have
fallen. A round platform of ash stone, 160 m across, hangs in the Rift. Three wide bands of light cross its floor, one
per world (Eydora green, Mnemora silver-blue, Nar-Kael violet); a ring of pale gold - the Interworld - runs around the
middle, where the Heart stands. The heroes arrive on a pier in the south. Broken pieces of the three worlds drift around:
a furnace chimney of the Forge, an archive tower, a torn slab of the Engine. Nothing stands on the platform itself: the
four phases need all of it (roots, seals, echoes, the shards of the Obelisk at 27 m from the Heart).

Run in the editor (editor closed), after Tools/CreateTestContent.py made the Heart:
  UnrealEditor-Cmd.exe Afterform.uproject -run=pythonscript -script="<path>/Tools/HeartMap.py" -unattended -nosplash
CreateTestContent.py calls build() itself.
"""

import math
import os
import random
import sys

import unreal

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import AmberMap  # noqa: E402
import ForgeLook as look  # noqa: E402
import ForgeMap as kit  # noqa: E402
import MapDressing as dressing  # noqa: E402

MAP_PATH = "/Game/Afterform/Maps/L_ELHeart"

# Radius of the platform (m) and the pier of arrival: middle (x, y), size (x, y).
PLATFORM_RADIUS = 80.0
PIER = ((0.0, -105.0), (30.0, 40.0))

# The bands of the three worlds: (yaw of the band through the middle, material key).
BANDS = ((90.0, "Mnemora"), (30.0, "Eydora"), (150.0, "NarKael"))

# Pieces of the three worlds drifting around the platform: (x, y, z, width, depth, height, yaw, pitch, roll, material key).
PIECES = ((-150.0, 60.0, 30.0, 16.0, 16.0, 60.0, 10.0, 12.0, -6.0, "Eydora"), (160.0, 50.0, 24.0, 22.0, 22.0, 40.0, -20.0, -10.0, 14.0, "NarKael"),
          (-40.0, 170.0, 40.0, 14.0, 14.0, 70.0, 0.0, 8.0, 10.0, "Mnemora"), (120.0, -140.0, 10.0, 30.0, 8.0, 20.0, 35.0, 25.0, 0.0, "NarKael"),
          (-130.0, -120.0, 18.0, 18.0, 18.0, 30.0, 60.0, -15.0, 20.0, "Eydora"), (60.0, 160.0, 52.0, 26.0, 6.0, 26.0, -40.0, 30.0, -25.0, "Mnemora"))

# A pale gold light from above (the Interworld), a violet fill from below (the Rift).
LIGHT = {"sun_rotation": unreal.Rotator(roll=0.0, pitch=-55.0, yaw=30.0), "sun_intensity": 2.4, "sun_color": unreal.Color(r=255, g=238, b=210, a=255),
         "fill_rotation": unreal.Rotator(roll=0.0, pitch=30.0, yaw=-150.0), "fill_intensity": 0.7, "fill_color": unreal.Color(r=170, g=90, b=255, a=255),
         "sky_intensity": 4.0, "fog_density": 0.004, "fog_falloff": 0.06, "fog_color": unreal.LinearColor(0.05, 0.04, 0.08, 1.0), "fog_start": 5000.0,
         "exposure": 1.35}


def build():
    levels = AmberMap.clean_map(MAP_PATH)
    cube = unreal.load_asset("/Engine/BasicShapes/Cube.Cube")
    cylinder = unreal.load_asset("/Engine/BasicShapes/Cylinder.Cylinder")
    sphere = unreal.load_asset("/Engine/BasicShapes/Sphere.Sphere")
    floor = look.load("MI_ELHeartFloor")
    stone = look.load("MI_ELHeartStone")
    glow = {key: look.load("MI_ELHeartGlow" + key) for key in ("Eydora", "Mnemora", "NarKael", "Gold")}

    look.place_lights(LIGHT)
    look.place_sky(sphere, "MI_ELSkyHeart")

    # ---------- The platform and the pier ----------
    diameter = PLATFORM_RADIUS * 2.0
    look.block(cylinder, floor, kit.M(0.0, 0.0, -1.0), unreal.Vector(diameter, diameter, 2.0), "HeartPlatform")
    look.block(cylinder, stone, kit.M(0.0, 0.0, -14.0), unreal.Vector(diameter - 6.0, diameter - 6.0, 24.0), "HeartPlatformCliff")
    look.block(cylinder, stone, kit.M(0.0, 0.0, -36.0), unreal.Vector(diameter - 30.0, diameter - 30.0, 20.0), "HeartPlatformRoot", solid=False)
    look.block(cylinder, glow["Gold"], kit.M(0.0, 0.0, -1.6), unreal.Vector(diameter + 0.6, diameter + 0.6, 0.35), "HeartPlatformRim", solid=False)
    kit.island(cube, floor, stone, "ArrivalPier", PIER[0], PIER[1], 0.0)

    # ---------- The three worlds and the Interworld on the floor ----------
    for yaw, key in BANDS:
        look.block(cube, glow[key], kit.M(0.0, 0.0, 0.03), unreal.Vector(diameter - 8.0, 3.0, 0.04), "Band" + key,
                   unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw), solid=False)
    for index in range(48):
        angle = math.radians(index * 7.5)
        look.block(cube, glow["Gold"], kit.M(math.cos(angle) * 45.0, math.sin(angle) * 45.0, 0.04), unreal.Vector(5.6, 0.8, 0.05),
                   "InterworldRing" + str(index), unreal.Rotator(roll=0.0, pitch=0.0, yaw=index * 7.5 + 90.0), solid=False)
    # Three tall stones on the rim carry the light of their world: landmarks for the three sides of the fight.
    for yaw, key in BANDS:
        for end in (-1.0, 1.0):
            angle = math.radians(yaw) if end > 0 else math.radians(yaw + 180.0)
            x, y = math.cos(angle) * (PLATFORM_RADIUS + 6.0), math.sin(angle) * (PLATFORM_RADIUS + 6.0)
            if y < -60.0 and abs(x) < 25.0:
                continue
            look.block(cube, stone, kit.M(x, y, 14.0), unreal.Vector(5.0, 5.0, 34.0), "WorldStone%s%d" % (key, int(end)), solid=False)
            look.block(cube, glow[key], kit.M(x, y, 31.5), unreal.Vector(5.6, 5.6, 1.2), "WorldStoneLight%s%d" % (key, int(end)), solid=False)

    # ---------- Pieces of the three worlds drifting around ----------
    for index, (x, y, z, width, depth, height, yaw, pitch, roll, key) in enumerate(PIECES):
        rotation = unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw)
        look.block(cube, stone, kit.M(x, y, z), unreal.Vector(width, depth, height), "WorldPiece" + str(index), rotation, solid=False)
        look.block(cube, glow[key], kit.M(x, y, z), unreal.Vector(width + 0.4, 0.4, height + 0.4), "WorldPieceSeam" + str(index), rotation, solid=False)
    rng = random.Random(2604)
    islands = (("HeartPlatform", (0.0, 0.0), (diameter, diameter), 0.0),)
    dressing.debris(cube, stone, glow["Gold"], islands, 30, rng)
    dressing.horizon(cube, stone, glow["Gold"], rng, count=24)
    dressing.light_pools(((0.0, 0.0, 34.0, 36000.0, 90.0), (0.0, -60.0, 16.0, 14000.0, 40.0)), unreal.Color(r=255, g=232, b=200, a=255))

    start = look.place(unreal.PlayerStart, kit.M(0.0, -112.0, 3.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=90.0))
    start.set_actor_label("PlayerStart")

    # ---------- The Heart and the goal ----------
    enemy_class = unreal.load_asset(kit.BLUEPRINTS + "/Enemies/BP_ELEnemy").generated_class()
    heart = kit.enemy("DA_ELEnemyRiftHeart")
    kit.spawner(kit.M(0.0, 0.0, 0.0), [(heart, 1)], 0.0, "SpawnerHeart", enemy_class)
    # The goal faces the Heart: after it falls, the way home stands between the pier and the place it stood.
    goal = look.place(unreal.ELDimensionGoal, kit.M(0.0, -48.0, 0.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=90.0))
    goal.set_editor_property("elite_enemy", heart)
    goal.set_editor_property("boss_enemy", heart)
    goal.set_actor_label("DimensionGoal")

    abyss = look.place(unreal.ELFallZone, kit.M(0.0, 0.0, -60.0))
    abyss.set_editor_property("extent", unreal.Vector(60000.0, 60000.0, 2000.0))
    abyss.set_actor_label("Abyss")

    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    mode = unreal.load_asset(kit.BLUEPRINTS + "/Core/BP_ELGameMode")
    world.get_world_settings().set_editor_property("default_game_mode", mode.generated_class())
    levels.save_current_level()
    unreal.log("[AfterformHeart] Map " + MAP_PATH)


if __name__ == "__main__":
    build()
