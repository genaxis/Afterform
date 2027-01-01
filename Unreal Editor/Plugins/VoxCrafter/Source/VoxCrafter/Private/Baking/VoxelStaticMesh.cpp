#include "Baking/VoxelStaticMesh.h"
#include "Baking/VoxelBake.h"
#include "Preview/VoxelSurface.h"
#include "VoxelBlueprintLibrary.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/StaticMesh.h"
#include "HAL/FileManager.h"
#include "Materials/Material.h"
#include "MaterialEditingLibrary.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "PhysicsEngine/BodySetup.h"
#include "StaticMeshAttributes.h"
#include "UObject/SavePackage.h"

DEFINE_LOG_CATEGORY_STATIC(LogVoxelBake, Log, All);

namespace VoxCrafter
{
    bool CanCreatePackage(const FString& Path)
    {
        const FString Name = FPackageName::GetLongPackageAssetName(Path);
        return Path.StartsWith(TEXT("/Game/"), ESearchCase::CaseSensitive) &&
            FPackageName::IsValidLongPackageName(Path) &&
            FPackageName::IsValidObjectPath(Path + TEXT(".") + Name) &&
            !Path.Equals(TEXT("/Game/VoxCrafter/M_VoxelMaster"), ESearchCase::IgnoreCase) &&
            !Name.Equals(TEXT("None"), ESearchCase::IgnoreCase) && !FindPackage(nullptr, *Path) &&
            !FPackageName::DoesPackageExist(Path);
    }

    // At a corner, only weld cells connected by faces among its eight incident cells.
    // This keeps two cubes touching at an edge or point as separate closed shells.
    template<typename Occupancy>
    static uint8 CornerComponent(FIntVector Corner, FIntVector Cell, const Occupancy& Occupied)
    {
        const FIntVector Offset = Corner - Cell;
        uint8 Visited = 0;
        uint8 Pending = 1 << (Offset.X + 2 * Offset.Y + 4 * Offset.Z);
        while (Pending)
        {
            const int32 I = FMath::CountTrailingZeros(static_cast<uint32>(Pending));
            const uint8 Bit = 1 << I;
            Pending &= ~Bit;
            Visited |= Bit;
            for (int32 Axis : {1, 2, 4})
            {
                const int32 J = I ^ Axis;
                if (!((Visited | Pending) & (1 << J)) &&
                    Occupied.Contains(Corner - FIntVector(J & 1, (J >> 1) & 1, J >> 2)))
                {
                    Pending |= 1 << J;
                }
            }
        }
        return Visited;
    }

    static void MakeBoxes(TSet<FIntVector>& Remaining, double Size, FKAggregateGeom& Collision)
    {
        TArray<FIntVector> Cells = Remaining.Array();
        Cells.Sort([](const FIntVector& A, const FIntVector& B)
        {
            if (A.Z != B.Z) return A.Z < B.Z;
            if (A.Y != B.Y) return A.Y < B.Y;
            return A.X < B.X;
        });
        for (const FIntVector& Start : Cells)
        {
            if (!Remaining.Contains(Start)) continue;
            FIntVector End = Start;
            // Expand one complete slab at a time; gaps and internal cavities stay empty.
            for (int32 Axis = 0; Axis < 3; ++Axis)
            {
                auto HasSlab = [&]()
                {
                    for (int32 Y = Start.Y; Y <= End.Y; ++Y)
                    {
                        for (int32 X = Start.X; X <= End.X; ++X)
                        {
                            FIntVector P(X, Y, Start.Z);
                            P[Axis] = End[Axis] + 1;
                            if (!Remaining.Contains(P)) return false;
                            if (Axis == 0) break;
                        }
                    }
                    return true;
                };
                while (HasSlab()) ++End[Axis];
            }
            for (int32 Z = Start.Z; Z <= End.Z; ++Z)
                for (int32 Y = Start.Y; Y <= End.Y; ++Y)
                    for (int32 X = Start.X; X <= End.X; ++X)
                        Remaining.Remove(FIntVector(X, Y, Z));

            FKBoxElem& Box = Collision.BoxElems.AddDefaulted_GetRef();
            Box.Center = FVector(Start + End) * (Size * 0.5);
            Box.X = (End.X - Start.X + 1) * Size;
            Box.Y = (End.Y - Start.Y + 1) * Size;
            Box.Z = (End.Z - Start.Z + 1) * Size;
        }
    }

    bool MakeGeometry(const UVoxelModel& Model, FMeshDescription& Description,
        FStaticMeshAttributes& Attributes, TSet<FIntVector>& Occupied, TArray<int32>* VertexLayers)
    {
        auto Positions = Attributes.GetVertexPositions();
        auto Normals = Attributes.GetVertexInstanceNormals();
        auto Colors = Attributes.GetVertexInstanceColors();
        auto UVs = Attributes.GetVertexInstanceUVs();
        UVs.SetNumChannels(1);
        const FPolygonGroupID Group = Description.CreatePolygonGroup();
        Attributes.GetPolygonGroupMaterialSlotNames()[Group] = SlotName;
        TMap<FIntVector4, FVertexID> Vertices;
        int32 LastLayer = INDEX_NONE;
        bool bValid = true;
        const bool bVisited = VisitFaces(Model, Occupied, [&](const FSurfaceFace& Face)
        {
            if (!bValid) return;
            if (VertexLayers && LastLayer != Face.LayerIndex)
            {
                Vertices.Reset();
                LastLayer = Face.LayerIndex;
            }
            FVertexInstanceID Instances[4];
            const FVector3d Center = FVector3d(Face.Cell) * Model.VoxelSizeCm;
            for (int32 I = 0; I < 4; ++I)
            {
                FIntVector Corner = Face.Cell;
                for (int32 Axis = 0; Axis < 3; ++Axis)
                {
                    // MeshDescription stores float positions. Reject cells that would collapse.
                    const double Coord = Center[Axis];
                    if (FMath::Abs(static_cast<int64>(Face.Cell[Axis])) > (1 << 22) ||
                        FMath::Abs(Coord) + Model.VoxelSizeCm > MAX_flt ||
                        float(Coord - 0.5 * Model.VoxelSizeCm) == float(Coord + 0.5 * Model.VoxelSizeCm))
                    {
                        bValid = false;
                        return;
                    }
                    Corner[Axis] += Face.Points[I][Axis] > Coord;
                }
                const uint8 Component = VertexLayers
                    ? CornerComponent(Corner, Face.Cell, Model.Layers[Face.LayerIndex].Voxels)
                    : CornerComponent(Corner, Face.Cell, Occupied);
                const FIntVector4 Key(Corner.X, Corner.Y, Corner.Z, Component);
                FVertexID& Vertex = Vertices.FindOrAdd(Key, FVertexID(INDEX_NONE));
                if (Vertex == INDEX_NONE)
                {
                    Vertex = Description.CreateVertex();
                    Positions[Vertex] = FVector3f(Face.Points[I]);
                    if (VertexLayers)
                    {
                        const int32 Index = VertexLayers->Add(Face.LayerIndex);
                        check(Index == Vertex.GetValue());
                    }
                }
                const FVertexInstanceID Instance = Description.CreateVertexInstance(Vertex);
                Instances[I] = Instance;
                Normals[Instance] = FVector3f(Face.Normal);
                Colors[Instance] = Face.Color;
                UVs.Set(Instance, 0, FSurfaceFace::UVs[I]);
            }
            const FVertexInstanceID A[] = {Instances[0], Instances[1], Instances[2]};
            const FVertexInstanceID B[] = {Instances[0], Instances[2], Instances[3]};
            Description.CreateTriangle(Group, A);
            Description.CreateTriangle(Group, B);
        }, VertexLayers != nullptr);
        if (!bVisited || !bValid || Occupied.IsEmpty()) return false;
        auto Hardness = Attributes.GetEdgeHardnesses();
        for (FEdgeID Edge : Description.Edges().GetElementIDs())
        {
            const auto Adjacent = Description.GetEdgeConnectedTriangleIDs(Edge);
            if (Adjacent.Num() != 2) return false;
            Hardness[Edge] = Normals[Description.GetTriangleVertexInstances(Adjacent[0])[0]] !=
                             Normals[Description.GetTriangleVertexInstances(Adjacent[1])[0]];
        }
        return true;
    }

    bool MakeStaticGeometry(const UVoxelModel& Model, FMeshDescription& Description, FKAggregateGeom& Collision)
    {
        FStaticMeshAttributes Attributes(Description);
        Attributes.Register();
        TSet<FIntVector> Occupied;
        if (!MakeGeometry(Model, Description, Attributes, Occupied, nullptr)) return false;
        MakeBoxes(Occupied, Model.VoxelSizeCm, Collision);
        return true;
    }
}

UStaticMesh* UVoxelBlueprintLibrary::BakeToStaticMesh(const UVoxelModel* Model, const FString& PackagePath)
{
    check(IsInGameThread());
    const FString Name = FPackageName::GetLongPackageAssetName(PackagePath);
    if (!IsValid(Model) || !VoxCrafter::CanCreatePackage(PackagePath))
    {
        UE_LOG(LogVoxelBake, Warning, TEXT("Expected a valid model and an unused /Game/ package: %s"), *PackagePath);
        return nullptr;
    }
    FMeshDescription Description;
    FKAggregateGeom Collision;
    if (!VoxCrafter::MakeStaticGeometry(*Model, Description, Collision))
    {
        UE_LOG(LogVoxelBake, Warning, TEXT("Cannot bake empty, out-of-range or non-manifold voxel geometry."));
        return nullptr;
    }
    UMaterial* Master = GetOrCreateVoxelMaster();
    const FString File = FPackageName::LongPackageNameToFilename(PackagePath, FPackageName::GetAssetPackageExtension());
    if (!Master || !IFileManager::Get().MakeDirectory(*FPaths::GetPath(File), true))
    {
        UE_LOG(LogVoxelBake, Error, TEXT("Missing voxel material or output directory: %s"), *File);
        return nullptr;
    }
    if (!UMaterialEditingLibrary::HasMaterialUsage(Master, MATUSAGE_GeometryCollections))
    {
        Master->Modify();
        UMaterialEditingLibrary::SetBaseMaterialUsage(Master, MATUSAGE_GeometryCollections);
        Master->MarkPackageDirty();
        UE_LOG(LogVoxelBake, Display, TEXT("Enabled Geometry Collections on existing M_VoxelMaster. Save the material to persist the change."));
    }
    UPackage* Package = CreatePackage(*PackagePath);
    UStaticMesh* Mesh = NewObject<UStaticMesh>(Package, FName(*Name), RF_Public | RF_Standalone | RF_Transactional);
    Mesh->GetStaticMaterials().Emplace(Master, VoxCrafter::SlotName, VoxCrafter::SlotName);
    FMeshBuildSettings& Settings = Mesh->AddSourceModel().BuildSettings;
    Settings.bRecomputeNormals = false;
    Settings.bRecomputeTangents = true;
    Settings.bGenerateLightmapUVs = true;
    Settings.SrcLightmapIndex = 0;
    Settings.DstLightmapIndex = 1;
    Mesh->SetLightMapCoordinateIndex(1);
    Mesh->CreateMeshDescription(0, MoveTemp(Description));
    Mesh->CommitMeshDescription(0);
    Mesh->CreateBodySetup();
    Mesh->GetBodySetup()->AggGeom = MoveTemp(Collision);
    Mesh->SetCustomizedCollision(true);
    TArray<FText> Errors;
    Mesh->Build(true, &Errors);
    for (const FText& Error : Errors)
    {
        UE_LOG(LogVoxelBake, Warning, TEXT("%s"), *Error.ToString());
    }
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    if (!Mesh->HasValidRenderData() || !UPackage::SavePackage(Package, Mesh, *File, Args))
    {
        UE_LOG(LogVoxelBake, Error, TEXT("Failed to build or save %s"), *PackagePath);
        Mesh->ClearFlags(RF_Public | RF_Standalone);
        Mesh->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional);
        Mesh->MarkAsGarbage();
        Package->SetDirtyFlag(false);
        return nullptr;
    }
    FAssetRegistryModule::AssetCreated(Mesh);
    return Mesh;
}
