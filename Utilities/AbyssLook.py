"""
The lower layer of the Interworld, the Abyss of Broken Forms (GDD 8.2, ArtData PALETTES 5.3.3), on L_Abyss: what does not depend on
the seed. Light, sky and the debris a hero falls past (no threads of light since 2026-11-09). Since 2026-11-09 the Abyss is a
dark void of stone blocks out to the horizon; the blocks come from the seed (AAbyssDirector_AF).
The floor and the portals are built from the seed at run time (AAbyssDirector_AF).
Utilities/CreateTestContent.py calls dress_abyss() when it builds the map. Run alone it replaces only what it placed before:
  UnrealEditor-Cmd.exe Afterform.uproject -run=pythonscript -script="<path>/Utilities/AbyssLook.py" -unattended -nosplash
"""

import math
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ForgeLook as look  # noqa: E402

MAP_PATH = "/Game/Afterform/Maps/L_Abyss"

# A dark, silent void (2026-11-09): cold light from far above shapes the blocks, a haze swallows the far ones.
# 2026-11-12 (owner: "from some angles the Abyss is just dark"): the sun stands lower, so the sides of the blocks take light too;
# two lights without shadows from the other sides keep every face of a block readable; the haze is a little lighter than
# the stone in shadow, so far blocks stand as silhouettes against it instead of sinking into black.
LIGHT = {
    "sun_rotation": unreal.Rotator(roll=0.0, pitch=-50.0, yaw=35.0),
    "sun_intensity": 5.0,
    "sun_color": unreal.Color(r=200, g=214, b=235, a=255),
    "fill_rotation": unreal.Rotator(roll=0.0, pitch=-22.0, yaw=215.0),
    "fill_intensity": 1.5,
    "fill_color": unreal.Color(r=96, g=120, b=170, a=255),
    "rim_rotation": unreal.Rotator(roll=0.0, pitch=-14.0, yaw=125.0),
    "rim_intensity": 0.8,
    "rim_color": unreal.Color(r=110, g=118, b=150, a=255),
    "sky_intensity": 2.0,
    "fog_density": 0.01,
    "fog_falloff": 0.004,
    "fog_color": unreal.LinearColor(0.012, 0.017, 0.03, 1.0),
    "fog_start": 12000.0,
    "exposure": 1.5,
}

# Threads of light from the top of the world down (GDD 8.2): (x, y, material) in meters. None since 2026-11-09 (owner: no pillars of
# light in the Abyss; the portals are found by looking).
THREADS = ()
# Echo islands far away: (x, y, z, size) in meters. Since 2026-11-09 the field of blocks of AAbyssDirector_AF fills the distance instead.
ECHOES = ()
# Debris placed in the map: none since 2026-11-12. The cubes in the air are everywhere now, they move, and they come from the
# seed at run time (AbyssGenerator_AF::BuildChunk, FAbyssFloater_AF).
DEBRIS = 0


def m(x, y, z=0.0):
    """A position written in meters."""
    return unreal.Vector(x * 100.0, y * 100.0, z * 100.0)


def place_threads(cube):
    for index, (x, y, material) in enumerate(THREADS):
        look.block(cube, look.load(material), m(x, y, 150.0), unreal.Vector(0.5, 0.5, 1400.0), "LightThread" + str(index), solid=False)


def place_echoes(cube, cone):
    stone = look.load("MI_AbyssStone")
    rock = look.load("MI_BetweenStone")
    for index, (x, y, z, size) in enumerate(ECHOES):
        look.block(cube, stone, m(x, y, z), unreal.Vector(size, size * 0.8, 10.0), "EchoIsland" + str(index), unreal.Rotator(roll=index * 3.0 - 6.0, pitch=0.0, yaw=index * 37.0), solid=False)
        look.block(cone, rock, m(x, y, z - size * 0.6), unreal.Vector(size * 0.9, size * 0.9, size), "EchoRock" + str(index), unreal.Rotator(roll=180.0, pitch=0.0, yaw=0.0), solid=False)


def place_debris(cube):
    """Spiral of debris around the shaft of the fall; none of it stands where a hero lands."""
    materials = ("MI_AbyssStone", "MI_BetweenStone", "MI_ChaosFracture", "MI_AshBone", "MI_LivingRoot")
    for index in range(DEBRIS):
        angle = math.radians(index * 137.5)
        radius = 70.0 + (index * 31 % 120)
        height = 30.0 + index * 4.1
        size = 2.0 + (index * 7 % 9)
        look.block(cube, look.load(materials[index % 5]), m(math.cos(angle) * radius, math.sin(angle) * radius, height), unreal.Vector(size, size * 0.8, size * 0.6),
                   "Debris" + str(index), unreal.Rotator(roll=index * 31.0, pitch=index * 17.0, yaw=index * 53.0), solid=False)


def dress_abyss():
    """Places the light, the sky and everything that does not change with the seed."""
    cube = unreal.load_asset("/Engine/BasicShapes/Cube.Cube")
    cone = unreal.load_asset("/Engine/BasicShapes/Cone.Cone")
    sphere = unreal.load_asset("/Engine/BasicShapes/Sphere.Sphere")
    look.place_lights(LIGHT)
    look.place_sky(sphere, "MI_SkyAbyss")
    place_threads(cube)
    place_echoes(cube, cone)
    place_debris(cube)


def main():
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if not levels.load_level(MAP_PATH):
        raise RuntimeError("Could not load " + MAP_PATH)
    for actor in look.actors().get_all_level_actors():
        if look.TAG in [str(tag) for tag in actor.get_editor_property("tags")]:
            look.actors().destroy_actor(actor)
    dress_abyss()
    levels.save_current_level()
    unreal.log("[AfterformAbyss] Dressed " + MAP_PATH)


if __name__ == "__main__":
    main()
