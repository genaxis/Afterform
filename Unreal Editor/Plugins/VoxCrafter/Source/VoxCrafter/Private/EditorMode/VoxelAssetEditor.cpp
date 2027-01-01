#include "EditorMode/VoxelAssetEditor.h"
#include "EditorMode/VoxCrafterMode.h"
#include "Editor.h"
#include "AssetTypeCategories.h"
#include "PreviewScene.h"
#include "Components/DirectionalLightComponent.h"
#include "SEditorViewport.h"
#include "Toolkits/AssetEditorToolkit.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "Widgets/Docking/SDockTab.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Text/STextBlock.h"
#include "Misc/MessageDialog.h"
#include "Framework/Commands/GenericCommands.h"
#include "UObject/StrongObjectPtr.h"

#define LOCTEXT_NAMESPACE "VoxCrafterAsset"

namespace VoxCrafter
{
    class FModelClient final : public FEditorViewportClient
    {
        TStrongObjectPtr<UVoxCrafterMode> State;
    public:
        FModelClient(FPreviewScene* Scene, UVoxCrafterMode* Mode, TWeakPtr<SEditorViewport> Widget)
            : FEditorViewportClient(nullptr, Scene, Widget), State(Mode)
        {
            SetViewRotation(FRotator(-30, 45, 0));
            SetViewMode(VMI_Lit);
            EngineShowFlags.SetGrid(false);
            EngineShowFlags.SetSelectionOutline(false);
            // Editor overlays and hard voxel edges must use the same projection each frame.
            EngineShowFlags.SetTemporalAA(false);
            EngineShowFlags.SetMotionBlur(false);
            EngineShowFlags.SetEyeAdaptation(false);
            EngineShowFlags.SetDynamicShadows(false);
            EngineShowFlags.SetScreenSpaceReflections(false);
            SetRealtime(false);
            OverrideNearClipPlane(0.1f);
        }

        virtual FLinearColor GetBackgroundColor() const override { return State->Background; }
        virtual void Draw(const FSceneView* View, FPrimitiveDrawInterface* PDI) override
        {
            FEditorViewportClient::Draw(View, PDI);
            State->Render(View, Viewport, PDI);
        }
        virtual bool InputKey(const FInputKeyEventArgs& Args) override
        {
            if (Args.Key == EKeys::F && Args.Event == IE_Pressed && !IsCtrlPressed())
            {
                State->Focus();
                return true;
            }
            if (State->InputKey(this, Viewport, Args.Key, Args.Event))
            {
                Invalidate(false, false);
                return true;
            }
            return FEditorViewportClient::InputKey(Args);
        }
        virtual void MouseMove(FViewport* V, int32 X, int32 Y) override
        {
            if (!State->MouseMove(this, V, X, Y)) FEditorViewportClient::MouseMove(V, X, Y);
        }
        virtual void CapturedMouseMove(FViewport* V, int32 X, int32 Y) override
        {
            if (!State->MouseMove(this, V, X, Y)) FEditorViewportClient::CapturedMouseMove(V, X, Y);
        }
        virtual void MouseLeave(FViewport* V) override
        {
            State->MouseLeave(this, V);
            FEditorViewportClient::MouseLeave(V);
        }
        virtual void LostFocus(FViewport* V) override
        {
            State->EndStroke();
            State->CancelDrag();
            FEditorViewportClient::LostFocus(V);
        }
    };

    class SModelViewport final : public SEditorViewport
    {
        TSharedPtr<FPreviewScene> Scene;
        UVoxCrafterMode* State = nullptr;
    public:
        SLATE_BEGIN_ARGS(SModelViewport) {}
        SLATE_END_ARGS()
        void Construct(const FArguments&, TSharedRef<FPreviewScene> InScene, UVoxCrafterMode* InMode)
        {
            State = InMode;
            Scene = InScene;
            SEditorViewport::Construct(SEditorViewport::FArguments());
            State->ViewClient = GetViewportClient();
            State->Focus();
        }
        virtual TSharedRef<FEditorViewportClient> MakeEditorViewportClient() override
        {
            return MakeShared<FModelClient>(Scene.Get(), State, SharedThis(this));
        }
    };

    static const FName ModelTab(TEXT("VoxCrafter.Model"));
    static const FName ToolsTab(TEXT("VoxCrafter.Tools"));
    static const FName LayersTab(TEXT("VoxCrafter.Layers"));
    static const FName PaletteTab(TEXT("VoxCrafter.Palette"));
    static const FName PropertiesTab(TEXT("VoxCrafter.Properties"));
    static const FName ModelingTab(TEXT("VoxCrafter.Modeling"));

    class FModelEditor final : public FAssetEditorToolkit
    {
        TSharedRef<FPreviewScene> Scene = MakeShared<FPreviewScene>(FPreviewScene::ConstructionValues()
            .SetEditor(true).SetTransactional(false).ShouldSimulatePhysics(false).AllowAudioPlayback(false)
            .SetLightRotation(FRotator(-50,25,0)));
        TStrongObjectPtr<UVoxCrafterMode> State{NewObject<UVoxCrafterMode>()};
        TSharedPtr<SModelViewport> View;
        TMap<FName,TSharedPtr<SWidget>> Panels;

        TSharedRef<SDockTab> Spawn(const FSpawnTabArgs& Args)
        {
            return SNew(SDockTab)[Panels.FindChecked(Args.GetTabId().TabType).ToSharedRef()];
        }

        TSharedRef<SWidget> MakeViewport()
        {
            auto Bar = SNew(SHorizontalBox);
            auto Add = [&](FText Text, ELevelViewportType Type)
            {
                Bar->AddSlot().AutoWidth().Padding(1)
                [
                    SNew(SButton).Text(Text)
                    .ButtonColorAndOpacity_Lambda([Weak=State->ViewClient,Type]
                    {
                        auto C = Weak.Pin();
                        return C && C->GetViewportType()==Type ? FLinearColor(.04f,.4f,.7f) : FLinearColor::White;
                    })
                    .OnClicked_Lambda([Weak=TWeakObjectPtr<UVoxCrafterMode>(State.Get()),Type]
                    {
                        if (Weak.IsValid()) Weak->Projection(Type);
                        return FReply::Handled();
                    })
                ];
            };
            Add(LOCTEXT("Perspective","Perspective"),LVT_Perspective);
            Add(LOCTEXT("Top","Top"),LVT_OrthoTop);
            Add(LOCTEXT("Front","Front"),LVT_OrthoFront);
            Add(LOCTEXT("Left","Left"),LVT_OrthoLeft);
            Bar->AddSlot().AutoWidth().Padding(6,1)[SNew(SButton).Text(LOCTEXT("Focus","Focus  F"))
                .OnClicked_Lambda([Weak=TWeakObjectPtr<UVoxCrafterMode>(State.Get())]
                {
                    if (Weak.IsValid()) Weak->Focus();
                    return FReply::Handled();
                })];
            return SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight().Padding(4)[Bar]
            + SVerticalBox::Slot().FillHeight(1)[View.ToSharedRef()]
            + SVerticalBox::Slot().AutoHeight().Padding(8,4)
                [SNew(STextBlock).Text_UObject(State.Get(),&UVoxCrafterMode::Stats)]
            + SVerticalBox::Slot().AutoHeight().Padding(8,0,8,4)
            [
                SNew(STextBlock).ColorAndOpacity(FSlateColor::UseSubduedForeground())
                    .Text_Lambda([Weak=TWeakObjectPtr<UVoxCrafterMode>(State.Get())]{return Weak.IsValid() ? Weak->Status : FText::GetEmpty();})
            ];
        }

        bool SaveDraft()
        {
            const FString Path = ChooseModelPath();
            if (Path.IsEmpty()) return false;
            auto* Original = State->Document();
            auto* Asset = UVoxelBlueprintLibrary::SaveModelAs(Original, Path);
            if (!Asset)
            {
                State->Status = LOCTEXT("Failed", "Choose an unused path under /Game/.");
                return false;
            }
            AddEditingObject(Asset);
            RemoveEditingObject(Original);
            State->SetDocument(Asset);
            State->Status = LOCTEXT("Saved", "Model saved.");
            return true;
        }

    public:
        virtual ~FModelEditor() override { State->Exit(); }
        UVoxCrafterMode* GetState() const { return State.Get(); }
        virtual FName GetToolkitFName() const override { return TEXT("VoxCrafter"); }
        virtual FText GetBaseToolkitName() const override { return LOCTEXT("Title","VoxCrafter"); }
        virtual FText GetToolkitName() const override
        {
            if (State->Document() && State->Document()->IsAsset()) return FAssetEditorToolkit::GetToolkitName();
            return State->bModified ? LOCTEXT("DraftDirty","VoxCrafter — Untitled *") : LOCTEXT("Draft","VoxCrafter — Untitled");
        }
        virtual FString GetWorldCentricTabPrefix() const override { return TEXT("VoxCrafter"); }
        virtual FLinearColor GetWorldCentricTabColorScale() const override { return FLinearColor(0.04f,0.62f,0.9f); }
        virtual void RegisterTabSpawners(const TSharedRef<FTabManager>& Manager) override
        {
            FAssetEditorToolkit::RegisterTabSpawners(Manager);
            const auto Group = Manager->AddLocalWorkspaceMenuCategory(GetBaseToolkitName());
            auto Register = [&](FName Id, FText Title)
            {
                Manager->RegisterTabSpawner(Id, FOnSpawnTab::CreateSP(this, &FModelEditor::Spawn))
                    .SetDisplayName(Title).SetGroup(Group);
            };
            Register(ModelTab,LOCTEXT("Viewport","Viewport"));
            Register(ToolsTab,LOCTEXT("Tools","Tools"));
            Register(LayersTab,LOCTEXT("Layers","Layers"));
            Register(PaletteTab,LOCTEXT("Palette","Palette"));
            Register(PropertiesTab,LOCTEXT("Properties","Properties"));
            Register(ModelingTab,LOCTEXT("Modeling","Modeling"));
        }
        virtual void UnregisterTabSpawners(const TSharedRef<FTabManager>& Manager) override
        {
            for (auto Id : {ModelTab,ToolsTab,LayersTab,PaletteTab,PropertiesTab,ModelingTab}) Manager->UnregisterTabSpawner(Id);
            FAssetEditorToolkit::UnregisterTabSpawners(Manager);
        }
        virtual void SaveAsset_Execute() override
        {
            if (!State->Document()) return;
            if (!State->Document()->IsAsset()) SaveDraft();
            else FAssetEditorToolkit::SaveAsset_Execute();
        }
        virtual bool CanSaveAssetAs() const override { return State->Document() && State->Document()->IsAsset(); }
        virtual bool OnRequestClose(EAssetEditorCloseReason Reason) override
        {
            State->EndStroke();
            if (State->Document() && !State->Document()->IsAsset() && State->bModified)
            {
                const auto Answer = FMessageDialog::Open(EAppMsgType::YesNoCancel,
                    LOCTEXT("SaveBeforeClose","Save the untitled voxel model before closing?"));
                if (Answer == EAppReturnType::Cancel || (Answer == EAppReturnType::Yes && !SaveDraft())) return false;
                State->bModified = false;
            }
            return FAssetEditorToolkit::OnRequestClose(Reason);
        }

        void Init(UVoxelModel* Model)
        {
            // A soft opposing light keeps the underside readable while orbiting.
            Scene->DirectionalLight->SetForwardShadingPriority(1);
            auto* Fill = NewObject<UDirectionalLightComponent>(GetTransientPackage(),NAME_None,RF_Transient);
            Fill->SetMobility(EComponentMobility::Movable);
            Fill->SetCastShadows(false);
            Fill->SetIntensity(1.3f);
            Scene->AddComponent(Fill,FTransform(FRotator(35,-125,0)));
            State->PreviewWorld = Scene->GetWorld();
            State->SetDocument(Model);
            State->Save.BindSP(this, &FModelEditor::SaveAsset_Execute);
            View = SNew(SModelViewport, Scene, State.Get());
            Panels.Add(ModelTab,MakeViewport());
            Panels.Add(ToolsTab,MakePanel(State.Get(),EPanel::Tools));
            Panels.Add(LayersTab,MakePanel(State.Get(),EPanel::Layers));
            Panels.Add(PaletteTab,MakePanel(State.Get(),EPanel::Palette));
            Panels.Add(PropertiesTab,MakePanel(State.Get(),EPanel::Properties));
            Panels.Add(ModelingTab,MakePanel(State.Get(),EPanel::Modeling));
            const auto Layout = FTabManager::NewLayout("VoxCrafter_Asset_v3")
                ->AddArea(FTabManager::NewPrimaryArea()->SetOrientation(Orient_Horizontal)
                    ->Split(FTabManager::NewStack()->SetSizeCoefficient(.14f)->AddTab(ToolsTab,ETabState::OpenedTab))
                    ->Split(FTabManager::NewStack()->SetSizeCoefficient(.59f)->AddTab(ModelTab,ETabState::OpenedTab))
                    ->Split(FTabManager::NewSplitter()->SetOrientation(Orient_Vertical)->SetSizeCoefficient(.27f)
                        ->Split(FTabManager::NewStack()->SetSizeCoefficient(.54f)->AddTab(LayersTab,ETabState::OpenedTab)
                            ->AddTab(ModelingTab,ETabState::OpenedTab)->SetForegroundTab(LayersTab))
                        ->Split(FTabManager::NewStack()->SetSizeCoefficient(.46f)
                            ->AddTab(PropertiesTab,ETabState::OpenedTab)->AddTab(PaletteTab,ETabState::OpenedTab)
                            ->SetForegroundTab(PropertiesTab))));
            InitAssetEditor(EToolkitMode::Standalone, nullptr, TEXT("VoxCrafterEditor"), Layout, true, true, Model);
            GetToolkitCommands()->MapAction(FGenericCommands::Get().Undo,
                FExecuteAction::CreateLambda([] { GEditor->UndoTransaction(); }),
                FCanExecuteAction::CreateLambda([] { return !GEditor->IsTransactionActive(); }));
            GetToolkitCommands()->MapAction(FGenericCommands::Get().Redo,
                FExecuteAction::CreateLambda([] { GEditor->RedoTransaction(); }),
                FCanExecuteAction::CreateLambda([] { return !GEditor->IsTransactionActive(); }));
        }
    };

    static TWeakPtr<FModelEditor> Workspace;
    void OpenWorkspace()
    {
        if (auto Current = Workspace.Pin())
        {
            Current->FocusWindow(Current->GetState()->Document());
            return;
        }
        auto Editor = MakeShared<FModelEditor>();
        Workspace = Editor;
        Editor->Init(UVoxelBlueprintLibrary::CreateModel());
    }

    UVoxCrafterMode* WorkspaceState()
    {
        auto Current = Workspace.Pin();
        return Current ? Current->GetState() : nullptr;
    }
}

FText UAssetDefinition_VoxelModel::GetAssetDisplayName() const { return LOCTEXT("Asset","Voxel Model"); }
TConstArrayView<FAssetCategoryPath> UAssetDefinition_VoxelModel::GetAssetCategories() const
{
    static const FAssetCategoryPath Categories[] = { EAssetCategoryPaths::Basic };
    return Categories;
}

UVoxelModelFactory::UVoxelModelFactory()
{
    SupportedClass = UVoxelModel::StaticClass();
    bCreateNew = true;
    bEditAfterNew = true;
}
FText UVoxelModelFactory::GetDisplayName() const { return LOCTEXT("Create","VoxCrafter — Voxel Model"); }
uint32 UVoxelModelFactory::GetMenuCategories() const { return EAssetTypeCategories::Basic; }
UObject* UVoxelModelFactory::FactoryCreateNew(UClass* Class, UObject* Outer, FName Name, EObjectFlags Flags,
    UObject*, FFeedbackContext*)
{
    return NewObject<UVoxelModel>(Outer, Class, Name, Flags | RF_Transactional);
}
TSoftClassPtr<UObject> UAssetDefinition_VoxelModel::GetAssetClass() const { return UVoxelModel::StaticClass(); }
EAssetCommandResult UAssetDefinition_VoxelModel::OpenAssets(const FAssetOpenArgs& Args) const
{
    for (UVoxelModel* Model : Args.LoadObjects<UVoxelModel>())
        MakeShared<VoxCrafter::FModelEditor>()->Init(Model);
    return EAssetCommandResult::Handled;
}

#undef LOCTEXT_NAMESPACE
