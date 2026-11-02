"""
One-off fix of 2026-11-02 (run inside Unreal, editor closed):
  UnrealEditor-Cmd.exe Afterform.uproject -run=pythonscript -script="<path>/Tools/FixNoiseMips.py" -unattended -nosplash
The voxel noise mask of every surface material gets no mips and no streaming, as Tools/CreateMaterials.py now makes it,
without rebuilding the materials. Safe to run again.
"""

import unreal

texture = unreal.load_asset("/Game/Afterform/Materials/T_ELVoxelNoise")
texture.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
texture.set_editor_property("never_stream", True)
texture.set_editor_property("filter", unreal.TextureFilter.TF_NEAREST)
unreal.EditorAssetLibrary.save_loaded_asset(texture, False)
unreal.log("[AfterformMaterials] T_ELVoxelNoise: no mips, never streamed")
