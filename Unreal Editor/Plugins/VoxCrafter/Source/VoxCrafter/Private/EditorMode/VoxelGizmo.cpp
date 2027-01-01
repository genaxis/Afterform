#include "EditorMode/VoxCrafterMode.h"
#include "PrimitiveDrawingUtils.h"
#include "PrimitiveDrawInterface.h"

#define LOCTEXT_NAMESPACE "VoxCrafterGizmo"

namespace
{
    const FVector Axes[] = { FVector::XAxisVector, FVector::YAxisVector, FVector::ZAxisVector };
    const FLinearColor Tints[] = { {1,.09f,.04f}, {.15f,1,.1f}, {.05f,.38f,1} };

    // Closest point of the infinite axis to a normalized mouse ray, relative to the pivot.
    bool AxisParameter(FVector O, FVector D, int32 A, double& T)
    {
        const double Den = 1-D[A]*D[A];
        if (Den < .015) return false;
        const double Distance = (O[A]*D[A] - (O|D))/Den;
        T = O[A]+Distance*D[A];
        return Distance >= 0;
    }

    bool RingPoint(FVector O, FVector D, int32 A, FVector& P)
    {
        if (FMath::Abs(D[A]) < .08) return false;
        const double T = -O[A]/D[A];
        P = O + T*D;
        return T>=0 && !P.IsNearlyZero();
    }
}

void UVoxCrafterMode::SetGizmo(int32 NewMode)
{
    EndStroke();
    CancelDrag();
    Anchor.Reset();
    Hover.Reset();
    Gizmo = Selection.IsEmpty() || Gizmo==NewMode ? 0 : NewMode;
    Status = Selection.IsEmpty() ? LOCTEXT("Select","Select cells first (0, B or Ctrl+A).")
        : Gizmo==1 ? LOCTEXT("Move","Drag an axis to move. Esc cancels.")
        : Gizmo==2 ? LOCTEXT("Rotate","Drag a ring to rotate in 90° steps. Esc cancels.")
        : LOCTEXT("Off","Transform handles off.");
    RefreshView();
}

double UVoxCrafterMode::GizmoSize() const
{
    const auto Client = ViewClient.Pin();
    if (!Client || !Client->Viewport || Client->Viewport->GetSizeXY().X<=0) return 2*Model->VoxelSizeCm;
    if (Client->IsOrtho()) return 86*Client->GetOrthoUnitsPerPixel(Client->Viewport);
    const double Depth = FVector::Dist(Client->GetViewLocation(),FVector(Selection[0])*Model->VoxelSizeCm);
    return 172*Depth*FMath::Tan(FMath::DegreesToRadians(Client->ViewFOV*.5)) /
        FMath::Max(1,Client->Viewport->GetSizeXY().X);
}

bool UVoxCrafterMode::BeginDrag(FVector Origin, FVector Direction)
{
    if (!Gizmo || Selection.IsEmpty() || !HasLayer() || Model->Layers[Layer].bLocked) return false;
    const FVector O = Origin-FVector(Selection[0])*Model->VoxelSizeCm;
    const FVector D = Direction.GetSafeNormal();
    const double Length = GizmoSize();
    double Best = Length*.115;
    for (int32 A=0; A<3; ++A)
    {
        if (Gizmo==1)
        {
            double T;
            if (!AxisParameter(O,D,A,T) || T<Length*.13 || T>Length*1.1) continue;
            const double Gap = FVector::CrossProduct(Axes[A]*T-O,D).Size();
            if (Gap>=Best) continue;
            DragStart = T;
            Best = Gap;
        }
        else
        {
            FVector P;
            if (!RingPoint(O,D,A,P)) continue;
            const double Gap = FMath::Abs(P.Size()-Length);
            if (Gap>=Best) continue;
            DragVector = P.GetSafeNormal();
            Best = Gap;
        }
        DragAxis = A;
    }
    return DragAxis!=INDEX_NONE;
}

void UVoxCrafterMode::UpdateDrag(FVector Origin, FVector Direction)
{
    if (DragAxis==INDEX_NONE || Selection.IsEmpty()) return;
    const FVector O = Origin-FVector(Selection[0])*Model->VoxelSizeCm;
    const FVector D = Direction.GetSafeNormal();
    if (Gizmo==1)
    {
        double T;
        if (!AxisParameter(O,D,DragAxis,T)) return;
        DragSteps = FMath::RoundToInt(FMath::Clamp((T-DragStart)/Model->VoxelSizeCm,-4194304.,4194304.));
        Status = FText::Format(LOCTEXT("Cells","Move: {0} cells"),DragSteps);
    }
    else
    {
        FVector P;
        if (!RingPoint(O,D,DragAxis,P)) return;
        const double Angle = FMath::Atan2(FVector::CrossProduct(DragVector,P)[DragAxis],DragVector|P);
        DragSteps = FMath::RoundToInt(Angle*2/UE_DOUBLE_PI);
        Status = FText::Format(LOCTEXT("Degrees","Rotate: {0}°"),DragSteps*90);
    }
    RefreshView();
}

void UVoxCrafterMode::FinishDrag()
{
    const int32 Axis = DragAxis, Steps = DragSteps;
    CancelDrag();
    if (Axis==INDEX_NONE || Steps==0) return;
    FIntVector Delta = FIntVector::ZeroValue;
    if (Gizmo==1) Delta[Axis]=Steps;
    Transform(Delta,Gizmo==1 ? -1 : Axis,false,Steps);
}

void UVoxCrafterMode::CancelDrag()
{
    DragAxis = INDEX_NONE;
    DragSteps = 0;
    RefreshView();
}

void UVoxCrafterMode::DrawGizmo(FPrimitiveDrawInterface* PDI) const
{
    const double Size = Model->VoxelSizeCm;
    const FVector Pivot = FVector(Selection[0])*Size;
    const double L = GizmoSize();
    const FVector Delta = DragAxis!=INDEX_NONE && Gizmo==1 ? Axes[DragAxis]*(DragSteps*Size) : FVector::ZeroVector;
    const FVector Center = Pivot+Delta;
    for (int32 A=0; A<3; ++A)
    {
        const FLinearColor Tint = A==DragAxis ? FLinearColor::Yellow : Tints[A];
        if (Gizmo==1)
        {
            PDI->DrawLine(Center,Center+Axes[A]*L,Tint,SDPG_Foreground,3,0,true);
            PDI->DrawPoint(Center+Axes[A]*L,Tint,12,SDPG_Foreground);
        }
        else
        {
            auto At = [&](double T){ return Pivot+L*(Axes[(A+1)%3]*FMath::Cos(T)+Axes[(A+2)%3]*FMath::Sin(T)); };
            for (int32 I=0; I<64; ++I)
                PDI->DrawLine(At(I*UE_DOUBLE_PI/32),At((I+1)*UE_DOUBLE_PI/32),Tint,SDPG_Foreground,2,0,true);
        }
    }
    if (DragAxis==INDEX_NONE || !DragSteps) return;
    const FQuat Rotation(Axes[DragAxis],Gizmo==2 ? DragSteps*UE_DOUBLE_PI/2 : 0.);
    FBox Box(ForceInit);
    for (const auto P : Selection)
    {
        const FVector C = Center+Rotation.RotateVector(FVector(P)*Size-Pivot);
        if (Selection.Num()>1024) Box+=C;
        else DrawWireBox(PDI,FBox::BuildAABB(C,FVector(Size*.5)),FLinearColor::Yellow,SDPG_Foreground,1,0,true);
    }
    if (Box.IsValid) DrawWireBox(PDI,Box.ExpandBy(Size*.5),FLinearColor::Yellow,SDPG_Foreground,2,0,true);
}
#undef LOCTEXT_NAMESPACE
