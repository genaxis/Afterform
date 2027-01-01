#pragma once

#include "ThumbnailRendering/ThumbnailRenderer.h"
#include "VoxelThumbnail.generated.h"

UCLASS()
class UVoxelThumbnail final : public UThumbnailRenderer
{
    GENERATED_BODY()
public:
    virtual void GetThumbnailSize(UObject*,float Zoom,uint32& W,uint32& H) const override
    {
        W=H=FMath::Max(1,FMath::RoundToInt(256*Zoom));
    }
    virtual EThumbnailRenderFrequency GetThumbnailRenderFrequency(UObject*) const override
    {
        return EThumbnailRenderFrequency::OnPropertyChange;
    }
    virtual void Draw(UObject* Object,int32 X,int32 Y,uint32 W,uint32 H,FRenderTarget*,FCanvas* Canvas,bool) override;
};
