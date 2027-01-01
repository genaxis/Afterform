#include "Modules/ModuleManager.h"
#include "Misc/CoreDelegates.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Containers/Ticker.h"
#include "VoxelBlueprintLibrary.h"
#include "Baking/VoxelBake.h"
#include "AssetToolsModule.h"
#include "ContentBrowserMenuContexts.h"
#include "Editor.h"
#include "EditorMode/VoxCrafterMode.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "Misc/MessageDialog.h"
#include "ToolMenus.h"
#include "Styling/AppStyle.h"
#include "Preview/VoxelThumbnail.h"
#include "ThumbnailRendering/ThumbnailManager.h"

#define LOCTEXT_NAMESPACE "VoxCrafter"

class FVoxCrafterModule final : public IModuleInterface
{
public:
    virtual void StartupModule() override
    {
        if (GIsEditor && !IsRunningCommandlet())
        {
            UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateRaw(
                this, &FVoxCrafterModule::RegisterMenus));
            InitHandle = FCoreDelegates::GetOnPostEngineInit().AddLambda([this]
            {
                UThumbnailManager::Get().RegisterCustomRenderer(UVoxelModel::StaticClass(),UVoxelThumbnail::StaticClass());
                // DataValidation registers Blueprint validators in OnFilesLoaded.
                // Save on a subsequent tick, outside that delegate's broadcast.
                MaterialTick = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([](float)
                {
                    if (IsEngineExitRequested()) return false;
                    if (IAssetRegistry::GetChecked().IsLoadingAssets()) return true;
                    UVoxelBlueprintLibrary::GetOrCreateVoxelMaster();
                    return false;
                }));
            });
        }
    }

    virtual void ShutdownModule() override
    {
        if (UObjectInitialized() && GIsEditor && !IsRunningCommandlet())
            if (auto* Thumbnails = UThumbnailManager::TryGet()) Thumbnails->UnregisterCustomRenderer(UVoxelModel::StaticClass());
        FTSTicker::RemoveTicker(MaterialTick);
        FCoreDelegates::GetOnPostEngineInit().Remove(InitHandle);
        UToolMenus::UnRegisterStartupCallback(this);
        UToolMenus::UnregisterOwner(this);
    }

private:
    static void BakeSkeletal(FAssetData Asset)
    {
        const FString Base = TEXT("/Game/VoxCrafter/Meshes/SK_") + Asset.AssetName.ToString();
        FString Path = Base;
        for (int32 Index = 1; Index <= 10000; ++Index)
        {
            if (VoxCrafter::CanCreatePackage(Path) && VoxCrafter::CanCreatePackage(Path + TEXT("_Skeleton"))) break;
            Path = FString::Printf(TEXT("%s_%d"), *Base, Index);
        }
        auto* Mesh = UVoxelBlueprintLibrary::BakeToSkeletalMesh(Cast<UVoxelModel>(Asset.GetAsset()), Path);
        if (!Mesh)
        {
            FMessageDialog::Open(EAppMsgType::Ok, LOCTEXT("RigFailed",
                "Could not bake the skeletal mesh. Check the Output Log for details."));
            return;
        }
        GEditor->SyncBrowserToObject(Mesh);
        GEditor->GetEditorSubsystem<UAssetEditorSubsystem>()->OpenEditorForAsset(Mesh);
    }

    static void BakeStatic(FAssetData Asset)
    {
        FString PackagePath, AssetName;
        const FString Base = TEXT("/Game/VoxCrafter/Meshes/SM_") + Asset.AssetName.ToString();
        FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools").Get()
            .CreateUniqueAssetName(Base, TEXT(""), PackagePath, AssetName);
        if (UStaticMesh* Mesh = UVoxelBlueprintLibrary::BakeToStaticMesh(Cast<UVoxelModel>(Asset.GetAsset()), PackagePath))
        {
            GEditor->SyncBrowserToObject(Mesh);
        }
        else
        {
            FMessageDialog::Open(EAppMsgType::Ok, LOCTEXT("BakeFailed",
                "Could not bake the voxel model. Check the Output Log for details."));
        }
    }

    void RegisterMenus()
    {
        FToolMenuOwnerScoped Owner(this);
        const auto Open = FToolMenuExecuteAction::CreateLambda([](const FToolMenuContext&) { VoxCrafter::OpenWorkspace(); });
        const FText Title = LOCTEXT("OpenEditor", "VoxCrafter");
        const FText Tip = LOCTEXT("OpenEditorTip", "Open the standalone VoxCrafter asset editor.");
        const FSlateIcon Icon(FAppStyle::GetAppStyleSetName(), "ClassIcon.StaticMesh");
        UToolMenus::Get()->ExtendMenu("LevelEditor.MainMenu.Window")->FindOrAddSection("VoxCrafter")
            .AddMenuEntry("OpenVoxCrafter", Title, Tip, Icon, Open);
        UToolMenu* Menu = UToolMenus::Get()->ExtendMenu("ContentBrowser.AssetContextMenu");
        Menu->FindOrAddSection("GetAssetActions").AddDynamicEntry("VoxCrafterActions",
            FNewToolMenuSectionDelegate::CreateLambda([](FToolMenuSection& Section)
            {
                const auto* Context = Section.FindContext<UContentBrowserAssetContextMenuContext>();
                if (!Context || Context->SelectedAssets.Num() != 1) return;
                const FAssetData& Asset = Context->SelectedAssets[0];
                if (Asset.AssetClassPath != UVoxelModel::StaticClass()->GetClassPathName()) return;
                Section.AddMenuEntry("VoxCrafterEdit", LOCTEXT("EditVoxels", "Edit in VoxCrafter"),
                    LOCTEXT("EditTip", "Open this voxel model in a dedicated editor."), FSlateIcon(),
                    FUIAction(FExecuteAction::CreateLambda([Asset]
                    {
                        GEditor->GetEditorSubsystem<UAssetEditorSubsystem>()->OpenEditorForAsset(Asset.GetAsset());
                    })));
                Section.AddMenuEntry("VoxCrafterBakeStatic", LOCTEXT("BakeStatic", "Bake to Static Mesh"),
                    LOCTEXT("BakeStaticTip", "Save a new Static Mesh in /Game/VoxCrafter/Meshes."),
                    FSlateIcon(), FUIAction(FExecuteAction::CreateStatic(&FVoxCrafterModule::BakeStatic, Asset)));
                Section.AddMenuEntry("VoxCrafterBakeSkeletal", LOCTEXT("BakeSkeletal", "Bake to Skeletal Mesh"),
                    LOCTEXT("BakeSkeletalTip", "Save a mesh and skeleton with one rigid bone per layer, then open the mesh editor."),
                    FSlateIcon(), FUIAction(FExecuteAction::CreateStatic(&FVoxCrafterModule::BakeSkeletal, Asset)));
            }));
    }

    FDelegateHandle InitHandle;
    FTSTicker::FDelegateHandle MaterialTick;
};

IMPLEMENT_MODULE(FVoxCrafterModule, VoxCrafter)

#undef LOCTEXT_NAMESPACE
