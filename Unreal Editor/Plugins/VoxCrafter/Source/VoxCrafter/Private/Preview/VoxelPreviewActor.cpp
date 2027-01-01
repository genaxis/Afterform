#include "Preview/VoxelPreviewActor.h"
#include "Preview/VoxelSurface.h"
#include "VoxelBlueprintLibrary.h"
#include "Components/DynamicMeshComponent.h"
#include "Editor.h"
#include "Engine/World.h"
#include "Materials/Material.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"

AVoxelPreviewActor::AVoxelPreviewActor()
{
    bIsEditorOnlyActor = true;
    SetActorHiddenInGame(true);
    Surface = CreateDefaultSubobject<UDynamicMeshComponent>(TEXT("VoxelSurface"));
    SetRootComponent(Surface);
    Surface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Surface->SetGenerateOverlapEvents(false);
    Surface->SetCanEverAffectNavigation(false);
    Surface->SetTangentsType(EDynamicMeshComponentTangentsMode::AutoCalculated);
}

bool AVoxelPreviewActor::Initialize(UVoxelModel* Source, UMaterial* Material)
{
    Model = Source;
    if (GetWorld()->WorldType == EWorldType::EditorPreview) SetActorHiddenInGame(false);
    Surface->SetMaterial(0, Material);
    Model->OnModelChanged.AddUObject(this, &AVoxelPreviewActor::Refresh);
    Model->OnCellsChanged.AddUObject(this, &AVoxelPreviewActor::RefreshCells);
    Refresh();
    return IsValid(Model);
}

void AVoxelPreviewActor::Refresh()
{
    if (!IsValid(Model)) return;
    TSet<FIntVector> Dirty;
    for (const auto& Pair : Parts) Dirty.Add(Pair.Key);
    Chunks.Reset();
    Visible = 0;
    for (int32 L = 0; L < Model->Layers.Num(); ++L)
    for (const auto& Cell : Model->Layers[L].Voxels)
    {
        if (Model->Layers[L].bHidden || !Model->Palette.IsValidIndex(Cell.Value)) continue;
        const FIntVector Key = VoxCrafter::ChunkKey(Cell.Key);
        Chunks.FindOrAdd(Key).Add(Cell.Key, L);
        ++Visible;
        Dirty.Add(Key);
    }
    Rebuild(Dirty);
}

void AVoxelPreviewActor::RefreshCells(int32 Layer, TConstArrayView<FIntVector> Cells)
{
    TSet<FIntVector> Dirty;
    for (FIntVector P : Cells)
    {
        const FIntVector Key = VoxCrafter::ChunkKey(P);
        Dirty.Add(Key);
        auto& Chunk = Chunks.FindOrAdd(Key);
        const bool bPresent = !Model->Layers[Layer].bHidden && Model->Layers[Layer].Voxels.Contains(P);
        const bool bChanged = bPresent != Chunk.Contains(P);
        if (bChanged) Visible += bPresent ? 1 : -1;
        if (bPresent) Chunk.Add(P, Layer);
        else Chunk.Remove(P);
        if (Chunk.IsEmpty()) Chunks.Remove(Key);
        if (!bChanged) continue;
        for (int32 Axis = 0; Axis < 3; ++Axis)
        {
            const int32 Local = P[Axis] - Key[Axis] * VoxCrafter::ChunkSide;
            if (Local && Local != VoxCrafter::ChunkSide - 1) continue;
            FIntVector Neighbor = Key;
            Neighbor[Axis] += Local ? 1 : -1;
            if (Chunks.Contains(Neighbor)) Dirty.Add(Neighbor);
        }
    }
    Rebuild(Dirty);
}

void AVoxelPreviewActor::Rebuild(const TSet<FIntVector>& Dirty)
{
    for (const auto& Key : Dirty)
    {
        if (Chunks.Contains(Key)) continue;
        if (auto* Part = Parts.Find(Key))
        {
            Triangles -= (*Part)->GetMesh()->TriangleCount();
            if (*Part == Surface)
            {
                bRootInUse = false;
                Surface->SetMesh(UE::Geometry::FDynamicMesh3());
            }
            else (*Part)->DestroyComponent();
            Parts.Remove(Key);
        }
    }
    for (const auto& Key : Dirty)
    {
        const auto* Cells = Chunks.Find(Key);
        if (!Cells) continue;
        auto* Part = Parts.FindRef(Key).Get();
        if (!Part)
        {
            if (!bRootInUse)
            {
                Part = Surface;
                bRootInUse = true;
            }
            else
            {
                Part = NewObject<UDynamicMeshComponent>(this, NAME_None, RF_Transient);
                Part->SetupAttachment(Surface);
                Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Part->SetGenerateOverlapEvents(false);
                Part->SetCanEverAffectNavigation(false);
                Part->SetTangentsType(EDynamicMeshComponentTangentsMode::AutoCalculated);
                Part->SetMaterial(0, Surface->GetMaterial(0));
                Part->RegisterComponent();
            }
            Parts.Add(Key, Part);
        }
        UE::Geometry::FDynamicMesh3 Mesh;
        Mesh.EnableTriangleGroups();
        Mesh.EnableAttributes();
        Mesh.Attributes()->EnablePrimaryColors();
        VoxCrafter::AppendChunk(*Model, *Cells, [&](FIntVector P)
        {
            const auto* Other = Chunks.Find(VoxCrafter::ChunkKey(P));
            return Other && Other->Contains(P);
        }, Mesh);
        Triangles += Mesh.TriangleCount() - Part->GetMesh()->TriangleCount();
        Part->SetMesh(MoveTemp(Mesh));
        ++RebuildCount;
    }
    if (GEditor && GetWorld()->WorldType == EWorldType::Editor) GEditor->RedrawLevelEditingViewports();
}

bool AVoxelPreviewActor::TraceGrid(FVector Origin, FVector Direction, FIntVector& Hit, FIntVector& Normal) const
{
    constexpr int32 Side = VoxCrafter::ChunkSide;
    double Closest = TNumericLimits<double>::Max();
    bool bHit = false;
    if (Origin.ContainsNaN() || Direction.ContainsNaN() || Direction.IsNearlyZero()) return false;
    // Clip the ray to each occupied chunk, then walk only crossed grid cells.
    for (const auto& Chunk : Chunks)
    {
        const FIntVector Base = Chunk.Key * Side;
        const FVector Min = FVector(Base) - FVector(0.5);
        double Near = 0, Far = Closest;
        int32 FaceAxis = INDEX_NONE;
        for (int32 A = 0; A < 3; ++A)
        {
            if (FMath::Abs(Direction[A]) < 1.e-12)
            {
                if (Origin[A] < Min[A] || Origin[A] >= Min[A] + Side) Far = -1;
                continue;
            }
            double T0 = (Min[A] - Origin[A]) / Direction[A];
            double T1 = (Min[A] + Side - Origin[A]) / Direction[A];
            if (T1 < T0) Swap(T0, T1);
            if (T0 >= Near) { Near = T0; FaceAxis = A; }
            Far = FMath::Min(Far, T1);
        }
        if (Near >= Far) continue;
        FIntVector Local, Step;
        FVector Next, Delta;
        const FVector Entry = Origin + Near * Direction - Min;
        for (int32 A = 0; A < 3; ++A)
        {
            Step[A] = Direction[A] > 0 ? 1 : -1;
            Local[A] = FMath::Clamp(FMath::FloorToInt(Entry[A] + Step[A] * 1.e-8), 0, Side - 1);
            if (FMath::Abs(Direction[A]) < 1.e-12)
            {
                Next[A] = Delta[A] = TNumericLimits<double>::Max();
                continue;
            }
            Delta[A] = 1.0 / FMath::Abs(Direction[A]);
            Next[A] = (Min[A] + Local[A] + (Step[A] > 0) - Origin[A]) / Direction[A];
        }
        while (Near < Far)
        {
            if (FaceAxis != INDEX_NONE && Chunk.Value.Contains(Base + Local))
            {
                Closest = Near;
                Hit = Base + Local;
                Normal = FIntVector::ZeroValue;
                Normal[FaceAxis] = -Step[FaceAxis];
                bHit = true;
                break;
            }
            Near = Next.GetMin();
            for (int32 A = 0; A < 3; ++A)
            {
                if (Next[A] > Near + 1.e-9) continue;
                FaceAxis = A;
                Next[A] += Delta[A];
                Local[A] += Step[A];
                if (Local[A] < 0 || Local[A] >= Side) Far = -1;
            }
        }
    }
    return bHit;
}

void AVoxelPreviewActor::Destroyed()
{
    if (IsValid(Model))
    {
        Model->OnModelChanged.RemoveAll(this);
        Model->OnCellsChanged.RemoveAll(this);
    }
    Super::Destroyed();
}

AActor* UVoxelBlueprintLibrary::ShowPreview(UVoxelModel* Model, FVector Origin)
{
    if (!IsValid(Model) || !GEditor || Origin.ContainsNaN())
    {
        return nullptr;
    }
    UWorld* World = GEditor->GetEditorWorldContext().World();
    if (!World || World->WorldType != EWorldType::Editor)
    {
        return nullptr;
    }
    return AVoxelPreviewActor::SpawnIn(World, Model, Origin);
}

AVoxelPreviewActor* AVoxelPreviewActor::SpawnIn(UWorld* World, UVoxelModel* Source, FVector Origin)
{
    if (!IsValid(World) || !IsValid(Source)) return nullptr;
    UMaterial* Master = UVoxelBlueprintLibrary::GetOrCreateVoxelMaster();
    if (!Master)
    {
        return nullptr;
    }
    // On-demand viewports may retain the fallback checkerboard after a cold shader load.
    // Wait only for this material, once at preview creation, never during brush strokes.
    if (World->WorldType == EWorldType::EditorPreview) Master->EnsureIsComplete();
    FActorSpawnParameters Params;
    Params.ObjectFlags = RF_Transient | RF_DuplicateTransient | RF_TextExportTransient;
    Params.bTemporaryEditorActor = true;
    Params.bHideFromSceneOutliner = true;
    Params.bCreateActorPackage = false;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Preview = World->SpawnActor<AVoxelPreviewActor>(Origin, FRotator::ZeroRotator, Params);
    if (Preview && !Preview->Initialize(Source, Master))
    {
        UVoxelBlueprintLibrary::HidePreview(Preview);
        return nullptr;
    }
    return Preview;
}

bool UVoxelBlueprintLibrary::HidePreview(AActor* Preview)
{
    if (!IsValid(Preview) || !Preview->IsA<AVoxelPreviewActor>() || !Preview->GetWorld())
    {
        return false;
    }
    return Preview->GetWorld()->DestroyActor(Preview, false, false);
}
