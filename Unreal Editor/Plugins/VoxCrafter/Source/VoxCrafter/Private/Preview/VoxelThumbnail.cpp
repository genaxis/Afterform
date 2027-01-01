#include "Preview/VoxelThumbnail.h"
#include "VoxelModel.h"
#include "CanvasItem.h"
#include "CanvasTypes.h"
#include "GlobalRenderResources.h"

void UVoxelThumbnail::Draw(UObject* Object,int32 X,int32 Y,uint32 W,uint32 H,FRenderTarget*,FCanvas* Canvas,bool)
{
    const auto* Model = Cast<UVoxelModel>(Object);
    if (!Canvas || !Model || !W || !H) return;
    FCanvasTileItem Background(FVector2D(X,Y),FVector2D(W,H),FLinearColor(.012f,.026f,.047f));
    Canvas->DrawItem(Background);

    // Collapse very large models to a thumbnail-sized grid before drawing in depth order.
    FBox Bounds(ForceInit);
    for (const auto& Layer : Model->Layers)
        if (!Layer.bHidden) for (const auto& Pair : Layer.Voxels) Bounds += FVector(Pair.Key);
    struct FBlock { FVector2D Pos; double Depth; FLinearColor Color; };
    TMap<FIntPoint,FBlock> Visible;
    const double Step = Bounds.IsValid ? FMath::Max(1.,Bounds.GetSize().GetMax()/96.) : 1.;
    for (const auto& Layer : Model->Layers)
    {
        if (Layer.bHidden) continue;
        for (const auto& Pair : Layer.Voxels)
        {
            if (!Model->Palette.IsValidIndex(Pair.Value)) continue;
            const FVector Local = (FVector(Pair.Key)-Bounds.Min)/Step;
            const int32 A=FMath::RoundToInt(Local.X), B=FMath::RoundToInt(Local.Y), C=FMath::RoundToInt(Local.Z);
            const FIntPoint Key(A-B,A+B-2*C);
            const double Depth=-(Local.X+Local.Y+Local.Z);
            const FBlock* Old=Visible.Find(Key);
            if (!Old || Depth<Old->Depth)
                Visible.Add(Key,FBlock{FVector2D(Key.X,Key.Y*.5),Depth,Model->Palette[Pair.Value]});
        }
    }
    TArray<FBlock> Blocks;
    Visible.GenerateValueArray(Blocks);
    if (Blocks.IsEmpty()) Blocks.Add(FBlock{FVector2D::ZeroVector,0,FLinearColor(.08f,.52f,.95f)});
    Blocks.Sort([](const FBlock& A,const FBlock& B){return A.Depth>B.Depth;});
    FBox2D Rect(ForceInit);
    for (const auto& Block : Blocks) Rect+=Block.Pos;
    const double S=.88*FMath::Min(W/(Rect.GetSize().X+2),H/(Rect.GetSize().Y+2));
    const FVector2D Center(X+W*.5,Y+H*.5);
    TArray<FCanvasUVTri> Tris;
    auto Face = [&](FVector2D A,FVector2D B,FVector2D C,FVector2D D,FLinearColor Color)
    {
        Color.A=1;
        FCanvasUVTri T{};
        T.V0_Color=T.V1_Color=T.V2_Color=Color;
        T.V0_Pos=A; T.V1_Pos=B; T.V2_Pos=C;
        Tris.Add(T);
        T.V1_Pos=C; T.V2_Pos=D;
        Tris.Add(T);
    };
    for (const auto& Block : Blocks)
    {
        const FVector2D P=Center+(Block.Pos-Rect.GetCenter())*S;
        const FVector2D L(-S,-S*.5),R(S,-S*.5),Down(0,S);
        const FLinearColor Color = Block.Color+FLinearColor(.009f,.009f,.009f,0);
        Face(P+L,P-Down,P+R,P,Color);
        Face(P+L,P,P+Down,P+L+Down,Color*.66f);
        Face(P,P+R,P+R+Down,P+Down,Color*.37f);
        if (Tris.Num()>=3072)
        {
            FCanvasTriangleItem Batch(Tris,GWhiteTexture);
            Canvas->DrawItem(Batch);
            Tris.Reset();
        }
    }
    if (!Tris.IsEmpty())
    {
        FCanvasTriangleItem Batch(Tris,GWhiteTexture);
        Canvas->DrawItem(Batch);
    }
}
