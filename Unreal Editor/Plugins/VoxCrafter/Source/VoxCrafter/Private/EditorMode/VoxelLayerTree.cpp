#include "EditorMode/VoxCrafterMode.h"
#include "Widgets/Views/STreeView.h"
#include "DragAndDrop/DecoratedDragDropOp.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "VoxCrafterTree"
namespace VoxCrafter
{
    class FLayerDrag final : public FDecoratedDragDropOp
    {
    public:
        DRAG_DROP_OPERATOR_TYPE(FLayerDrag,FDecoratedDragDropOp)
        TWeakObjectPtr<UVoxCrafterMode> Owner;
        FName Name;
        static TSharedRef<FLayerDrag> Start(UVoxCrafterMode* Mode, FName Layer)
        {
            auto Drag = MakeShared<FLayerDrag>();
            Drag->Name = Layer;
            Drag->Owner = Mode;
            Drag->DefaultHoverText = FText::FromName(Layer);
            Drag->Construct();
            return Drag;
        }
    };

    class SLayerTree final : public SCompoundWidget
    {
        using FItem = TSharedPtr<FName>;
        TArray<FItem> Roots;
        TMap<FName,TArray<FItem>> Children;
        TMap<FName,int32> Indices;
        TWeakObjectPtr<UVoxCrafterMode> Mode;
        TSharedPtr<STreeView<FItem>> Tree;

        int32 Index(FName Name) const
        {
            const auto* Found = Indices.Find(Name);
            return Found ? *Found : INDEX_NONE;
        }

        void Rebuild()
        {
            TSet<FName> Collapsed;
            for (const auto& Pair : Children)
                for (auto Item : Pair.Value)
                    if (Children.Contains(*Item) && !Tree->IsItemExpanded(Item)) Collapsed.Add(*Item);
            Children.Reset();
            Roots.Reset();
            Indices.Reset();
            if (!Mode.IsValid() || !Mode->Document()) return;
            const auto& Layers = Mode->Document()->Layers;
            Roots.Add(MakeShared<FName>(TEXT("Root")));
            for (int32 I=0; I<Layers.Num(); ++I)
            {
                Indices.Add(Layers[I].Name,I);
                Children.FindOrAdd(Layers[I].Parent).Add(MakeShared<FName>(Layers[I].Name));
            }
            Tree->RequestTreeRefresh();
            Tree->SetItemExpansion(Roots[0],true);
            for (const auto& Pair : Children)
                for (auto Item : Pair.Value)
                    if (Children.Contains(*Item) && !Collapsed.Contains(*Item)) Tree->SetItemExpansion(Item,true);
        }

        TSharedRef<ITableRow> MakeRow(FItem Item, const TSharedRef<STableViewBase>& Owner)
        {
            const FName Name = *Item;
            return SNew(STableRow<FItem>,Owner)
                .Padding(FMargin(2,3))
                .OnDragDetected_Lambda([this,Name](const FGeometry&,const FPointerEvent& E)
                {
                    if (!Mode.IsValid() || Index(Name)==INDEX_NONE || !E.IsMouseButtonDown(EKeys::LeftMouseButton))
                        return FReply::Unhandled();
                    return FReply::Handled().BeginDragDrop(FLayerDrag::Start(Mode.Get(),Name));
                })
                .OnCanAcceptDrop_Lambda([this,Name](const FDragDropEvent& Event,EItemDropZone,FItem) -> TOptional<EItemDropZone>
                {
                    const auto Op = Event.GetOperationAs<FLayerDrag>();
                    if (!Op || Op->Owner!=Mode || Op->Name==Name) return {};
                    return EItemDropZone::OntoItem;
                })
                .OnAcceptDrop_Lambda([this,Name](const FDragDropEvent& Event,EItemDropZone,FItem)
                {
                    const auto Op = Event.GetOperationAs<FLayerDrag>();
                    if (!Op || !Mode.IsValid() || Op->Owner!=Mode) return FReply::Unhandled();
                    const int32 Source = Index(Op->Name);
                    if (UVoxelBlueprintLibrary::SetLayerParent(Mode->Document(),Source,Name))
                    {
                        Mode->SelectLayer(Source);
                        Mode->Status = LOCTEXT("Moved","Bone parent changed.");
                    }
                    else Mode->Status = LOCTEXT("Denied","Cannot reparent: check visibility, lock and hierarchy.");
                    return FReply::Handled();
                })
                [
                    SNew(STextBlock).ColorAndOpacity_Lambda([this,Name]
                    {
                        return Mode.IsValid() && Mode->Layer==Index(Name) ? FSlateColor(FLinearColor(.12f,.8f,1)) : FSlateColor::UseForeground();
                    })
                    .Text_Lambda([this,Name]
                    {
                        const int32 I = Index(Name);
                        if (!Mode.IsValid() || !Mode->Document() || !Mode->Document()->Layers.IsValidIndex(I)) return FText::FromName(Name);
                        const auto& L = Mode->Document()->Layers[I];
                        return FText::FromString(FString::Printf(TEXT("%s   %d%s%s"),*Name.ToString(),L.Voxels.Num(),
                            L.bHidden ? TEXT("   hidden") : TEXT(""),L.bLocked ? TEXT("   locked") : TEXT("")));
                    })
                ];
        }
    public:
        SLATE_BEGIN_ARGS(SLayerTree) {}
        SLATE_END_ARGS()
        void Construct(const FArguments&, UVoxCrafterMode* State)
        {
            Mode = State;
            ChildSlot
            [
                SAssignNew(Tree,STreeView<FItem>).TreeItemsSource(&Roots)
                .OnGenerateRow(this,&SLayerTree::MakeRow)
                .OnGetChildren_Lambda([this](FItem Parent,TArray<FItem>& Out)
                {
                    if (auto* Nodes = Children.Find(*Parent)) Out.Append(*Nodes);
                })
                .OnSelectionChanged_Lambda([this](FItem Item,ESelectInfo::Type)
                {
                    if (Item && Mode.IsValid() && Mode->Layer!=Index(*Item)) Mode->SelectLayer(Index(*Item));
                })
                .SelectionMode(ESelectionMode::Single)
            ];
            State->StructureChanged.AddSP(this,&SLayerTree::Rebuild);
            Rebuild();
        }
    };

    TSharedRef<SWidget> MakeLayerTree(UVoxCrafterMode* Mode) { return SNew(SLayerTree,Mode); }
}
#undef LOCTEXT_NAMESPACE
