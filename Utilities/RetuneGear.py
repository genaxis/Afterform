"""
Puts the heroes' gear settings of Utilities/CreateTestContent.py (the weapon(...) lines of create_hans .. create_frida) into the
hero data that already exists, without rebuilding anything else: the baked clips, the maps and the blueprints stay.
For tuning how gear sits in the hands; look at the result with the test Shots.Gear. Editor closed:
  UnrealEditor-Cmd.exe Afterform.uproject -run=pythonscript -script="<path>/Utilities/RetuneGear.py" -unattended -nosplash
"""

import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import CreateTestContent as content  # noqa: E402


def existing(name, folder, data_class):
    asset = unreal.load_asset(folder + "/" + name)
    if asset is None:
        raise RuntimeError("Missing " + folder + "/" + name + ": run Utilities/CreateTestContent.py first")
    return asset


def main():
    content.make_data_asset = existing
    content.make_node_set = lambda name, tag: None
    for make in (content.create_hans, content.create_gwil, content.create_gark, content.create_lancer, content.create_nemo, content.create_rice,
                 content.create_spite, content.create_umas, content.create_callisto, content.create_zart, content.create_okin, content.create_frida):
        make()
    # The hero data was written anew, so its texts lost their localization keys: give them back (as CreateTestContent.py does),
    # or the hero cards stay English in the Russian game.
    unreal.SystemLibrary.execute_console_command(None, "Afterform.Loc.KeyAssetTexts")
    unreal.log("[AfterformGear] Done")


if __name__ == "__main__":
    main()
