#pragma once

#include "CoreMinimal.h"

class UVoxelModel;
struct FMeshDescription;
struct FKAggregateGeom;

namespace VoxCrafter
{
    bool MakeStaticGeometry(const UVoxelModel& Model, FMeshDescription& Description, FKAggregateGeom& Collision);
}
