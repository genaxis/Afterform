"""Run from Unreal Editor with the Python Editor Script Plugin enabled."""

from pathlib import Path
import unreal


def bake(source, destination, skeletal=True):
    """source: JSON file on disk. destination: unused UE package, without .uasset."""
    api = unreal.VoxelBlueprintLibrary
    source = str(Path(source).resolve(strict=True))
    operation = (api.bake_skeletal_mesh_from_json_file if skeletal
                 else api.bake_static_mesh_from_json_file)
    mesh = operation(source, destination)
    if not mesh:
        raise RuntimeError(f"Bake failed for {destination}. See Unreal Output Log.")
    unreal.log(f"Saved {mesh.get_path_name()}")
    return mesh


if __name__ == "__main__":
    source = Path(__file__).with_name("DeskLamp.json")
    bake(source, "/Game/VoxCrafter/Meshes/SK_DeskLamp")
    bake(source, "/Game/VoxCrafter/Meshes/SM_DeskLamp", skeletal=False)
