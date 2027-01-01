"""
The look of the player's view (owner, 2026-11-09, fourth round). Run inside Unreal, editor closed:
  UnrealEditor-Cmd.exe Afterform.uproject -run=pythonscript -script="<path>/Utilities/CameraLook.py" -unattended -nosplash

Makes in /Game/Afterform/Materials:
  MPC_Camera   HeroPosition (the hero's chest), DitherRadius (cm), DitherOn (0..1); AHeroCharacter_AF::UpdateCameraLook sets them,
  M_Trail      the light of a weapon's swing (UWeaponTrail_AF follows the real blade, heroes and enemies),
  M_Outline    post process: the silhouette of every object gets a line in a darker shade of its own color (its color x Darken),
               fading out with distance so far edges never shimmer; added to the hero's camera by AHeroCharacter_AF::BeginPlay.
And gives M_Surface (the world) and M_Voxel (models) the dithering: a pixel between the camera and the hero, inside a cone around
that line, is dropped in a 4x4 screen pattern while DitherOn is up (shadows keep the whole object), so a pillar or a block's edge never hides the hero.

CreateMaterials.py (M_Surface) and ImportVoxelModels.py (M_Voxel) call add_occlusion_dither after they rebuild their graphs;
run alone, this script adds it to masters that do not have it yet, binds their MPC_Camera nodes again and rebuilds M_Outline
and M_Trail (MPC_Camera itself is kept: see create_collection).
Voxel meshes are imported with Nanite off: a post process line over millions of Nanite triangles would shimmer far away.
"""

import unreal

MATERIALS = "/Game/Afterform/Materials"

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
asset_library = unreal.EditorAssetLibrary
graph = unreal.MaterialEditingLibrary


def log(message):
    unreal.log("[AfterformCameraLook] " + message)


COLLECTION_NAMES = ("HeroPosition", "DitherRadius", "DitherOn")


def create_collection():
    """
    MPC_Camera with the three values the hero's camera sets every frame. A collection that exists already is left as it is:
    materials find its values by hidden ids, Python cannot read those ids, and writing the lists back once gave the values new
    ids, so every dithering node of M_Surface and M_Voxel lost its value and both masters fell back to the engine's grey
    material (owner, 2026-11-09: "where are all the textures"). Only missing values are added.
    """
    path = MATERIALS + "/MPC_Camera"
    if asset_library.does_asset_exist(path):
        collection = unreal.load_asset(path)
    else:
        collection = asset_tools.create_asset("MPC_Camera", MATERIALS, unreal.MaterialParameterCollection, unreal.MaterialParameterCollectionFactoryNew())
    vectors = [str(p.get_editor_property("parameter_name")) for p in collection.get_editor_property("vector_parameters")]
    scalars = [str(p.get_editor_property("parameter_name")) for p in collection.get_editor_property("scalar_parameters")]
    if "HeroPosition" in vectors and "DitherRadius" in scalars and "DitherOn" in scalars:
        log("MPC_Camera kept")
        return collection
    vector = unreal.CollectionVectorParameter()
    vector.set_editor_property("parameter_name", "HeroPosition")
    vector.set_editor_property("default_value", unreal.LinearColor(0.0, 0.0, 0.0, 1.0))
    radius = unreal.CollectionScalarParameter()
    radius.set_editor_property("parameter_name", "DitherRadius")
    radius.set_editor_property("default_value", 230.0)
    switch = unreal.CollectionScalarParameter()
    switch.set_editor_property("parameter_name", "DitherOn")
    switch.set_editor_property("default_value", 0.0)
    collection.set_editor_property("vector_parameters", [vector])
    collection.set_editor_property("scalar_parameters", [radius, switch])
    asset_library.save_loaded_asset(collection)
    log("MPC_Camera made")
    return collection


def rebind_collection_nodes(material, collection):
    """
    Points every collection node of a material at its value again (by name; the engine then takes the value's id). The
    dithering's three nodes stand one under the other in the order of COLLECTION_NAMES, so a node whose name was lost gets it
    back from its place. Returns the number of nodes bound.
    """
    nodes = [node for node in unreal.ObjectIterator(unreal.MaterialExpressionCollectionParameter) if node.get_outer() == material]
    nodes.sort(key=lambda node: node.get_editor_property("material_expression_editor_y"))
    for index, node in enumerate(nodes):
        name = str(node.get_editor_property("parameter_name"))
        if name not in COLLECTION_NAMES:
            name = COLLECTION_NAMES[index % len(COLLECTION_NAMES)]
        node.set_editor_property("collection", collection)
        node.set_editor_property("parameter_name", "None")
        node.set_editor_property("parameter_name", name)
    return len(nodes)


def collection_value(material, collection, name, x, y):
    node = graph.create_material_expression(material, unreal.MaterialExpressionCollectionParameter, x, y)
    node.set_editor_property("collection", collection)
    node.set_editor_property("parameter_name", name)
    return node


def custom(material, code, inputs, x, y, output=unreal.CustomMaterialOutputType.CMOT_FLOAT1):
    """A small HLSL node. Inputs: {name: (node, output name)}."""
    node = graph.create_material_expression(material, unreal.MaterialExpressionCustom, x, y)
    node.set_editor_property("code", code)
    node.set_editor_property("output_type", output)
    entries = []
    for name in inputs:
        entry = unreal.CustomInput()
        entry.set_editor_property("input_name", name)
        entries.append(entry)
    node.set_editor_property("inputs", entries)
    for name, (source, source_output) in inputs.items():
        if not graph.connect_material_expressions(source, source_output, node, name):
            raise RuntimeError("Could not connect input " + name)
    return node


DITHER_CODE = """
// Shadows always keep the whole object (the dithering is only for the player's eye).
#if SHADOW_DEPTH_SHADER
return 1.0;
#endif
// 1 = keep the pixel, 0 = drop it. A cone from the camera to the hero's chest, wider at the hero; inside it the pixels thin out
// to a quarter in a fixed 4x4 screen pattern (the voxel look stays: no soft fade).
float3 toHero = Hero - Cam;
float heroDistance = length(toHero);
if (On <= 0.001 || heroDistance < 1.0) return 1.0;
float3 dir = toHero / heroDistance;
float3 toPixel = Pos - Cam;
float along = dot(toPixel, dir);
if (along <= 0.0 || along >= heroDistance - 120.0) return 1.0;
float side = length(toPixel - dir * along);
float radius = Radius * (0.45 + 0.55 * saturate(along / heroDistance));
float solid = saturate((side - radius) / (radius * 0.4));
float keep = lerp(1.0, lerp(0.25, 1.0, solid), On);
uint2 cell = uint2(Parameters.SvPosition.xy) % 4;
uint index = cell.y * 4 + cell.x;
float pattern[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
return keep > (pattern[index] + 0.5) / 16.0 ? 1.0 : 0.0;
"""


def add_occlusion_dither(material, collection=None, x=-600, y=1100):
    """Masked blend, opacity mask = the dither of MPC_Camera; shadows always keep the whole object."""
    if collection is None:
        collection = unreal.load_asset(MATERIALS + "/MPC_Camera") or create_collection()
    position = graph.create_material_expression(material, unreal.MaterialExpressionWorldPosition, x - 400, y)
    camera = graph.create_material_expression(material, unreal.MaterialExpressionCameraPositionWS, x - 400, y + 100)
    hero = collection_value(material, collection, "HeroPosition", x - 400, y + 200)
    radius = collection_value(material, collection, "DitherRadius", x - 400, y + 300)
    switch = collection_value(material, collection, "DitherOn", x - 400, y + 400)
    dither = custom(material, DITHER_CODE,
                    {"Pos": (position, ""), "Cam": (camera, ""), "Hero": (hero, ""), "Radius": (radius, ""), "On": (switch, "")}, x - 150, y)
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    material.set_editor_property("opacity_mask_clip_value", 0.5)
    graph.connect_material_property(dither, "", unreal.MaterialProperty.MP_OPACITY_MASK)


OUTLINE_CODE = """
// The silhouette of a near object: a neighbour pixel much farther away means this pixel is the object's edge. The line takes the
// object's own color, darker (Darken), and fades between FadeStart and FadeEnd (cm) so far edges never shimmer.
float2 uv = GetDefaultSceneTextureUV(Parameters, PPI_PostProcessInput0);
float2 texel = View.BufferSizeAndInvSize.zw * max(1.0, floor(View.BufferSizeAndInvSize.y / 720.0 * Width + 0.5));
float depth = SceneTextureLookup(uv, PPI_SceneDepth, false).r;
float3 color = InputColor.rgb;
float edge = 0.0;
float2 steps[8] = { float2(1, 0), float2(-1, 0), float2(0, 1), float2(0, -1), float2(0.7, 0.7), float2(-0.7, 0.7), float2(0.7, -0.7), float2(-0.7, -0.7) };
for (int i = 0; i < 8; ++i)
{
    float2 neighborUV = uv + steps[i] * texel;
    float other = SceneTextureLookup(neighborUV, PPI_SceneDepth, false).r;
    edge = max(edge, (other - depth) > max(depth * Threshold, 60.0) ? 1.0 : 0.0);
}
float fade = 1.0 - saturate((depth - FadeStart) / max(FadeEnd - FadeStart, 1.0));
return lerp(color, color * Darken, edge * fade) + Dummy.rgb * 0.0;
"""


def create_outline():
    """The post process of the outline (blendable before depth of field, so the temporal upscaler steadies it)."""
    path = MATERIALS + "/M_Outline"
    if asset_library.does_asset_exist(path):
        material = unreal.load_asset(path)
        graph.delete_all_material_expressions(material)
    else:
        material = asset_tools.create_asset("M_Outline", MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property("material_domain", unreal.MaterialDomain.MD_POST_PROCESS)
    location = None
    for name in ("BL_SCENE_COLOR_BEFORE_DOF", "BL_BEFORE_TRANSLUCENCY", "BL_SCENE_COLOR_BEFORE_BLOOM"):
        location = getattr(unreal.BlendableLocation, name, None)
        if location is not None:
            break
    if location is not None:
        material.set_editor_property("blendable_location", location)

    # A scene texture node switches the lookups on; its value is multiplied by zero in the code.
    scene = graph.create_material_expression(material, unreal.MaterialExpressionSceneTexture, -900, 0)
    scene.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)
    depth_scene = graph.create_material_expression(material, unreal.MaterialExpressionSceneTexture, -900, -100)
    depth_scene.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_SCENE_DEPTH)

    def value(name, default, y):
        node = graph.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -900, y)
        node.set_editor_property("parameter_name", name)
        node.set_editor_property("default_value", default)
        return node

    darken = value("Darken", 0.4, 200)
    threshold = value("Threshold", 0.06, 300)
    fade_start = value("FadeStart", 4500.0, 400)
    fade_end = value("FadeEnd", 10000.0, 500)
    width = value("Width", 1.8, 600)
    line = custom(material, OUTLINE_CODE,
                  {"InputColor": (scene, "Color"), "Dummy": (scene, "Color"), "Darken": (darken, ""), "Threshold": (threshold, ""), "FadeStart": (fade_start, ""), "FadeEnd": (fade_end, ""),
                   "Width": (width, "")},
                  -500, 0, unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    graph.connect_material_property(line, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    graph.recompile_material(material)
    asset_library.save_loaded_asset(material)
    log("M_Outline")
    return material


TRAIL_CODE = """
// U = age (0 new .. 1 gone), V = inner edge 0 .. tip 1. A soft body that grows toward the tip, a bright rim on the tip's path
// that turns toward white, everything fading with age (squared, so the end of the ribbon thins out quickly).
float life = saturate(1.0 - UV.x);
life *= life;
float body = pow(saturate(UV.y), 1.8) * 0.8;
float rim = smoothstep(0.78, 1.0, UV.y);
float3 light = Color.rgb * body + lerp(Color.rgb, float3(1.0, 1.0, 1.0), 0.55) * rim * 1.3;
return light * life * Strength;
"""


def create_trail():
    """
    M_Trail: the light of a weapon's swing (UWeaponTrail_AF, a ribbon along the real blade, heroes and enemies). Unlit and
    additive, both sides drawn; the texture coordinates of the ribbon carry its age (U) and the place across it (V).
    """
    path = MATERIALS + "/M_Trail"
    if asset_library.does_asset_exist(path):
        material = unreal.load_asset(path)
        graph.delete_all_material_expressions(material)
    else:
        material = asset_tools.create_asset("M_Trail", MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property("two_sided", True)
    color = graph.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -700, -100)
    color.set_editor_property("parameter_name", "Color")
    color.set_editor_property("default_value", unreal.LinearColor(0.85, 0.9, 1.0, 1.0))
    strength = graph.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -700, 50)
    strength.set_editor_property("parameter_name", "Strength")
    strength.set_editor_property("default_value", 2.2)
    coordinates = graph.create_material_expression(material, unreal.MaterialExpressionTextureCoordinate, -700, 150)
    light = custom(material, TRAIL_CODE,
                   {"Color": (color, ""), "Strength": (strength, ""), "UV": (coordinates, "")}, -350, 0, unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    graph.connect_material_property(light, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    graph.recompile_material(material)
    asset_library.save_loaded_asset(material)
    log("M_Trail")
    return material


def give_dither(path, collection):
    """Adds the dithering to a master once (a masked master already has it) and binds its collection nodes again."""
    material = unreal.load_asset(path)
    if material is None:
        log("Missing " + path)
        return
    if material.get_editor_property("blend_mode") != unreal.BlendMode.BLEND_MASKED:
        add_occlusion_dither(material, collection)
        log("Dithering added to " + path)
    log("%s: %d collection nodes bound" % (path, rebind_collection_nodes(material, collection)))
    graph.recompile_material(material)
    asset_library.save_loaded_asset(material)


def main():
    collection = create_collection()
    create_outline()
    create_trail()
    give_dither(MATERIALS + "/M_Surface", collection)
    give_dither("/Game/Afterform/Art/Materials/M_Voxel", collection)
    log("Done")


if __name__ == "__main__":
    main()
