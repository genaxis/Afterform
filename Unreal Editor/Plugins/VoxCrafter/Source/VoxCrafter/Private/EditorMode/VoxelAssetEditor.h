#pragma once

#include "AssetDefinitionDefault.h"
#include "Factories/Factory.h"
#include "VoxelAssetEditor.generated.h"

UCLASS()
class UAssetDefinition_VoxelModel final : public UAssetDefinitionDefault
{
    GENERATED_BODY()
public:
    virtual FText GetAssetDisplayName() const override;
    virtual TConstArrayView<FAssetCategoryPath> GetAssetCategories() const override;
    virtual TSoftClassPtr<UObject> GetAssetClass() const override;
    virtual FLinearColor GetAssetColor() const override { return FLinearColor(0.04f, 0.62f, 0.9f); }
    virtual EAssetCommandResult OpenAssets(const FAssetOpenArgs& Args) const override;
};

UCLASS()
class UVoxelModelFactory final : public UFactory
{
    GENERATED_BODY()
public:
    UVoxelModelFactory();
    virtual FText GetDisplayName() const override;
    virtual FString GetDefaultNewAssetName() const override { return TEXT("VM_Model"); }
    virtual uint32 GetMenuCategories() const override;
    virtual UObject* FactoryCreateNew(UClass* Class, UObject* Outer, FName Name, EObjectFlags Flags,
        UObject* Context, FFeedbackContext* Warn) override;
};
