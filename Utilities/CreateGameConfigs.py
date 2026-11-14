"""
The config assets of the Data layer (owner's architecture rules of 2026-11-14: content is never written into code, every
kind of content has a config structure of its own). Run inside Unreal, editor closed:
  UnrealEditor-Cmd.exe Afterform.uproject -run=pythonscript -script="<path>/Utilities/CreateGameConfigs.py" -unattended -nosplash

Makes or completes, without rebuilding anything else:
  /Game/Afterform/Data/DA_Economy   UEconomyData_AF: what enemies and goals pay, the rarity rows of the goals (GDD 19;
                                    the document of the numbers is Afterform_GameData, sheet ECONOMY). A new asset starts
                                    with the values of the class; an asset that exists is left as the designer set it.
  /Game/Afterform/Data/Heroes/*     the look of each hero's Return Tree (UHeroData_AF::TreeLook), from TREE_LOOKS of
                                    Utilities/CreateTestContent.py.
Safe to run again. CreateTestContent.py calls create_economy() too.
"""

import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

DATA = "/Game/Afterform/Data"

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
asset_library = unreal.EditorAssetLibrary


def log(message):
    unreal.log("[AfterformConfigs] " + message)


def create_economy():
    """DA_Economy: made once with the values of UEconomyData_AF; later changes are the designer's and stay."""
    path = DATA + "/DA_Economy"
    if asset_library.does_asset_exist(path):
        log("DA_Economy exists: left as it is")
        return unreal.load_asset(path)
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", unreal.EconomyData_AF)
    asset = asset_tools.create_asset("DA_Economy", DATA, unreal.EconomyData_AF, factory)
    if asset is None:
        raise RuntimeError("Could not create " + path)
    asset_library.save_loaded_asset(asset)
    log("DA_Economy made: %d reward rows, %d portal rows" % (len(asset.get_editor_property("rewards")), len(asset.get_editor_property("portal_odds"))))
    return asset


def set_tree_looks():
    """Writes the tree looks into the hero data that exists (CreateTestContent.py does it for data it makes anew)."""
    import CreateTestContent as content
    for name in content.TREE_LOOKS:
        hero = unreal.load_asset(content.DATA_HEROES + "/DA_Hero" + name)
        if hero is None:
            raise RuntimeError("Missing hero data of " + name + ": run Utilities/CreateTestContent.py first")
        content.set_tree_look(hero, name)
        asset_library.save_loaded_asset(hero)
        look = hero.get_editor_property("tree_look")
        log("Tree of %s: %s, %s" % (name, look.get_editor_property("trunk").get_name(), look.get_editor_property("marks").get_name()))


def main():
    create_economy()
    set_tree_looks()
    log("Done")


if __name__ == "__main__":
    main()
