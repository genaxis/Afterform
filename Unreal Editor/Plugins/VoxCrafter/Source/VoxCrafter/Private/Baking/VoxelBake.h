#pragma once

#include "CoreMinimal.h"

class UVoxelModel;
class FStaticMeshAttributes;
struct FMeshDescription;

namespace VoxCrafter
{
    inline const FName SlotName(TEXT("VoxelMaster"));
    bool CanCreatePackage(const FString& Path);

    // Providing VertexLayers keeps the layer interfaces closed and the vertices independent.
    bool MakeGeometry(const UVoxelModel& Model, FMeshDescription& Description,
        FStaticMeshAttributes& Attributes, TSet<FIntVector>& Occupied, TArray<int32>* VertexLayers);
}
