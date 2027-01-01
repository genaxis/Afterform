#include "VoxelModel.h"

void UVoxelModel::PostEditChangeProperty(FPropertyChangedEvent& Event)
{
    Super::PostEditChangeProperty(Event);
    if (!bUpdatingCells) OnModelChanged.Broadcast();
}

void UVoxelModel::NotifyCells(int32 Layer, TConstArrayView<FIntVector> Positions)
{
    TGuardValue<bool> Guard(bUpdatingCells, true);
    PostEditChange();
    OnCellsChanged.Broadcast(Layer, Positions);
}

bool UVoxelModel::BoneOrder(TArray<int32>& OutOrder) const
{
    OutOrder.Reset();
    TMap<FName, TArray<int32>> Children;
    TSet<FName> Names;
    Names.Add(TEXT("Root"));
    for (int32 I = 0; I < Layers.Num(); ++I)
    {
        const auto& L = Layers[I];
        if (L.Name.IsNone() || Names.Contains(L.Name)) return false;
        Names.Add(L.Name);
        Children.FindOrAdd(L.Parent).Add(I);
    }
    if (const auto* Roots = Children.Find(TEXT("Root"))) OutOrder.Append(*Roots);
    for (int32 I = 0; I < OutOrder.Num(); ++I)
    {
        if (const auto* Next = Children.Find(Layers[OutOrder[I]].Name)) OutOrder.Append(*Next);
    }
    return OutOrder.Num() == Layers.Num();
}

UVoxelModel::UVoxelModel()
{
    Layers.AddDefaulted();
    Palette.Reserve(256);
    for (int32 Index = 0; Index < 256; ++Index)
    {
        const uint8 Gray = static_cast<uint8>(255 - Index);
        Palette.Add(FLinearColor::FromSRGBColor(FColor(Gray, Gray, Gray)));
    }
}
