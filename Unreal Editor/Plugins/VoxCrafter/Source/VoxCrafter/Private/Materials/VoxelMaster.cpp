#include "VoxelBlueprintLibrary.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Factories/MaterialFactoryNew.h"
#include "HAL/FileManager.h"
#include "MaterialEditingLibrary.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionVertexColor.h"
#include "Misc/App.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "UObject/SavePackage.h"

DEFINE_LOG_CATEGORY_STATIC(LogVoxelMaster, Log, All);

namespace
{
    using FGraph = UMaterialEditingLibrary;

    UMaterialExpressionScalarParameter* AddScalar(UMaterial* Material, FName Name, float Value, int32 Y)
    {
        auto* Node = Cast<UMaterialExpressionScalarParameter>(
            FGraph::CreateMaterialExpression(Material, UMaterialExpressionScalarParameter::StaticClass(), -450, Y));
        if (Node)
        {
            Node->ParameterName = Name;
            Node->DefaultValue = Value;
        }
        return Node;
    }

    bool BuildGraph(UMaterial* Material)
    {
        auto* Vertex = FGraph::CreateMaterialExpression(Material, UMaterialExpressionVertexColor::StaticClass(), -450, -250);
        auto* Metallic = AddScalar(Material, TEXT("Metallic"), 0.0f, 0);
        auto* Roughness = AddScalar(Material, TEXT("Roughness"), 0.7f, 180);
        if (!Vertex || !Metallic || !Roughness ||
            !FGraph::ConnectMaterialProperty(Vertex, TEXT(""), MP_BaseColor) ||
            !FGraph::ConnectMaterialProperty(Metallic, TEXT(""), MP_Metallic) ||
            !FGraph::ConnectMaterialProperty(Roughness, TEXT(""), MP_Roughness))
        {
            return false;
        }
        FGraph::SetBaseMaterialUsage(Material, MATUSAGE_SkeletalMesh);
        FGraph::SetBaseMaterialUsage(Material, MATUSAGE_GeometryCollections);
        const TArray<FString> Errors = FGraph::RecompileMaterial(Material);
        for (const FString& Error : Errors)
        {
            UE_LOG(LogVoxelMaster, Error, TEXT("%s"), *Error);
        }
        return Errors.IsEmpty() && FGraph::HasMaterialUsage(Material, MATUSAGE_SkeletalMesh)
            && FGraph::HasMaterialUsage(Material, MATUSAGE_GeometryCollections);
    }
}

UMaterial* UVoxelBlueprintLibrary::GetOrCreateVoxelMaster()
{
    check(IsInGameThread());
    const FString Name = TEXT("M_VoxelMaster");
    const FString PackageName = TEXT("/Game/VoxCrafter/") + Name;
    const FString ObjectPath = PackageName + TEXT(".") + Name;
    if (UObject* Existing = FindObject<UObject>(nullptr, *ObjectPath))
    {
        if (!Existing->IsA<UMaterial>())
        {
            UE_LOG(LogVoxelMaster, Error, TEXT("Asset name occupied: %s"), *ObjectPath);
        }
        return Cast<UMaterial>(Existing);
    }
    if (FPackageName::DoesPackageExist(PackageName))
    {
        UMaterial* Existing = LoadObject<UMaterial>(nullptr, *ObjectPath);
        if (!Existing)
        {
            UE_LOG(LogVoxelMaster, Error, TEXT("Cannot load %s; existing package preserved."), *ObjectPath);
        }
        return Existing;
    }

    if (!FApp::CanEverRender())
    {
        UE_LOG(LogVoxelMaster, Warning, TEXT("Creating M_VoxelMaster requires rendering. Use -AllowCommandletRendering without -NullRHI."));
        return nullptr;
    }
    const FString File = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
    if (!IFileManager::Get().MakeDirectory(*FPaths::GetPath(File), true))
    {
        UE_LOG(LogVoxelMaster, Error, TEXT("Cannot create material directory for %s"), *File);
        return nullptr;
    }
    UPackage* Package = CreatePackage(*PackageName);
    auto* Factory = NewObject<UMaterialFactoryNew>();
    auto* Material = Cast<UMaterial>(Factory->FactoryCreateNew(UMaterial::StaticClass(), Package, FName(*Name),
        RF_Public | RF_Standalone | RF_Transactional, nullptr, GWarn));
    if (!Material || !BuildGraph(Material))
    {
        UE_LOG(LogVoxelMaster, Error, TEXT("Failed to build %s"), *ObjectPath);
        if (Material)
        {
            Material->ClearFlags(RF_Public | RF_Standalone);
            Material->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional);
            Material->MarkAsGarbage();
        }
        return nullptr;
    }
    FAssetRegistryModule::AssetCreated(Material);
    Material->MarkPackageDirty();
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    if (!UPackage::SavePackage(Package, Material, *File, Args))
    {
        UE_LOG(LogVoxelMaster, Error, TEXT("Material is available in memory only. Save manually: %s"), *File);
    }
    return Material;
}
