#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VoxelModel.generated.h"

USTRUCT(BlueprintType)
struct VOXCRAFTER_API FVoxelLayer
{
    GENERATED_BODY()

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Voxel")
    FName Name = TEXT("Layer_1");

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Voxel")
    FName Parent = TEXT("Root");

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Voxel")
    bool bHidden = false;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Voxel")
    bool bLocked = false;

    // Pivot in grid units, in the same model space as the voxel coordinates.
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Voxel")
    FVector Pivot = FVector::ZeroVector;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Voxel")
    TMap<FIntVector, int32> Voxels;
};

UCLASS(BlueprintType)
class VOXCRAFTER_API UVoxelModel : public UDataAsset
{
    GENERATED_BODY()

public:
    UVoxelModel();

    DECLARE_MULTICAST_DELEGATE(FOnModelChanged);
    FOnModelChanged OnModelChanged;
    DECLARE_MULTICAST_DELEGATE_TwoParams(FOnCellsChanged, int32, TConstArrayView<FIntVector>);
    FOnCellsChanged OnCellsChanged;
    void NotifyCells(int32 Layer, TConstArrayView<FIntVector> Positions);
    bool BoneOrder(TArray<int32>& OutOrder) const;
    virtual void PostEditChangeProperty(FPropertyChangedEvent& Event) override;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Voxel")
    TArray<FVoxelLayer> Layers;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Voxel")
    TArray<FLinearColor> Palette;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Voxel")
    float VoxelSizeCm = 10.0f;

private:
    bool bUpdatingCells = false;
};
