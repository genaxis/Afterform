"""
Imports the voxel models converted by Tools/VoxToGltf.py into the project (run inside Unreal, editor closed):
  UnrealEditor-Cmd.exe Afterform.uproject -run=pythonscript -script="<path>/Tools/ImportVoxelModels.py" -unattended -nosplash

Creates:
  - M_ELVoxel: the shared voxel material (vertex color = base color, vertex alpha = emissive mask, matte surface, GDD 5.5).
  - SK_ELHans, SK_ELGwil: rigid skeletal meshes (+ skeletons) of the heroes.
  - SM_ELNesk, SM_ELKasken, SM_ELKaskenArrow, SM_ELDexo: weapons as static meshes.
Running it again re-imports everything over the existing assets.
"""

import os

import unreal

PROJECT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXPORT = os.path.join(PROJECT, "Intermediate", "VoxelExport")
ROOT = "/Game/Afterform/Art"
MATERIAL_PATH = ROOT + "/Materials"

# glTF file name -> destination folder.
MODELS = {
    "SK_ELHans": ROOT + "/Characters/Hans",
    "SM_ELNesk": ROOT + "/Characters/Hans",
    "SK_ELGwil": ROOT + "/Characters/Gwil",
    "SM_ELKasken": ROOT + "/Characters/Gwil",
    "SM_ELKaskenArrow": ROOT + "/Characters/Gwil",
    "SM_ELDexo": ROOT + "/Characters/Gwil",
    "SK_ELGark": ROOT + "/Characters/Gark",
    "SM_ELTrion": ROOT + "/Characters/Gark",
    "SK_ELLancer": ROOT + "/Characters/Lancer",
    "SM_ELRaito": ROOT + "/Characters/Lancer",
    "SM_ELLancerDragon": ROOT + "/Characters/Lancer",
    "SK_ELNemo": ROOT + "/Characters/Nemo",
    "SM_ELVex": ROOT + "/Characters/Nemo",
    "SM_ELSpek": ROOT + "/Characters/Nemo",
    "SK_ELRice": ROOT + "/Characters/Rice",
    "SM_ELLexon": ROOT + "/Characters/Rice",
    "SM_ELDeacon": ROOT + "/Characters/Rice",
    "SM_ELCessil": ROOT + "/Characters/Rice",
    "SK_ELSpite": ROOT + "/Characters/Spite",
    "SM_ELMoka": ROOT + "/Characters/Spite",
    "SM_ELKumo": ROOT + "/Characters/Spite",
    "SK_ELUmas": ROOT + "/Characters/Umas",
    "SM_ELLefo": ROOT + "/Characters/Umas",
    "SM_ELGibson": ROOT + "/Characters/Umas",
    "SM_ELExima": ROOT + "/Characters/Umas",
    "SK_ELCallisto": ROOT + "/Characters/Callisto",
    "SM_ELLasta": ROOT + "/Characters/Callisto",
    "SM_ELJata": ROOT + "/Characters/Callisto",
    "SM_ELDirp": ROOT + "/Characters/Callisto",
    "SM_ELMorf": ROOT + "/Characters/Callisto",
    "SM_ELFiro": ROOT + "/Characters/Callisto",
    "SK_ELZart": ROOT + "/Characters/Zart",
    "SM_ELNori": ROOT + "/Characters/Zart",
    "SM_ELMusta": ROOT + "/Characters/Zart",
    "SM_ELMustaCarpet": ROOT + "/Characters/Zart",
    "SK_ELOkin": ROOT + "/Characters/Okin",
    "SK_ELFrida": ROOT + "/Characters/Frida",
    "SM_ELOriss": ROOT + "/Characters/Frida",
    "SM_ELAshel": ROOT + "/Characters/Frida",
    "SK_ELChainWorker": ROOT + "/Enemies/ChainWorker",
    "SK_ELForgeOverseer": ROOT + "/Enemies/ForgeOverseer",
    "SK_ELFurnaceShooter": ROOT + "/Enemies/FurnaceShooter",
    "SK_ELSparkRunner": ROOT + "/Enemies/SparkRunner",
    "SK_ELChainHerald": ROOT + "/Enemies/ChainHerald",
    "SK_ELChainWarden": ROOT + "/Enemies/ChainWarden",
    "SM_ELChainAnchor": ROOT + "/Enemies/ChainAnchor",
    "SK_ELContractBailiff": ROOT + "/Enemies/ContractBailiff",
    "SK_ELInkScribe": ROOT + "/Enemies/InkScribe",
    "SK_ELPageLeech": ROOT + "/Enemies/PageLeech",
    "SK_ELIndexHand": ROOT + "/Enemies/IndexHand",
    "SK_ELEditorOfNames": ROOT + "/Enemies/EditorOfNames",
    "SK_ELLibrarianOfOaths": ROOT + "/Enemies/LibrarianOfOaths",
    "SK_ELSealedWitness": ROOT + "/Enemies/SealedWitness",
    "SK_ELJudge": ROOT + "/Enemies/Judge",
    "SM_ELContract": ROOT + "/Enemies/Contract",
    "SM_ELFalseContract": ROOT + "/Enemies/Contract",
    "SM_ELLawSeal": ROOT + "/Enemies/Contract",
    "SM_ELOrdis": ROOT + "/Enemies/Ordis",
    "SM_ELOrdisBeacon": ROOT + "/Enemies/Ordis",
    "SM_ELLensEye": ROOT + "/Enemies/Lens",
    "SM_ELLensBeacon": ROOT + "/Enemies/Lens",
    "SK_ELPistonOfLawlessness": ROOT + "/Enemies/PistonOfLawlessness",
    "SK_ELGlitchArcher": ROOT + "/Enemies/GlitchArcher",
    "SK_ELRecursiveBit": ROOT + "/Enemies/RecursiveBit",
    "SK_ELErrorLeech": ROOT + "/Enemies/ErrorLeech",
    "SK_ELRulebreakersGear": ROOT + "/Enemies/RulebreakersGear",
    "SK_ELParadoxEngineer": ROOT + "/Enemies/ParadoxEngineer",
    "SK_ELInvertedMechanic": ROOT + "/Enemies/InvertedMechanic",
    "SM_ELEntropyCore": ROOT + "/Enemies/EntropyCore",
    "SM_ELEngineHeart1": ROOT + "/Enemies/EntropyCore",
    "SM_ELEngineHeart2": ROOT + "/Enemies/EntropyCore",
    "SM_ELEngineHeart3": ROOT + "/Enemies/EntropyCore",
    "SM_ELRepairPylon": ROOT + "/Enemies/InvertedMechanic",
    "SM_ELLawForm1": ROOT + "/Enemies/LawThatNeverExisted",
    "SM_ELLawForm2": ROOT + "/Enemies/LawThatNeverExisted",
    "SM_ELLawForm3": ROOT + "/Enemies/LawThatNeverExisted",
    "SM_ELLawBeacon": ROOT + "/Enemies/LawThatNeverExisted",
    # River of Captured Faces and the Heart of the Rift (2026-11-08).
    "SK_ELFaceThief": ROOT + "/Enemies/FaceThief",
    "SK_ELBridgeButcher": ROOT + "/Enemies/BridgeButcher",
    "SK_ELMaskedEel": ROOT + "/Enemies/MaskedEel",
    "SK_ELSorrowfulFerryman": ROOT + "/Enemies/SorrowfulFerryman",
    "SK_ELCollectorOfFaces": ROOT + "/Enemies/CollectorOfFaces",
    "SK_ELDuelistOfTheRedRiver": ROOT + "/Enemies/DuelistOfTheRedRiver",
    "SK_ELTollCollector": ROOT + "/Enemies/TollCollector",
    "SK_ELBorrowedExecutioner": ROOT + "/Enemies/BorrowedExecutioner",
    "SM_ELTollMask": ROOT + "/Enemies/TollCollector",
    "SM_ELOrdisRiver": ROOT + "/Enemies/OrdisRiver",
    "SM_ELRiverBeacon": ROOT + "/Enemies/OrdisRiver",
    "SM_ELRiftHeart": ROOT + "/Enemies/RiftHeart",
    "SM_ELHeartRoot": ROOT + "/Enemies/RiftHeart",
    "SM_ELHeartBeacon": ROOT + "/Enemies/RiftHeart",
    "SK_ELTalosVarlo": ROOT + "/Enemies/TalosVarlo",
    "SM_ELTalosHammer": ROOT + "/Enemies/TalosVarlo",
    "SK_ELTarvel": ROOT + "/Enemies/Tarvel",
    "SM_ELTarvelBeacon": ROOT + "/Enemies/Tarvel",
    "SK_ELAnchorAcolyte": ROOT + "/Enemies/AnchorAcolyte",
    "SK_ELHookExecutioner": ROOT + "/Enemies/HookExecutioner",
    "SM_ELHarpoonHook": ROOT + "/Enemies/HookExecutioner",
    # Amber Metropolis.
    "SK_ELAmberBruiser": ROOT + "/Enemies/AmberBruiser",
    "SK_ELVoltSpearman": ROOT + "/Enemies/VoltSpearman",
    "SK_ELSignalMoth": ROOT + "/Enemies/SignalMoth",
    "SK_ELStreetSparkHound": ROOT + "/Enemies/StreetSparkHound",
    "SK_ELTerminalWarden": ROOT + "/Enemies/TerminalWarden",
    "SM_ELTerminal": ROOT + "/Enemies/TerminalWarden",
    "SK_ELGlassLineSniper": ROOT + "/Enemies/GlassLineSniper",
    "SK_ELConductor": ROOT + "/Enemies/Conductor",
    "SM_ELTrafficCore": ROOT + "/Enemies/TrafficCore",
    "SM_ELLumarHeart": ROOT + "/Enemies/Lumar",
    "SM_ELLumarBeacon": ROOT + "/Enemies/Lumar",
    "SM_ELAmberNode": ROOT + "/Enemies/Lumar",
    # Silicon Terraces.
    "SK_ELPrismaticWalker": ROOT + "/Enemies/PrismaticWalker",
    "SK_ELTerraceNeedlecaster": ROOT + "/Enemies/TerraceNeedlecaster",
    "SK_ELMirrorSeed": ROOT + "/Enemies/MirrorSeed",
    "SK_ELSiliconLeaper": ROOT + "/Enemies/SiliconLeaper",
    "SK_ELCartographer": ROOT + "/Enemies/Cartographer",
    "SK_ELObsidianRefractor": ROOT + "/Enemies/ObsidianRefractor",
    "SK_ELArchitect": ROOT + "/Enemies/Architect",
    "SK_ELSaintParallax": ROOT + "/Enemies/SaintParallax",
    # Hero ability effects.
    "SM_ELChainZonePost": ROOT + "/Characters/Hans",
    "SM_ELCoralSnare": ROOT + "/Characters/Gwil",
}

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
asset_library = unreal.EditorAssetLibrary
material_library = unreal.MaterialEditingLibrary


def log(message):
    unreal.log("[AfterformVoxel] " + message)


def create_voxel_material():
    """Opaque matte material that takes its color from the mesh vertex colors."""
    path = MATERIAL_PATH + "/M_ELVoxel"
    if asset_library.does_asset_exist(path):
        # Keep the asset (meshes reference it) and rebuild its graph.
        material = unreal.load_asset(path)
        material_library.delete_all_material_expressions(material)
    else:
        material = asset_tools.create_asset("M_ELVoxel", MATERIAL_PATH, unreal.Material, unreal.MaterialFactoryNew())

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
        raise RuntimeError("M_ELVoxel: the vertex color is not connected to the base color")

    material.set_editor_property("used_with_skeletal_mesh", True)
    material_library.recompile_material(material)
    asset_library.save_loaded_asset(material)
    log("Material " + path)
    return material


def import_model(name, folder):
    source = os.path.join(EXPORT, name + ".glb")
    if not os.path.exists(source):
        raise RuntimeError("Missing " + source + ": run Tools/VoxToGltf.py first")

    task = unreal.AssetImportTask()
    task.set_editor_property("filename", source)
    task.set_editor_property("destination_path", folder)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", False)
    asset_tools.import_asset_tasks([task])

    # The glTF importer creates several assets (mesh, skeleton, physics asset, material) in sub folders.
    # Move them straight into the destination folder so the Content Browser stays simple.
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
        if isinstance(asset, (unreal.SkeletalMesh, unreal.StaticMesh)):
            mesh = asset
    if mesh is None:
        raise RuntimeError("Import failed for " + source)
    return mesh


def assign_material(asset, material):
    if isinstance(asset, unreal.StaticMesh):
        # Small voxel props do not need Nanite (and the shared material is not set up for it).
        nanite = asset.get_editor_property("nanite_settings")
        nanite.set_editor_property("enabled", False)
        asset.set_editor_property("nanite_settings", nanite)
        asset.set_material(0, material)
    elif isinstance(asset, unreal.SkeletalMesh):
        # Array items come back as copies: build new slot structs instead of editing them in place.
        slots = []
        for old_slot in asset.get_editor_property("materials"):
            slot = unreal.SkeletalMaterial()
            slot.set_editor_property("material_interface", material)
            slot.set_editor_property("material_slot_name", old_slot.get_editor_property("material_slot_name"))
            slots.append(slot)
        asset.set_editor_property("materials", slots)


def clean_import_folders(folder, keep):
    """Removes the importer's own materials and the now empty sub folders."""
    for path in asset_library.list_assets(folder, recursive=True, include_folder=False):
        asset = unreal.load_asset(path)
        if isinstance(asset, (unreal.MaterialInterface, unreal.Texture)) and asset != keep:
            asset_library.delete_asset(path)
    for path in asset_library.list_assets(folder, recursive=True, include_folder=True):
        if path.endswith("/") and not asset_library.list_assets(path, recursive=True, include_folder=False):
            asset_library.delete_directory(path)


def describe(asset):
    bounds = asset.get_bounds()
    log("{0}: origin {1} extent {2}".format(asset.get_name(), bounds.origin, bounds.box_extent))
    if isinstance(asset, unreal.SkeletalMesh):
        actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
        actor = actors.spawn_actor_from_class(unreal.SkeletalMeshActor, unreal.Vector(0, 0, 0))
        component = actor.skeletal_mesh_component
        component.set_skinned_asset_and_update(asset)
        for bone in ("root", "head", "hand_l", "hand_r", "foot_l", "upperarm_l"):
            log("   bone {0} at {1} rotation {2}".format(bone, component.get_socket_location(bone), component.get_socket_rotation(bone)))
        actors.destroy_actor(actor)


def main():
    material = create_voxel_material()
    # EL_IMPORT_ONLY="SK_ELGark,SM_ELTrion" imports only those models (the others stay as they are).
    only = {name.strip() for name in os.environ.get("EL_IMPORT_ONLY", "").split(",") if name.strip()}
    for name, folder in MODELS.items():
        if only and name not in only:
            continue
        asset = import_model(name, folder)
        assign_material(asset, material)
        asset_library.save_loaded_asset(asset)
        describe(asset)
    for folder in {folder for name, folder in MODELS.items() if not only or name in only}:
        clean_import_folders(folder, material)
    for path in asset_library.list_assets(ROOT, recursive=True, include_folder=False):
        asset_library.save_asset(path, only_if_is_dirty=True)
    log("Done")


main()
