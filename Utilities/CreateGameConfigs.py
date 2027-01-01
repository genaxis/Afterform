"""
The config assets of the Data layer (owner's architecture rules of 2026-11-14: content is never written into code, every
kind of content has a config structure of its own). Run inside Unreal, editor closed:
  UnrealEditor-Cmd.exe Afterform.uproject -run=pythonscript -script="<path>/Utilities/CreateGameConfigs.py" -unattended -nosplash

Makes or completes, without rebuilding anything else:
  /Game/Afterform/Data/DA_Economy   UEconomyData_AF: what enemies and goals pay, the rarity rows of the goals (GDD 19;
                                    the document of the numbers is Afterform_GameData, sheet ECONOMY). A new asset starts
                                    with the values of the class; an asset that exists is left as the designer set it.
  /Game/Afterform/Data/DA_Artifacts UArtifactData_AF: the cards, prices and effect numbers of the artifacts (GDD 16).
  /Game/Afterform/Data/DA_Dimensions UDimensionData_AF: the dimensions (number, name, map, world), the names of the
                                    worlds, the types of portals (name, effect line, risk, reward, Instability, weight
                                    of the draw, what the type changes in its dimension).
  /Game/Afterform/Data/DA_Route     URouteData_AF: Transition Tempo and Route Instability (GDD 9.7-9.9).
  /Game/Afterform/Data/DA_Achievements UAchievementData_AF: the profile achievement definitions.
  /Game/Afterform/Data/DA_Statuses UStatusData_AF: HUD status icons, colors and tooltip text (GDD 21.6).
  /Game/Afterform/Data/Heroes/*   the look of each hero's Return Tree (UHeroData_AF::TreeLook), from TREE_LOOKS of
                                    Utilities/CreateTestContent.py, and the hero's own look of the HUD
                                    (UHeroData_AF::HudTheme), from HUD_THEMES, plus any health emblems still at their defaults.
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


def create_config(name, data_class):
    """A config asset made once with the values of its class; later changes are the designer's and stay."""
    path = DATA + "/" + name
    if asset_library.does_asset_exist(path):
        log(name + " exists: left as it is")
        return unreal.load_asset(path)
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", data_class)
    asset = asset_tools.create_asset(name, DATA, data_class, factory)
    if asset is None:
        raise RuntimeError("Could not create " + path)
    asset_library.save_loaded_asset(asset)
    log(name + " made")
    return asset


def create_artifacts():
    """DA_Artifacts: the cards, prices and effect numbers of the artifacts (UArtifactData_AF)."""
    return create_config("DA_Artifacts", unreal.ArtifactData_AF)


def create_dimensions():
    """DA_Dimensions: the dimensions, the worlds and the types of portals (UDimensionData_AF)."""
    return create_config("DA_Dimensions", unreal.DimensionData_AF)


def create_route():
    """DA_Route: Transition Tempo and Route Instability (URouteData_AF)."""
    return create_config("DA_Route", unreal.RouteData_AF)


def create_achievements():
    """DA_Achievements: the existing profile achievement definitions (UAchievementData_AF)."""
    return create_config("DA_Achievements", unreal.AchievementData_AF)


def create_statuses():
    """DA_Statuses: HUD status icons, colors and tooltips (UStatusData_AF)."""
    return create_config("DA_Statuses", unreal.StatusData_AF)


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


def set_hud_themes():
    """Writes the HUD themes into the hero data that exists (CreateTestContent.py does it for data it makes anew)."""
    import CreateTestContent as content
    for name in content.HUD_THEMES:
        hero = unreal.load_asset(content.DATA_HEROES + "/DA_Hero" + name)
        if hero is None:
            raise RuntimeError("Missing hero data of " + name + ": run Utilities/CreateTestContent.py first")
        content.set_hud_theme(hero, name)
        asset_library.save_loaded_asset(hero)
        log("HUD theme of %s: %s" % (name, hero.get_editor_property("hud_theme").get_editor_property("rim")))


def seed_health_emblems():
    """Fills the health emblem on existing hero assets that still have its class defaults."""
    import CreateTestContent as content

    defaults = unreal.get_default_object(unreal.HeroData_AF).get_editor_property("health_emblem").export_text()
    for name in content.HEALTH_EMBLEMS:
        path = content.DATA_HEROES + "/DA_Hero" + name
        hero = unreal.load_asset(path)
        if hero is None:
            raise RuntimeError("Missing hero data at " + path)
        emblem = hero.get_editor_property("health_emblem")
        if emblem.export_text() != defaults:
            continue
        content.set_health_emblem(hero, name)
        if not asset_library.save_loaded_asset(hero):
            raise RuntimeError("Could not save health emblem at " + path)
        log("Health emblem seeded for " + name)


def main():
    create_economy()
    create_artifacts()
    create_dimensions()
    create_achievements()
    create_route()
    create_statuses()
    set_tree_looks()
    set_hud_themes()
    seed_health_emblems()
    log("Done")


if __name__ == "__main__":
    main()
