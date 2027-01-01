#include "Baking/VoxelSkeletalMesh.h"
#include "Baking/VoxelBake.h"
#include "VoxelBlueprintLibrary.h"
#include "Animation/Skeleton.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "BoneWeights.h"
#include "Engine/SkeletalMesh.h"
#include "HAL/FileManager.h"
#include "MaterialEditingLibrary.h"
#include "Materials/Material.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "ReferenceSkeleton.h"
#include "Rendering/SkeletalMeshModel.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "SkeletalMeshAttributes.h"
#include "SkinnedAssetCompiler.h"
#include "UObject/SavePackage.h"

DEFINE_LOG_CATEGORY_STATIC(LogVoxelRig, Log, All);

namespace VoxCrafter
{
    bool MakeSkeletalGeometry(const UVoxelModel& Model, FMeshDescription& Description, FReferenceSkeleton& Reference)
    {
        if (Model.Layers.IsEmpty() || Model.Layers.Num() >= MAX_uint16 ||
            !FMath::IsFinite(Model.VoxelSizeCm) || Model.VoxelSizeCm <= 0)
        {
            return false;
        }
        FSkeletalMeshAttributes Attr(Description);
        Attr.Register();
        TArray<int32> Order;
        if (!Model.BoneOrder(Order)) return false;
        TMap<FName, int32> Bones;
        TArray<int32> BoneForLayer;
        BoneForLayer.SetNum(Model.Layers.Num());
        {
            FReferenceSkeletonModifier Modifier(Reference, nullptr);
            auto AddBone = [&](FName Name, int32 Parent, const FTransform& Pose)
            {
                Bones.Add(Name, Reference.GetRawBoneNum());
                Modifier.Add(FMeshBoneInfo(Name, Name.ToString(), Parent), Pose);
                const FBoneID ID = Attr.CreateBone();
                Attr.GetBoneNames()[ID] = Name;
                Attr.GetBoneParentIndices()[ID] = Parent;
                Attr.GetBonePoses()[ID] = Pose;
            };
            AddBone(TEXT("Root"), INDEX_NONE, FTransform::Identity);
            for (int32 LayerIndex : Order)
            {
                const FVoxelLayer& Layer = Model.Layers[LayerIndex];
                const FVector Pivot = Layer.Pivot * Model.VoxelSizeCm;
                if (Layer.Name.IsNone() || Bones.Contains(Layer.Name) ||
                    Layer.Name.ToString().TrimStartAndEnd().IsEmpty() || Pivot.ContainsNaN() ||
                    Pivot.GetAbsMax() > MAX_flt)
                {
                    return false;
                }
                const int32 Parent = Bones.FindChecked(Layer.Parent);
                const FVector ParentPivot = Parent ? Model.Layers[Order[Parent-1]].Pivot * Model.VoxelSizeCm : FVector::ZeroVector;
                const FVector Local = Pivot - ParentPivot;
                if (Local.GetAbsMax() > MAX_flt) return false;
                BoneForLayer[LayerIndex] = Reference.GetRawBoneNum();
                AddBone(Layer.Name, Parent, FTransform(Local));
            }
        }
        TSet<FIntVector> Occupied;
        TArray<int32> VertexLayers;
        if (!MakeGeometry(Model, Description, Attr, Occupied, &VertexLayers)) return false;

        auto Weights = Attr.GetVertexSkinWeights();
        for (FVertexID Vertex : Description.Vertices().GetElementIDs())
        {
            const int32 Bone = BoneForLayer[VertexLayers[Vertex.GetValue()]];
            const UE::AnimationCore::FBoneWeight Influence(Bone, 1.0f);
            Weights.Set(Vertex, MakeArrayView(&Influence, 1));
        }
        return true;
    }

    static bool BuildRig(USkeletalMesh* Mesh, USkeleton* Skeleton, UMaterial* Master,
        const FReferenceSkeleton& Reference, FMeshDescription&& Description)
    {
        Mesh->SetRefSkeleton(Reference);
        Mesh->SetSkeleton(Skeleton);
        if (!Skeleton->MergeAllBonesToBoneTree(Mesh, false)) return false;
        Mesh->CalculateInvRefMatrices();
        Mesh->SetMaterials({FSkeletalMaterial(Master, SlotName, SlotName)});
        Mesh->SetNumSourceModels(1);
        auto& Source = Mesh->GetSourceModel(0);
        // The default reduction can collapse coincident faces with different bone weights.
        Source.ReductionSettings.NumOfTrianglesPercentage = 1.0f;
        Source.ReductionSettings.NumOfVertPercentage = 1.0f;
        Source.bHasBeenSimplified = false;
        auto& Settings = Source.BuildSettings;
        Settings.bRecomputeNormals = false;
        Settings.bRecomputeTangents = true;
        Settings.bUseMikkTSpace = true;
        if (Mesh->GetImportedModel()->LODModels.IsEmpty())
        {
            Mesh->GetImportedModel()->LODModels.Add(new FSkeletalMeshLODModel());
        }
        const int32 ExpectedTriangles = Description.Triangles().Num();
        if (!Mesh->CreateMeshDescription(0, MoveTemp(Description)) || !Mesh->CommitMeshDescription(0))
        {
            return false;
        }
        Mesh->SetHasVertexColors(true);
        Mesh->SetVertexColorGuid(FGuid::NewGuid());
        Mesh->Build();
        USkinnedAsset* Assets[] = {Mesh};
        FSkinnedAssetCompilingManager::Get().FinishCompilation(Assets);
        const FSkeletalMeshRenderData* Render = Mesh->GetResourceForRendering();
        if (!Render || Render->LODRenderData.IsEmpty() || !Render->LODRenderData[0].GetNumVertices())
        {
            return false;
        }
        int32 ActualTriangles = 0;
        for (const auto& Section : Render->LODRenderData[0].RenderSections)
        {
            ActualTriangles += Section.NumTriangles;
        }
        if (ActualTriangles != ExpectedTriangles)
        {
            UE_LOG(LogVoxelRig, Error, TEXT("LOD 0 changed topology during build: expected %d triangles, got %d."),
                ExpectedTriangles, ActualTriangles);
            return false;
        }
        Skeleton->SetPreviewMesh(Mesh);
        return true;
    }

    static bool SaveRig(USkeletalMesh* Mesh, USkeleton* Skeleton, const FString& MeshFile, const FString& SkeletonFile)
    {
        FSavePackageArgs Args;
        Args.TopLevelFlags = RF_Public | RF_Standalone;
        if (!UPackage::SavePackage(Skeleton->GetPackage(), Skeleton, *SkeletonFile, Args)) return false;
        if (!UPackage::SavePackage(Mesh->GetPackage(), Mesh, *MeshFile, Args))
        {
            // Both paths were unused before this operation.
            if (!IFileManager::Get().Delete(*SkeletonFile))
            {
                UE_LOG(LogVoxelRig, Error, TEXT("Failed to remove incomplete skeleton: %s"), *SkeletonFile);
            }
            return false;
        }
        FAssetRegistryModule::AssetCreated(Skeleton);
        FAssetRegistryModule::AssetCreated(Mesh);
        return true;
    }
}

USkeletalMesh* UVoxelBlueprintLibrary::BakeToSkeletalMesh(const UVoxelModel* Model, const FString& PackagePath)
{
    check(IsInGameThread());
    const FString SkeletonPath = PackagePath + TEXT("_Skeleton");
    if (!IsValid(Model) || !VoxCrafter::CanCreatePackage(PackagePath) || !VoxCrafter::CanCreatePackage(SkeletonPath))
    {
        UE_LOG(LogVoxelRig, Warning, TEXT("Expected a model and two unused /Game/ paths: %s, %s"), *PackagePath, *SkeletonPath);
        return nullptr;
    }
    FMeshDescription Description;
    FReferenceSkeleton Reference;
    if (!VoxCrafter::MakeSkeletalGeometry(*Model, Description, Reference))
    {
        UE_LOG(LogVoxelRig, Warning, TEXT("Check voxel geometry, layer names and pivots. Root is reserved."));
        return nullptr;
    }
    const FString Extension = FPackageName::GetAssetPackageExtension();
    const FString MeshFile = FPackageName::LongPackageNameToFilename(PackagePath, Extension);
    const FString SkeletonFile = FPackageName::LongPackageNameToFilename(SkeletonPath, Extension);
    UMaterial* Master = GetOrCreateVoxelMaster();
    if (!Master || !IFileManager::Get().MakeDirectory(*FPaths::GetPath(MeshFile), true))
    {
        UE_LOG(LogVoxelRig, Error, TEXT("Missing material or invalid destination: %s"), *MeshFile);
        return nullptr;
    }
    if (!UMaterialEditingLibrary::HasMaterialUsage(Master, MATUSAGE_SkeletalMesh))
    {
        Master->Modify();
        UMaterialEditingLibrary::SetBaseMaterialUsage(Master, MATUSAGE_SkeletalMesh);
        Master->MarkPackageDirty();
    }
    const EObjectFlags Flags = RF_Public | RF_Standalone | RF_Transactional;
    auto* Skeleton = NewObject<USkeleton>(CreatePackage(*SkeletonPath),
        FName(*FPackageName::GetLongPackageAssetName(SkeletonPath)), Flags);
    auto* Mesh = NewObject<USkeletalMesh>(CreatePackage(*PackagePath),
        FName(*FPackageName::GetLongPackageAssetName(PackagePath)), Flags);
    if (!VoxCrafter::BuildRig(Mesh, Skeleton, Master, Reference, MoveTemp(Description)) ||
        !VoxCrafter::SaveRig(Mesh, Skeleton, MeshFile, SkeletonFile))
    {
        UE_LOG(LogVoxelRig, Error, TEXT("Could not build or save %s"), *PackagePath);
        UObject* Failed[] = {Mesh, Skeleton};
        for (UObject* Asset : Failed)
        {
            UPackage* Package = Asset->GetPackage();
            Asset->ClearFlags(RF_Public | RF_Standalone);
            Asset->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional);
            Asset->MarkAsGarbage();
            Package->SetDirtyFlag(false);
        }
        return nullptr;
    }
    return Mesh;
}
