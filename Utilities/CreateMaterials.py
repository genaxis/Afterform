"""
Builds the world materials of the Art Bible (GDD 5.5, Afterform_ArtData, sheet MATERIALS). Run inside Unreal, editor closed:
  UnrealEditor-Cmd.exe Afterform.uproject -run=pythonscript -script="<path>/Utilities/CreateMaterials.py" -unattended -nosplash

Everything lands in /Game/Afterform/Materials:
  T_VoxelNoise     the shared mask texture from Utilities/MakeMaterialTextures.py,
  M_Surface        opaque world surfaces, voxel pattern in world space, cracks and heat can glow,
  M_Glass          see-through soul and crystal surfaces,
  M_Telegraph      danger zones: a clean outline at a constant width, never touched by the scene's light,
  M_StatusOverlay  a glow drawn over a body (mesh overlay material), the silhouette stays free,
  M_SkyDome        the sky of a dimension,
  MI_EL*             one instance per material of the Art Bible, plus the Forge's own surfaces.
Running it again rebuilds the graphs and overwrites the values.
"""

import os

import sys

import unreal

MATERIALS = "/Game/Afterform/Materials"
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ProjectPaths  # noqa: E402
TEXTURE_FILE = os.path.join(ProjectPaths.ASSETS_EXPORT, "Materials", "T_VoxelNoise.png")

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
asset_library = unreal.EditorAssetLibrary
graph = unreal.MaterialEditingLibrary


def log(message):
    unreal.log("[AfterformMaterials] " + message)


def linear(hex_code, strength=1.0):
    """Palette colors are written as sRGB HEX in Afterform_ArtData; materials work with linear values."""
    code = hex_code.lstrip("#")
    channels = []
    for start in (0, 2, 4):
        value = int(code[start:start + 2], 16) / 255.0
        value = value / 12.92 if value <= 0.04045 else ((value + 0.055) / 1.055) ** 2.4
        channels.append(value * strength)
    return unreal.LinearColor(channels[0], channels[1], channels[2], 1.0)


def import_noise():
    """Imports the mask texture: linear values, sharp voxels near the camera, mips far away."""
    task = unreal.AssetImportTask()
    task.filename = TEXTURE_FILE
    task.destination_path = MATERIALS
    task.replace_existing = True
    task.automated = True
    task.save = False
    asset_tools.import_asset_tasks([task])
    texture = unreal.load_asset(MATERIALS + "/T_VoxelNoise")
    if texture is None:
        raise RuntimeError("Missing " + TEXTURE_FILE + ": run Utilities/MakeMaterialTextures.py first")
    texture.set_editor_property("srgb", False)
    texture.set_editor_property("filter", unreal.TextureFilter.TF_NEAREST)
    texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
    # No mips and no streaming (2026-11-02, the owner saw the surfaces change as the hero moved): with point filtering every
    # switch of mip or every streamed-in mip changed the voxel pattern at once. One level keeps each voxel where it is.
    texture.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    texture.set_editor_property("never_stream", True)
    asset_library.save_loaded_asset(texture)
    return texture


def fresh_material(name):
    """
    Returns the material with an empty graph; instances and meshes that point to it stay valid. Every master may be drawn on
    instanced meshes (the floor and blocks of the Abyss, portal outlines): without the flag a built game and a commandlet draw
    the engine's grey grid there instead (found 2026-11-09).
    """
    path = MATERIALS + "/" + name
    if asset_library.does_asset_exist(path):
        material = unreal.load_asset(path)
        graph.delete_all_material_expressions(material)
    else:
        material = asset_tools.create_asset(name, MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property("used_with_instanced_static_meshes", True)
    # The blocks of the world are drawn by Nanite (SM_Block): without this flag a built game cannot make the shader and
    # writes "missing usage flag Nanite" for every instance of the master (found in the logs of Builds 173-175). Only the
    # solid master: Nanite draws nothing see-through.
    material.set_editor_property("used_with_nanite", name == "M_Surface")
    return material


def scalar(material, name, value, x, y):
    node = graph.create_material_expression(material, unreal.MaterialExpressionScalarParameter, x, y)
    node.set_editor_property("parameter_name", name)
    node.set_editor_property("default_value", value)
    return node


def vector(material, name, value, x, y):
    node = graph.create_material_expression(material, unreal.MaterialExpressionVectorParameter, x, y)
    node.set_editor_property("parameter_name", name)
    node.set_editor_property("default_value", value)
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


def noise_uv(material, cell, x, y):
    """
    Texture position of a world point: one texel = one voxel, on the side of the voxel that faces the normal.
    The world position is wrapped first, so the numbers stay small far from the origin.
    """
    world = graph.create_material_expression(material, unreal.MaterialExpressionWorldPosition, x - 500, y)
    size = graph.create_material_expression(material, unreal.MaterialExpressionConstant, x - 500, y + 120)
    size.set_editor_property("r", 512.0)
    tile = graph.create_material_expression(material, unreal.MaterialExpressionMultiply, x - 350, y + 80)
    graph.connect_material_expressions(cell, "", tile, "A")
    graph.connect_material_expressions(size, "", tile, "B")
    scaled = graph.create_material_expression(material, unreal.MaterialExpressionDivide, x - 200, y)
    graph.connect_material_expressions(world, "", scaled, "A")
    graph.connect_material_expressions(tile, "", scaled, "B")
    wrapped = graph.create_material_expression(material, unreal.MaterialExpressionFrac, x - 80, y)
    graph.connect_material_expressions(scaled, "", wrapped, "")
    normal = graph.create_material_expression(material, unreal.MaterialExpressionVertexNormalWS, x - 80, y + 120)
    return custom(material,
                  "float3 a = abs(N);\n"
                  "return a.z >= a.x && a.z >= a.y ? P.xy : (a.x >= a.y ? P.yz : P.xz);",
                  {"P": (wrapped, ""), "N": (normal, "")}, x + 60, y, unreal.CustomMaterialOutputType.CMOT_FLOAT2)


def noise_sample(material, texture, uv, x, y):
    node = graph.create_material_expression(material, unreal.MaterialExpressionTextureSample, x, y)
    node.set_editor_property("texture", texture)
    node.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    graph.connect_material_expressions(uv, "", node, "UVs")
    return node


def create_surface(texture):
    """Opaque master: two colors mixed by the voxel, plate and patch masks; cracks and heat can glow."""
    material = fresh_material("M_Surface")

    cell = scalar(material, "Cell", 10.0, -1900, -300)
    uv = noise_uv(material, cell, -1500, -300)
    coarse_scale = scalar(material, "CoarseScale", 0.11, -1400, -80)
    coarse_uv = graph.create_material_expression(material, unreal.MaterialExpressionMultiply, -1230, -120)
    graph.connect_material_expressions(uv, "", coarse_uv, "A")
    graph.connect_material_expressions(coarse_scale, "", coarse_uv, "B")
    near = noise_sample(material, texture, uv, -1050, -350)
    far = noise_sample(material, texture, coarse_uv, -1050, -60)

    voxel_amount = scalar(material, "VoxelAmount", 0.5, -1050, 220)
    plate_amount = scalar(material, "PlateAmount", 0.5, -1050, 300)
    patch_amount = scalar(material, "PatchAmount", 0.5, -1050, 380)
    crack_width = scalar(material, "CrackWidth", 0.25, -1050, 460)
    crack_dark = scalar(material, "CrackDark", 0.6, -1050, 540)
    heat_start = scalar(material, "HeatStart", 1.1, -1050, 620)

    # Near.rgb = voxel, plate, crack; far.a = large patch. The tone is 0..1 around 0.5.
    tone = custom(material,
                  "return saturate(0.5 + (Near.r - 0.5) * Voxel + (Near.g - 0.5) * Plate + (Far.a - 0.5) * Patch * 2.0);",
                  {"Near": (near, "RGBA"), "Far": (far, "RGBA"), "Voxel": (voxel_amount, ""), "Plate": (plate_amount, ""), "Patch": (patch_amount, "")},
                  -700, -300)
    crack = custom(material,
                   "return Near.b >= 1.0 - Width ? 1.0 : 0.0;",
                   {"Near": (near, "RGBA"), "Width": (crack_width, "")}, -700, -120)
    heat = custom(material,
                  "return saturate((Far.a + (Near.r - 0.5) * 0.08 - Start) / 0.12);",
                  {"Near": (near, "RGBA"), "Far": (far, "RGBA"), "Start": (heat_start, "")}, -700, 40)

    dark_color = vector(material, "DarkColor", unreal.LinearColor(0.02, 0.02, 0.025, 1.0), -700, -560)
    light_color = vector(material, "LightColor", unreal.LinearColor(0.08, 0.08, 0.09, 1.0), -700, -430)
    mixed = graph.create_material_expression(material, unreal.MaterialExpressionLinearInterpolate, -400, -480)
    graph.connect_material_expressions(dark_color, "", mixed, "A")
    graph.connect_material_expressions(light_color, "", mixed, "B")
    graph.connect_material_expressions(tone, "", mixed, "Alpha")
    base = custom(material,
                  "return Color * (1.0 - Crack * Dark) * (1.0 - Heat * 0.8);",
                  {"Color": (mixed, ""), "Crack": (crack, ""), "Dark": (crack_dark, ""), "Heat": (heat, "")},
                  -200, -400, unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    graph.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)

    # Light: cracks and heat glow in one color, slowly breathing; a flicker rate above 0 cuts it into hard bursts.
    glow_color = vector(material, "GlowColor", unreal.LinearColor(1.0, 0.25, 0.04, 1.0), -700, 200)
    crack_glow = scalar(material, "CrackGlow", 0.0, -700, 330)
    heat_glow = scalar(material, "HeatGlow", 0.0, -700, 410)
    flat_glow = scalar(material, "FlatGlow", 0.0, -700, 490)
    pulse_speed = scalar(material, "PulseSpeed", 0.0, -700, 570)
    flicker_rate = scalar(material, "FlickerRate", 0.0, -700, 650)
    time = graph.create_material_expression(material, unreal.MaterialExpressionTime, -700, 730)
    pulse = custom(material,
                   "float wave = 0.85 + 0.15 * sin(T * Speed + Far.a * 12.0);\n"
                   "if (Rate > 0.0)\n"
                   "{\n"
                   "    float step = floor(T * Rate);\n"
                   "    wave *= frac(sin(step * 12.9898) * 43758.5453) > 0.35 ? 1.0 : 0.15;\n"
                   "}\n"
                   "return wave;",
                   {"T": (time, ""), "Speed": (pulse_speed, ""), "Rate": (flicker_rate, ""), "Far": (far, "RGBA")}, -420, 620)
    emissive = custom(material,
                      "return Glow * (Crack * CrackGlow + Heat * HeatGlow + FlatGlow) * Pulse;",
                      {"Glow": (glow_color, ""), "Crack": (crack, ""), "CrackGlow": (crack_glow, ""), "Heat": (heat, ""),
                       "HeatGlow": (heat_glow, ""), "FlatGlow": (flat_glow, ""), "Pulse": (pulse, "")},
                      -200, 300, unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    graph.connect_material_property(emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    roughness_low = scalar(material, "RoughnessLow", 0.7, -420, -100)
    roughness_high = scalar(material, "RoughnessHigh", 0.9, -420, -20)
    roughness = graph.create_material_expression(material, unreal.MaterialExpressionLinearInterpolate, -200, -60)
    graph.connect_material_expressions(roughness_low, "", roughness, "A")
    graph.connect_material_expressions(roughness_high, "", roughness, "B")
    graph.connect_material_expressions(tone, "", roughness, "Alpha")
    graph.connect_material_property(roughness, "", unreal.MaterialProperty.MP_ROUGHNESS)
    graph.connect_material_property(scalar(material, "Metallic", 0.0, -200, 80), "", unreal.MaterialProperty.MP_METALLIC)
    graph.connect_material_property(scalar(material, "Specular", 0.4, -200, 160), "", unreal.MaterialProperty.MP_SPECULAR)

    material.set_editor_property("used_with_static_lighting", False)
    # Walls and pillars between the camera and the hero are dithered away (Utilities/CameraLook.py, 2026-11-09).
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import CameraLook
    CameraLook.add_occlusion_dither(material)
    graph.recompile_material(material)
    asset_library.save_loaded_asset(material)
    log("Material M_Surface")
    return material


def create_glass(texture):
    """See-through master: a soft inner light, stronger edges (GDD 5.5: strong gloss only on crystals, water, glass, ice)."""
    material = fresh_material("M_Glass")
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)

    cell = scalar(material, "Cell", 10.0, -1500, 0)
    uv = noise_uv(material, cell, -1100, 0)
    near = noise_sample(material, texture, uv, -700, 0)
    fresnel = graph.create_material_expression(material, unreal.MaterialExpressionFresnel, -700, 300)
    fresnel.set_editor_property("exponent", 2.5)
    inner = vector(material, "InnerColor", unreal.LinearColor(0.05, 0.6, 0.55, 1.0), -700, -260)
    edge = vector(material, "EdgeColor", unreal.LinearColor(0.5, 1.0, 0.95, 1.0), -700, -130)
    strength = scalar(material, "Glow", 1.0, -700, 450)
    color = custom(material,
                   "return lerp(Inner * (0.75 + Near.g * 0.5), Edge, Rim) * Glow;",
                   {"Inner": (inner, ""), "Edge": (edge, ""), "Rim": (fresnel, ""), "Near": (near, "RGBA"), "Glow": (strength, "")},
                   -350, -100, unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    graph.connect_material_property(color, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    low = scalar(material, "OpacityInner", 0.25, -350, 150)
    high = scalar(material, "OpacityEdge", 0.85, -350, 230)
    opacity = graph.create_material_expression(material, unreal.MaterialExpressionLinearInterpolate, -150, 180)
    graph.connect_material_expressions(low, "", opacity, "A")
    graph.connect_material_expressions(high, "", opacity, "B")
    graph.connect_material_expressions(fresnel, "", opacity, "Alpha")
    graph.connect_material_property(opacity, "", unreal.MaterialProperty.MP_OPACITY)
    graph.recompile_material(material)
    asset_library.save_loaded_asset(material)
    log("Material M_Glass")
    return material


def create_telegraph():
    """
    Danger zones (GDD 5.5: their own outline material; 5.12: the outline reads in grayscale). Unlit, so the scene's light
    never dims a warning. The code gives the zone's real half sizes in cm, the outline keeps one width on any zone.
    The meshes are the engine's unit shapes: 100 cm across, the point runs from -50 to 50.
    """
    material = fresh_material("M_Telegraph")
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)

    local = graph.create_material_expression(material, unreal.MaterialExpressionLocalPosition, -900, 0)
    half_x = scalar(material, "HalfX", 300.0, -900, 150)
    half_y = scalar(material, "HalfY", 300.0, -900, 230)
    round_shape = scalar(material, "Round", 1.0, -900, 310)
    width = scalar(material, "EdgeWidth", 40.0, -900, 390)
    edge = custom(material,
                  "float2 q = saturate(abs(P.xy) / 50.0);\n"
                  "float d = Round > 0.5 ? (1.0 - length(q)) * HalfX : min((1.0 - q.x) * HalfX, (1.0 - q.y) * HalfY);\n"
                  "return d <= Width ? 1.0 : 0.0;",
                  {"P": (local, ""), "HalfX": (half_x, ""), "HalfY": (half_y, ""), "Round": (round_shape, ""), "Width": (width, "")},
                  -550, 100)
    color = vector(material, "Color", linear("#FF5A32"), -550, -220)
    edge_color = vector(material, "EdgeColor", linear("#FF5A32"), -550, -90)
    brightness = scalar(material, "Brightness", 1.0, -550, 40)
    area_scale = scalar(material, "AreaScale", 0.45, -550, 240)
    lit = custom(material,
                 "return Edge > 0.5 ? EdgeColor * Brightness : Color * AreaScale;",
                 {"Edge": (edge, ""), "EdgeColor": (edge_color, ""), "Brightness": (brightness, ""), "Color": (color, ""), "AreaScale": (area_scale, "")},
                 -300, -100, unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    graph.connect_material_property(lit, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    fill = scalar(material, "FillOpacity", 0.25, -300, 320)
    opacity = custom(material, "return max(Edge, Fill);", {"Edge": (edge, ""), "Fill": (fill, "")}, -120, 320)
    graph.connect_material_property(opacity, "", unreal.MaterialProperty.MP_OPACITY)
    graph.recompile_material(material)
    asset_library.save_loaded_asset(material)
    log("Material M_Telegraph")
    return material


def create_status_overlay():
    """Drawn over a body as a mesh overlay: light only along the edges, so the body and its silhouette stay visible."""
    material = fresh_material("M_StatusOverlay")
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    fresnel = graph.create_material_expression(material, unreal.MaterialExpressionFresnel, -700, 200)
    fresnel.set_editor_property("exponent", 3.5)
    color = vector(material, "Color", unreal.LinearColor(1.0, 0.3, 0.05, 1.0), -700, -120)
    strength = scalar(material, "Strength", 1.0, -700, 30)
    time = graph.create_material_expression(material, unreal.MaterialExpressionTime, -700, 110)
    light = custom(material,
                   "return Color * Rim * Strength * (0.8 + 0.2 * sin(T * 6.0));",
                   {"Color": (color, ""), "Rim": (fresnel, ""), "Strength": (strength, ""), "T": (time, "")},
                   -350, 0, unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    graph.connect_material_property(light, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    material.set_editor_property("used_with_skeletal_mesh", True)
    graph.recompile_material(material)
    asset_library.save_loaded_asset(material)
    log("Material M_StatusOverlay")
    return material


def create_sky(texture):
    """A sky dome: dark at the top, the dimension's glow along the horizon, slow smoke; the sky light captures it."""
    material = fresh_material("M_SkyDome")
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property("two_sided", True)
    material.set_editor_property("is_sky", True)

    camera = graph.create_material_expression(material, unreal.MaterialExpressionCameraVectorWS, -1200, 0)
    time = graph.create_material_expression(material, unreal.MaterialExpressionTime, -1200, 120)
    smoke_uv = custom(material,
                      "float3 d = -V;\n"
                      "return d.xy / (abs(d.z) + 0.35) * Scale + float2(T * 0.002, T * 0.0013);",
                      {"V": (camera, ""), "T": (time, ""), "Scale": (scalar(material, "SmokeScale", 0.35, -1200, 220), "")},
                      -900, 0, unreal.CustomMaterialOutputType.CMOT_FLOAT2)
    smoke = noise_sample(material, texture, smoke_uv, -650, 0)
    zenith = vector(material, "ZenithColor", linear("#050408"), -650, -380)
    horizon = vector(material, "HorizonColor", linear("#1E0D06"), -650, -250)
    smoke_color = vector(material, "SmokeColor", linear("#2E160C"), -650, -120)
    color = custom(material,
                   "float h = saturate(1.0 - abs(-V.z) * 2.2);\n"
                   "float s = saturate((Smoke.a - 0.42) * 3.0);\n"
                   "return lerp(Zenith, Horizon, h * h) + SmokeColor * s * (0.25 + h);",
                   {"V": (camera, ""), "Zenith": (zenith, ""), "Horizon": (horizon, ""), "SmokeColor": (smoke_color, ""), "Smoke": (smoke, "RGBA")},
                   -300, -100, unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    graph.connect_material_property(color, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    graph.recompile_material(material)
    asset_library.save_loaded_asset(material)
    log("Material M_SkyDome")
    return material


def make_instance(name, parent, scalars=None, vectors=None):
    """A material instance of a master; values not named keep the master's defaults."""
    path = MATERIALS + "/" + name
    if asset_library.does_asset_exist(path):
        instance = unreal.load_asset(path)
        graph.clear_all_material_instance_parameters(instance)
    else:
        instance = asset_tools.create_asset(name, MATERIALS, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    instance.set_editor_property("parent", parent)
    for key, value in (scalars or {}).items():
        graph.set_material_instance_scalar_parameter_value(instance, key, value)
    for key, value in (vectors or {}).items():
        graph.set_material_instance_vector_parameter_value(instance, key, value)
    asset_library.save_loaded_asset(instance)
    log("Instance " + name)
    return instance


def surface(name, parent, dark, light, glow=None, **scalars):
    """A surface instance from palette HEX codes."""
    vectors = {"DarkColor": linear(dark), "LightColor": linear(light)}
    if glow:
        vectors["GlowColor"] = linear(glow)
    return make_instance(name, parent, scalars, vectors)


def create_art_bible_set(surface_master, glass_master):
    """The list of GDD 5.5 / ArtData MATERIALS. M_TelegraphDanger = M_Telegraph, M_StatusOverlay = M_StatusOverlay."""
    surface("MI_BetweenStone", surface_master, "#111827", "#2A2638", "#5F6878", CrackWidth=0.3, CrackDark=-1.5, RoughnessLow=0.85, RoughnessHigh=0.95)
    surface("MI_MemoryGold", surface_master, "#B9A56E", "#F1DFA3", "#F1DFA3", FlatGlow=1.2, PulseSpeed=1.2, CrackWidth=0.0, RoughnessLow=0.5, RoughnessHigh=0.7)
    surface("MI_RunicSeam", surface_master, "#111827", "#1B2233", "#A7F6FF", CrackWidth=0.12, CrackDark=0.0, CrackGlow=0.6, PulseSpeed=1.5)
    surface("MI_LivingRoot", surface_master, "#2A2415", "#3C5944", "#D99B32", PlateAmount=0.15, PatchAmount=0.8, HeatStart=0.62, HeatGlow=0.5, PulseSpeed=0.8)
    surface("MI_ChainIron", surface_master, "#0F1013", "#34363C", "#FF7A1E", PlateAmount=0.75, PatchAmount=0.5, CrackWidth=0.1, CrackGlow=0.12,
            Metallic=0.2, RoughnessLow=0.45, RoughnessHigh=0.72)
    surface("MI_MoltenCore", surface_master, "#120704", "#2A0D05", "#FF6A14", VoxelAmount=0.3, PlateAmount=0.1, PatchAmount=0.9, HeatStart=0.34,
            HeatGlow=2.2, CrackWidth=0.45, CrackGlow=1.6, PulseSpeed=1.1)
    surface("MI_AshBone", surface_master, "#6E665A", "#A79C8A", None, PlateAmount=0.2, PatchAmount=0.5, CrackDark=0.4, RoughnessLow=0.85, RoughnessHigh=0.97, Specular=0.25)
    surface("MI_ArchiveInk", surface_master, "#0A0E16", "#1D273B", "#8FB5D9", PlateAmount=0.7, CrackWidth=0.14, CrackGlow=0.3)
    surface("MI_BellBronze", surface_master, "#3A3324", "#8A6B3D", None, PlateAmount=0.25, PatchAmount=0.9, Metallic=0.5, RoughnessLow=0.5, RoughnessHigh=0.75)
    surface("MI_FuneralIce", surface_master, "#2C4F73", "#8FB5D9", "#E4F2FF", PlateAmount=0.3, CrackWidth=0.3, CrackDark=-2.0, CrackGlow=0.1, RoughnessLow=0.08, RoughnessHigh=0.2, Specular=0.7)
    surface("MI_ChaosFracture", surface_master, "#100617", "#25212D", "#B833FF", CrackWidth=0.3, CrackDark=0.0, CrackGlow=1.8, PulseSpeed=2.4)
    surface("MI_GlitchEdge", surface_master, "#0C1420", "#25212D", "#32D7FF", CrackWidth=0.45, CrackDark=0.0, CrackGlow=2.0, FlickerRate=7.0)
    make_instance("MI_SoulGlass", glass_master, {"Glow": 0.45, "OpacityInner": 0.22, "OpacityEdge": 0.8},
                  {"InnerColor": linear("#45D6D0"), "EdgeColor": linear("#BFFFFA")})
    make_instance("MI_LivingCrystal", glass_master, {"Glow": 0.5, "OpacityInner": 0.45, "OpacityEdge": 0.95},
                  {"InnerColor": linear("#62E6A6"), "EdgeColor": linear("#D8FFEF")})


def create_interworld_set(surface_master, sky_master):
    """The Abode of Echoes (ArtData PALETTES 5.3.2: cold stone, grey-violet, gold memory, turquoise souls, crimson veins)."""
    surface("MI_InterworldFloor", surface_master, "#232A3C", "#3A3F55", "#9E2448", PlateAmount=0.5, PatchAmount=0.4, VoxelAmount=0.3, CrackWidth=0.14, CrackDark=0.2,
            CrackGlow=0.7, PulseSpeed=0.7, RoughnessLow=0.75, RoughnessHigh=0.92)
    surface("MI_InterworldPath", surface_master, "#2F2B3E", "#4E4A5E", "#45D6D0", PlateAmount=0.6, PatchAmount=0.35, VoxelAmount=0.3, CrackWidth=0.12, CrackDark=0.3,
            CrackGlow=0.25, PulseSpeed=0.9, RoughnessLow=0.75, RoughnessHigh=0.92)
    surface("MI_InterworldRune", surface_master, "#232A3C", "#3A3F55", "#A7F6FF", PlateAmount=0.4, PatchAmount=0.35, VoxelAmount=0.3, CrackWidth=0.09, CrackDark=0.0,
            CrackGlow=0.3, PulseSpeed=1.1, RoughnessLow=0.75, RoughnessHigh=0.92)
    surface("MI_ObeliskStone", surface_master, "#1C2233", "#343A50", "#F1DFA3", PlateAmount=0.6, PatchAmount=0.4, CrackWidth=0.16, CrackDark=0.0, CrackGlow=0.9, PulseSpeed=0.8)
    surface("MI_SoulTrace", surface_master, "#0E2C2C", "#123B3A", "#45D6D0", FlatGlow=0.45, PulseSpeed=1.4)
    surface("MI_MemoryFire", surface_master, "#B9A56E", "#F1DFA3", "#F1DFA3", FlatGlow=0.45, PulseSpeed=1.2, CrackWidth=0.0, RoughnessLow=0.5, RoughnessHigh=0.7)
    surface("MI_RiftGlow", surface_master, "#120B1F", "#1E1233", "#7A3BD6", FlatGlow=0.5, CrackWidth=0.4, CrackDark=0.0, CrackGlow=2.0, PulseSpeed=0.6, Cell=60.0)
    make_instance("MI_SkyInterworld", sky_master, {"SmokeScale": 0.5},
                  {"ZenithColor": linear("#020308"), "HorizonColor": linear("#0A0714"), "SmokeColor": linear("#10142C")})


def create_abyss_set(surface_master, glass_master, sky_master):
    """
    The Abyss of Broken Forms (2026-11-09): a dark, silent void of stone blocks out to the horizon. Graphite stone, white-turquoise
    light only along the rims of the floor, the traces of the three worlds in the portals.
    """
    # The field (2026-11-09, owner's reference picture): cold grey concrete, mottled, no cracks or seams. The landing block and
    # the portal bases (MI_AbyssSeam) are a lighter stone of the same kind, so the places that matter read at a glance.
    surface("MI_AbyssStone", surface_master, "#2E343B", "#59626C", None, PlateAmount=0.0, PatchAmount=0.55, VoxelAmount=0.18, CrackWidth=0.0, CrackDark=0.0,
            Cell=25.0, CoarseScale=0.08, RoughnessLow=0.85, RoughnessHigh=0.97)
    surface("MI_AbyssSeam", surface_master, "#5E666F", "#9AA2AA", None, PlateAmount=0.0, PatchAmount=0.45, VoxelAmount=0.15, CrackWidth=0.0, CrackDark=0.0,
            Cell=25.0, CoarseScale=0.08, RoughnessLow=0.8, RoughnessHigh=0.95)
    surface("MI_AbyssTower", surface_master, "#2A3037", "#505862", None, PlateAmount=0.0, PatchAmount=0.55, VoxelAmount=0.18, CrackWidth=0.0, CrackDark=0.0,
            Cell=25.0, CoarseScale=0.08, RoughnessLow=0.85, RoughnessHigh=0.97)
    surface("MI_LightThread", surface_master, "#0E2030", "#123040", "#A7F6FF", FlatGlow=0.6, PulseSpeed=0.8)
    for key, color in (("Eydora", "#A9D653"), ("Mnemora", "#91B7E8"), ("NarKael", "#C13BFF")):
        surface("MI_Trace" + key, surface_master, "#101018", "#181820", color, FlatGlow=0.5, PulseSpeed=0.9)
        # The color of the world, calm in the dark void (2026-11-09): seen from far, never a flash.
        surface("MI_Portal" + key, surface_master, "#1A1B26", "#2C2E3C", color, FlatGlow=3.2, PlateAmount=0.3, PulseSpeed=1.6, CrackWidth=0.0)
        make_instance("MI_PortalSurface" + key, glass_master, {"Glow": 0.6, "OpacityInner": 0.45, "OpacityEdge": 0.8}, {"InnerColor": linear(color), "EdgeColor": linear(color)})
        # The thin pillar of light over a portal of the Abyss (2026-11-09).
        surface("MI_Beam" + key, surface_master, "#101018", "#181820", color, FlatGlow=0.8, PulseSpeed=1.0)
    for key, color in (("Return", "#45D6D0"), ("Deeper", "#C86A32"), ("Heart", "#F2E6C8")):
        surface("MI_Portal" + key, surface_master, "#1A1B26", "#2C2E3C", color, FlatGlow=3.2, PlateAmount=0.3, PulseSpeed=1.6, CrackWidth=0.0)
        make_instance("MI_PortalSurface" + key, glass_master, {"Glow": 0.6, "OpacityInner": 0.45, "OpacityEdge": 0.8}, {"InnerColor": linear(color), "EdgeColor": linear(color)})
        surface("MI_Beam" + key, surface_master, "#101018", "#181820", color, FlatGlow=1.1, PulseSpeed=1.0)
    make_instance("MI_SkyAbyss", sky_master, {"SmokeScale": 0.5},
                  {"ZenithColor": linear("#020306"), "HorizonColor": linear("#0A0C14"), "SmokeColor": linear("#11141F")})


def create_forge_set(surface_master):
    """The Forge of Heavenly Chains (ArtData PALETTES: black iron, chain grey, molten orange, fire seams)."""
    surface("MI_ForgeFloor", surface_master, "#34353A", "#4C4E54", "#FF7A1E", PlateAmount=0.5, PatchAmount=0.4, VoxelAmount=0.3, CrackWidth=0.16,
            CrackDark=0.6, CrackGlow=0.0, Metallic=0.1, RoughnessLow=0.6, RoughnessHigh=0.85)
    surface("MI_ForgeArenaFloor", surface_master, "#2C2C31", "#46474D", "#FF5A14", PlateAmount=0.55, PatchAmount=0.5, VoxelAmount=0.3, CrackWidth=0.12,
            CrackDark=0.2, CrackGlow=0.8, PulseSpeed=1.0, Metallic=0.1, RoughnessLow=0.6, RoughnessHigh=0.85)
    surface("MI_ForgeHotIron", surface_master, "#120D0B", "#2E2520", "#FF6A14", PlateAmount=0.7, PatchAmount=0.8, HeatStart=0.6, HeatGlow=1.2,
            CrackWidth=0.14, CrackGlow=0.9, PulseSpeed=1.3, Metallic=0.2)
    surface("MI_ForgeRust", surface_master, "#2C1A12", "#6B4228", None, PlateAmount=0.5, PatchAmount=0.9, CrackDark=0.5, Metallic=0.15, RoughnessLow=0.7, RoughnessHigh=0.92)
    surface("MI_ForgeChainGold", surface_master, "#6E6048", "#A8966E", "#F1DFA3", PlateAmount=0.8, PatchAmount=0.4, CrackWidth=0.14, CrackGlow=0.4, PulseSpeed=0.9, Metallic=0.2)


def create_amber_set(surface_master, glass_master, sky_master):
    """Amber Metropolis (ArtData PALETTES: dark bronze, amber, graphite; accent electric turquoise; conductive veins)."""
    surface("MI_AmberStreet", surface_master, "#17181B", "#2C2D31", "#2FE0D0", PlateAmount=0.6, PatchAmount=0.35, VoxelAmount=0.3, CrackWidth=0.1,
            CrackDark=0.3, CrackGlow=0.35, PulseSpeed=1.1, Metallic=0.15, RoughnessLow=0.55, RoughnessHigh=0.8)
    surface("MI_AmberTower", surface_master, "#1C130B", "#4A3220", "#FFA23A", PlateAmount=0.85, PatchAmount=0.3, HeatStart=0.66, HeatGlow=0.9,
            CrackWidth=0.08, CrackGlow=0.2, PulseSpeed=0.5, Metallic=0.35, RoughnessLow=0.45, RoughnessHigh=0.7)
    surface("MI_AmberGlowBlock", surface_master, "#7A3E08", "#C66A12", "#FFB347", FlatGlow=0.55, PlateAmount=0.4, CrackWidth=0.1, CrackGlow=0.6, PulseSpeed=0.7)
    surface("MI_AmberConduit", surface_master, "#06201E", "#0B3533", "#2FE0D0", FlatGlow=0.9, PulseSpeed=1.8)
    surface("MI_AmberBronzeMetal", surface_master, "#2A1A0C", "#6B4A26", None, PlateAmount=0.5, PatchAmount=0.7, Metallic=0.55, RoughnessLow=0.4, RoughnessHigh=0.65)
    surface("MI_AmberArenaFloor", surface_master, "#1E1610", "#3A2A1A", "#FFA23A", PlateAmount=0.55, PatchAmount=0.4, VoxelAmount=0.3, CrackWidth=0.12,
            CrackDark=0.2, CrackGlow=0.8, PulseSpeed=1.0, Metallic=0.2)
    make_instance("MI_AmberGlass", glass_master, {"Glow": 0.35, "OpacityInner": 0.35, "OpacityEdge": 0.85},
                  {"InnerColor": linear("#C66A12"), "EdgeColor": linear("#FFB347")})
    make_instance("MI_SkyAmber", sky_master, {"SmokeScale": 0.45},
                  {"ZenithColor": linear("#06090C"), "HorizonColor": linear("#3A1E08"), "SmokeColor": linear("#1E2A2A")})


def create_silicon_set(surface_master, glass_master, sky_master):
    """Silicon Terraces (ArtData PALETTES: sandstone, glass, pale silicon; accents cold cyan and mirage purple)."""
    surface("MI_SiliconSandFloor", surface_master, "#6B5A3E", "#9A845E", None, PlateAmount=0.25, PatchAmount=0.8, VoxelAmount=0.35,
            CrackDark=0.4, RoughnessLow=0.8, RoughnessHigh=0.95)
    surface("MI_SiliconTerraceStone", surface_master, "#7E7462", "#B4A889", "#5FE6FF", PlateAmount=0.7, PatchAmount=0.35, VoxelAmount=0.3,
            CrackWidth=0.08, CrackDark=0.2, CrackGlow=0.25, PulseSpeed=0.8, RoughnessLow=0.7, RoughnessHigh=0.9)
    surface("MI_SiliconPaleStone", surface_master, "#6D7480", "#A9B2BF", "#9B6BFF", PlateAmount=0.8, PatchAmount=0.3, CrackWidth=0.1, CrackGlow=0.3,
            PulseSpeed=0.6, Metallic=0.15, RoughnessLow=0.35, RoughnessHigh=0.6)
    surface("MI_SiliconCyanGlow", surface_master, "#0B2A33", "#10404D", "#5FE6FF", FlatGlow=0.9, PulseSpeed=1.4)
    surface("MI_SiliconMirageGlow", surface_master, "#1A0F2E", "#2B1A4A", "#9B6BFF", FlatGlow=0.9, PulseSpeed=2.2)
    surface("MI_SiliconArenaFloor", surface_master, "#5E6670", "#8C96A3", "#5FE6FF", PlateAmount=0.6, PatchAmount=0.3, VoxelAmount=0.3, CrackWidth=0.12,
            CrackDark=0.1, CrackGlow=0.7, PulseSpeed=0.9, Metallic=0.2, RoughnessLow=0.3, RoughnessHigh=0.55)
    make_instance("MI_SiliconGlassPlate", glass_master, {"Glow": 0.3, "OpacityInner": 0.25, "OpacityEdge": 0.9},
                  {"InnerColor": linear("#5FE6FF"), "EdgeColor": linear("#C9F6FF")})
    make_instance("MI_SkySilicon", sky_master, {"SmokeScale": 0.3},
                  {"ZenithColor": linear("#16202E"), "HorizonColor": linear("#8C8270"), "SmokeColor": linear("#4E4A5E")})


def create_archive_set(surface_master, glass_master, sky_master):
    """Archive of the Nameless (ArtData PALETTES: parchment, ink, stone dust; accents red seals and blue archival light)."""
    surface("MI_ArchiveFloor", surface_master, "#2A2822", "#4A453A", "#8FB5D9", PlateAmount=0.75, PatchAmount=0.35, VoxelAmount=0.3, CrackWidth=0.08,
            CrackDark=0.3, CrackGlow=0.25, PulseSpeed=0.6, RoughnessLow=0.75, RoughnessHigh=0.92)
    surface("MI_ArchiveStone", surface_master, "#1C1E24", "#3A3D46", "#8FB5D9", PlateAmount=0.85, PatchAmount=0.3, CrackWidth=0.1, CrackGlow=0.2,
            PulseSpeed=0.5, RoughnessLow=0.7, RoughnessHigh=0.9)
    surface("MI_ArchiveParchment", surface_master, "#8A7A5C", "#C9B992", None, PlateAmount=0.3, PatchAmount=0.7, VoxelAmount=0.4, CrackDark=0.35,
            RoughnessLow=0.85, RoughnessHigh=0.97)
    surface("MI_ArchiveBlueGlow", surface_master, "#0C1A2B", "#16304A", "#8FB5D9", FlatGlow=0.9, PulseSpeed=0.9)
    surface("MI_ArchiveSealGlow", surface_master, "#3A0808", "#5C1010", "#E0443A", FlatGlow=0.9, PulseSpeed=1.6)
    surface("MI_ArchiveArenaFloor", surface_master, "#15171D", "#2A2E38", "#8FB5D9", PlateAmount=0.6, PatchAmount=0.3, VoxelAmount=0.3, CrackWidth=0.12,
            CrackDark=0.15, CrackGlow=0.7, PulseSpeed=0.8, RoughnessLow=0.6, RoughnessHigh=0.85)
    make_instance("MI_SkyArchive", sky_master, {"SmokeScale": 0.4},
                  {"ZenithColor": linear("#05070C"), "HorizonColor": linear("#2A3346"), "SmokeColor": linear("#3A352C")})


def create_entropy_set(surface_master, glass_master, sky_master):
    """Entropy Engine (ArtData PALETTES: black metal, dark graphite; accents red, cyan, purple; Nar-Kael trace #C13BFF)."""
    surface("MI_EntropyFloor", surface_master, "#121216", "#26262E", "#C13BFF", PlateAmount=0.8, PatchAmount=0.3, VoxelAmount=0.3, CrackWidth=0.1,
            CrackDark=0.2, CrackGlow=0.45, PulseSpeed=1.6, Metallic=0.35, RoughnessLow=0.45, RoughnessHigh=0.7)
    surface("MI_EntropyMachine", surface_master, "#0C0C10", "#2E2E38", "#E8285C", PlateAmount=0.9, PatchAmount=0.25, CrackWidth=0.08, CrackGlow=0.35,
            PulseSpeed=2.2, Metallic=0.55, RoughnessLow=0.35, RoughnessHigh=0.6)
    surface("MI_EntropyRiftGlow", surface_master, "#3A0828", "#6A1450", "#C13BFF", FlatGlow=0.9, PulseSpeed=2.6)
    surface("MI_EntropyRedGlow", surface_master, "#3A0812", "#6A1022", "#FF2E5C", FlatGlow=0.9, PulseSpeed=3.0)
    surface("MI_EntropyCyanGlow", surface_master, "#06262A", "#0C4048", "#3CFFE0", FlatGlow=0.9, PulseSpeed=1.8)
    surface("MI_EntropyArenaFloor", surface_master, "#16141C", "#2C2836", "#C13BFF", PlateAmount=0.6, PatchAmount=0.3, VoxelAmount=0.3, CrackWidth=0.12,
            CrackDark=0.15, CrackGlow=0.8, PulseSpeed=1.4, Metallic=0.3, RoughnessLow=0.4, RoughnessHigh=0.65)
    make_instance("MI_SkyEntropy", sky_master, {"SmokeScale": 0.55},
                  {"ZenithColor": linear("#06030C"), "HorizonColor": linear("#3A0C3A"), "SmokeColor": linear("#2A0C2A")})


def create_river_set(surface_master, glass_master, sky_master):
    """River of Captured Faces (Mnemora: wet dark stone and rope, a red river, pale masks; the trace of Mnemora #91B7E8)."""
    surface("MI_RiverFloor", surface_master, "#1A1C22", "#2E3038", "#91B7E8", PlateAmount=0.7, PatchAmount=0.35, VoxelAmount=0.3, CrackWidth=0.08,
            CrackDark=0.3, CrackGlow=0.2, PulseSpeed=0.8, RoughnessLow=0.35, RoughnessHigh=0.6)
    surface("MI_RiverStone", surface_master, "#14161A", "#262A30", "#B0242C", PlateAmount=0.4, PatchAmount=0.5, CrackWidth=0.1, CrackGlow=0.25,
            PulseSpeed=1.0, RoughnessLow=0.6, RoughnessHigh=0.85)
    surface("MI_RiverWater", surface_master, "#2A0408", "#4A0A12", "#B0242C", FlatGlow=0.18, PulseSpeed=0.7, RoughnessLow=0.1, RoughnessHigh=0.2)
    surface("MI_RiverRedGlow", surface_master, "#3A0810", "#6A1020", "#FF3C46", FlatGlow=0.9, PulseSpeed=1.4)
    surface("MI_RiverMaskGlow", surface_master, "#2A2C30", "#4A4C52", "#E8F2FF", FlatGlow=0.8, PulseSpeed=1.0)
    surface("MI_RiverRope", surface_master, "#3A2E20", "#5A4630", "#91B7E8", PlateAmount=0.2, PatchAmount=0.6, CrackWidth=0.0, RoughnessLow=0.7,
            RoughnessHigh=0.95)
    surface("MI_RiverArenaFloor", surface_master, "#1C1A20", "#34303A", "#FF3C46", PlateAmount=0.6, PatchAmount=0.3, VoxelAmount=0.3, CrackWidth=0.12,
            CrackDark=0.15, CrackGlow=0.7, PulseSpeed=1.2, RoughnessLow=0.35, RoughnessHigh=0.6)
    make_instance("MI_SkyRiver", sky_master, {"SmokeScale": 0.6},
                  {"ZenithColor": linear("#05040A"), "HorizonColor": linear("#3A0A14"), "SmokeColor": linear("#2A0A12")})


def create_heart_set(surface_master, glass_master, sky_master):
    """Heart of the Rift (ash graphite; the traces of the three worlds #A9D653, #91B7E8, #C13BFF and the pale gold of the Interworld)."""
    surface("MI_HeartFloor", surface_master, "#18181E", "#2C2C36", "#F2E6C8", PlateAmount=0.7, PatchAmount=0.3, VoxelAmount=0.3, CrackWidth=0.1,
            CrackDark=0.2, CrackGlow=0.5, PulseSpeed=1.0, RoughnessLow=0.4, RoughnessHigh=0.7)
    surface("MI_HeartStone", surface_master, "#101014", "#22222A", "#F2E6C8", PlateAmount=0.4, PatchAmount=0.5, CrackWidth=0.08, CrackGlow=0.3,
            PulseSpeed=0.8, RoughnessLow=0.6, RoughnessHigh=0.85)
    for key, color in (("Eydora", "#A9D653"), ("Mnemora", "#91B7E8"), ("NarKael", "#C13BFF"), ("Gold", "#F2E6C8")):
        surface("MI_HeartGlow" + key, surface_master, "#101014", "#1C1C24", color, FlatGlow=0.9, PulseSpeed=1.2)
    make_instance("MI_SkyHeart", sky_master, {"SmokeScale": 0.5},
                  {"ZenithColor": linear("#040408"), "HorizonColor": linear("#1E1830"), "SmokeColor": linear("#2A2440")})


def create_dimension_sets_only():
    """Only the Amber, Silicon, Archive, Entropy, River, Heart and Abyss sets, on the masters already made (env EL_MATERIAL_SETS=dimensions): nothing else is rebuilt."""
    surface_master = unreal.load_asset(MATERIALS + "/M_Surface")
    glass_master = unreal.load_asset(MATERIALS + "/M_Glass")
    sky_master = unreal.load_asset(MATERIALS + "/M_SkyDome")
    create_amber_set(surface_master, glass_master, sky_master)
    create_silicon_set(surface_master, glass_master, sky_master)
    create_archive_set(surface_master, glass_master, sky_master)
    create_entropy_set(surface_master, glass_master, sky_master)
    create_river_set(surface_master, glass_master, sky_master)
    create_heart_set(surface_master, glass_master, sky_master)
    # The portal of the Heart of the Rift (MI_PortalHeart...) lives in the Abyss set.
    create_abyss_set(surface_master, glass_master, sky_master)
    log("Done")


def main():
    texture = import_noise()
    surface_master = create_surface(texture)
    glass_master = create_glass(texture)
    create_telegraph()
    create_status_overlay()
    sky_master = create_sky(texture)
    create_art_bible_set(surface_master, glass_master)
    create_forge_set(surface_master)
    create_interworld_set(surface_master, sky_master)
    create_abyss_set(surface_master, glass_master, sky_master)
    create_amber_set(surface_master, glass_master, sky_master)
    create_silicon_set(surface_master, glass_master, sky_master)
    create_archive_set(surface_master, glass_master, sky_master)
    create_entropy_set(surface_master, glass_master, sky_master)
    create_river_set(surface_master, glass_master, sky_master)
    create_heart_set(surface_master, glass_master, sky_master)
    log("Done")


if os.environ.get("EL_MATERIAL_SETS") == "dimensions":
    create_dimension_sets_only()
else:
    main()
