"""
The look of the Forge of Heavenly Chains on L_TestArena (GDD 5.4, ArtData PALETTES: black iron, chain grey, molten orange,
furnaces, chains, fire seams): light, sky, fog, exposure, furnaces, fire seams and the chains that give the place its name.

Utilities/CreateTestContent.py calls dress_forge() when it builds the map. Run alone it replaces only what it placed before,
which is the quick way to tune the light (editor closed):
  UnrealEditor-Cmd.exe Afterform.uproject -run=pythonscript -script="<path>/Utilities/ForgeLook.py" -unattended -nosplash

The numbers below passed the grayscale check of GDD 5.13 (test Afterform.Visual.ForgeLook).
"""

import math

import unreal

MAP_PATH = "/Game/Afterform/Maps/L_TestArena"
MATERIALS = "/Game/Afterform/Materials/"
# Everything placed here carries this actor tag, so a new run can find it.
TAG = "ForgeLook"
# Maps are written at human scale and multiplied by 3 (GDD 5.6).
S = 3.0

# Cold key light: the shape of the iron, the shadows.
SUN_ROTATION = unreal.Rotator(roll=0.0, pitch=-38.0, yaw=-40.0)
SUN_INTENSITY = 3.0
SUN_COLOR = unreal.Color(r=165, g=176, b=190, a=255)
# Warm light without shadows from the other side: the furnaces' glow in the smoke, so no face of the iron goes pure black.
FILL_ROTATION = unreal.Rotator(roll=0.0, pitch=-20.0, yaw=140.0)
FILL_INTENSITY = 0.6
FILL_COLOR = unreal.Color(r=255, g=165, b=105, a=255)
# Ambient light from the sky dome.
SKY_LIGHT_INTENSITY = 6.0
# Warm pools in front of the furnaces.
FURNACE_LIGHT_INTENSITY = 20000.0
FURNACE_LIGHT_RADIUS = 4500.0
FURNACE_LIGHT_COLOR = unreal.Color(r=255, g=140, b=70, a=255)
# Smoke that hangs low and takes distant shapes down to silhouettes.
FOG_DENSITY = 0.006
FOG_FALLOFF = 0.15
FOG_COLOR = unreal.LinearColor(0.035, 0.018, 0.012, 1.0)
FOG_START = 4000.0
# Fixed exposure: the picture must not breathe when the camera turns to a furnace (GDD 4.4: readability first).
EXPOSURE_BIAS = 1.5
# The light of the Forge as one set; Utilities/InterworldLook.py passes its own set to place_lights.
LIGHT = {"sun_rotation": SUN_ROTATION, "sun_intensity": SUN_INTENSITY, "sun_color": SUN_COLOR,
         "fill_rotation": FILL_ROTATION, "fill_intensity": FILL_INTENSITY, "fill_color": FILL_COLOR,
         "sky_intensity": SKY_LIGHT_INTENSITY, "fog_density": FOG_DENSITY, "fog_falloff": FOG_FALLOFF, "fog_color": FOG_COLOR, "fog_start": FOG_START,
         "exposure": EXPOSURE_BIAS}

# Furnaces on the edges of the ground: (x, y, turn), the mouth faces the middle of the ground.
FURNACES = ((3750.0, 1500.0, 180.0), (-3750.0, 1800.0, 0.0), (3750.0, -800.0, 180.0), (1500.0, 3700.0, -90.0), (-1500.0, 3700.0, -90.0))
# Fire seams in the floor: (x, y, length, width, turn), in human-scale cm and m.
SEAMS = ((2600.0, 1500.0, 11.0, 0.35, 0.0), (-2600.0, 1800.0, 11.0, 0.35, 0.0), (2600.0, -800.0, 11.0, 0.35, 0.0),
         (1500.0, 2700.0, 9.0, 0.35, 90.0), (-1500.0, 2700.0, 9.0, 0.35, 90.0))
# Chains that rise into the smoke over the pillars of the arena: (x, y, height of the pillar in m).
CHAINS = ((1800.0, 1200.0, 6.0), (-1600.0, -900.0, 4.0), (900.0, -1900.0, 7.0), (-2200.0, 1700.0, 5.0), (3200.0, 2400.0, 8.0), (-3000.0, -2600.0, 7.0))
# Links of one chain.
CHAIN_LINKS = 14


def actors():
    return unreal.get_editor_subsystem(unreal.EditorActorSubsystem)


def load(name):
    material = unreal.load_asset(MATERIALS + name)
    if material is None:
        raise RuntimeError("Missing material " + name + ": run Utilities/CreateMaterials.py first")
    return material


def place(actor_class, location, rotation=None):
    actor = actors().spawn_actor_from_class(actor_class, location, rotation or unreal.Rotator(0.0, 0.0, 0.0))
    actor.set_editor_property("tags", [TAG])
    return actor


def block(mesh, material, location, scale, label, rotation=None, solid=True):
    actor = place(unreal.StaticMeshActor, location, rotation)
    component = actor.static_mesh_component
    component.set_static_mesh(mesh)
    component.set_material(0, material)
    if not solid:
        component.set_collision_profile_name("NoCollision")
        component.set_editor_property("cast_shadow", False)
    actor.set_actor_scale3d(scale)
    actor.set_actor_label(label)
    return actor


def place_lights(light):
    sun = place(unreal.DirectionalLight, unreal.Vector(0.0, 0.0, 6000.0), light["sun_rotation"])
    sun.light_component.set_editor_property("intensity", light["sun_intensity"])
    sun.light_component.set_editor_property("light_color", light["sun_color"])
    # The sun is the one directional light used for fog and see-through materials.
    sun.light_component.set_editor_property("forward_shading_priority", 1)

    fill = place(unreal.DirectionalLight, unreal.Vector(0.0, 0.0, 6000.0), light["fill_rotation"])
    fill.light_component.set_editor_property("intensity", light["fill_intensity"])
    fill.light_component.set_editor_property("light_color", light["fill_color"])
    fill.light_component.set_editor_property("cast_shadows", False)

    # A map may ask for one more light without shadows (the Abyss, 2026-11-12: the sides of its blocks that face away from
    # the sun were black from some angles).
    if "rim_rotation" in light:
        rim = place(unreal.DirectionalLight, unreal.Vector(0.0, 0.0, 6000.0), light["rim_rotation"])
        rim.light_component.set_editor_property("intensity", light["rim_intensity"])
        rim.light_component.set_editor_property("light_color", light["rim_color"])
        rim.light_component.set_editor_property("cast_shadows", False)

    sky_light = place(unreal.SkyLight, unreal.Vector(0.0, 0.0, 1000.0))
    sky_light.light_component.set_editor_property("real_time_capture", True)
    sky_light.light_component.set_editor_property("intensity", light["sky_intensity"])

    fog = place(unreal.ExponentialHeightFog, unreal.Vector(0.0, 0.0, 0.0))
    fog.component.set_editor_property("fog_density", light["fog_density"])
    fog.component.set_editor_property("fog_height_falloff", light["fog_falloff"])
    fog.component.set_editor_property("fog_inscattering_luminance", light["fog_color"])
    fog.component.set_editor_property("start_distance", light["fog_start"])

    volume = place(unreal.PostProcessVolume, unreal.Vector(0.0, 0.0, 0.0))
    volume.set_editor_property("unbound", True)
    settings = volume.get_editor_property("settings")
    for key, value in (("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL),
                       ("auto_exposure_apply_physical_camera_exposure", False),
                       ("auto_exposure_bias", light["exposure"]),
                       ("bloom_intensity", 0.5),
                       ("bloom_threshold", 1.0),
                       ("vignette_intensity", 0.25),
                       ("ambient_occlusion_intensity", 0.7),
                       ("ambient_occlusion_radius", 300.0)):
        settings.set_editor_property("override_" + key, True)
        settings.set_editor_property(key, value)
    volume.set_editor_property("settings", settings)


def place_sky(sphere, material="M_SkyDome"):
    # The engine sphere is 100 cm across: 3 km of sky around the ground. It only shows and feeds the sky light.
    block(sphere, load(material), unreal.Vector(0.0, 0.0, 0.0), unreal.Vector(6000.0, 6000.0, 6000.0), "SkyDome", solid=False)


def place_furnace(cube, cylinder, index, x, y, turn):
    """A landmark of black iron with a molten mouth and a chimney; the warm light stands in front of the mouth."""
    iron = load("MI_ChainIron")
    rotation = unreal.Rotator(roll=0.0, pitch=0.0, yaw=turn)
    forward = unreal.Vector(math.cos(math.radians(turn)), math.sin(math.radians(turn)), 0.0)
    label = "Furnace" + str(index)
    base = unreal.Vector(x * S, y * S, 0.0)
    block(cube, iron, base + unreal.Vector(0.0, 0.0, 1800.0), unreal.Vector(30.0, 36.0, 36.0), label, rotation)
    block(cube, load("MI_MoltenCore"), base + forward * 1505.0 + unreal.Vector(0.0, 0.0, 750.0), unreal.Vector(0.2, 20.0, 15.0), label + "Mouth", rotation, solid=False)
    block(cube, load("MI_ForgeHotIron"), base + unreal.Vector(0.0, 0.0, 3700.0), unreal.Vector(34.0, 40.0, 2.0), label + "Rim", rotation)
    block(cylinder, iron, base + unreal.Vector(0.0, 0.0, 6200.0), unreal.Vector(12.0, 12.0, 46.0), label + "Chimney")
    block(cylinder, load("MI_ForgeHotIron"), base + unreal.Vector(0.0, 0.0, 8650.0), unreal.Vector(13.0, 13.0, 2.0), label + "ChimneyTop")
    light = place(unreal.PointLight, base + forward * 2200.0 + unreal.Vector(0.0, 0.0, 800.0))
    light.point_light_component.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    light.point_light_component.set_editor_property("intensity", FURNACE_LIGHT_INTENSITY)
    light.point_light_component.set_editor_property("attenuation_radius", FURNACE_LIGHT_RADIUS)
    light.point_light_component.set_editor_property("light_color", FURNACE_LIGHT_COLOR)
    light.point_light_component.set_editor_property("cast_shadows", False)


def place_seams(cube):
    molten = load("MI_MoltenCore")
    for index, (x, y, length, width, turn) in enumerate(SEAMS):
        block(cube, molten, unreal.Vector(x * S, y * S, 1.0), unreal.Vector(length * S, width * S, 0.03), "FireSeam" + str(index),
              unreal.Rotator(roll=0.0, pitch=0.0, yaw=turn), solid=False)


def place_chains(cube):
    """Links of the Heavenly Chains: stretched blocks turned 90 degrees to each other, up into the smoke."""
    iron = load("MI_ChainIron")
    for chain, (x, y, height) in enumerate(CHAINS):
        z = height * 100.0 * S
        for link in range(CHAIN_LINKS):
            block(cube, iron, unreal.Vector(x * S, y * S, z + 300.0 + link * 620.0), unreal.Vector(1.8, 4.5, 7.5), "Chain%dLink%d" % (chain, link),
                  unreal.Rotator(roll=0.0, pitch=0.0, yaw=(link % 2) * 90.0 + chain * 17.0), solid=False)


def dress_forge():
    """Places the light, the sky and the dressing on the open map."""
    cube = unreal.load_asset("/Engine/BasicShapes/Cube.Cube")
    cylinder = unreal.load_asset("/Engine/BasicShapes/Cylinder.Cylinder")
    sphere = unreal.load_asset("/Engine/BasicShapes/Sphere.Sphere")
    place_lights(LIGHT)
    place_sky(sphere)
    for index, (x, y, turn) in enumerate(FURNACES):
        place_furnace(cube, cylinder, index, x, y, turn)
    place_seams(cube)
    place_chains(cube)


def main():
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if not levels.load_level(MAP_PATH):
        raise RuntimeError("Could not load " + MAP_PATH)
    for actor in actors().get_all_level_actors():
        tags = [str(tag) for tag in actor.get_editor_property("tags")]
        old_light = isinstance(actor, (unreal.DirectionalLight, unreal.SkyLight, unreal.SkyAtmosphere, unreal.ExponentialHeightFog, unreal.PostProcessVolume))
        if TAG in tags or old_light:
            actors().destroy_actor(actor)
    dress_forge()
    levels.save_current_level()
    unreal.log("[AfterformForge] Dressed " + MAP_PATH)


if __name__ == "__main__":
    main()
