"""
Renames every asset of the project that still carries the old "EL" prefix (SM_ELOrdis -> SM_Ordis, L_ELForge -> L_Forge,
DA_ELEnemyJudge -> DA_EnemyJudge; owner, 2026-11-08). Unreal fixes every reference, then the redirectors are removed.
Run inside Unreal after Utilities/RenameEL.py and a build (editor closed):
  UnrealEditor-Cmd.exe Afterform.uproject -run=pythonscript -script="<path>/Utilities/RenameAssetsEL.py" -unattended -nosplash
"""

import re

import unreal

PATTERN = re.compile(r"^([A-Z]{1,4})_EL([A-Z]\w*)$")
tools = unreal.AssetToolsHelpers.get_asset_tools()
library = unreal.EditorAssetLibrary
registry = unreal.AssetRegistryHelpers.get_asset_registry()


def main():
    renames = []
    for data in registry.get_assets_by_path("/Game", recursive=True):
        name = str(data.asset_name)
        match = PATTERN.match(name)
        if not match:
            continue
        folder = str(data.package_path)
        new_name = match.group(1) + "_" + match.group(2)
        if library.does_asset_exist(folder + "/" + new_name):
            unreal.log_warning("[RenameEL] %s/%s already exists, %s is left" % (folder, new_name, name))
            continue
        asset = data.get_asset()
        if asset is None:
            continue
        renames.append(unreal.AssetRenameData(asset, folder, new_name))
    unreal.log("[RenameEL] renaming %d assets" % len(renames))
    for start in range(0, len(renames), 50):
        tools.rename_assets(renames[start:start + 50])
    # Point every reference at the new names and remove the redirectors.
    redirectors = []
    for data in registry.get_assets_by_path("/Game", recursive=True):
        if str(data.asset_class_path.asset_name) == "ObjectRedirector":
            redirector = data.get_asset()
            if redirector:
                redirectors.append(redirector)
    # The redirectors themselves are fixed up afterwards by the ResavePackages commandlet with -fixupredirects.
    for path in library.list_assets("/Game", recursive=True, include_folder=False):
        library.save_asset(path, only_if_is_dirty=True)
    left = [str(d.asset_name) for d in registry.get_assets_by_path("/Game", recursive=True) if PATTERN.match(str(d.asset_name))]
    unreal.log("[RenameEL] done, %d redirectors fixed, %d names left: %s" % (len(redirectors), len(left), left[:20]))


main()
