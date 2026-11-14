"""
Things of the world's look that every map shares (owner, 2026-11-12). Run inside Unreal, editor closed:
  UnrealEditor-Cmd.exe Afterform.uproject -run=pythonscript -script="<path>/Utilities/WorldLook.py" -unattended -nosplash

Makes:
  /Game/Afterform/Art/Shapes/SM_Block   the engine's cube drawn by Nanite. The Abyss is built of thousands of large blocks; as
                                        ordinary meshes they overflowed the shadows' queue (the on-screen warning "Non-Nanite
                                        Marking Job Queue overflow"). AAbyssDirector_AF uses it for every block.
  /Game/Afterform/Materials/M_VoidMist  the mist under every place (AVoidMist_AF): see MIST_CODE.
Also lets the solid master M_Surface be drawn by Nanite (the blocks use its instances).
Safe to run again: all of it is rebuilt in place.
"""

import unreal

MATERIALS = "/Game/Afterform/Materials"
SHAPES = "/Game/Afterform/Art/Shapes"

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
asset_library = unreal.EditorAssetLibrary
graph = unreal.MaterialEditingLibrary


def log(message):
    unreal.log("[AfterformWorldLook] " + message)


def create_block():
    path = SHAPES + "/SM_Block"
    if not asset_library.does_asset_exist(path):
        if not asset_library.duplicate_asset("/Engine/BasicShapes/Cube", path):
            raise RuntimeError("Could not make " + path)
    mesh = unreal.load_asset(path)
    # The mesh's own property: the editor subsystems are not there in a commandlet.
    settings = mesh.get_editor_property("nanite_settings")
    settings.set_editor_property("enabled", True)
    mesh.set_editor_property("nanite_settings", settings)
    mesh.modify()
    asset_library.save_loaded_asset(mesh)
    log("SM_Block (Nanite %s)" % mesh.get_editor_property("nanite_settings").get_editor_property("enabled"))
    return mesh


MIST_CODE = """
// A voxel mist: square cells of haze fixed in the world, each breathing at its own pace; wide patches drift across them, so the
// sea has thick and thin places. Thin = how closed the layer is (0: holes between the cells, 1: one even sheet).
float2 cell = floor(Pos.xy / Cell);
float h = frac(sin(dot(cell + Seed * 17.0, float2(12.9898, 78.233))) * 43758.5453);
float h2 = frac(sin(dot(cell + Seed * 31.0, float2(39.3468, 11.135))) * 24634.6345);
float breath = 0.5 + 0.5 * sin(Time * (0.15 + 0.35 * h2) + h * 6.2831);
float2 wide = Pos.xy / (Cell * 9.0) + Time * 0.012 * float2(1.0, 0.6) + Seed;
float patch = 0.5 + 0.25 * sin(wide.x * 2.1) + 0.25 * sin(wide.y * 1.7 + wide.x * 0.8);
float haze = lerp(saturate(breath * patch * 1.6), 1.0, Thin);
// No hard cut where the camera goes through a layer, and no edge far away.
float fadeNear = saturate((Depth - 120.0) / 900.0);
float fadeFar = 1.0 - saturate((length(Pos.xy - Cam.xy) - 380000.0) / 160000.0);
return saturate(Opacity * haze * fadeNear * fadeFar);
"""


def custom(material, code, inputs, x, y):
    node = graph.create_material_expression(material, unreal.MaterialExpressionCustom, x, y)
    node.set_editor_property("code", code)
    node.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    entries = []
    for name in inputs:
        entry = unreal.CustomInput()
        entry.set_editor_property("input_name", name)
        entries.append(entry)
    node.set_editor_property("inputs", entries)
    for name, source in inputs.items():
        if not graph.connect_material_expressions(source, "", node, name):
            raise RuntimeError("Could not connect input " + name)
    return node


def create_mist():
    path = MATERIALS + "/M_VoidMist"
    if asset_library.does_asset_exist(path):
        material = unreal.load_asset(path)
        graph.delete_all_material_expressions(material)
    else:
        material = asset_tools.create_asset("M_VoidMist", MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property("two_sided", True)

    def scalar(name, default, y):
        node = graph.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -900, y)
        node.set_editor_property("parameter_name", name)
        node.set_editor_property("default_value", default)
        return node

    color = graph.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -900, -200)
    color.set_editor_property("parameter_name", "Color")
    color.set_editor_property("default_value", unreal.LinearColor(0.05, 0.06, 0.08, 1.0))
    position = graph.create_material_expression(material, unreal.MaterialExpressionWorldPosition, -900, 0)
    camera = graph.create_material_expression(material, unreal.MaterialExpressionCameraPositionWS, -900, 100)
    depth = graph.create_material_expression(material, unreal.MaterialExpressionPixelDepth, -900, 200)
    time = graph.create_material_expression(material, unreal.MaterialExpressionTime, -900, 300)
    haze = custom(material, MIST_CODE,
                  {"Pos": position, "Cam": camera, "Depth": depth, "Time": time, "Cell": scalar("Cell", 600.0, 400), "Seed": scalar("Seed", 1.0, 500),
                   "Thin": scalar("Thin", 0.0, 600), "Opacity": scalar("Opacity", 0.5, 700)}, -500, 100)
    # Soft where the mist meets a block or an island: no hard line around them.
    soft = graph.create_material_expression(material, unreal.MaterialExpressionDepthFade, -500, 500)
    soft.set_editor_property("fade_distance_default", 700.0)
    opacity = graph.create_material_expression(material, unreal.MaterialExpressionMultiply, -200, 200)
    graph.connect_material_expressions(haze, "", opacity, "A")
    graph.connect_material_expressions(soft, "", opacity, "B")
    graph.connect_material_property(color, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    graph.connect_material_property(opacity, "", unreal.MaterialProperty.MP_OPACITY)
    graph.recompile_material(material)
    asset_library.save_loaded_asset(material)
    log("M_VoidMist")
    return material


def allow_nanite():
    """The solid master may be drawn by Nanite (the blocks are): the flag CreateMaterials.py gives a new M_Surface, for the one that exists."""
    material = unreal.load_asset(MATERIALS + "/M_Surface")
    if not material:
        log("M_Surface is not made yet: run CreateMaterials.py first")
        return
    if not material.get_editor_property("used_with_nanite"):
        material.set_editor_property("used_with_nanite", True)
        graph.recompile_material(material)
        asset_library.save_loaded_asset(material)
    log("M_Surface (used with Nanite %s)" % material.get_editor_property("used_with_nanite"))


def main():
    create_block()
    allow_nanite()
    create_mist()
    log("Done")


if __name__ == "__main__":
    main()
