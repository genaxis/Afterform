#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "VoxelModel.h"
#include "VoxelBlueprintLibrary.generated.h"

class UMaterial;
class UStaticMesh;
class USkeletalMesh;

UENUM(BlueprintType)
enum class EVoxelTool : uint8
{
    Attach,
    Erase,
    Paint,
    BoxFill,
    Eyedropper,
    Sphere,
    Cylinder,
    Line,
    FloodFill,
    Select,
    SelectBox
};

UENUM(BlueprintType)
enum class EVoxelCombine : uint8
{
    Paste, Union, Subtract, Intersect
};

UCLASS()
class VOXCRAFTER_API UVoxelBlueprintLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()

public:
    /** Extend selected exposed faces along a signed axis. Returns new cells. */
    UFUNCTION(BlueprintCallable, Category="VoxCrafter|Modeling")
    static TArray<FIntVector> ExtrudeSelection(UVoxelModel* Model, int32 LayerIndex,
        const TArray<FIntVector>& Cells, int32 Axis, int32 Distance);

    UFUNCTION(BlueprintCallable, Category="VoxCrafter|Modeling")
    static int32 SeparateSelection(UVoxelModel* Model, int32 LayerIndex,
        const TArray<FIntVector>& Cells, FName NewName);

    /** Move cells at or above the specified coordinate to a sibling layer. */
    UFUNCTION(BlueprintCallable, Category="VoxCrafter|Modeling")
    static int32 SliceLayer(UVoxelModel* Model, int32 LayerIndex, int32 Axis, int32 Coordinate, FName NewName);

    /** Scale 0 uses a linear gradient; positive scales use seeded 3D noise. */
    UFUNCTION(BlueprintCallable, Category="VoxCrafter|Modeling")
    static int32 ShadeSelection(UVoxelModel* Model, int32 LayerIndex, const TArray<FIntVector>& Cells,
        int32 Axis, int32 StartColor, int32 EndColor, int32 NoiseScale = 0, int32 Seed = 0);

    UFUNCTION(BlueprintCallable, Category="VoxCrafter|Modeling")
    static bool CopyVoxels(const UVoxelModel* Model, int32 LayerIndex, const TArray<FIntVector>& Cells);

    UFUNCTION(BlueprintPure, Category="VoxCrafter|Modeling")
    static int32 ClipboardSize();

    /** Combine the entire active layer with the translated clipboard. Returns changed count or -1. */
    UFUNCTION(BlueprintCallable, Category="VoxCrafter|Modeling")
    static int32 CombineClipboard(UVoxelModel* Model, int32 LayerIndex, FIntVector Offset, EVoxelCombine Operation);

    /** Creates a transient document. For a persistent document create a VoxelModel data asset. */
    UFUNCTION(BlueprintCallable, Category="VoxCrafter")
    static UVoxelModel* CreateModel();

    /** Saves a new editable copy. PackagePath must be an unused /Game/ package path. */
    UFUNCTION(BlueprintCallable, Category="VoxCrafter")
    static UVoxelModel* SaveModelAs(const UVoxelModel* Model, const FString& PackagePath);

    /** Replaces a document in one undo step. Returns an empty string on success or a validation error. */
    UFUNCTION(BlueprintCallable, Category="VoxCrafter|JSON")
    static FString ImportJson(UVoxelModel* Model, const FString& Json);

    /** Version 1 JSON, sorted by coordinate. Empty on invalid input. */
    UFUNCTION(BlueprintCallable, Category="VoxCrafter|JSON")
    static FString ExportJson(const UVoxelModel* Model);

    /** Returns an empty string on success or an error. FilePath is a filesystem path. */
    UFUNCTION(BlueprintCallable, Category="VoxCrafter|JSON")
    static FString ImportJsonFile(UVoxelModel* Model, const FString& FilePath);

    /** Writes UTF-8. Returns an empty string on success or an error. */
    UFUNCTION(BlueprintCallable, Category="VoxCrafter|JSON")
    static FString ExportJsonFile(const UVoxelModel* Model, const FString& FilePath, bool bOverwrite = false);

    /** Bakes a JSON file without changing the open document. PackagePath must be unused. */
    UFUNCTION(BlueprintCallable, Category="VoxCrafter|JSON")
    static UStaticMesh* BakeStaticMeshFromJsonFile(const FString& FilePath, const FString& PackagePath);

    /** Bakes the mesh and its sibling _Skeleton directly from a JSON file. */
    UFUNCTION(BlueprintCallable, Category="VoxCrafter|JSON")
    static USkeletalMesh* BakeSkeletalMeshFromJsonFile(const FString& FilePath, const FString& PackagePath);

    /** Returns the owning layer or -1. */
    UFUNCTION(BlueprintPure, Category="VoxCrafter|Voxels")
    static int32 FindVoxelLayer(const UVoxelModel* Model, FIntVector Position);

    /** Box and Line use two endpoints. Sphere and Z-cylinder start at the center; End defines radius and height.
        Mirror bits: X=1, Y=2, Z=4.
        Returns changed cells, or -1 for invalid input or more than 65536 candidate cells. */
    UFUNCTION(BlueprintCallable, Category="VoxCrafter|Voxels")
    static int32 ApplyBrush(UVoxelModel* Model, EVoxelTool Tool, int32 LayerIndex, FIntVector Start,
        FIntVector End, int32 ColorIndex, int32 MirrorMask = 0);

    /** Interpolates a drag segment for Attach, Paint or Erase. */
    UFUNCTION(BlueprintCallable, Category="VoxCrafter|Voxels")
    static int32 ApplyStroke(UVoxelModel* Model, EVoxelTool Tool, int32 LayerIndex, FIntVector Start,
        FIntVector End, int32 ColorIndex, int32 MirrorMask = 0);

    /** Square brush in the plane normal to X=0, Y=1 or Z=2. Radius 0..7, in cells. */
    UFUNCTION(BlueprintCallable, Category="VoxCrafter|Voxels")
    static int32 ApplySizedStroke(UVoxelModel* Model, EVoxelTool Tool, int32 LayerIndex, FIntVector Start,
        FIntVector End, int32 ColorIndex, int32 PlaneAxis, int32 Radius, int32 MirrorMask = 0);

    UFUNCTION(BlueprintCallable, Category="VoxCrafter")
    static UMaterial* GetOrCreateVoxelMaster();

    /** Spawns an editor-only preview. Grid cell (0,0,0) is centered at Origin, in cm. */
    UFUNCTION(BlueprintCallable, Category="VoxCrafter|Preview")
    static AActor* ShowPreview(UVoxelModel* Model, FVector Origin);

    /** Only removes previews created by VoxCrafter. */
    UFUNCTION(BlueprintCallable, Category="VoxCrafter|Preview")
    static bool HidePreview(AActor* Preview);

    /** Saves a new mesh at a package path such as /Game/VoxCrafter/SM_Crate. Never overwrites assets. */
    UFUNCTION(BlueprintCallable, Category="VoxCrafter|Baking")
    static UStaticMesh* BakeToStaticMesh(const UVoxelModel* Model, const FString& PackagePath);

    /** Saves the mesh and a sibling <PackagePath>_Skeleton. Both package names must be unused. */
    UFUNCTION(BlueprintCallable, Category="VoxCrafter|Baking")
    static USkeletalMesh* BakeToSkeletalMesh(const UVoxelModel* Model, const FString& PackagePath);

    UFUNCTION(BlueprintCallable, Category="VoxCrafter")
    static bool SetVoxelSize(UVoxelModel* Model, float SizeCm);

    UFUNCTION(BlueprintCallable, Category="VoxCrafter")
    static bool SetPaletteColor(UVoxelModel* Model, int32 Index, FLinearColor Color);

    /** Returns the new layer index or -1. Root is reserved for the skeleton. */
    UFUNCTION(BlueprintCallable, Category="VoxCrafter|Layers")
    static int32 AddLayer(UVoxelModel* Model, FName Name);

    UFUNCTION(BlueprintCallable, Category="VoxCrafter|Layers")
    static bool RenameLayer(UVoxelModel* Model, int32 LayerIndex, FName NewName);

    UFUNCTION(BlueprintCallable, Category="VoxCrafter|Layers")
    static bool RemoveLayer(UVoxelModel* Model, int32 LayerIndex);

    UFUNCTION(BlueprintCallable, Category="VoxCrafter|Layers")
    static bool SetLayerPivot(UVoxelModel* Model, int32 LayerIndex, FVector Pivot);

    /** Keeps pivots in model space. Use Root to detach. Cycles are rejected. */
    UFUNCTION(BlueprintCallable, Category="VoxCrafter|Layers")
    static bool SetLayerParent(UVoxelModel* Model, int32 LayerIndex, FName Parent);

    /** Returns -1 for an empty cell or invalid layer. */
    UFUNCTION(BlueprintPure, Category="VoxCrafter|Voxels")
    static int32 GetVoxel(const UVoxelModel* Model, int32 LayerIndex, FIntVector Position);

    /** Inserts or recolors a cell. A cell cannot belong to two bones. */
    UFUNCTION(BlueprintCallable, Category="VoxCrafter|Voxels")
    static bool SetVoxel(UVoxelModel* Model, int32 LayerIndex, FIntVector Position, int32 ColorIndex);

    UFUNCTION(BlueprintCallable, Category="VoxCrafter|Voxels")
    static bool EraseVoxel(UVoxelModel* Model, int32 LayerIndex, FIntVector Position);

    UFUNCTION(BlueprintCallable, Category="VoxCrafter|Layers")
    static bool SetLayerHidden(UVoxelModel* Model, int32 LayerIndex, bool bHidden);

    UFUNCTION(BlueprintCallable, Category="VoxCrafter|Layers")
    static bool SetLayerLocked(UVoxelModel* Model, int32 LayerIndex, bool bLocked);

    UFUNCTION(BlueprintCallable, Category="VoxCrafter|Layers")
    static int32 DuplicateLayer(UVoxelModel* Model, int32 LayerIndex, FName NewName, FIntVector Offset);

    UFUNCTION(BlueprintCallable, Category="VoxCrafter|Layers")
    static bool MergeLayers(UVoxelModel* Model, int32 Source, int32 Destination);

    UFUNCTION(BlueprintCallable, Category="VoxCrafter|Selection")
    static TArray<FIntVector> SelectRegion(const UVoxelModel* Model, int32 LayerIndex, FIntVector Start, FIntVector End);

    /** Axis -1 translates only; 0/1/2 rotate +90 degrees around X/Y/Z at Pivot. Empty on failure. */
    UFUNCTION(BlueprintCallable, Category="VoxCrafter|Selection")
    static TArray<FIntVector> TransformSelection(UVoxelModel* Model, int32 LayerIndex, const TArray<FIntVector>& Cells,
        FIntVector Offset, FIntVector Pivot, int32 Axis = -1, bool bCopy = false, int32 QuarterTurns = 1);

    UFUNCTION(BlueprintCallable, Category="VoxCrafter|Selection")
    static bool DeleteSelection(UVoxelModel* Model, int32 LayerIndex, const TArray<FIntVector>& Cells);

    UFUNCTION(BlueprintCallable, Category="VoxCrafter|Voxels")
    static int32 FloodFill(UVoxelModel* Model, int32 LayerIndex, FIntVector Seed, int32 ColorIndex);

    UFUNCTION(BlueprintCallable, Category="VoxCrafter|VOX")
    static FString ImportVoxFile(UVoxelModel* Model, const FString& FilePath);

    UFUNCTION(BlueprintCallable, Category="VoxCrafter|VOX")
    static FString ExportVoxFile(const UVoxelModel* Model, const FString& FilePath, bool bOverwrite = false);
};
