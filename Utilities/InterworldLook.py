"""
The upper layer of the Interworld, the Abode of Echoes (GDD 8.1, ArtData PALETTES 5.3.2), on L_Interworld: the floating platform
and its light. A draft of the level (task LVL-02): disks and blocks stand in for the final voxel art.

The five zones (meters, X east, Y north): Circle of Embodiment in the south, Link of Connection in the middle, Trial Ground in the
west, Obelisk of Return in the east, the Immersion Edge at the end of the bridge in the north.
Utilities/CreateTestContent.py calls dress_interworld() when it builds the map. Run alone it replaces only what it placed before:
  UnrealEditor-Cmd.exe Afterform.uproject -run=pythonscript -script="<path>/Utilities/InterworldLook.py" -unattended -nosplash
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

# The Abode of Echoes since 2026-11-12 (owner: the old place was plain disks, cones and chains): one island of stone slabs.
# In its middle the Well, the way down into the Abyss; around the Well a wide ring to walk; four grounds on its sides:
# the Arrival in the south (the player wakes there), the Grove of Return in the east (the Return Tree), the Trial Ground in
# the west (echo dummies), the Camp in the north (a fire, heroes at rest). Everything is slabs of one grid, so the island
# reads as one broken piece of a world, thick in the middle and thin at its rim. Distances in meters.
CELL = 6.0
WELL = 18.0
RING = 62.0
# Grounds: (x, y, radius, material, label).
GROUNDS = ((0.0, -100.0, 28.0, "MI_InterworldRune", "Arrival"), (104.0, 0.0, 34.0, "MI_InterworldPath", "Grove"),
           (-104.0, 0.0, 32.0, "MI_InterworldFloor", "TrialGround"), (0.0, 100.0, 28.0, "MI_InterworldPath", "Camp"))
# Half width of the ways from the ring to the grounds.
WAY = 9.0
# Memory fires (GDD 8.1: gold fires of memory): (x, y) in meters. The large one burns in the middle of the Camp.
FIRES = ((-12.0, -70.0), (12.0, -70.0), (70.0, -12.0), (70.0, 12.0), (-70.0, -12.0), (-70.0, 12.0), (-12.0, 70.0), (12.0, 70.0))
CAMP_FIRE = (0.0, 100.0)
FIRE_LIGHT_INTENSITY = 1400.0
FIRE_LIGHT_RADIUS = 2600.0
FIRE_LIGHT_COLOR = unreal.Color(r=241, g=223, b=163, a=255)
# The Well's light from below.
WELL_LIGHT_COLOR = unreal.Color(r=110, g=242, b=230, a=255)


def m(x, y, z=0.0):
    """A position written in meters."""
    return unreal.Vector(x * 100.0, y * 100.0, z * 100.0)


def block_mesh():
    """The cube Nanite draws (Utilities/WorldLook.py); the engine's cube when it is not made yet."""
    return unreal.load_asset("/Game/Afterform/Art/Shapes/SM_Block") or unreal.load_asset("/Engine/BasicShapes/Cube.Cube")


def ground_of(x, y):
    """The material of the island at a point, or None over the void. The Well is void."""
    reach = math.hypot(x, y)
    if reach < WELL:
        return None
    if reach <= RING:
        return "MI_InterworldFloor"
    for gx, gy, radius, material, _label in GROUNDS:
        if math.hypot(x - gx, y - gy) <= radius:
            return material
    # The four ways: straight from the ring to each ground.
    if (abs(x) <= WAY and abs(y) <= 100.0) or (abs(y) <= WAY and abs(x) <= 104.0):
        return "MI_InterworldPath"
    return None


def inland(x, y):
    """How far a point of the island is from its rim, in cells (0 at the rim): the island is thick where this is large."""
    for step in range(1, 7):
        for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1), (1, 1), (-1, 1), (1, -1), (-1, -1)):
            if ground_of(x + dx * step * CELL, y + dy * step * CELL) is None:
                return step - 1
    return 6


def place_island(cube):
    """
    The slabs. Every slab's top is the floor (Z = 0); its depth grows inland, so from the side and from below the island is
    a stepped root of stone. At the rim broken slabs hang a little lower: the edge is not a cut line.
    """
    count = 0
    cells = int(150.0 / CELL)
    for iy in range(-cells, cells + 1):
        for ix in range(-cells, cells + 1):
            x, y = ix * CELL, iy * CELL
            material = ground_of(x, y)
            noise = (ix * 73 + iy * 151 + ix * iy * 7) % 17
            if material is not None:
                depth = 5.0 + inland(x, y) * 6.5 + noise * 0.35
                look.block(cube, look.load(material), m(x, y, -depth / 2.0), unreal.Vector(CELL, CELL, depth), "Slab%d_%d" % (ix, iy))
                count += 1
            elif noise < 6 and any(ground_of(x + dx * CELL, y + dy * CELL) for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))) and math.hypot(x, y) > WELL + CELL:
                drop = 1.0 + noise * 0.8
                depth = 4.0 + noise * 0.5
                look.block(cube, look.load("MI_BetweenStone"), m(x, y, -drop - depth / 2.0), unreal.Vector(CELL * 0.9, CELL * 0.9, depth), "Rim%d_%d" % (ix, iy),
                           unreal.Rotator(roll=noise - 3.0, pitch=3.0 - noise * 0.5, yaw=noise * 5.0))
                count += 1
    return count


def place_well(cube):
    """
    The Well in the middle (owner, 2026-11-12: the way down into the Abyss is in the middle of the place): a low curb of
    stones with four gaps, the light of the Rift rising out of it, and stones of the Abyss hanging in its throat.
    """
    curb = look.load("MI_RunicSeam")
    for index in range(36):
        angle = math.radians(index * 10.0)
        if index % 9 in (0, 1):
            continue  # a gap toward each of the four ways
        look.block(cube, curb, m(math.cos(angle) * (WELL + 1.2), math.sin(angle) * (WELL + 1.2), 0.9), unreal.Vector(3.2, 2.4, 1.8 + (index % 3) * 0.5), "WellCurb" + str(index),
                   unreal.Rotator(roll=0.0, pitch=0.0, yaw=index * 10.0))
    tower = look.load("MI_AbyssTower")
    for index in range(34):
        angle = math.radians(index * 47.0)
        radius = 5.0 + (index * 13 % 11)
        size = 2.0 + (index * 7 % 5)
        look.block(cube, tower, m(math.cos(angle) * radius, math.sin(angle) * radius, -8.0 - index * 3.2), unreal.Vector(size, size * 0.8, size * 0.7), "WellStone" + str(index),
                   unreal.Rotator(roll=index * 23.0, pitch=index * 31.0, yaw=index * 17.0), solid=False)
    glow = look.load("MI_RiftGlow")
    for index in range(10):
        angle = math.radians(index * 36.0)
        look.block(cube, glow, m(math.cos(angle) * 9.0, math.sin(angle) * 9.0, -70.0 - index * 4.0), unreal.Vector(7.0, 7.0, 1.0), "WellGlow" + str(index),
                   unreal.Rotator(roll=0.0, pitch=0.0, yaw=index * 36.0), solid=False)
    light = look.place(unreal.PointLight, m(0.0, 0.0, -9.0))
    light.point_light_component.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    light.point_light_component.set_editor_property("intensity", 60000.0)
    light.point_light_component.set_editor_property("attenuation_radius", 6500.0)
    light.point_light_component.set_editor_property("light_color", WELL_LIGHT_COLOR)
    light.point_light_component.set_editor_property("cast_shadows", False)


def place_fire(cube, index, x, y, size=1.0):
    """A bowl of stone on a short post, and the gold fire of memory over it."""
    iron = look.load("MI_ChainIron")
    look.block(cube, iron, m(x, y, 1.6 * size), unreal.Vector(1.0 * size, 1.0 * size, 3.2 * size), "FirePost" + str(index))
    look.block(cube, look.load("MI_BetweenStone"), m(x, y, 3.5 * size), unreal.Vector(2.6 * size, 2.6 * size, 0.8 * size), "FireBowl" + str(index), unreal.Rotator(roll=0.0, pitch=0.0, yaw=45.0))
    look.block(cube, look.load("MI_MemoryFire"), m(x, y, 4.9 * size), unreal.Vector(1.4 * size, 1.4 * size, 1.4 * size), "MemoryFire" + str(index),
               unreal.Rotator(roll=45.0, pitch=35.0, yaw=0.0), solid=False)
    light = look.place(unreal.PointLight, m(x, y, 6.0 * size))
    light.point_light_component.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    light.point_light_component.set_editor_property("intensity", FIRE_LIGHT_INTENSITY * size * size)
    light.point_light_component.set_editor_property("attenuation_radius", FIRE_LIGHT_RADIUS * size)
    light.point_light_component.set_editor_property("light_color", FIRE_LIGHT_COLOR)
    light.point_light_component.set_editor_property("cast_shadows", False)


def place_grounds(cube):
    """What stands on the four grounds: nothing here is taken from another world's set."""
    stone = look.load("MI_BetweenStone")
    seam = look.load("MI_RunicSeam")
    # Gates where the ways reach the grounds: two leaning stones and a broken lintel.
    for index, (x, y, turn) in enumerate(((0.0, -70.0, 0.0), (70.0, 0.0, 90.0), (-70.0, 0.0, 90.0), (0.0, 70.0, 0.0))):
        side = unreal.Vector(math.cos(math.radians(turn)), math.sin(math.radians(turn)), 0.0)
        for sign in (-1.0, 1.0):
            look.block(cube, stone, m(x, y, 7.0) + side * (sign * 1250.0), unreal.Vector(3.0, 3.6, 14.0), "GatePost%d_%d" % (index, sign > 0.0),
                       unreal.Rotator(roll=sign * 4.0, pitch=0.0, yaw=turn))
        look.block(cube, seam, m(x, y, 15.2) + side * -350.0, unreal.Vector(17.0, 3.2, 2.4), "GateLintel" + str(index), unreal.Rotator(roll=0.0, pitch=3.0, yaw=turn))
    # The Grove of Return: standing stones in a ring around the Tree (the Tree itself is AObelisk_AF).
    for index in range(9):
        angle = math.radians(index * 40.0 + 20.0)
        height = 6.0 + (index * 5 % 7)
        look.block(cube, look.load("MI_ObeliskStone"), m(104.0 + math.cos(angle) * 30.0, math.sin(angle) * 30.0, height / 2.0), unreal.Vector(2.6, 3.4, height), "GroveStone" + str(index),
                   unreal.Rotator(roll=(index % 3 - 1) * 3.0, pitch=0.0, yaw=index * 40.0 + 20.0))
    # The Trial Ground: a low wall around its far side and a line the dummies stand behind.
    for index in range(11):
        angle = math.radians(120.0 + index * 12.0)
        look.block(cube, stone, m(-104.0 + math.cos(angle) * 29.0, math.sin(angle) * 29.0, 1.3), unreal.Vector(5.6, 1.6, 2.6 + (index % 2) * 0.8), "TrialWall" + str(index),
                   unreal.Rotator(roll=0.0, pitch=0.0, yaw=120.0 + index * 12.0 + 90.0))
    look.block(cube, seam, m(-108.0, 0.0, 0.02), unreal.Vector(0.5, 36.0, 0.04), "TrialLine", solid=False)
    # The Camp: stones to sit on around the large fire.
    for index in range(7):
        angle = math.radians(index * 51.0 + 10.0)
        look.block(cube, stone, m(CAMP_FIRE[0] + math.cos(angle) * 11.0, CAMP_FIRE[1] + math.sin(angle) * 11.0, 0.5), unreal.Vector(2.4, 1.6, 1.0), "CampSeat" + str(index),
                   unreal.Rotator(roll=0.0, pitch=0.0, yaw=index * 51.0 + 100.0))


def place_soul_trace(cube):
    """Turquoise traces of souls in the floor, from the Arrival to the Well: small uneven glints along a winding way."""
    trace = look.load("MI_SoulTrace")
    y = -92.0
    index = 0
    while y < -WELL - 3.0:
        wander = math.sin(y * 0.09) * 3.0 + math.sin(y * 0.23 + 1.3) * 1.1
        side = ((index * 37) % 7 - 3) * 0.45
        size = 0.35 + ((index * 53) % 9) * 0.09
        look.block(cube, trace, m(wander + side, y, 0.015), unreal.Vector(size, size * (1.0 + (index % 3) * 0.4), 0.03), "SoulTrace" + str(index),
                   unreal.Rotator(roll=0.0, pitch=0.0, yaw=(index * 47) % 90), solid=False)
        y += 1.1 + ((index * 29) % 5) * 0.7
        index += 1


def place_shards(cube):
    """Debris of different worlds hanging around the island; it stands apart so that it never stops a hero."""
    materials = ("MI_BetweenStone", "MI_AshBone", "MI_LivingRoot", "MI_ChaosFracture")
    for index in range(30):
        angle = math.radians(index * 137.5)
        radius = 175.0 + (index * 37 % 110)
        x, y = math.cos(angle) * radius, math.sin(angle) * radius
        size = 6.0 + (index * 13 % 15)
        look.block(cube, look.load(materials[index % 4]), m(x, y, -20.0 + (index * 29 % 80)), unreal.Vector(size, size * 0.7, size * 0.5), "Shard" + str(index),
                   unreal.Rotator(roll=index * 31.0, pitch=index * 17.0, yaw=index * 53.0), solid=False)


def dress_interworld():
    """Places the island, the light and the sky on the open map."""
    cube = block_mesh()
    sphere = unreal.load_asset("/Engine/BasicShapes/Sphere.Sphere")
    look.place_lights(LIGHT)
    look.place_sky(sphere, "MI_SkyInterworld")
    slabs = place_island(cube)
    place_well(cube)
    place_grounds(cube)
    place_soul_trace(cube)
    for index, (x, y) in enumerate(FIRES):
        place_fire(cube, index, x, y)
    place_fire(cube, len(FIRES), CAMP_FIRE[0], CAMP_FIRE[1], 2.2)
    place_shards(cube)
    unreal.log("[AfterformInterworld] %d slabs" % slabs)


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
