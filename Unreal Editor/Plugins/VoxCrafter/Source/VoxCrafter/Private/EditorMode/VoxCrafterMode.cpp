#include "EditorMode/VoxCrafterMode.h"
#include "Preview/VoxelPreviewActor.h"
#include "Editor.h"
#include "EditorViewportClient.h"
#include "PrimitiveDrawingUtils.h"
#include "PrimitiveDrawInterface.h"
#include "SceneManagement.h"
#include "Styling/AppStyle.h"
#include "Toolkits/BaseToolkit.h"

#define LOCTEXT_NAMESPACE "VoxCrafterMode"

static bool TwoClicks(EVoxelTool Tool)
{
    return Tool == EVoxelTool::BoxFill || Tool == EVoxelTool::Sphere || Tool == EVoxelTool::Cylinder ||
        Tool == EVoxelTool::Line || Tool == EVoxelTool::SelectBox;
}

void UVoxCrafterMode::RefreshView()
{
    if (auto Client = ViewClient.Pin()) Client->Invalidate(false, false);
}

void UVoxCrafterMode::OnCells(int32 LayerIndex, TConstArrayView<FIntVector> Positions)
{
    bModified = true;
    if (Layer == LayerIndex && HasLayer())
        Selection.RemoveAll([&](FIntVector P) { return !Model->Layers[Layer].Voxels.Contains(P); });
    RefreshView();
}

void UVoxCrafterMode::SelectAll()
{
    if (!HasLayer() || Model->Layers[Layer].bHidden) return;
    SelectTool(EVoxelTool::Select);
    Model->Layers[Layer].Voxels.GenerateKeyArray(Selection);
    RefreshView();
}

void UVoxCrafterMode::Transform(FIntVector Delta, int32 Axis, bool bCopy, int32 Turns)
{
    if (Selection.IsEmpty()) { Status = LOCTEXT("EmptySelection","Select voxels first."); return; }
    const auto Cells = Selection;
    auto Moved = UVoxelBlueprintLibrary::TransformSelection(Model,Layer,Cells,Delta,Cells[0],Axis,bCopy,Turns);
    if (Moved.IsEmpty()) Status = LOCTEXT("Conflict","Locked, occupied or outside grid. Check XYZ offset.");
    else
    {
        Selection = MoveTemp(Moved);
        Status = LOCTEXT("Moved","Selection transformed.");
    }
    RefreshView();
}

void UVoxCrafterMode::CopyCells()
{
    Status=UVoxelBlueprintLibrary::CopyVoxels(Document(),Layer,Selection)
        ? FText::Format(LOCTEXT("Copied","Copied {0} cells to VoxCrafter."),UVoxelBlueprintLibrary::ClipboardSize())
        : LOCTEXT("NothingCopied","Select visible cells to copy.");
}

void UVoxCrafterMode::Combine(EVoxelCombine Operation)
{
    const int32 Count=UVoxelBlueprintLibrary::CombineClipboard(Document(),Layer,ClipboardOffset,Operation);
    Status=Count<0 ? LOCTEXT("CombineFailed","Check clipboard, layer lock and destination. Adjust Modeling offset.")
        : FText::Format(LOCTEXT("Combined","Changed cells: {0}"),Count);
}

void UVoxCrafterMode::DeleteSelected()
{
    const auto Cells = Selection;
    if (UVoxelBlueprintLibrary::DeleteSelection(Model,Layer,Cells)) Selection.Reset();
    RefreshView();
}

void UVoxCrafterMode::Duplicate()
{
    if (!HasLayer()) return;
    int32 I = Model->Layers.Num();
    FName Name;
    do { Name = FName(*FString::Printf(TEXT("Copy_%d"),++I)); }
    while (Model->Layers.ContainsByPredicate([Name](const auto& L){ return L.Name == Name; }));
    const int32 Index = UVoxelBlueprintLibrary::DuplicateLayer(Model,Layer,Name,Offset);
    if (Index != INDEX_NONE) SelectLayer(Index);
    else Status = LOCTEXT("CopyOverlap","Layer overlaps. Increase the XYZ offset.");
}

void UVoxCrafterMode::Merge(int32 Target)
{
    const int32 Source = Layer;
    if (UVoxelBlueprintLibrary::MergeLayers(Model,Source,Target)) SelectLayer(Target - (Target > Source));
    else Status = LOCTEXT("NoMerge","Unlock and show both layers first.");
}

void UVoxCrafterMode::Exit()
{
    EndStroke();
    if (Document())
    {
        Model->OnModelChanged.RemoveAll(this);
        Model->OnCellsChanged.RemoveAll(this);
    }
    UVoxelBlueprintLibrary::HidePreview(Preview.Get());
    Preview.Reset();
    Hover.Reset();
    Anchor.Reset();
    Model = nullptr;
    Selection.Reset();
}

void UVoxCrafterMode::SetDocument(UVoxelModel* Source)
{
    EndStroke();
    if (!IsValid(Source) || Source->Layers.IsEmpty() || Source->Palette.Num() != 256) return;
    Exit();
    Model = Source;
    bModified = false;
    Layer = Color = PlaneZ = 0;
    Model->OnModelChanged.AddUObject(this, &UVoxCrafterMode::OnChanged);
    Model->OnCellsChanged.AddUObject(this, &UVoxCrafterMode::OnCells);
    Preview = AVoxelPreviewActor::SpawnIn(PreviewWorld.Get(), Model, FVector::ZeroVector);
    StructureChanged.Broadcast();
    SelectTool(EVoxelTool::Attach);
    if (!Preview.IsValid()) Status = LOCTEXT("NoPreview", "Preview unavailable. Check M_VoxelMaster.");
}

void UVoxCrafterMode::OnChanged()
{
    CancelDrag();
    Selection.Reset();
    RefreshView();
    bModified = true;
    Layer = FMath::Clamp(Layer, 0, FMath::Max(0, Model->Layers.Num() - 1));
    StructureChanged.Broadcast();
    Hover.Reset();
    Anchor.Reset();
}

void UVoxCrafterMode::SelectTool(EVoxelTool NewTool)
{
    EndStroke();
    CancelDrag();
    Gizmo = 0;
    Tool = NewTool;
    Hover.Reset();
    Anchor.Reset();
    Status = Tool == EVoxelTool::Select ? LOCTEXT("Toggle","Click to toggle cells. First cell is the rotation pivot.")
        : Tool == EVoxelTool::FloodFill ? LOCTEXT("Flood","Click a color to fill connected cells in this layer.")
        : Tool == EVoxelTool::Sphere || Tool == EVoxelTool::Cylinder ? LOCTEXT("Center","Click center, then radius. Grid Z sets cylinder height.")
        : TwoClicks(Tool) ? LOCTEXT("First", "Click the first corner. Esc cancels.")
        : LOCTEXT("Hint", "Click or drag to edit. Alt + mouse navigates.");
    RefreshView();
}

void UVoxCrafterMode::SelectLayer(int32 Index)
{
    if (Document() && Model->Layers.IsValidIndex(Index))
    {
        Layer = Index;
        Selection.Reset();
        SelectTool(Tool);
    }
}

FText UVoxCrafterMode::Stats() const
{
    const auto* Actor = Cast<AVoxelPreviewActor>(Preview.Get());
    if (!Actor || !Document()) return FText::GetEmpty();
    return FText::Format(LOCTEXT("Stats","{0} visible voxels     {1} triangles     {2} bones     {3} selected"),
        Actor->VisibleCount(), Actor->TriangleCount(), Model->Layers.Num()+1, Selection.Num());
}

int32 UVoxCrafterMode::GridAxis() const
{
    if (auto Client = ViewClient.Pin())
    {
        if (Client->GetViewportType()==LVT_OrthoFront) return 0;
        if (Client->GetViewportType()==LVT_OrthoLeft) return 1;
    }
    return 2;
}

void UVoxCrafterMode::Projection(ELevelViewportType Type)
{
    if (auto Client = ViewClient.Pin())
    {
        EndStroke();
        CancelDrag();
        Anchor.Reset();
        Client->SetViewportType(Type);
        Client->SetViewMode(VMI_Lit);
        Client->EngineShowFlags.SetGrid(false);
        Client->EngineShowFlags.SetTemporalAA(false);
        Client->EngineShowFlags.SetMotionBlur(false);
        Client->EngineShowFlags.SetDynamicShadows(false);
        Client->EngineShowFlags.SetEyeAdaptation(false);
        Client->EngineShowFlags.SetScreenSpaceReflections(false);
        Focus();
    }
}

void UVoxCrafterMode::Focus()
{
    auto Client = ViewClient.Pin();
    if (!Client || !Preview.IsValid()) return;
    FBox Bounds = Preview->GetComponentsBoundingBox(true);
    const bool bEmpty = !Model->Layers.ContainsByPredicate([](const FVoxelLayer& L)
    {
        return !L.bHidden && !L.Voxels.IsEmpty();
    });
    if (bEmpty || !Bounds.IsValid || Bounds.GetExtent().IsNearlyZero())
    {
        FVector Center = FVector::ZeroVector;
        Center[GridAxis()] = PlaneZ * Model->VoxelSizeCm;
        Bounds = FBox::BuildAABB(Center, FVector(Model->VoxelSizeCm * 6));
    }
    Client->SetLookAtLocation(Bounds.GetCenter());
    Hover.Reset();
    if (Client->IsOrtho())
    {
        Client->FocusViewportOnBox(Bounds.ExpandBy(Model->VoxelSizeCm),true);
        return;
    }
    Client->SetViewLocation(Bounds.GetCenter() - Client->GetViewRotation().Vector() *
        (Bounds.GetExtent().Size() + Model->VoxelSizeCm) * 2.2);
    Client->Invalidate();
}

TOptional<FIntVector> UVoxCrafterMode::Pick(FVector Origin, FVector Direction, FIntVector* Face) const
{
    if (!HasLayer() || !Preview.IsValid() || Direction.IsNearlyZero() || Model->VoxelSizeCm <= 0) return {};
    Origin = (Origin - Preview->GetActorLocation()) / Model->VoxelSizeCm;
    const bool bAdd = Tool == EVoxelTool::Attach || (TwoClicks(Tool) && Tool != EVoxelTool::SelectBox);
    FIntVector Target, Normal;
    if (CastChecked<AVoxelPreviewActor>(Preview.Get())->TraceGrid(Origin, Direction, Target, Normal))
    {
        if (Face) *Face = Normal;
        if (bAdd)
        {
            for (int32 Axis = 0; Axis < 3; ++Axis)
            {
                if (FMath::Abs(int64(Target[Axis])) > (1 << 22)) return {};
            }
            Target += Normal;
        }
        return Target;
    }
    const int32 Axis = GridAxis();
    if ((!bAdd && Tool != EVoxelTool::SelectBox) || FMath::Abs(Direction[Axis]) < 1.e-9) return {};
    if (Face) { *Face = FIntVector::ZeroValue; (*Face)[Axis] = 1; }
    const double Distance = (PlaneZ - Origin[Axis]) / Direction[Axis];
    const FVector P = Origin + Distance * Direction;
    if (Distance < 0 || P.ContainsNaN() || P.GetAbsMax() > (1 << 22)) return {};
    return FIntVector(FMath::RoundToInt(P.X), FMath::RoundToInt(P.Y), FMath::RoundToInt(P.Z));
}

bool UVoxCrafterMode::BeginStroke(FVector Origin, FVector Direction)
{
    EndStroke();
    if (Tool > EVoxelTool::Paint || !HasLayer() || Model->Layers[Layer].bLocked || Model->Layers[Layer].bHidden) return false;
    FIntVector Normal;
    Hover = Pick(Origin, Direction, &Normal);
    if (!Hover.IsSet()) return false;
    PlaneAxis = Normal.X ? 0 : Normal.Y ? 1 : 2;
    HoverAxis = PlaneAxis;
    Previous = *Hover;
    Stroke = MakeUnique<FScopedTransaction>(LOCTEXT("Stroke","Voxel brush stroke"));
    StrokeCount = UVoxelBlueprintLibrary::ApplySizedStroke(Model, Tool, Layer, Previous, Previous, Color, PlaneAxis, BrushRadius, Mirrors);
    return true;
}

void UVoxCrafterMode::ContinueStroke(FVector Origin, FVector Direction)
{
    if (!Stroke || !HasLayer() || !Preview.IsValid() || FMath::Abs(Direction[PlaneAxis]) < 1.e-9) return;
    Origin = (Origin - Preview->GetActorLocation()) / Model->VoxelSizeCm;
    const double Distance = (Previous[PlaneAxis] - Origin[PlaneAxis]) / Direction[PlaneAxis];
    const FVector P = Origin + Distance * Direction;
    if (Distance < 0 || P.ContainsNaN() || P.GetAbsMax() > (1 << 22)) return;
    const FIntVector Target(FMath::RoundToInt(P.X),FMath::RoundToInt(P.Y),FMath::RoundToInt(P.Z));
    if (Target == Previous) return;
    const int32 Count = UVoxelBlueprintLibrary::ApplySizedStroke(Model, Tool, Layer, Previous, Target, Color, PlaneAxis, BrushRadius, Mirrors);
    if (Count < 0) return;
    StrokeCount += Count;
    Previous = Target;
    Hover = Target;
}

void UVoxCrafterMode::EndStroke()
{
    if (!Stroke) return;
    if (StrokeCount <= 0) Stroke->Cancel();
    Stroke.Reset();
    Status = StrokeCount > 0 ? FText::Format(LOCTEXT("Count", "Changed cells: {0}"), StrokeCount)
        : LOCTEXT("Blocked", "No change. Check the active layer and color.");
}

void UVoxCrafterMode::ApplyRay(FVector Origin, FVector Direction)
{
    Hover = Pick(Origin, Direction);
    if (!Hover.IsSet()) return;
    const FIntVector Target = Hover.GetValue();
    using FAPI = UVoxelBlueprintLibrary;
    if (Tool == EVoxelTool::Eyedropper)
    {
        const int32 OwnerLayer = FAPI::FindVoxelLayer(Model, Target);
        const int32 Sample = FAPI::GetVoxel(Model, OwnerLayer, Target);
        if (Sample != INDEX_NONE)
        {
            Color = Sample;
            Status = FText::Format(LOCTEXT("Sample", "Sampled color {0}."), Color);
        }
        return;
    }
    if (Tool == EVoxelTool::Select)
    {
        if (FAPI::GetVoxel(Model,Layer,Target) != INDEX_NONE && !Selection.Remove(Target)) Selection.Add(Target);
        RefreshView();
        return;
    }
    if (TwoClicks(Tool) && !Anchor.IsSet())
    {
        Anchor = Target;
        Status = Tool==EVoxelTool::Sphere || Tool==EVoxelTool::Cylinder
            ? LOCTEXT("Radius","Click the radius. Grid Z changes the end height.")
            : LOCTEXT("Last", "Click the opposite corner. Change Grid Z for height.");
        return;
    }
    const FIntVector Start = Anchor.Get(Target);
    Anchor.Reset();
    if (Tool == EVoxelTool::SelectBox)
    {
        Selection = FAPI::SelectRegion(Model,Layer,Start,Target);
        Selection.Sort([&](const FIntVector& A, const FIntVector& B)
        {
            return (FVector(A)-FVector(Start)).SizeSquared() < (FVector(B)-FVector(Start)).SizeSquared();
        });
        Status = LOCTEXT("RegionSelected","Selected active layer cells. Rotate around the highlighted cell.");
        RefreshView();
        return;
    }
    const int32 Count = FAPI::ApplyBrush(Model, Tool, Layer, Start, Target, Color, Mirrors);
    if (Count < 0) Status = LOCTEXT("Limit", "Outside grid or over 65,536 cells including mirrors.");
    else if (!Count) Status = LOCTEXT("Blocked", "No change. Check the active layer and color.");
    else Status = FText::Format(LOCTEXT("Count", "Changed cells: {0}"), Count);
}

bool UVoxCrafterMode::MouseMove(FEditorViewportClient* Client, FViewport* Viewport, int32, int32)
{
    if (!HasLayer()) return false;
    const FViewportCursorLocation Ray = Client->GetCursorWorldLocationFromMousePos();
    if (DragAxis != INDEX_NONE)
    {
        UpdateDrag(Ray.GetOrigin(),Ray.GetDirection());
        return true;
    }
    if (Stroke)
    {
        ContinueStroke(Ray.GetOrigin(), Ray.GetDirection());
        Viewport->InvalidateDisplay();
        return true;
    }
    FIntVector Face = FIntVector::ZeroValue;
    const auto Next = Pick(Ray.GetOrigin(), Ray.GetDirection(), &Face);
    const int32 Axis = Face.X ? 0 : Face.Y ? 1 : 2;
    if (Next != Hover || Axis != HoverAxis)
    {
        HoverAxis = Axis;
        Hover = Next;
        Viewport->InvalidateDisplay();
    }
    return false;
}

bool UVoxCrafterMode::MouseLeave(FEditorViewportClient*, FViewport* Viewport)
{
    EndStroke();
    CancelDrag();
    Hover.Reset();
    Viewport->InvalidateDisplay();
    return false;
}

bool UVoxCrafterMode::InputKey(FEditorViewportClient* Client, FViewport*, FKey Key, EInputEvent Event)
{
    if (DragAxis != INDEX_NONE)
    {
        if (Key == EKeys::Escape) CancelDrag();
        else if (Key == EKeys::LeftMouseButton && Event == IE_Released) FinishDrag();
        return true;
    }
    if (Event == IE_Pressed && !Stroke && !Client->IsAltPressed() && !Client->IsMovingCamera())
    {
        if (Client->IsCtrlPressed())
        {
            if (Key == EKeys::A) { SelectAll(); return true; }
            if (Key == EKeys::C) { CopyCells(); return true; }
            if (Key == EKeys::V) { Combine(EVoxelCombine::Paste); return true; }
            if (Key == EKeys::D) { Transform(Offset,-1,true); return true; }
        }
        else
        {
            if (Key==EKeys::W || Key==EKeys::E) { SetGizmo(Key==EKeys::W ? 1 : 2); return true; }
            if (Key==EKeys::LeftBracket || Key==EKeys::RightBracket)
            {
                BrushRadius = FMath::Clamp(BrushRadius + (Key==EKeys::RightBracket ? 1 : -1),0,7);
                RefreshView();
                return true;
            }
            const FKey Keys[] = { EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,
                EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine,EKeys::Zero,EKeys::B };
            for (int32 I=0; I<UE_ARRAY_COUNT(Keys); ++I)
                if (Key == Keys[I]) { SelectTool(static_cast<EVoxelTool>(I)); return true; }
            if (Key == EKeys::Escape) { if (!Anchor) Selection.Reset(); SelectTool(Tool); return true; }
            if (Key == EKeys::Delete) { DeleteSelected(); return true; }
            if (Key == EKeys::R) { Transform(FIntVector::ZeroValue,2); return true; }
            if (Key == EKeys::M) { Transform(Offset); return true; }
            if (Key == EKeys::Left || Key == EKeys::Right || Key == EKeys::Down || Key == EKeys::Up ||
                Key == EKeys::PageUp || Key == EKeys::PageDown)
            {
                Transform(FIntVector((Key==EKeys::Right)-(Key==EKeys::Left),(Key==EKeys::Up)-(Key==EKeys::Down),
                    (Key==EKeys::PageUp)-(Key==EKeys::PageDown)));
                return true;
            }
        }
    }
    if (Key == EKeys::LeftMouseButton)
    {
        if (Event == IE_Released)
        {
            EndStroke();
            const bool bHandled = bConsumedPress;
            bConsumedPress = false;
            return bHandled;
        }
        if (Event == IE_Pressed || Event == IE_DoubleClick)
        {
            bConsumedPress = false;
            if (!HasLayer() || Client->IsAltPressed() || Client->IsMovingCamera()) return false;
            const auto Ray = Client->GetCursorWorldLocationFromMousePos();
            if (Gizmo && !Selection.IsEmpty()) return BeginDrag(Ray.GetOrigin(),Ray.GetDirection());
            if (Tool != EVoxelTool::Eyedropper && Tool != EVoxelTool::Select && Tool != EVoxelTool::SelectBox &&
                (Model->Layers[Layer].bLocked || Model->Layers[Layer].bHidden))
            {
                Status = LOCTEXT("Locked","Show and unlock the active layer first.");
                bConsumedPress = true;
                return true;
            }
            if (Tool > EVoxelTool::Paint)
                ApplyRay(Ray.GetOrigin(), Ray.GetDirection());
            else BeginStroke(Ray.GetOrigin(), Ray.GetDirection());
            bConsumedPress = true;
            return bConsumedPress;
        }
    }
    return false;
}

void UVoxCrafterMode::Render(const FSceneView*, FViewport*, FPrimitiveDrawInterface* PDI)
{
    if (!HasLayer() || !Preview.IsValid()) return;
    const double Size = Model->VoxelSizeCm;
    const FVector Origin = Preview->GetActorLocation();
    const int32 Axis = GridAxis();
    FVector Grid = Origin, GridU = FVector::ZeroVector, GridV = FVector::ZeroVector;
    Grid[Axis] += PlaneZ*Size;
    GridU[(Axis+1)%3] = Size;
    GridV[(Axis+2)%3] = Size;
    const double Span = GridExtent - .5;
    for (int32 I = -GridExtent; bGrid && I < GridExtent; ++I)
    {
        PDI->DrawLine(Grid+GridU*(I+.5)-GridV*Span,Grid+GridU*(I+.5)+GridV*Span,GridColor,SDPG_World);
        PDI->DrawLine(Grid+GridV*(I+.5)-GridU*Span,Grid+GridV*(I+.5)+GridU*Span,GridColor,SDPG_World);
    }
    PDI->DrawPoint(Origin + Model->Layers[Layer].Pivot * Size, FLinearColor::Yellow, 7, SDPG_Foreground);
    if (!Selection.IsEmpty())
    {
        const FLinearColor Tint(0.1f,1,0.35f);
        FBox Bounds(ForceInit);
        for (auto P : Selection)
        {
            const FVector C = Origin + FVector(P)*Size;
            if (Selection.Num() <= 1024)
                DrawWireBox(PDI,FBox::BuildAABB(C,FVector(Size*0.505)),Tint,SDPG_Foreground,1,0,true);
            else Bounds += C;
        }
        if (Bounds.IsValid) DrawWireBox(PDI,Bounds.ExpandBy(Size*0.5),Tint,SDPG_Foreground,2,0,true);
        PDI->DrawPoint(Origin + FVector(Selection[0])*Size,FLinearColor(1,0.3f,0),10,SDPG_Foreground);
        if (Gizmo) { DrawGizmo(PDI); return; }
    }
    if (!Hover.IsSet() && !Anchor.IsSet()) return;
    const FVector A(Anchor.IsSet() ? *Anchor : *Hover);
    const FVector B(Hover.IsSet() ? *Hover : *Anchor);
    const FLinearColor Tint = Tool == EVoxelTool::Erase ? FLinearColor::Red : FLinearColor(0,0.8f,1);
    const int32 Bits = Tool == EVoxelTool::Eyedropper || Tool >= EVoxelTool::FloodFill ? 0 : Mirrors;
    for (int32 Mask = Bits;; Mask = (Mask - 1) & Bits)
    {
        const FVector Scale(Mask & 1 ? -Size : Size, Mask & 2 ? -Size : Size, Mask & 4 ? -Size : Size);
        if (Anchor.IsSet() && (Tool == EVoxelTool::Sphere || Tool == EVoxelTool::Cylinder))
        {
            const FVector C = Origin + A*Scale;
            const bool bCylinder = Tool == EVoxelTool::Cylinder;
            const double R = (FMath::RoundToDouble(bCylinder ? (B-A).Size2D() : (B-A).Size()) + .5)*Size;
            const FVector Height(0,0,(B.Z-A.Z)*Scale.Z);
            for (int32 I=0; I<32; ++I)
            {
                const double T = I*UE_DOUBLE_PI/16, Next = (I+1)*UE_DOUBLE_PI/16;
                const FVector U(R*FMath::Cos(T),R*FMath::Sin(T),0), V(R*FMath::Cos(Next),R*FMath::Sin(Next),0);
                PDI->DrawLine(C+U,C+V,Tint,SDPG_Foreground,1);
                if (bCylinder)
                {
                    PDI->DrawLine(C+Height+U,C+Height+V,Tint,SDPG_Foreground,1);
                    if (!(I%8)) PDI->DrawLine(C+U,C+Height+U,Tint,SDPG_Foreground,1);
                }
                else
                {
                    PDI->DrawLine(C+FVector(U.X,0,U.Y),C+FVector(V.X,0,V.Y),Tint,SDPG_Foreground,1);
                    PDI->DrawLine(C+FVector(0,U.X,U.Y),C+FVector(0,V.X,V.Y),Tint,SDPG_Foreground,1);
                }
            }
        }
        else if (Anchor.IsSet() && Tool == EVoxelTool::Line)
        {
            PDI->DrawLine(Origin+A*Scale, Origin+B*Scale,Tint,SDPG_Foreground,2);
        }
        else
        {
            FBox Box(ForceInit);
            Box += Origin + A * Scale;
            Box += Origin + B * Scale;
            FVector Expand(.5*Size);
            if (Tool <= EVoxelTool::Paint)
                for (int32 D=0; D<3; ++D) if (D!=HoverAxis) Expand[D] += BrushRadius*Size;
            DrawWireBox(PDI, Box.ExpandBy(Expand), Tint, SDPG_Foreground, 1.5f, 0, true);
        }
        if (!Mask) break;
    }
}

#undef LOCTEXT_NAMESPACE
