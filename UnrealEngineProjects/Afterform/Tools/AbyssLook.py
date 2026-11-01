"""
The lower layer of the Interworld, the Abyss of Broken Forms (GDD 8.2, ArtData PALETTES 5.3.3), on L_ELAbyss: what does not depend on
the seed. Light, sky, the threads of light that join top and bottom, the far echo islands and the debris a hero falls past.
The floor and the portals are built from the seed at run time (AELAbyssDirector).
Tools/CreateTestContent.py calls dress_abyss() when it builds the map. Run alone it replaces only what it placed before:
  UnrealEditor-Cmd.exe Afterform.uproject -run=pythonscript -script="<path>/Tools/AbyssLook.py" -unattended -nosplash
"""

import math
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ForgeLook as look  # noqa: E402

MAP_PATH = "/Game/Afterform/Maps/L_ELAbyss"

# Lower and darker than the top: cold light from above, violet from the depth.
LIGHT = {
    "sun_rotation": unreal.Rotator(roll=0.0, pitch=-62.0, yaw=40.0),
    "sun_intensity": 2.4,
    "sun_color": unreal.Color(r=150, g=165, b=210, a=255),
    "fill_rotation": unreal.Rotator(roll=0.0, pitch=45.0, yaw=200.0),
    "fill_intensity": 1.1,
    "fill_color": unreal.Color(r=170, g=80, b=230, a=255),
    "sky_intensity": 9.0,
    "fog_density": 0.002,
    "fog_falloff": 0.02,
    "fog_color": unreal.LinearColor(0.003, 0.0015, 0.008, 1.0),
    "fog_start": 12000.0,
    "exposure": 1.5,
}

# Threads of light from the top of the world down (GDD 8.2): (x, y, material) in meters.
THREADS = ((-90.0, 40.0, "MI_ELLightThread"), (110.0, -60.0, "MI_ELLightThread"), (40.0, 130.0, "MI_ELTraceEydora"), (-130.0, -80.0, "MI_ELTraceMnemora"),
           (140.0, 70.0, "MI_ELTraceNarKael"), (-30.0, -140.0, "MI_ELLightThread"), (60.0, -115.0, "MI_ELTraceEydora"), (-150.0, 20.0, "MI_ELTraceNarKael"))
# Echo islands far away: (x, y, z, size) in meters. Their shapes tell of other worlds, and they cannot be reached.
ECHOES = ((-320.0, 180.0, 60.0, 60.0), (300.0, 240.0, -40.0, 80.0), (360.0, -160.0, 90.0, 50.0), (-260.0, -280.0, -70.0, 70.0), (60.0, 380.0, 130.0, 55.0), (-40.0, -360.0, 40.0, 65.0))
# Debris along the fall: pieces that flash past a falling hero.
DEBRIS = 70


def m(x, y, z=0.0):
    """A position written in meters."""
    return unreal.Vector(x * 100.0, y * 100.0, z * 100.0)


def place_threads(cube):
    for index, (x, y, material) in enumerate(THREADS):
        look.block(cube, look.load(material), m(x, y, 150.0), unreal.Vector(0.5, 0.5, 1400.0), "LightThread" + str(index), solid=False)


def place_echoes(cube, cone):
    stone = look.load("MI_ELAbyssStone")
    rock = look.load("MI_ELBetweenStone")
    for index, (x, y, z, size) in enumerate(ECHOES):
        look.block(cube, stone, m(x, y, z), unreal.Vector(size, size * 0.8, 10.0), "EchoIsland" + str(index), unreal.Rotator(roll=index * 3.0 - 6.0, pitch=0.0, yaw=index * 37.0), solid=False)
        look.block(cone, rock, m(x, y, z - size * 0.6), unreal.Vector(size * 0.9, size * 0.9, size), "EchoRock" + str(index), unreal.Rotator(roll=180.0, pitch=0.0, yaw=0.0), solid=False)


def place_debris(cube):
    """Spiral of debris around the shaft of the fall; none of it stands where a hero lands."""
    materials = ("MI_ELAbyssStone", "MI_ELBetweenStone", "MI_ELChaosFracture", "MI_ELAshBone", "MI_ELLivingRoot")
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
    look.place_sky(sphere, "MI_ELSkyAbyss")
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
