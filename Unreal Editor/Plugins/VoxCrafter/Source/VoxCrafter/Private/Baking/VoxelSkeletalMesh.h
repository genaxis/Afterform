#pragma once

class UVoxelModel;
struct FMeshDescription;
struct FReferenceSkeleton;

namespace VoxCrafter
{
    bool MakeSkeletalGeometry(const UVoxelModel& Model, FMeshDescription& Description, FReferenceSkeleton& Reference);
}
