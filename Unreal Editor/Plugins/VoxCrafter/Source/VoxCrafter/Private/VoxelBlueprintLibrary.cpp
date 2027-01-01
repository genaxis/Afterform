#include "VoxelBlueprintLibrary.h"
#include "ScopedTransaction.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Baking/VoxelBake.h"
#include "FileHelpers.h"
#include "Misc/PackageName.h"
#include "Misc/Change.h"
#include "Misc/ITransaction.h"
#include "Containers/TransArray.h"

#define LOCTEXT_NAMESPACE "VoxCrafter"

namespace
{
    class FCellEdit final : public FCommandChange
    {
    public:
        int32 Layer;
        int32 Color;
        TArray<FIntVector> Positions;
        TArray<int16> Before;

        void Write(UObject* Object, bool bUndo)
        {
            UVoxelModel* Model = CastChecked<UVoxelModel>(Object);
            if (!Model->Layers.IsValidIndex(Layer)) return;
            auto& Map = Model->Layers[Layer].Voxels;
            for (int32 I = 0; I < Positions.Num(); ++I)
            {
                const int32 Index = bUndo ? Before[I] : Color;
                if (Index == INDEX_NONE) Map.Remove(Positions[I]);
                else Map.Add(Positions[I], Index);
            }
            Model->MarkPackageDirty();
            Model->NotifyCells(Layer, Positions);
        }
        virtual void Apply(UObject* Object) override { Write(Object, false); }
        virtual void Revert(UObject* Object) override { Write(Object, true); }
        virtual FString ToString() const override { return TEXT("VoxCrafter cell edit"); }
        virtual SIZE_T GetSize() const override { return sizeof(*this) + Positions.GetAllocatedSize() + Before.GetAllocatedSize(); }
    };

    void EditCells(UVoxelModel* Model, int32 Layer, TArray<FIntVector> Positions, int32 Color)
    {
        FScopedTransaction Transaction(LOCTEXT("Brush", "Edit voxels"), !GUndo);
        Model->SetFlags(RF_Transactional);
        auto Delta = MakeUnique<FCellEdit>();
        Delta->Layer = Layer;
        Delta->Color = Color;
        Delta->Positions = MoveTemp(Positions);
        Delta->Before.Reserve(Delta->Positions.Num());
        for (const auto& P : Delta->Positions)
        {
            const int32* Old = Model->Layers[Layer].Voxels.Find(P);
            Delta->Before.Add(Old ? *Old : INDEX_NONE);
        }
        Delta->Apply(Model);
        if (GUndo) GUndo->StoreUndo(Model, MoveTemp(Delta));
    }

    bool HasLayer(const UVoxelModel* Model, int32 Index)
    {
        return IsValid(Model) && Model->Layers.IsValidIndex(Index);
    }

    bool Editable(const UVoxelModel* Model, int32 Index)
    {
        return HasLayer(Model, Index) && !Model->Layers[Index].bLocked && !Model->Layers[Index].bHidden;
    }

    bool InsideGrid(const FIntVector& P)
    {
        return FVector(P).GetAbsMax() <= (1 << 22);
    }

    bool IsAvailable(const UVoxelModel* Model, FName Name, int32 Except = INDEX_NONE)
    {
        if (Name.IsNone() || Name == TEXT("Root") || Name.ToString().TrimStartAndEnd().IsEmpty())
        {
            return false;
        }
        for (int32 Index = 0; Index < Model->Layers.Num(); ++Index)
        {
            if (Index != Except && Model->Layers[Index].Name == Name)
            {
                return false;
            }
        }
        return true;
    }

    TMap<FIntVector,int32> ClipboardCells;
    TArray<FLinearColor> ClipboardPalette;

    bool ValidSelection(const UVoxelModel* Model,int32 Layer,const TArray<FIntVector>& Cells)
    {
        if (!HasLayer(Model,Layer) || Model->Layers[Layer].bHidden || Cells.IsEmpty() ||
            Cells.Num()>262144 || Model->Palette.Num()!=256) return false;
        const auto& Map=Model->Layers[Layer].Voxels;
        for (auto P : Cells)
        {
            const auto* Index=Map.Find(P);
            if (!InsideGrid(P) || !Index || !Model->Palette.IsValidIndex(*Index)) return false;
        }
        return true;
    }

    int32 NearestColor(const UVoxelModel* Model,FLinearColor Color)
    {
        int32 Index=0;
        float Best=MAX_flt;
        for (int32 I=0; I<Model->Palette.Num(); ++I)
        {
            const auto D=Model->Palette[I]-Color;
            const float Error=D.R*D.R+D.G*D.G+D.B*D.B;
            if (Error<Best) { Best=Error; Index=I; }
            if (Best==0) break;
        }
        return Index;
    }

    template<typename Func>
    bool Edit(UVoxelModel* Model, const FText& Label, Func Change)
    {
        const FScopedTransaction Transaction(Label);
        Model->SetFlags(RF_Transactional);
        Model->Modify();
        Change();
        Model->PostEditChange();
        return true;
    }
}

UVoxelModel* UVoxelBlueprintLibrary::CreateModel()
{
    return NewObject<UVoxelModel>(GetTransientPackage(), NAME_None, RF_Transactional | RF_Transient);
}

UVoxelModel* UVoxelBlueprintLibrary::SaveModelAs(const UVoxelModel* Model, const FString& PackagePath)
{
    if (!IsValid(Model) || !VoxCrafter::CanCreatePackage(PackagePath)) return nullptr;
    UPackage* Package = CreatePackage(*PackagePath);
    auto* Copy = NewObject<UVoxelModel>(Package, FName(*FPackageName::GetLongPackageAssetName(PackagePath)),
        RF_Public | RF_Standalone | RF_Transactional);
    Copy->Layers = Model->Layers;
    Copy->Palette = Model->Palette;
    Copy->VoxelSizeCm = Model->VoxelSizeCm;
    Copy->MarkPackageDirty();
    if (!UEditorLoadingAndSavingUtils::SavePackages({Package}, false))
    {
        Copy->ClearFlags(RF_Public | RF_Standalone);
        Copy->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional);
        Copy->MarkAsGarbage();
        Package->SetDirtyFlag(false);
        return nullptr;
    }
    FAssetRegistryModule::AssetCreated(Copy);
    return Copy;
}

TArray<FIntVector> UVoxelBlueprintLibrary::ExtrudeSelection(UVoxelModel* Model,int32 LayerIndex,
    const TArray<FIntVector>& Cells,int32 Axis,int32 Distance)
{
    if (!Editable(Model,LayerIndex) || !ValidSelection(Model,LayerIndex,Cells) ||
        Axis<0 || Axis>2 || !Distance || FMath::Abs(int64(Distance))>256) return {};
    FIntVector Step(0);
    Step[Axis]=Distance>0 ? 1 : -1;
    const auto& Source=Model->Layers[LayerIndex].Voxels;
    TMap<FIntVector,int32> Added;
    for (auto P : Cells)
    {
        if (Source.Contains(P+Step)) continue;
        auto Q=P;
        for (int32 N=0; N<FMath::Abs(Distance); ++N)
        {
            Q+=Step;
            if (!InsideGrid(Q) || FindVoxelLayer(Model,Q)!=INDEX_NONE || Added.Num()>=262144) return {};
            Added.Add(Q,Source.FindChecked(P));
        }
    }
    TArray<FIntVector> Result;
    Added.GenerateKeyArray(Result);
    if (!Added.IsEmpty()) Edit(Model,LOCTEXT("Extrude","Extrude voxel faces"),[&]
    {
        Model->Layers[LayerIndex].Voxels.Append(Added);
    });
    return Result;
}

int32 UVoxelBlueprintLibrary::SeparateSelection(UVoxelModel* Model,int32 LayerIndex,
    const TArray<FIntVector>& Cells,FName NewName)
{
    if (!Editable(Model,LayerIndex) || !ValidSelection(Model,LayerIndex,Cells) ||
        !IsAvailable(Model,NewName) || Model->Layers.Num()>=4096) return INDEX_NONE;
    auto& Source=Model->Layers[LayerIndex];
    FVoxelLayer NewLayer;
    NewLayer.Name=NewName;
    NewLayer.Parent=Source.Parent;
    NewLayer.Pivot=Source.Pivot;
    for (auto P : Cells) NewLayer.Voxels.Add(P,Source.Voxels.FindChecked(P));
    Edit(Model,LOCTEXT("Separate","Separate voxels into layer"),[&]
    {
        for (const auto& Pair : NewLayer.Voxels) Source.Voxels.Remove(Pair.Key);
        Model->Layers.Add(MoveTemp(NewLayer));
    });
    return Model->Layers.Num()-1;
}

int32 UVoxelBlueprintLibrary::SliceLayer(UVoxelModel* Model,int32 LayerIndex,int32 Axis,int32 Coordinate,FName NewName)
{
    if (!Editable(Model,LayerIndex) || Axis<0 || Axis>2) return INDEX_NONE;
    TArray<FIntVector> Cells;
    const auto& Source=Model->Layers[LayerIndex].Voxels;
    for (const auto& Pair : Source) if (Pair.Key[Axis]>=Coordinate) Cells.Add(Pair.Key);
    if (Cells.Num()==Source.Num()) return INDEX_NONE;
    return SeparateSelection(Model,LayerIndex,Cells,NewName);
}

int32 UVoxelBlueprintLibrary::ShadeSelection(UVoxelModel* Model,int32 LayerIndex,const TArray<FIntVector>& Cells,
    int32 Axis,int32 StartColor,int32 EndColor,int32 NoiseScale,int32 Seed)
{
    if (!Editable(Model,LayerIndex) || !ValidSelection(Model,LayerIndex,Cells) || Axis<0 || Axis>2 ||
        NoiseScale<0 || NoiseScale>4096 || !Model->Palette.IsValidIndex(StartColor) ||
        !Model->Palette.IsValidIndex(EndColor)) return -1;
    int32 Low=Cells[0][Axis], High=Low;
    for (auto P : Cells) { Low=FMath::Min(Low,P[Axis]); High=FMath::Max(High,P[Axis]); }
    if (!NoiseScale && Low==High) return -1;
    int32 Ramp[256];
    Ramp[0]=StartColor;
    Ramp[255]=EndColor;
    for (int32 I=1; I<255; ++I)
        Ramp[I]=NearestColor(Model,FMath::Lerp(Model->Palette[StartColor],Model->Palette[EndColor],I/255.f));
    FRandomStream Stream(Seed);
    const FVector Shift=Stream.VRand()*127.31;
    auto& Map=Model->Layers[LayerIndex].Voxels;
    TMap<FIntVector,int32> Changes;
    for (auto P : Cells)
    {
        const double T=NoiseScale ? .5+FMath::PerlinNoise3D(FVector(P)/NoiseScale+Shift)
            : double(P[Axis]-Low)/(High-Low);
        const int32 Color=Ramp[FMath::Clamp(FMath::RoundToInt(255*T),0,255)];
        if (Color!=Map.FindChecked(P)) Changes.Add(P,Color);
    }
    if (!Changes.IsEmpty()) Edit(Model,NoiseScale ? LOCTEXT("Noise","Noise paint") : LOCTEXT("Gradient","Gradient fill"),
        [&]{ Map.Append(Changes); });
    return Changes.Num();
}

bool UVoxelBlueprintLibrary::CopyVoxels(const UVoxelModel* Model,int32 LayerIndex,const TArray<FIntVector>& Cells)
{
    if (!ValidSelection(Model,LayerIndex,Cells)) return false;
    ClipboardCells.Reset();
    ClipboardPalette=Model->Palette;
    for (auto P : Cells) ClipboardCells.Add(P,Model->Layers[LayerIndex].Voxels.FindChecked(P));
    return true;
}

int32 UVoxelBlueprintLibrary::ClipboardSize() { return ClipboardCells.Num(); }

int32 UVoxelBlueprintLibrary::CombineClipboard(UVoxelModel* Model,int32 LayerIndex,FIntVector Offset,EVoxelCombine Operation)
{
    if (!Editable(Model,LayerIndex) || !InsideGrid(Offset) || Model->Palette.Num()!=256 ||
        ClipboardCells.IsEmpty() || Operation>EVoxelCombine::Intersect) return -1;
    auto& Map=Model->Layers[LayerIndex].Voxels;
    if (Operation==EVoxelCombine::Subtract || Operation==EVoxelCombine::Intersect)
    {
        TArray<FIntVector> Removed;
        for (const auto& Pair : Map)
            if (ClipboardCells.Contains(Pair.Key-Offset)==(Operation==EVoxelCombine::Subtract)) Removed.Add(Pair.Key);
        if (!Removed.IsEmpty()) Edit(Model,Operation==EVoxelCombine::Subtract ?
            LOCTEXT("Subtract","Subtract voxels") : LOCTEXT("Intersect","Intersect voxels"),[&]
        {
            for (auto P : Removed) Map.Remove(P);
        });
        return Removed.Num();
    }
    TMap<FIntVector,int32> Added;
    TMap<int32,int32> Remap;
    for (const auto& Pair : ClipboardCells)
    {
        const auto P=Pair.Key+Offset;
        if (Operation==EVoxelCombine::Union && Map.Contains(P)) continue;
        if (!InsideGrid(P) || FindVoxelLayer(Model,P)!=INDEX_NONE) return -1;
        if (!Remap.Contains(Pair.Value))
        {
            const auto C=ClipboardPalette[Pair.Value];
            Remap.Add(Pair.Value,Model->Palette[Pair.Value]==C ? Pair.Value : NearestColor(Model,C));
        }
        Added.Add(P,Remap.FindChecked(Pair.Value));
    }
    if (!Added.IsEmpty()) Edit(Model,Operation==EVoxelCombine::Union ?
        LOCTEXT("Union","Union voxels") : LOCTEXT("Paste","Paste voxels"),[&]{ Map.Append(Added); });
    return Added.Num();
}

int32 UVoxelBlueprintLibrary::FindVoxelLayer(const UVoxelModel* Model, FIntVector Position)
{
    return IsValid(Model) ? Model->Layers.IndexOfByPredicate([&](const FVoxelLayer& Layer)
    {
        return Layer.Voxels.Contains(Position);
    }) : INDEX_NONE;
}

static int32 EditRegion(UVoxelModel* Model, EVoxelTool Tool, int32 LayerIndex,
    FIntVector Start, FIntVector End, int32 ColorIndex, int32 MirrorMask, bool bLine, int32 Plane = 2, int32 Brush = 0)
{
    if (!Editable(Model, LayerIndex) || Tool == EVoxelTool::Eyedropper || Tool > EVoxelTool::Line || (MirrorMask & ~7) ||
        (Tool != EVoxelTool::Erase && !Model->Palette.IsValidIndex(ColorIndex))) return -1;
    if (bLine && Tool > EVoxelTool::Paint) return -1;
    const bool bSphere = Tool == EVoxelTool::Sphere;
    const bool bCylinder = Tool == EVoxelTool::Cylinder;
    bLine |= Tool == EVoxelTool::Line;
    if (!bLine && Tool <= EVoxelTool::Paint) End = Start;
    if (!InsideGrid(Start) || !InsideGrid(End)) return -1;
    const FIntVector Center = Start;
    int32 Radius = 0;
    if (bSphere || bCylinder)
    {
        FVector D = FVector(End - Start);
        if (bCylinder) D.Z = 0;
        Radius = FMath::RoundToInt(D.Size());
        if (Radius > 127) return -1;
        Start = Center - FIntVector(Radius, Radius, bSphere ? Radius : 0);
        End = Center + FIntVector(Radius, Radius, bSphere ? Radius : End.Z - Center.Z);
    }
    int64 Count = 1;
    int32 Steps = 0;
    for (int32 Axis = 0; Axis < 3; ++Axis)
    {
        if (!bLine && Start[Axis] > End[Axis]) Swap(Start[Axis], End[Axis]);
        if (FMath::Abs(int64(Start[Axis])) > (1 << 22) || FMath::Abs(int64(End[Axis])) > (1 << 22)) return -1;
        Steps = FMath::Max(Steps, FMath::Abs(End[Axis]-Start[Axis]));
        if (!bLine) Count *= int64(End[Axis]) - Start[Axis] + 1;
        if (MirrorMask & (1 << Axis)) Count *= 2;
        if (Count > 65536) return -1;
    }
    if (Plane < 0 || Plane > 2 || Brush < 0 || Brush > 7) return -1;
    if (bLine && Count * (Steps + 1) * FMath::Square(2*Brush+1) > 65536) return -1;
    if (Brush)
        for (int32 A=0; A<3; ++A)
            if (A!=Plane && FMath::Max(FMath::Abs(Start[A]),FMath::Abs(End[A]))+Brush > (1<<22)) return -1;
    TSet<FIntVector> Changes;
    auto& Cells = Model->Layers[LayerIndex].Voxels;
    for (int32 Mask = MirrorMask;; Mask = (Mask - 1) & MirrorMask)
    {
        auto Collect = [&](int32 X, int32 Y, int32 Z)
        {
            if (bSphere || bCylinder)
            {
                const int32 DX = X-Center.X, DY = Y-Center.Y, DZ = bSphere ? Z-Center.Z : 0;
                if (DX*DX + DY*DY + DZ*DZ > Radius*Radius) return;
            }
            const FIntVector P(Mask & 1 ? -X : X, Mask & 2 ? -Y : Y, Mask & 4 ? -Z : Z);
            const int32* Old = Cells.Find(P);
            if (Old)
            {
                if (Tool == EVoxelTool::Erase || (Tool == EVoxelTool::Paint && *Old != ColorIndex)) Changes.Add(P);
            }
            else if (Tool != EVoxelTool::Erase && Tool != EVoxelTool::Paint &&
                UVoxelBlueprintLibrary::FindVoxelLayer(Model, P) == INDEX_NONE)
            {
                Changes.Add(P);
            }
        };
        if (bLine)
        {
            for (int32 I = 0; I <= Steps; ++I)
            {
                const FVector P = FMath::Lerp(FVector(Start), FVector(End), double(I) / FMath::Max(1, Steps));
                const FIntVector Mid(FMath::RoundToInt(P.X), FMath::RoundToInt(P.Y), FMath::RoundToInt(P.Z));
                for (int32 U=-Brush; U<=Brush; ++U)
                for (int32 V=-Brush; V<=Brush; ++V)
                {
                    FIntVector Q = Mid;
                    Q[(Plane+1)%3] += U;
                    Q[(Plane+2)%3] += V;
                    Collect(Q.X,Q.Y,Q.Z);
                }
            }
        }
        else
        {
            for (int32 Z = Start.Z; Z <= End.Z; ++Z)
            for (int32 Y = Start.Y; Y <= End.Y; ++Y)
            for (int32 X = Start.X; X <= End.X; ++X) Collect(X,Y,Z);
        }
        if (Mask == 0) break;
    }
    if (Changes.IsEmpty()) return 0;
    EditCells(Model, LayerIndex, Changes.Array(), Tool == EVoxelTool::Erase ? INDEX_NONE : ColorIndex);
    return Changes.Num();
}

int32 UVoxelBlueprintLibrary::ApplyBrush(UVoxelModel* Model, EVoxelTool Tool, int32 LayerIndex,
    FIntVector Start, FIntVector End, int32 ColorIndex, int32 MirrorMask)
{
    if (Tool == EVoxelTool::FloodFill) return FloodFill(Model, LayerIndex, Start, ColorIndex);
    return EditRegion(Model, Tool, LayerIndex, Start, End, ColorIndex, MirrorMask, false);
}

int32 UVoxelBlueprintLibrary::ApplyStroke(UVoxelModel* Model, EVoxelTool Tool, int32 LayerIndex,
    FIntVector Start, FIntVector End, int32 ColorIndex, int32 MirrorMask)
{
    return EditRegion(Model, Tool, LayerIndex, Start, End, ColorIndex, MirrorMask, true);
}

bool UVoxelBlueprintLibrary::SetVoxelSize(UVoxelModel* Model, float SizeCm)
{
    if (!IsValid(Model) || !FMath::IsFinite(SizeCm) || SizeCm <= 0 || Model->VoxelSizeCm == SizeCm)
    {
        return false;
    }
    return Edit(Model, LOCTEXT("Size", "Change voxel size"), [&] { Model->VoxelSizeCm = SizeCm; });
}

int32 UVoxelBlueprintLibrary::ApplySizedStroke(UVoxelModel* Model, EVoxelTool Tool, int32 LayerIndex,
    FIntVector Start, FIntVector End, int32 ColorIndex, int32 PlaneAxis, int32 Radius, int32 MirrorMask)
{
    return EditRegion(Model,Tool,LayerIndex,Start,End,ColorIndex,MirrorMask,true,PlaneAxis,Radius);
}

bool UVoxelBlueprintLibrary::SetPaletteColor(UVoxelModel* Model, int32 Index, FLinearColor Color)
{
    if (!IsValid(Model) || !Model->Palette.IsValidIndex(Index) ||
        !FMath::IsFinite(Color.R) || !FMath::IsFinite(Color.G) || !FMath::IsFinite(Color.B))
    {
        return false;
    }
    Color = Color.GetClamped();
    Color.A = 1.0f;
    return Model->Palette[Index] != Color &&
        Edit(Model, LOCTEXT("Palette", "Change voxel color"), [&] { Model->Palette[Index] = Color; });
}

int32 UVoxelBlueprintLibrary::AddLayer(UVoxelModel* Model, FName Name)
{
    if (!IsValid(Model) || !IsAvailable(Model, Name))
    {
        return INDEX_NONE;
    }
    const int32 Index = Model->Layers.Num();
    Edit(Model, LOCTEXT("Add", "Add voxel layer"), [&] { Model->Layers.AddDefaulted_GetRef().Name = Name; });
    return Index;
}

bool UVoxelBlueprintLibrary::RenameLayer(UVoxelModel* Model, int32 LayerIndex, FName NewName)
{
    return Editable(Model, LayerIndex) && Model->Layers[LayerIndex].Name != NewName &&
        IsAvailable(Model, NewName, LayerIndex) &&
        Edit(Model, LOCTEXT("Rename", "Rename voxel layer"), [&]
        {
            const FName Old = Model->Layers[LayerIndex].Name;
            for (auto& L : Model->Layers) if (L.Parent == Old) L.Parent = NewName;
            Model->Layers[LayerIndex].Name = NewName;
        });
}

bool UVoxelBlueprintLibrary::RemoveLayer(UVoxelModel* Model, int32 LayerIndex)
{
    return Editable(Model, LayerIndex) && Model->Layers.Num() > 1 &&
        Edit(Model, LOCTEXT("Remove", "Remove voxel layer"), [&]
        {
            const auto& Removed = Model->Layers[LayerIndex];
            for (auto& L : Model->Layers) if (L.Parent == Removed.Name) L.Parent = Removed.Parent;
            Model->Layers.RemoveAt(LayerIndex);
        });
}

bool UVoxelBlueprintLibrary::SetLayerParent(UVoxelModel* Model, int32 LayerIndex, FName Parent)
{
    if (!Editable(Model, LayerIndex) || Model->Layers[LayerIndex].Parent == Parent) return false;
    TMap<FName, FName> Parents;
    for (const auto& Layer : Model->Layers) Parents.Add(Layer.Name, Layer.Parent);
    FName Cursor = Parent;
    for (int32 Depth = 0; Cursor != TEXT("Root"); ++Depth)
    {
        const FName* Next = Parents.Find(Cursor);
        if (!Next || Depth >= Parents.Num() || Cursor == Model->Layers[LayerIndex].Name) return false;
        Cursor = *Next;
    }
    return Edit(Model, LOCTEXT("Parent", "Change voxel bone parent"), [&] { Model->Layers[LayerIndex].Parent = Parent; });
}

bool UVoxelBlueprintLibrary::SetLayerPivot(UVoxelModel* Model, int32 LayerIndex, FVector Pivot)
{
    return Editable(Model, LayerIndex) && !Pivot.ContainsNaN() && Model->Layers[LayerIndex].Pivot != Pivot &&
        Edit(Model, LOCTEXT("Pivot", "Move layer pivot"), [&] { Model->Layers[LayerIndex].Pivot = Pivot; });
}

int32 UVoxelBlueprintLibrary::GetVoxel(const UVoxelModel* Model, int32 LayerIndex, FIntVector Position)
{
    const int32* Color = HasLayer(Model, LayerIndex) ? Model->Layers[LayerIndex].Voxels.Find(Position) : nullptr;
    return Color ? *Color : INDEX_NONE;
}

bool UVoxelBlueprintLibrary::SetVoxel(UVoxelModel* Model, int32 LayerIndex, FIntVector Position, int32 ColorIndex)
{
    if (!Editable(Model, LayerIndex) || !Model->Palette.IsValidIndex(ColorIndex) ||
        GetVoxel(Model, LayerIndex, Position) == ColorIndex)
    {
        return false;
    }
    for (int32 Index = 0; Index < Model->Layers.Num(); ++Index)
    {
        if (Index != LayerIndex && Model->Layers[Index].Voxels.Contains(Position))
        {
            return false;
        }
    }
    EditCells(Model, LayerIndex, {Position}, ColorIndex);
    return true;
}

bool UVoxelBlueprintLibrary::EraseVoxel(UVoxelModel* Model, int32 LayerIndex, FIntVector Position)
{
    if (!Editable(Model, LayerIndex) || GetVoxel(Model, LayerIndex, Position) == INDEX_NONE) return false;
    EditCells(Model, LayerIndex, {Position}, INDEX_NONE);
    return true;
}

bool UVoxelBlueprintLibrary::SetLayerHidden(UVoxelModel* Model, int32 LayerIndex, bool bHidden)
{
    return HasLayer(Model, LayerIndex) && Model->Layers[LayerIndex].bHidden != bHidden &&
        Edit(Model, LOCTEXT("Visibility","Change layer visibility"), [&] { Model->Layers[LayerIndex].bHidden = bHidden; });
}

bool UVoxelBlueprintLibrary::SetLayerLocked(UVoxelModel* Model, int32 LayerIndex, bool bLocked)
{
    return HasLayer(Model, LayerIndex) && Model->Layers[LayerIndex].bLocked != bLocked &&
        Edit(Model, LOCTEXT("Lock","Change layer lock"), [&] { Model->Layers[LayerIndex].bLocked = bLocked; });
}

int32 UVoxelBlueprintLibrary::DuplicateLayer(UVoxelModel* Model, int32 LayerIndex, FName NewName, FIntVector Offset)
{
    if (!HasLayer(Model, LayerIndex) || !IsAvailable(Model, NewName) || !InsideGrid(Offset)) return INDEX_NONE;
    const auto& Source = Model->Layers[LayerIndex];
    FVoxelLayer Copy;
    Copy.Name = NewName;
    Copy.Parent = Source.Parent;
    Copy.Pivot = Source.Pivot + FVector(Offset);
    for (const auto& Cell : Source.Voxels)
    {
        if (!InsideGrid(Cell.Key)) return INDEX_NONE;
        const auto P = Cell.Key + Offset;
        if (!InsideGrid(P) || FindVoxelLayer(Model,P) != INDEX_NONE) return INDEX_NONE;
        Copy.Voxels.Add(P,Cell.Value);
    }
    Edit(Model, LOCTEXT("Duplicate","Duplicate layer"), [&] { Model->Layers.Add(MoveTemp(Copy)); });
    return Model->Layers.Num()-1;
}

bool UVoxelBlueprintLibrary::MergeLayers(UVoxelModel* Model, int32 Source, int32 Destination)
{
    if (Source == Destination || !Editable(Model, Source) || !Editable(Model, Destination)) return false;
    return Edit(Model, LOCTEXT("Merge","Merge voxel layers"), [&]
    {
        const auto& From = Model->Layers[Source];
        Model->Layers[Destination].Voxels.Append(From.Voxels);
        for (auto& L : Model->Layers) if (L.Parent == From.Name) L.Parent = From.Parent;
        Model->Layers.RemoveAt(Source);
    });
}

TArray<FIntVector> UVoxelBlueprintLibrary::SelectRegion(const UVoxelModel* Model, int32 LayerIndex, FIntVector Start, FIntVector End)
{
    TArray<FIntVector> Result;
    if (!HasLayer(Model,LayerIndex) || Model->Layers[LayerIndex].bHidden) return Result;
    const auto Min = Start.ComponentMin(End), Max = Start.ComponentMax(End);
    for (const auto& Cell : Model->Layers[LayerIndex].Voxels)
        if (Cell.Key.ComponentMin(Min) == Min && Cell.Key.ComponentMax(Max) == Max) Result.Add(Cell.Key);
    return Result;
}

TArray<FIntVector> UVoxelBlueprintLibrary::TransformSelection(UVoxelModel* Model, int32 LayerIndex,
    const TArray<FIntVector>& Cells, FIntVector Offset, FIntVector Pivot, int32 Axis, bool bCopy, int32 QuarterTurns)
{
    if (!Editable(Model,LayerIndex) || Cells.IsEmpty() || Axis < -1 || Axis > 2 ||
        !InsideGrid(Offset) || !InsideGrid(Pivot)) return {};
    auto& Map = Model->Layers[LayerIndex].Voxels;
    TSet<FIntVector> Original(Cells);
    TMap<FIntVector,int32> NewCells;
    TArray<FIntVector> Result;
    for (FIntVector P : Cells)
    {
        const auto* Color = Map.Find(P);
        if (!Color || !InsideGrid(P)) return {};
        FIntVector D = P - Pivot;
        for (int32 Turn=0; Axis>=0 && Turn<((QuarterTurns%4+4)%4); ++Turn)
        {
            const int32 U = (Axis+1)%3, V = (Axis+2)%3;
            Swap(D[U], D[V]);
            D[U] = -D[U];
        }
        const FIntVector Target = Pivot + D + Offset;
        if (!InsideGrid(Target) || ((bCopy || !Original.Contains(Target)) && FindVoxelLayer(Model,Target) != INDEX_NONE))
            return {};
        NewCells.Add(Target,*Color);
        Result.Add(Target);
    }
    Edit(Model, LOCTEXT("Transform","Transform selected voxels"), [&]
    {
        if (!bCopy) for (auto P : Original) Map.Remove(P);
        Map.Append(NewCells);
    });
    return Result;
}

bool UVoxelBlueprintLibrary::DeleteSelection(UVoxelModel* Model, int32 LayerIndex, const TArray<FIntVector>& Cells)
{
    if (!Editable(Model,LayerIndex) || Cells.IsEmpty()) return false;
    for (auto P : Cells) if (!Model->Layers[LayerIndex].Voxels.Contains(P)) return false;
    EditCells(Model,LayerIndex,Cells,INDEX_NONE);
    return true;
}

int32 UVoxelBlueprintLibrary::FloodFill(UVoxelModel* Model, int32 LayerIndex, FIntVector Seed, int32 ColorIndex)
{
    if (!Editable(Model,LayerIndex) || !Model->Palette.IsValidIndex(ColorIndex)) return -1;
    const int32 Old = GetVoxel(Model,LayerIndex,Seed);
    if (Old == INDEX_NONE || Old == ColorIndex) return 0;
    TSet<FIntVector> Seen;
    TArray<FIntVector> Queue{Seed};
    Seen.Add(Seed);
    for (int32 I=0; I<Queue.Num(); ++I)
    for (int32 A=0; A<3; ++A)
    for (int32 Sign : {-1,1})
    {
        auto P = Queue[I];
        if (P[A] == (Sign > 0 ? MAX_int32 : MIN_int32)) continue;
        P[A] += Sign;
        if (!Seen.Contains(P) && GetVoxel(Model,LayerIndex,P) == Old)
        {
            Seen.Add(P);
            Queue.Add(P);
        }
    }
    const int32 Count = Queue.Num();
    EditCells(Model,LayerIndex,MoveTemp(Queue),ColorIndex);
    return Count;
}

#undef LOCTEXT_NAMESPACE
