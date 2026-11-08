"""
The upper layer of the Interworld, the Abode of Echoes (GDD 8.1, ArtData PALETTES 5.3.2), on L_Interworld: the floating platform
and its light. A draft of the level (task LVL-02): disks and blocks stand in for the final voxel art.

The five zones (meters, X east, Y north): Circle of Embodiment in the south, Link of Connection in the middle, Trial Ground in the
west, Obelisk of Return in the east, the Immersion Edge at the end of the bridge in the north.
Tools/CreateTestContent.py calls dress_interworld() when it builds the map. Run alone it replaces only what it placed before:
  UnrealEditor-Cmd.exe Afterform.uproject -run=pythonscript -script="<path>/Tools/InterworldLook.py" -unattended -nosplash
"""

import math
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ForgeLook as look  # noqa: E402

MAP_PATH = "/Game/Afterform/Maps/L_Interworld"

# Cold light of nowhere: the shape of the stone. The second light comes from the depth below, cold and dim.
LIGHT = {
    "sun_rotation": unreal.Rotator(roll=0.0, pitch=-46.0, yaw=115.0),
    "sun_intensity": 2.8,
    "sun_color": unreal.Color(r=150, g=175, b=215, a=255),
    "fill_rotation": unreal.Rotator(roll=0.0, pitch=35.0, yaw=-60.0),
    "fill_intensity": 0.9,
    "fill_color": unreal.Color(r=95, g=120, b=170, a=255),
    "sky_intensity": 9.0,
    "fog_density": 0.0015,
    "fog_falloff": 0.03,
    "fog_color": unreal.LinearColor(0.004, 0.004, 0.014, 1.0),
    "fog_start": 9000.0,
    "exposure": 1.5,
}

# Memory fires along the way (GDD 8.1: gold fires of memory).
FIRE_LIGHT_INTENSITY = 1400.0
FIRE_LIGHT_RADIUS = 2600.0
FIRE_LIGHT_COLOR = unreal.Color(r=241, g=223, b=163, a=255)
# Fires: (x, y) in meters.
FIRES = ((-14.0, -48.0), (14.0, -48.0), (-14.0, 34.0), (14.0, 34.0), (-11.0, 70.0), (11.0, 70.0), (-11.0, 108.0), (11.0, 108.0), (84.0, -10.0), (84.0, 10.0))
# Thickness of the floor pieces in meters; their tops are at Z = 0.
FLOOR_THICKNESS = 8.0

# Disks: (x, y, radius, material, label).
DISKS = ((0.0, -95.0, 42.0, "MI_InterworldRune", "CircleOfEmbodiment"), (0.0, 0.0, 38.0, "MI_InterworldFloor", "LinkOfConnection"),
         (-95.0, 0.0, 30.0, "MI_InterworldFloor", "TrialGround"), (95.0, 0.0, 26.0, "MI_InterworldPath", "ObeliskGround"))
# Bridges: (x, y, length along X, length along Y, label).
BRIDGES = ((0.0, -46.0, 18.0, 24.0, "BridgeSouth"), (-52.0, 0.0, 34.0, 16.0, "BridgeWest"), (52.0, 0.0, 34.0, 16.0, "BridgeEast"),
           (0.0, 75.0, 26.0, 80.0, "BridgeToTheEdge"))
# Arches over the bridge to the Edge: y of each, in meters.
ARCHES = (58.0, 84.0, 110.0)
# Chains that hold the platform to nothing: (x, y) in meters.
CHAINS = ((-48.0, -112.0), (48.0, -112.0), (-120.0, -18.0), (-74.0, 22.0), (118.0, 20.0), (72.0, -18.0), (-30.0, 36.0), (30.0, -32.0))
CHAIN_LINKS = 12


def m(x, y, z=0.0):
    """A position written in meters."""
    return unreal.Vector(x * 100.0, y * 100.0, z * 100.0)


def place_floor(cube, cylinder, cone):
    """The walkable pieces, and the rock that hangs under each disk."""
    for x, y, radius, material, label in DISKS:
        look.block(cylinder, look.load(material), m(x, y, -FLOOR_THICKNESS / 2.0), unreal.Vector(radius * 2.0, radius * 2.0, FLOOR_THICKNESS), label)
        look.block(cone, look.load("MI_BetweenStone"), m(x, y, -FLOOR_THICKNESS - radius * 0.55), unreal.Vector(radius * 1.9, radius * 1.9, radius * 1.1),
                   label + "Rock", unreal.Rotator(roll=180.0, pitch=0.0, yaw=0.0), solid=False)
    for x, y, length_x, length_y, label in BRIDGES:
        look.block(cube, look.load("MI_InterworldPath"), m(x, y, -3.0), unreal.Vector(length_x, length_y, 6.0), label)


def place_soul_trace(cube):
    """
    Turquoise traces of souls in the floor, from the Circle to the Edge (2026-11-02: no longer a dashed line, which read
    as a road marking). Small, uneven glints wander along a winding way, thick in some places and thin in others, the way
    footprints of light would; souls drifting above them come from AHubAmbience_AF.
    """
    trace = look.load("MI_SoulTrace")
    y = -50.0
    index = 0
    while y < 114.0:
        # A winding way, with a glint now on one side of it, now on the other, of different sizes and turns.
        wander = math.sin(y * 0.07) * 3.5 + math.sin(y * 0.19 + 1.3) * 1.2
        side = ((index * 37) % 7 - 3) * 0.45
        size = 0.35 + ((index * 53) % 9) * 0.09
        look.block(cube, trace, m(wander + side, y, 0.015), unreal.Vector(size, size * (1.0 + (index % 3) * 0.4), 0.03), "SoulTrace" + str(index),
                   unreal.Rotator(roll=0.0, pitch=0.0, yaw=(index * 47) % 90), solid=False)
        y += 1.1 + ((index * 29) % 5) * 0.7
        index += 1


def place_fires(cylinder, cube):
    iron = look.load("MI_ChainIron")
    gold = look.load("MI_MemoryFire")
    for index, (x, y) in enumerate(FIRES):
        look.block(cylinder, iron, m(x, y, 3.0), unreal.Vector(1.2, 1.2, 6.0), "FirePost" + str(index))
        look.block(cube, gold, m(x, y, 7.0), unreal.Vector(1.6, 1.6, 1.6), "MemoryFire" + str(index), unreal.Rotator(roll=45.0, pitch=35.0, yaw=0.0), solid=False)
        light = look.place(unreal.PointLight, m(x, y, 8.0))
        light.point_light_component.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
        light.point_light_component.set_editor_property("intensity", FIRE_LIGHT_INTENSITY)
        light.point_light_component.set_editor_property("attenuation_radius", FIRE_LIGHT_RADIUS)
        light.point_light_component.set_editor_property("light_color", FIRE_LIGHT_COLOR)
        light.point_light_component.set_editor_property("cast_shadows", False)


def place_arches(cube):
    stone = look.load("MI_BetweenStone")
    seam = look.load("MI_RunicSeam")
    for index, y in enumerate(ARCHES):
        for side in (-1.0, 1.0):
            look.block(cube, stone, m(side * 15.0, y, 13.0), unreal.Vector(4.0, 5.0, 26.0), "ArchPost%d_%d" % (index, side > 0.0))
        look.block(cube, seam, m(0.0, y, 28.0), unreal.Vector(36.0, 6.0, 4.0), "ArchTop" + str(index))


def place_rift(cube, cylinder):
    """The Immersion Edge: broken bridge ends, a far ring over the rift and the void of the Abyss below. Nothing here can be stood on."""
    stone = look.load("MI_InterworldPath")
    # Pieces of the bridge that fell and hang in the rift.
    for index, (x, y, z, turn) in enumerate(((-34.0, 128.0, -9.0, 12.0), (30.0, 140.0, -16.0, -18.0), (-20.0, 165.0, -24.0, 28.0), (38.0, 182.0, -30.0, -8.0))):
        look.block(cube, stone, m(x, y, z), unreal.Vector(18.0, 12.0, 3.0), "BrokenBridge" + str(index), unreal.Rotator(roll=index * 6.0 - 8.0, pitch=8.0, yaw=turn), solid=False)
    # A giant ring of stone segments: the mark of the Edge, seen from the Link of Connection (GDD 4.6: far landmarks).
    seam = look.load("MI_RunicSeam")
    center = m(0.0, 260.0, 30.0)
    for index in range(20):
        angle = math.radians(index * 18.0)
        location = center + unreal.Vector(math.cos(angle) * 9000.0, 0.0, math.sin(angle) * 9000.0)
        look.block(cube, seam, location, unreal.Vector(30.0, 12.0, 26.0), "EdgeRing" + str(index), unreal.Rotator(roll=0.0, pitch=-index * 18.0, yaw=0.0), solid=False)
    # Below the Edge (2026-11-09) the void of the Abyss already begins: dark stone blocks of every height going down into the dark,
    # the same blocks the heroes fall among in the Abyss, so the jump and the Abyss are one fall. Threads of light lead down.
    tower = look.load("MI_AbyssTower")
    for index in range(150):
        x = -260.0 + (index * 37 % 53) * 10.0 + (index * 13 % 7)
        y = 150.0 + (index * 29 % 47) * 10.0
        if abs(x) < 40.0 and y < 220.0:
            continue  # the shaft right under the Edge stays open: the jump falls clear
        top = -40.0 - (index * 71 % 360)
        depth = 120.0 + (index * 53 % 260)
        width = 8.0 + (index * 17 % 22)
        look.block(cube, tower, m(x, y, top - depth * 0.5), unreal.Vector(width, width * (0.6 + (index % 5) * 0.15), depth), "VoidBlock" + str(index), solid=False)
    for index, (x, y) in enumerate(((-30.0, 200.0), (45.0, 260.0), (-80.0, 320.0), (20.0, 380.0))):
        look.block(cube, look.load("MI_LightThread"), m(x, y, -300.0), unreal.Vector(0.4, 0.4, 600.0), "VoidThread" + str(index), solid=False)


def place_chains(cube):
    iron = look.load("MI_ChainIron")
    for chain, (x, y) in enumerate(CHAINS):
        for link in range(CHAIN_LINKS):
            look.block(cube, iron, m(x, y, -6.0 + link * 13.0), unreal.Vector(3.0, 7.0, 12.0), "HubChain%dLink%d" % (chain, link),
                       unreal.Rotator(roll=0.0, pitch=0.0, yaw=(link % 2) * 90.0 + chain * 23.0), solid=False)


def place_obelisk(cube):
    """Obelisk of Return: the tallest thing on the platform. The Return Tree is not built yet: for now it only marks the place."""
    look.block(cube, look.load("MI_ObeliskStone"), m(95.0, 0.0, 30.0), unreal.Vector(9.0, 9.0, 60.0), "ObeliskOfReturn")
    look.block(cube, look.load("MI_MemoryGold"), m(95.0, 0.0, 66.0), unreal.Vector(5.0, 5.0, 5.0), "ObeliskCrystal", unreal.Rotator(roll=45.0, pitch=35.0, yaw=0.0), solid=False)


def place_shards(cube):
    """Debris of different worlds hanging around the platform; it stands apart so that it never stops a hero."""
    materials = ("MI_BetweenStone", "MI_AshBone", "MI_LivingRoot", "MI_ChaosFracture")
    for index in range(26):
        angle = math.radians(index * 137.5)
        radius = 150.0 + (index * 37 % 90)
        x, y = math.cos(angle) * radius, math.sin(angle) * radius - 20.0
        size = 6.0 + (index * 13 % 15)
        look.block(cube, look.load(materials[index % 4]), m(x, y, -30.0 + (index * 29 % 70)), unreal.Vector(size, size * 0.7, size * 0.5), "Shard" + str(index),
                   unreal.Rotator(roll=index * 31.0, pitch=index * 17.0, yaw=index * 53.0), solid=False)


def dress_interworld():
    """Places the platform, the light and the sky on the open map."""
    cube = unreal.load_asset("/Engine/BasicShapes/Cube.Cube")
    cylinder = unreal.load_asset("/Engine/BasicShapes/Cylinder.Cylinder")
    cone = unreal.load_asset("/Engine/BasicShapes/Cone.Cone")
    sphere = unreal.load_asset("/Engine/BasicShapes/Sphere.Sphere")
    look.place_lights(LIGHT)
    look.place_sky(sphere, "MI_SkyInterworld")
    place_floor(cube, cylinder, cone)
    place_soul_trace(cube)
    place_fires(cylinder, cube)
    place_arches(cube)
    place_obelisk(cube)
    place_rift(cube, cylinder)
    place_chains(cube)
    place_shards(cube)


def main():
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if not levels.load_level(MAP_PATH):
        raise RuntimeError("Could not load " + MAP_PATH)
    for actor in look.actors().get_all_level_actors():
        if look.TAG in [str(tag) for tag in actor.get_editor_property("tags")]:
            look.actors().destroy_actor(actor)
    dress_interworld()
    levels.save_current_level()
    unreal.log("[AfterformInterworld] Dressed " + MAP_PATH)


if __name__ == "__main__":
    main()
