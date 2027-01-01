"""
Imports the pixel-art HUD textures made by Utilities/MakeUIArt.py (run inside Unreal, editor closed):
  UnrealEditor-Cmd.exe Afterform.uproject -run=pythonscript -script="<path>/Utilities/ImportUIArt.py" -unattended -nosplash

T_PixelFont goes to /Game/Afterform/UI, every T_Icon_* to /Game/Afterform/UI/Icons.
All textures are set up for crisp pixel art: nearest filtering, no mipmaps, UI compression.
Running it again re-imports over the existing assets.
"""

import os

import unreal

import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ProjectPaths  # noqa: E402
SOURCE = os.path.join(ProjectPaths.ASSETS_EXPORT, "Aseprite", "UI_HUD")
ROOT = "/Game/Afterform/UI"


def log(message):
    unreal.log("[AfterformUI] " + message)


def import_texture(file_path, destination):
    """Imports one PNG and returns the texture asset."""
    task = unreal.AssetImportTask()
    task.filename = file_path
    task.destination_path = destination
    task.replace_existing = True
    task.automated = True
    task.save = False
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    name = os.path.splitext(os.path.basename(file_path))[0]
    return unreal.load_asset(destination + "/" + name)


def make_pixel_perfect(texture):
    """Nearest filtering, no mips, uncompressed UI format: pixels stay sharp at any integer scale."""
    texture.set_editor_property("filter", unreal.TextureFilter.TF_NEAREST)
    texture.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    texture.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_PIXELS2D)
    texture.set_editor_property("srgb", True)
    texture.set_editor_property("never_stream", True)
    texture.set_editor_property("address_x", unreal.TextureAddress.TA_CLAMP)
    texture.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)


def main():
    count = 0
    for file_name in sorted(os.listdir(SOURCE)):
        # Files of the old "EL" names (T_ELIcon_*, T_ELPixelFont) still lie in the export folder as history: nothing reads
        # them, and importing them made 128 stray textures under UI (2026-11-16).
        if not file_name.lower().endswith(".png") or file_name.startswith("T_EL"):
            continue
        destination = ROOT + "/Icons" if file_name.startswith("T_Icon_") else ROOT
        texture = import_texture(os.path.join(SOURCE, file_name), destination)
        if not texture:
            unreal.log_error("[AfterformUI] failed to import " + file_name)
            continue
        make_pixel_perfect(texture)
        unreal.EditorAssetLibrary.save_loaded_asset(texture, False)
        count += 1
    log(f"imported {count} textures")


main()
