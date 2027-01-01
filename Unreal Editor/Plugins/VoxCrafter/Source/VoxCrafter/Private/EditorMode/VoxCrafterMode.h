#pragma once

#include "CoreMinimal.h"
#include "EditorViewportClient.h"
#include "VoxelBlueprintLibrary.h"
#include "ScopedTransaction.h"
#include "VoxCrafterMode.generated.h"

UCLASS()
class UVoxCrafterMode final : public UObject
{
    GENERATED_BODY()

public:
    void Exit();
    bool MouseMove(FEditorViewportClient* Client, FViewport* Viewport, int32 X, int32 Y);
    bool MouseLeave(FEditorViewportClient* Client, FViewport* Viewport);
    bool InputKey(FEditorViewportClient* Client, FViewport* Viewport, FKey Key, EInputEvent Event);
    void Render(const FSceneView* View, FViewport* Viewport, FPrimitiveDrawInterface* PDI);
    TWeakPtr<FEditorViewportClient> ViewClient;
    TWeakObjectPtr<UWorld> PreviewWorld;
    FSimpleDelegate Save;
    bool bModified = false;
    void RefreshView();
    TArray<FIntVector> Selection;
    FIntVector Offset = FIntVector(1,0,0);
    void Transform(FIntVector Delta, int32 Axis = -1, bool bCopy = false, int32 Turns = 1);
    int32 BrushRadius = 0;
    int32 GridExtent = 10;
    bool bGrid = true;
    FLinearColor Background = FLinearColor(.025f,.032f,.046f);
    FLinearColor GridColor = FLinearColor(.14f,.23f,.32f);
    FText Stats() const;
    int32 GridAxis() const;
    void Projection(ELevelViewportType Type);
    FSimpleMulticastDelegate StructureChanged;
    int32 Gizmo = 0;
    void SetGizmo(int32 NewMode);
    void CancelDrag();
    bool BeginDrag(FVector Origin, FVector Direction);
    void UpdateDrag(FVector Origin, FVector Direction);
    void FinishDrag();
    void SelectAll();
    void DeleteSelected();
    void CopyCells();
    void Combine(EVoxelCombine Operation);
    FIntVector ClipboardOffset = FIntVector::ZeroValue;
    void Duplicate();
    void Merge(int32 Target);
    AActor* GetPreview() const { return Preview.Get(); }

    void SetDocument(UVoxelModel* Source);
    UVoxelModel* Document() const { return IsValid(Model) ? Model.Get() : nullptr; }
    bool HasLayer() const { return Document() && Model->Layers.IsValidIndex(Layer); }
    void SelectTool(EVoxelTool NewTool);
    void SelectLayer(int32 Index);
    void Focus();
    void ApplyRay(FVector Origin, FVector Direction);
    bool BeginStroke(FVector Origin, FVector Direction);
    void ContinueStroke(FVector Origin, FVector Direction);
    void EndStroke();
    EVoxelTool Tool = EVoxelTool::Attach;
    int32 Layer = 0;
    int32 Color = 0;
    int32 Mirrors = 0;
    int32 PlaneZ = 0;
    FText Status;

private:
    UPROPERTY(Transient)
    TObjectPtr<UVoxelModel> Model;
    TWeakObjectPtr<AActor> Preview;
    TOptional<FIntVector> Hover;
    TOptional<FIntVector> Anchor;
    TOptional<FIntVector> Pick(FVector Origin, FVector Direction, FIntVector* Face = nullptr) const;
    TUniquePtr<FScopedTransaction> Stroke;
    FIntVector Previous = FIntVector::ZeroValue;
    int32 PlaneAxis = 2;
    int32 HoverAxis = 2;
    int32 DragAxis = INDEX_NONE;
    double DragStart = 0;
    FVector DragVector = FVector::ZeroVector;
    int32 DragSteps = 0;
    double GizmoSize() const;
    void DrawGizmo(FPrimitiveDrawInterface* PDI) const;
    int32 StrokeCount = 0;
    bool bConsumedPress = false;
    void OnChanged();
    void OnCells(int32 LayerIndex, TConstArrayView<FIntVector> Positions);
};

namespace VoxCrafter
{
    enum class EPanel : uint8 { Tools, Layers, Palette, Properties, Modeling };
    TSharedRef<SWidget> MakePanel(UVoxCrafterMode* Mode, EPanel Panel);
    TSharedRef<SWidget> MakeLayerTree(UVoxCrafterMode* Mode);
    FString ChooseModelPath();
    void OpenWorkspace();
    UVoxCrafterMode* WorkspaceState();
}
