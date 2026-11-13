"""
Gives the texts of /Game/Afterform assets localization keys, so Utilities/Localize.ps1 can gather and translate them (LOC-02).
Run with UnrealEditor-Cmd.exe Afterform.uproject -run=pythonscript -script=Utilities/KeyAssetTexts.py (Localize.ps1 does it);
CreateTestContent.py calls the same command at its end. The work is done by the C++ command Afterform.Loc.KeyAssetTexts.
"""

import unreal

unreal.SystemLibrary.execute_console_command(None, "Afterform.Loc.KeyAssetTexts")
