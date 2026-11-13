"""
Imports the voxel models exported by Utilities/VoxToFbx.py into the project as Static Meshes (owner, 2026-11-08), run inside
Unreal with the editor closed:
  UnrealEditor-Cmd.exe Afterform.uproject -run=pythonscript -script="<path>/Utilities/ImportVoxelModels.py" -unattended -nosplash

Creates:
  - M_Voxel: the shared voxel material (vertex color = base color, vertex alpha = emissive mask, matte surface, GDD 5.5).
  - SK_Hans, SK_Gwil: rigid skeletal meshes (+ skeletons) of the heroes.
  - SM_Nesk, SM_Kasken, SM_KaskenArrow, SM_Dexo: weapons as static meshes.
Running it again re-imports everything over the existing assets.
"""

import os

import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ProjectPaths  # noqa: E402
PROJECT = ProjectPaths.PROJECT
EXPORT = os.path.join(PROJECT, "Intermediate", "VoxelExport")
ROOT = "/Game/Afterform/Art"
MATERIAL_PATH = ROOT + "/Materials"

# glTF file name -> destination folder.
MODELS = {
    "SK_Hans": ROOT + "/Characters/Hans",
    "SM_Nesk": ROOT + "/Characters/Hans",
    "SK_Gwil": ROOT + "/Characters/Gwil",
    "SM_Kasken": ROOT + "/Characters/Gwil",
    "SM_KaskenArrow": ROOT + "/Characters/Gwil",
    "SM_Dexo": ROOT + "/Characters/Gwil",
    "SK_Gark": ROOT + "/Characters/Gark",
    "SM_Trion": ROOT + "/Characters/Gark",
    "SK_Lancer": ROOT + "/Characters/Lancer",
    "SM_Raito": ROOT + "/Characters/Lancer",
    "SM_LancerDragon": ROOT + "/Characters/Lancer",
    "SK_Nemo": ROOT + "/Characters/Nemo",
    "SM_Vex": ROOT + "/Characters/Nemo",
    "SM_Spek": ROOT + "/Characters/Nemo",
    "SK_Rice": ROOT + "/Characters/Rice",
    "SM_Lexon": ROOT + "/Characters/Rice",
    "SM_Deacon": ROOT + "/Characters/Rice",
    "SM_Cessil": ROOT + "/Characters/Rice",
    "SK_Spite": ROOT + "/Characters/Spite",
    "SM_Moka": ROOT + "/Characters/Spite",
    "SM_Kumo": ROOT + "/Characters/Spite",
    "SK_Umas": ROOT + "/Characters/Umas",
    "SM_Lefo": ROOT + "/Characters/Umas",
    "SM_Gibson": ROOT + "/Characters/Umas",
    "SM_Exima": ROOT + "/Characters/Umas",
    "SK_Callisto": ROOT + "/Characters/Callisto",
    "SM_Lasta": ROOT + "/Characters/Callisto",
    "SM_Jata": ROOT + "/Characters/Callisto",
    "SM_Dirp": ROOT + "/Characters/Callisto",
    "SM_Morf": ROOT + "/Characters/Callisto",
    "SM_Firo": ROOT + "/Characters/Callisto",
    "SK_Zart": ROOT + "/Characters/Zart",
    "SM_Nori": ROOT + "/Characters/Zart",
    "SM_Musta": ROOT + "/Characters/Zart",
    "SM_MustaCarpet": ROOT + "/Characters/Zart",
    "SK_Okin": ROOT + "/Characters/Okin",
    "SK_Frida": ROOT + "/Characters/Frida",
    "SM_Oriss": ROOT + "/Characters/Frida",
    "SM_Ashel": ROOT + "/Characters/Frida",
    "SK_ChainWorker": ROOT + "/Enemies/ChainWorker",
    "SK_ForgeOverseer": ROOT + "/Enemies/ForgeOverseer",
    "SK_FurnaceShooter": ROOT + "/Enemies/FurnaceShooter",
    "SK_SparkRunner": ROOT + "/Enemies/SparkRunner",
    "SK_ChainHerald": ROOT + "/Enemies/ChainHerald",
    "SK_ChainWarden": ROOT + "/Enemies/ChainWarden",
    "SM_ChainAnchor": ROOT + "/Enemies/ChainAnchor",
    "SK_ContractBailiff": ROOT + "/Enemies/ContractBailiff",
    "SK_InkScribe": ROOT + "/Enemies/InkScribe",
    "SK_PageLeech": ROOT + "/Enemies/PageLeech",
    "SK_IndexHand": ROOT + "/Enemies/IndexHand",
    "SK_EditorOfNames": ROOT + "/Enemies/EditorOfNames",
    "SK_LibrarianOfOaths": ROOT + "/Enemies/LibrarianOfOaths",
    "SK_SealedWitness": ROOT + "/Enemies/SealedWitness",
    "SK_Judge": ROOT + "/Enemies/Judge",
    "SM_Contract": ROOT + "/Enemies/Contract",
    "SM_FalseContract": ROOT + "/Enemies/Contract",
    "SM_LawSeal": ROOT + "/Enemies/Contract",
    "SM_Ordis": ROOT + "/Enemies/Ordis",
    "SM_OrdisBeacon": ROOT + "/Enemies/Ordis",
    "SM_LensEye": ROOT + "/Enemies/Lens",
    "SM_LensBeacon": ROOT + "/Enemies/Lens",
    "SK_PistonOfLawlessness": ROOT + "/Enemies/PistonOfLawlessness",
    "SK_GlitchArcher": ROOT + "/Enemies/GlitchArcher",
    "SK_RecursiveBit": ROOT + "/Enemies/RecursiveBit",
    "SK_ErrorLeech": ROOT + "/Enemies/ErrorLeech",
    "SK_RulebreakersGear": ROOT + "/Enemies/RulebreakersGear",
    "SK_ParadoxEngineer": ROOT + "/Enemies/ParadoxEngineer",
    "SK_InvertedMechanic": ROOT + "/Enemies/InvertedMechanic",
    "SM_EntropyCore": ROOT + "/Enemies/EntropyCore",
    "SM_EngineHeart1": ROOT + "/Enemies/EntropyCore",
    "SM_EngineHeart2": ROOT + "/Enemies/EntropyCore",
    "SM_EngineHeart3": ROOT + "/Enemies/EntropyCore",
    "SM_RepairPylon": ROOT + "/Enemies/InvertedMechanic",
    "SM_LawForm1": ROOT + "/Enemies/LawThatNeverExisted",
    "SM_LawForm2": ROOT + "/Enemies/LawThatNeverExisted",
    "SM_LawForm3": ROOT + "/Enemies/LawThatNeverExisted",
    "SM_LawBeacon": ROOT + "/Enemies/LawThatNeverExisted",
    # River of Captured Faces and the Heart of the Rift (2026-11-08).
    "SK_FaceThief": ROOT + "/Enemies/FaceThief",
    "SK_BridgeButcher": ROOT + "/Enemies/BridgeButcher",
    "SK_MaskedEel": ROOT + "/Enemies/MaskedEel",
    "SK_SorrowfulFerryman": ROOT + "/Enemies/SorrowfulFerryman",
    "SK_CollectorOfFaces": ROOT + "/Enemies/CollectorOfFaces",
    "SK_DuelistOfTheRedRiver": ROOT + "/Enemies/DuelistOfTheRedRiver",
    "SK_TollCollector": ROOT + "/Enemies/TollCollector",
    "SK_BorrowedExecutioner": ROOT + "/Enemies/BorrowedExecutioner",
    "SM_TollMask": ROOT + "/Enemies/TollCollector",
    "SM_OrdisRiver": ROOT + "/Enemies/OrdisRiver",
    "SM_RiverBeacon": ROOT + "/Enemies/OrdisRiver",
    "SM_RiftHeart": ROOT + "/Enemies/RiftHeart",
    "SM_HeartRoot": ROOT + "/Enemies/RiftHeart",
    "SM_HeartBeacon": ROOT + "/Enemies/RiftHeart",
    "SK_TalosVarlo": ROOT + "/Enemies/TalosVarlo",
    "SM_TalosHammer": ROOT + "/Enemies/TalosVarlo",
    "SK_Tarvel": ROOT + "/Enemies/Tarvel",
    "SM_TarvelBeacon": ROOT + "/Enemies/Tarvel",
    "SK_AnchorAcolyte": ROOT + "/Enemies/AnchorAcolyte",
    "SK_HookExecutioner": ROOT + "/Enemies/HookExecutioner",
    "SM_HarpoonHook": ROOT + "/Enemies/HookExecutioner",
    # Amber Metropolis.
    "SK_AmberBruiser": ROOT + "/Enemies/AmberBruiser",
    "SK_VoltSpearman": ROOT + "/Enemies/VoltSpearman",
    "SK_SignalMoth": ROOT + "/Enemies/SignalMoth",
    "SK_StreetSparkHound": ROOT + "/Enemies/StreetSparkHound",
    "SK_TerminalWarden": ROOT + "/Enemies/TerminalWarden",
    "SM_Terminal": ROOT + "/Enemies/TerminalWarden",
    "SK_GlassLineSniper": ROOT + "/Enemies/GlassLineSniper",
    "SK_Conductor": ROOT + "/Enemies/Conductor",
    "SM_TrafficCore": ROOT + "/Enemies/TrafficCore",
    "SM_LumarHeart": ROOT + "/Enemies/Lumar",
    "SM_LumarBeacon": ROOT + "/Enemies/Lumar",
    "SM_AmberNode": ROOT + "/Enemies/Lumar",
    # Silicon Terraces.
    "SK_PrismaticWalker": ROOT + "/Enemies/PrismaticWalker",
    "SK_TerraceNeedlecaster": ROOT + "/Enemies/TerraceNeedlecaster",
    "SK_MirrorSeed": ROOT + "/Enemies/MirrorSeed",
    "SK_SiliconLeaper": ROOT + "/Enemies/SiliconLeaper",
    "SK_Cartographer": ROOT + "/Enemies/Cartographer",
    "SK_ObsidianRefractor": ROOT + "/Enemies/ObsidianRefractor",
    "SK_Architect": ROOT + "/Enemies/Architect",
    "SK_SaintParallax": ROOT + "/Enemies/SaintParallax",
    # Hero ability effects.
    "SM_ChainZonePost": ROOT + "/Characters/Hans",
    "SM_CoralSnare": ROOT + "/Characters/Gwil",
}

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
asset_library = unreal.EditorAssetLibrary
material_library = unreal.MaterialEditingLibrary


def log(message):
    unreal.log("[AfterformVoxel] " + message)


def create_voxel_material():
    """Opaque matte material that takes its color from the mesh vertex colors."""
    path = MATERIAL_PATH + "/M_Voxel"
    if asset_library.does_asset_exist(path):
        # Keep the asset (meshes reference it) and rebuild its graph.
        material = unreal.load_asset(path)
        material_library.delete_all_material_expressions(material)
    else:
        material = asset_tools.create_asset("M_Voxel", MATERIAL_PATH, unreal.Material, unreal.MaterialFactoryNew())

    vertex_color_node = material_library.create_material_expression(material, unreal.MaterialExpressionVertexColor, -1200, 0)

    # Vertex colors hold the MagicaVoxel palette in sRGB, but the shader reads them as linear values:
    # raising them to the power 2.2 turns them back into true linear colors (otherwise everything looks washed out).
    # The VertexColor node's color output has no name ("" = RGB); a wrong name fails silently and leaves the model black.
    gamma = material_library.create_material_expression(material, unreal.MaterialExpressionConstant, -1200, 150)
    gamma.set_editor_property("r", 2.2)
    vertex_color = material_library.create_material_expression(material, unreal.MaterialExpressionPower, -1000, 0)
    material_library.connect_material_expressions(vertex_color_node, "", vertex_color, "Base")
    material_library.connect_material_expressions(gamma, "", vertex_color, "Exp")

    # Base color = painted vertex color, optionally tinted by the game (Open, dead, Soul Form).
    tint_color = material_library.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -900, -250)
    tint_color.set_editor_property("parameter_name", "TintColor")
    tint_color.set_editor_property("default_value", unreal.LinearColor(1.0, 1.0, 1.0, 1.0))
    tint_amount = material_library.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -900, -120)
    tint_amount.set_editor_property("parameter_name", "TintAmount")
    tint_amount.set_editor_property("default_value", 0.0)
    tinted = material_library.create_material_expression(material, unreal.MaterialExpressionLinearInterpolate, -500, -100)
    material_library.connect_material_expressions(vertex_color, "", tinted, "A")
    material_library.connect_material_expressions(tint_color, "", tinted, "B")
    material_library.connect_material_expressions(tint_amount, "", tinted, "Alpha")
    material_library.connect_material_property(tinted, "", unreal.MaterialProperty.MP_BASE_COLOR)

    # Emissive = color x alpha x strength: only Glow parts (alpha 1) shine (GDD 5.5: emissive is an accent).
    strength = material_library.create_material_expression(material, unreal.MaterialExpressionConstant, -600, 250)
    strength.set_editor_property("r", 6.0)
    glow_mask = material_library.create_material_expression(material, unreal.MaterialExpressionMultiply, -350, 200)
    material_library.connect_material_expressions(vertex_color_node, "A", glow_mask, "A")
    material_library.connect_material_expressions(strength, "", glow_mask, "B")
    emissive = material_library.create_material_expression(material, unreal.MaterialExpressionMultiply, -150, 150)
    material_library.connect_material_expressions(vertex_color, "", emissive, "A")
    material_library.connect_material_expressions(glow_mask, "", emissive, "B")

    # A thin edge of light on the faces that turn away from the camera: bodies stay apart from a dark floor (GDD 5.5).
    rim_shape = material_library.create_material_expression(material, unreal.MaterialExpressionFresnel, -600, 620)
    rim_shape.set_editor_property("exponent", 4.0)
    rim_color = material_library.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -600, 780)
    rim_color.set_editor_property("parameter_name", "RimColor")
    rim_color.set_editor_property("default_value", unreal.LinearColor(0.75, 0.8, 0.9, 1.0))
    rim_amount = material_library.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -600, 900)
    rim_amount.set_editor_property("parameter_name", "RimAmount")
    rim_amount.set_editor_property("default_value", 0.14)
    rim_tinted = material_library.create_material_expression(material, unreal.MaterialExpressionMultiply, -350, 700)
    material_library.connect_material_expressions(rim_shape, "", rim_tinted, "A")
    material_library.connect_material_expressions(rim_color, "", rim_tinted, "B")
    rim = material_library.create_material_expression(material, unreal.MaterialExpressionMultiply, -180, 720)
    material_library.connect_material_expressions(rim_tinted, "", rim, "A")
    material_library.connect_material_expressions(rim_amount, "", rim, "B")
    light = material_library.create_material_expression(material, unreal.MaterialExpressionAdd, -60, 300)
    material_library.connect_material_expressions(emissive, "", light, "A")
    material_library.connect_material_expressions(rim, "", light, "B")
    material_library.connect_material_property(light, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    roughness = material_library.create_material_expression(material, unreal.MaterialExpressionConstant, -300, 400)
    roughness.set_editor_property("r", 0.85)
    material_library.connect_material_property(roughness, "", unreal.MaterialProperty.MP_ROUGHNESS)

    specular = material_library.create_material_expression(material, unreal.MaterialExpressionConstant, -300, 500)
    specular.set_editor_property("r", 0.25)
    material_library.connect_material_property(specular, "", unreal.MaterialProperty.MP_SPECULAR)

    # Safety net: the base color must really come from the vertex colors.
    inputs = material_library.get_inputs_for_material_expression(material, tinted)
    if not inputs or inputs[0] != vertex_color:
        raise RuntimeError("M_Voxel: the vertex color is not connected to the base color")

    material.set_editor_property("used_with_skeletal_mesh", True)
    # Bodies between the camera and the hero are dithered away like walls (Utilities/CameraLook.py, 2026-11-09).
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import CameraLook
    CameraLook.add_occlusion_dither(material)
    material_library.recompile_material(material)
    asset_library.save_loaded_asset(material)
    log("Material " + path)
    return material


import json
import math

FBX_EXPORT = os.path.join(ProjectPaths.ASSETS_EXPORT, "Fbx")
# A .fbx saved by hand from Qubicle here wins over the generated one.
FBX_HAND = os.path.join(ProjectPaths.ASSETS_SOURCE, "Qubicle")


def short_name(name):
    """SK_Hans / SM_Trion -> Hans / Trion; the Static Mesh is SM_<short>."""
    return name.split("_", 1)[1] if "_" in name else name


def interchange_import(source, folder):
    """One Static Mesh from all objects of the file; every object's material becomes a slot named after the part."""
    pipeline = unreal.InterchangeGenericAssetsPipeline()
    mesh = pipeline.get_editor_property("mesh_pipeline")
    mesh.set_editor_property("combine_static_meshes_behavior", unreal.InterchangeCombineStaticMeshesBehavior.ALL)
    pipeline.get_editor_property("material_pipeline").set_editor_property("import_materials", False)
    pipeline.get_editor_property("common_meshes_properties").set_editor_property("recompute_normals", False)
    params = unreal.ImportAssetParameters()
    params.is_automated = True
    params.replace_existing = True
    params.override_pipelines = [unreal.SoftObjectPath(pipeline.get_path_name())]
    data = unreal.InterchangeManager.create_source_data(source)
    unreal.InterchangeManager.get_interchange_manager_scripted().import_asset(folder, data, params)


def import_model(name, folder):
    short = short_name(name)
    source = os.path.join(FBX_HAND, short + ".fbx")
    if not os.path.exists(source):
        source = os.path.join(FBX_EXPORT, short + ".fbx")
    if not os.path.exists(source):
        raise RuntimeError("Missing " + source + ": run python -I Utilities/VoxToFbx.py first")
    temp = folder + "/_Import"
    if asset_library.does_directory_exist(temp):
        asset_library.delete_directory(temp)
    interchange_import(source, temp)
    imported = [p for p in asset_library.list_assets(temp, recursive=True, include_folder=False)
                if isinstance(unreal.load_asset(p), unreal.StaticMesh)]
    if not imported:
        raise RuntimeError("Import failed for " + source)
    target = folder + "/SM_" + short
    if asset_library.does_asset_exist(target):
        # The data assets point at it again when Utilities/CreateTestContent.py runs.
        asset_library.delete_asset(target)
    asset_library.rename_asset(imported[0].split(".")[0], target)
    asset_library.delete_directory(temp)
    return unreal.load_asset(target), short


def assign_material(asset, material):
    nanite = asset.get_editor_property("nanite_settings")
    nanite.set_editor_property("enabled", False)
    asset.set_editor_property("nanite_settings", nanite)
    for slot in range(len(asset.get_editor_property("static_materials"))):
        asset.set_material(slot, material)


def _yaw_minus_90(vector):
    """Old skeletal mesh space (front +Y) -> static mesh space (front +X)."""
    return unreal.Vector(vector.y, -vector.x, vector.z)


def add_sockets(asset, short, folder):
    """Sockets at the rest joints (weapons sit on them): from the old skeletal model when it still exists (exact), else from
    the joints Utilities/VoxToFbx.py wrote."""
    for socket in list(asset.get_sockets_by_tag("")):
        asset.remove_socket(socket)
    joints = {}
    skeletal = unreal.load_asset(folder + "/SK_" + short) if asset_library.does_asset_exist(folder + "/SK_" + short) else None
    if isinstance(skeletal, unreal.SkeletalMesh):
        actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
        actor = actors.spawn_actor_from_class(unreal.SkeletalMeshActor, unreal.Vector(0, 0, 0))
        component = actor.skeletal_mesh_component
        component.set_skinned_asset_and_update(skeletal)
        turn = unreal.Rotator(roll=0.0, pitch=0.0, yaw=-90.0).quaternion()
        for bone in component.get_all_socket_names():
            transform = component.get_socket_transform(bone, unreal.RelativeTransformSpace.RTS_COMPONENT)
            rotation = turn * transform.rotation
            joints[str(bone)] = (_yaw_minus_90(transform.translation), rotation.rotator())
        actors.destroy_actor(actor)
    else:
        path = os.path.join(FBX_EXPORT, short + ".json")
        if os.path.exists(path):
            for bone, data in json.load(open(path, encoding="utf-8")).get("sockets", {}).items():
                x, y, z = data["location"]
                qx, qy, qz, qw = data["rotation"]
                joints[bone] = (unreal.Vector(x, y, z), unreal.Quat(qx, qy, qz, qw).rotator())
    for bone, (location, rotation) in joints.items():
        socket = unreal.StaticMeshSocket(asset)
        socket.set_editor_property("socket_name", bone)
        socket.set_editor_property("relative_location", location)
        socket.set_editor_property("relative_rotation", rotation)
        asset.add_socket(socket)
    return len(joints)


GLB_EXPORT = os.path.join(PROJECT, "Intermediate", "VoxelExport")


def import_skeletal(name, folder, material):
    """The moving body of a character (2026-11-08, owner: bring the movement back): a skeletal mesh from Utilities/VoxToGltf.py
    where every part is bound rigidly to its own bone. The game moves it; the Static Mesh stays for painting weights."""
    source = os.path.join(GLB_EXPORT, name + ".glb")
    if not os.path.exists(source):
        raise RuntimeError("Missing " + source + ": run python -I Utilities/VoxToGltf.py first")
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", source)
    task.set_editor_property("destination_path", folder)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", False)
    asset_tools.import_asset_tasks([task])
    mesh = None
    for imported_path in task.get_editor_property("imported_object_paths"):
        asset = unreal.load_asset(imported_path)
        if asset is None or isinstance(asset, (unreal.MaterialInterface, unreal.Texture)):
            continue
        target = folder + "/" + asset.get_name()
        if asset.get_path_name().split(".")[0] != target:
            if asset_library.does_asset_exist(target):
                asset_library.delete_asset(target)
            asset_library.rename_asset(asset.get_path_name().split(".")[0], target)
            asset = unreal.load_asset(target)
        if isinstance(asset, unreal.SkeletalMesh):
            mesh = asset
    if mesh is None:
        raise RuntimeError("Import failed for " + source)
    slots = []
    for old_slot in mesh.get_editor_property("materials"):
        slot = unreal.SkeletalMaterial()
        slot.set_editor_property("material_interface", material)
        slot.set_editor_property("material_slot_name", old_slot.get_editor_property("material_slot_name"))
        slots.append(slot)
    mesh.set_editor_property("materials", slots)
    asset_library.save_loaded_asset(mesh)
    # The glTF importer's own materials and empty folders go.
    for path in asset_library.list_assets(folder, recursive=True, include_folder=False):
        loaded = unreal.load_asset(path)
        if isinstance(loaded, (unreal.MaterialInterface, unreal.Texture)) and loaded != material:
            asset_library.delete_asset(path)
    for path in asset_library.list_assets(folder, recursive=True, include_folder=True):
        if path.endswith("/") and not asset_library.list_assets(path, recursive=True, include_folder=False):
            asset_library.delete_directory(path)
    return mesh


def main():
    material = create_voxel_material()
    # EL_IMPORT_ONLY / AF_IMPORT_ONLY="Hans,Trion" imports only those models (short names, the others stay as they are).
    only = {n.strip() for n in (os.environ.get("AF_IMPORT_ONLY") or os.environ.get("EL_IMPORT_ONLY", "")).split(",") if n.strip()}
    for name, folder in MODELS.items():
        if only and short_name(name) not in only and name not in only:
            continue
        if name.startswith("SK_"):
            import_skeletal(name, folder, material)
        asset, short = import_model(name, folder)
        assign_material(asset, material)
        sockets = add_sockets(asset, short, folder) if name.startswith("SK_") else 0
        asset_library.save_loaded_asset(asset)
        bounds = asset.get_bounds()
        log("SM_%s: %d parts, %d sockets, extent %s" % (short, len(asset.get_editor_property("static_materials")), sockets, bounds.box_extent))
    log("Done")


main()
