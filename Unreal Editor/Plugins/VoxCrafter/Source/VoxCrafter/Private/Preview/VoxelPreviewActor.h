#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VoxelPreviewActor.generated.h"

class UDynamicMeshComponent;
class UVoxelModel;
class UMaterial;

UCLASS(Transient, NotPlaceable, NotBlueprintable)
class AVoxelPreviewActor final : public AActor
{
    GENERATED_BODY()

public:
    AVoxelPreviewActor();
    static AVoxelPreviewActor* SpawnIn(UWorld* World, UVoxelModel* Source, FVector Origin);
    bool Initialize(UVoxelModel* Source, UMaterial* Material);
    virtual void Destroyed() override;
    bool TraceGrid(FVector Origin, FVector Direction, FIntVector& Hit, FIntVector& Normal) const;
    int32 GetRebuildCount() const { return RebuildCount; }
    int32 TriangleCount() const { return Triangles; }
    int32 VisibleCount() const { return Visible; }

private:
    UPROPERTY(Transient)
    TObjectPtr<UVoxelModel> Model;

    UPROPERTY()
    TObjectPtr<UDynamicMeshComponent> Surface;

    void Refresh();
    void RefreshCells(int32 Layer, TConstArrayView<FIntVector> Cells);
    void Rebuild(const TSet<FIntVector>& Dirty);
    TMap<FIntVector, TMap<FIntVector, int32>> Chunks;
    UPROPERTY(Transient)
    TMap<FIntVector, TObjectPtr<UDynamicMeshComponent>> Parts;
    int32 RebuildCount = 0;
    bool bRootInUse = false;
    int32 Triangles = 0;
    int32 Visible = 0;
};
