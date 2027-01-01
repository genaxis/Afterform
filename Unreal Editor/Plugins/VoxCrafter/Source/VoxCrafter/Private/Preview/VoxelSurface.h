#pragma once

#include "DynamicMesh/DynamicMesh3.h"

class UVoxelModel;

namespace VoxCrafter
{
    struct FSurfaceFace
    {
        FIntVector Cell;
        FVector3d Points[4];
        FVector3d Normal;
        FVector4f Color;
        int32 LayerIndex;
        inline static const FVector2f UVs[4] = {{0,0}, {1,0}, {1,1}, {0,1}};
    };

    bool VisitFaces(const UVoxelModel& Model, TSet<FIntVector>& Occupied,
        TFunctionRef<void(const FSurfaceFace&)> Visit, bool bSeparateLayers = false);

    // Triangle group IDs correspond to the source layer indices.
    bool BuildSurface(const UVoxelModel& Model, UE::Geometry::FDynamicMesh3& OutMesh);
    using FChunkCells = TMap<FIntVector, int32>;
    constexpr int32 ChunkSide = 16;
    FIntVector ChunkKey(FIntVector Cell);
    void AppendChunk(const UVoxelModel& Model, const FChunkCells& Cells,
        TFunctionRef<bool(FIntVector)> IsFilled, UE::Geometry::FDynamicMesh3& Mesh);
}
