#include "EditorMode/VoxCrafterMode.h"
#include "EditorMode/VoxelAssetEditor.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Editor.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "Engine/World.h"
#include "Slate/SceneViewport.h"
#include "InputKeyEventArgs.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/AutomationTest.h"
#include "SceneView.h"
#include "Toolkits/BaseToolkit.h"
#include "ToolMenus.h"
#include "Framework/Application/SlateApplication.h"
#include "Preview/VoxelPreviewActor.h"
#include "Preview/VoxelThumbnail.h"
#include "ThumbnailRendering/ThumbnailManager.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVoxelWorkspaceTest, "VoxCrafter.Editing.Workspace",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVoxelWorkspaceTest::RunTest(const FString&)
{
    using API = UVoxelBlueprintLibrary;
    auto* Doc = API::CreateModel();
    const FIntVector O(0), X(1,0,0);
    auto* Info = UThumbnailManager::Get().GetRenderingInfo(Doc);
    TestTrue(TEXT("Custom thumbnail"),Info && Cast<UVoxelThumbnail>(Info->Renderer.Get()));
    TestEqual(TEXT("YZ brush"),API::ApplySizedStroke(Doc,EVoxelTool::Attach,0,O,O,1,0,1),9);
    TestEqual(TEXT("YZ corner"), API::GetVoxel(Doc,0,FIntVector(0,1,-1)),1);
    TestEqual(TEXT("Reject oversized brush"),API::ApplySizedStroke(Doc,EVoxelTool::Attach,0,O,O,1,0,8),-1);
    TestEqual(TEXT("Erase footprint"),API::ApplySizedStroke(Doc,EVoxelTool::Erase,0,O,O,1,0,1),9);
    API::SetVoxel(Doc,0,X,3);
    auto Rotated = API::TransformSelection(Doc,0,{X},O,O,2,false,-1);
    TestTrue(TEXT("Clockwise"),Rotated.Contains(FIntVector(0,-1,0)));
    if (!FParse::Param(FCommandLine::Get(),TEXT("VoxTestMode"))) return true;
    VoxCrafter::OpenWorkspace();
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this,O,X]
    {
    auto* Mode = VoxCrafter::WorkspaceState();
    if (!TestNotNull(TEXT("Workspace open"), Mode)) return;
    auto* Draft = Mode->Document();
    Mode->SetDocument(API::CreateModel());
    Mode->Projection(LVT_OrthoFront);
    TestEqual(TEXT("Front plane"),Mode->GridAxis(),0);
    Mode->Projection(LVT_OrthoLeft);
    TestEqual(TEXT("Left plane"),Mode->GridAxis(),1);
    Mode->Projection(LVT_OrthoTop);
    TestEqual(TEXT("Top plane"),Mode->GridAxis(),2);
    const FVector Down(0,0,-1);
    Mode->BrushRadius=1;
    Mode->BeginStroke(FVector(0,0,100),Down);
    Mode->EndStroke();
    if (auto* Preview=Cast<AVoxelPreviewActor>(Mode->GetPreview()))
    {
        TestEqual(TEXT("Visible count"),Preview->VisibleCount(),9);
        TestTrue(TEXT("Surface triangles"),Preview->TriangleCount()>=12);
    }
    Mode->Selection={O,X};
    Mode->SetGizmo(1);
    const auto Client=Mode->ViewClient.Pin();
    const double Length=86*Client->GetOrthoUnitsPerPixel(Client->Viewport);
    const double Size=Mode->Document()->VoxelSizeCm;
    TestTrue(TEXT("Axis hit"),Mode->BeginDrag(FVector(Length*.6,0,100),Down));
    Mode->UpdateDrag(FVector(Length*.6+4*Size,0,100),Down);
    Mode->FinishDrag();
    TestTrue(TEXT("Axis translation"),Mode->Selection.Contains(FIntVector(4,0,0)));
    Mode->SetGizmo(2);
    TestTrue(TEXT("Ring hit"),Mode->BeginDrag(FVector(4*Size+Length,0,100),Down));
    Mode->UpdateDrag(FVector(4*Size,Length,100),Down);
    Mode->FinishDrag();
    TestTrue(TEXT("Ring rotation"),Mode->Selection.Contains(FIntVector(4,1,0)));
    Mode->Projection(LVT_Perspective);
    Mode->SetDocument(Draft);
    GEditor->GetEditorSubsystem<UAssetEditorSubsystem>()->CloseAllEditorsForAsset(Draft);
    },0.8f));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVoxelBrushTest, "VoxCrafter.Editing.Brush",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVoxelBrushTest::RunTest(const FString& Parameters)
{
    using FAPI = UVoxelBlueprintLibrary;
    UVoxelModel* Model = FAPI::CreateModel();
    FAPI::AddLayer(Model, TEXT("Other"));
    const FIntVector P(1,2,3);
    FAPI::SetVoxel(Model, 1, P, 99);
    TestEqual(TEXT("Protect another layer"), FAPI::ApplyBrush(Model, EVoxelTool::Attach, 0, P, P, 1, 7), 7);
    TestEqual(TEXT("Mirrored paint"), FAPI::ApplyBrush(Model, EVoxelTool::Paint, 0, P, P, 2, 7), 7);
    TestEqual(TEXT("Mirrored erase"), FAPI::ApplyBrush(Model, EVoxelTool::Erase, 0, P, P, 0, 7), 7);
    TestEqual(TEXT("Protected color"), FAPI::GetVoxel(Model, 1, P), 99);
    const FIntVector Zero = FIntVector::ZeroValue;
    TestEqual(TEXT("Reverse corners with symmetry"), FAPI::ApplyBrush(Model, EVoxelTool::BoxFill, 0,
        FIntVector(1,1,1), Zero, 3, 7), 27);
    TestEqual(TEXT("Limit"), FAPI::ApplyBrush(Model, EVoxelTool::BoxFill, 0, Zero, FIntVector(100,100,100), 0), -1);
    TestEqual(TEXT("No partial fill"), Model->Layers[0].Voxels.Num(), 27);
    if (FParse::Param(FCommandLine::Get(), TEXT("VoxTestUndo")))
    {
        TestTrue(TEXT("Undo fill"), GEditor->UndoTransaction());
        TestEqual(TEXT("One transaction"), Model->Layers[0].Voxels.Num(), 0);
        TestTrue(TEXT("Redo fill"), GEditor->RedoTransaction());
        TestEqual(TEXT("Restore fill"), Model->Layers[0].Voxels.Num(), 27);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVoxelModeTest, "VoxCrafter.Editing.Viewport",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVoxelModeTest::RunTest(const FString& Parameters)
{
    if (!FParse::Param(FCommandLine::Get(), TEXT("VoxTestMode")))
    {
        AddInfo(TEXT("Use -VoxTestMode in a dedicated editor to exercise viewport clicks."));
        return true;
    }
    auto* Subsystem = GEditor->GetEditorSubsystem<UAssetEditorSubsystem>();
    auto RunEntry = [&](FName MenuName)
    {
        auto* Menu = UToolMenus::Get()->FindMenu(MenuName);
        auto* Section = Menu ? Menu->FindSection("VoxCrafter") : nullptr;
        auto* Entry = Section ? Section->FindEntry("OpenVoxCrafter") : nullptr;
        return Entry && Entry->TryExecuteToolUIAction(FToolMenuContext());
    };
    if (!TestTrue(TEXT("Window > VoxCrafter"), RunEntry("LevelEditor.MainMenu.Window"))) return false;
    auto* Mode = VoxCrafter::WorkspaceState();
    if (!TestNotNull(TEXT("Standalone editor"), Mode)) return false;
    UVoxelModel* Model = Mode->Document();
    auto* Draft = Model;
    TestTrue(TEXT("Window focuses editor"), RunEntry("LevelEditor.MainMenu.Window"));
    TestTrue(TEXT("Document retained"), Mode->Document() == Model);
    if (!TestNotNull(TEXT("Preview"), Mode->GetPreview())) return false;
    TestTrue(TEXT("Isolated scene"), Mode->GetPreview()->GetWorld()->WorldType == EWorldType::EditorPreview);
    TestTrue(TEXT("Level untouched"), Mode->GetPreview()->GetWorld() != GEditor->GetEditorWorldContext().World());
    const FVector Down(0,0,-1);
    const FVector Above(0,0,100);
    if (auto Client = Mode->ViewClient.Pin())
    {
        TestNotNull(TEXT("Asset viewport"), Client->Viewport);
        TestTrue(TEXT("Client uses preview scene"), Client->GetWorld() == Mode->PreviewWorld.Get());
        Mode->ApplyRay(Client->GetViewLocation(), Client->GetViewRotation().Vector());
        TestEqual(TEXT("Camera points at grid"), Model->Layers[0].Voxels.Num(), 1);
    }
    else AddError(TEXT("Missing asset viewport client"));
    Mode->SetDocument(UVoxelBlueprintLibrary::CreateModel());
    Model = Mode->Document();
    Mode->ApplyRay(Above, Down);
    Mode->ApplyRay(Above, Down);
    TestEqual(TEXT("Attach to top face"), Model->Layers[0].Voxels.Num(), 2);
    Mode->SelectTool(EVoxelTool::Paint);
    Mode->Color = 27;
    Mode->ApplyRay(Above, Down);
    Mode->Color = 0;
    Mode->SelectTool(EVoxelTool::Eyedropper);
    Mode->ApplyRay(Above, Down);
    TestEqual(TEXT("Sample top voxel"), Mode->Color, 27);
    Mode->SelectTool(EVoxelTool::Erase);
    Mode->ApplyRay(Above, Down);
    TestEqual(TEXT("Nearest erased"), Model->Layers[0].Voxels.Num(), 1);
    Mode->SelectTool(EVoxelTool::BoxFill);
    Mode->ApplyRay(FVector(20,0,100), Down);
    Mode->PlaneZ = 1;
    Mode->ApplyRay(FVector(30,10,100), Down);
    TestEqual(TEXT("Two corners"), Model->Layers[0].Voxels.Num(), 9);
    Mode->SetDocument(UVoxelBlueprintLibrary::CreateModel());
    Model = Mode->Document();
    TestTrue(TEXT("Begin drag"), Mode->BeginStroke(Above, Down));
    Mode->ContinueStroke(FVector(80,0,100), Down);
    Mode->ContinueStroke(FVector(180,0,100), Down);
    Mode->EndStroke();
    TestEqual(TEXT("No skipped cells"), Model->Layers[0].Voxels.Num(), 19);
    if (FParse::Param(FCommandLine::Get(), TEXT("VoxTestUndo")))
    {
        TestTrue(TEXT("Undo stroke"), GEditor->UndoTransaction());
        TestEqual(TEXT("All segments reverted"), Model->Layers[0].Voxels.Num(), 0);
        TestTrue(TEXT("Redo stroke"), GEditor->RedoTransaction());
        TestEqual(TEXT("All segments restored"), Model->Layers[0].Voxels.Num(), 19);
    }
    Mode->SelectTool(EVoxelTool::Paint);
    Mode->Color = 37;
    Mode->BeginStroke(Above, Down);
    Mode->ContinueStroke(FVector(180,0,100), Down);
    Mode->EndStroke();
    TestEqual(TEXT("Continuous paint"), UVoxelBlueprintLibrary::GetVoxel(Model, 0, FIntVector(15,0,0)), 37);
    Mode->SelectTool(EVoxelTool::Erase);
    Mode->BeginStroke(Above, Down);
    Mode->ContinueStroke(FVector(180,0,100), Down);
    Mode->EndStroke();
    TestTrue(TEXT("Continuous erase"), Model->Layers[0].Voxels.IsEmpty());
    Mode->SetDocument(Draft);
    Subsystem->CloseAllEditorsForAsset(Draft);
    const FString Name = TEXT("VM_Test_") + FGuid::NewGuid().ToString();
    auto* Factory = NewObject<UVoxelModelFactory>();
    TestTrue(TEXT("Content Browser Add"), Factory->ShouldShowInNewMenu());
    auto* Asset = Factory->FactoryCreateNew(UVoxelModel::StaticClass(), CreatePackage(*(TEXT("/Game/") + Name)),
        FName(*Name), RF_Public, nullptr, GWarn);
    TestTrue(TEXT("Asset opens through UE"), Subsystem->OpenEditorForAsset(Asset));
    if (auto* Instance = Subsystem->FindEditorForAsset(Asset, false))
        TestEqual(TEXT("Double-click editor"), Instance->GetEditorName(), FName(TEXT("VoxCrafter")));
    else AddError(TEXT("Asset editor not registered"));
    Subsystem->CloseAllEditorsForAsset(Asset);
    Asset->ClearFlags(RF_Public);
    Asset->GetPackage()->SetDirtyFlag(false);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVoxelWindowTest, "VoxCrafter.Editing.AssetWindow",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVoxelWindowTest::RunTest(const FString& Parameters)
{
    if (!FParse::Param(FCommandLine::Get(), TEXT("VoxTestMode"))) return true;
    VoxCrafter::OpenWorkspace();
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this]
    {
        auto* Mode = VoxCrafter::WorkspaceState();
        if (!TestNotNull(TEXT("Draft open"), Mode)) return;
        auto Client = Mode->ViewClient.Pin();
        if (!Client || !Client->Viewport)
        {
            AddError(TEXT("Missing viewport"));
            return;
        }
        auto* V = static_cast<FSceneViewport*>(Client->Viewport);
        const FGeometry Geometry = V->GetCachedGeometry();
        const FVector2D Center = Geometry.LocalToAbsolute(Geometry.GetLocalSize() * 0.5f);
        TestTrue(TEXT("Rendered viewport"), V->GetSizeXY().GetMin() > 0);
        const TSet<FKey> Buttons;
        V->OnMouseMove(Geometry, FPointerEvent(0, Center, Center, Buttons, EKeys::Invalid, 0, FModifierKeysState()));
        Client->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::LeftMouseButton, IE_Pressed, 1));
        Client->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::LeftMouseButton, IE_Released, 0));
        TestEqual(TEXT("Viewport click"), Mode->Document()->Layers[0].Voxels.Num(), 1);
        TestTrue(TEXT("Unsaved work tracked"), Mode->bModified);
        TestFalse(TEXT("Redraw on changes"), Client->IsRealtime());
        TestFalse(TEXT("No temporal jitter"), Client->EngineShowFlags.TemporalAA);
        Client->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::Zero, IE_Pressed, 1));
        TestTrue(TEXT("Select shortcut"), Mode->Tool == EVoxelTool::Select);
        Client->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::LeftMouseButton, IE_Pressed, 1));
        Client->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::LeftMouseButton, IE_Released, 0));
        TestEqual(TEXT("Pick cell"), Mode->Selection.Num(), 1);
        Client->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::Right, IE_Pressed, 1));
        TestTrue(TEXT("Move shortcut"), Mode->Document()->Layers[0].Voxels.Contains(FIntVector(1,0,0)));
        Mode->SelectTool(EVoxelTool::BoxFill);
        UVoxelBlueprintLibrary::ApplyBrush(Mode->Document(),EVoxelTool::BoxFill,0,FIntVector(-3),FIntVector(3),0);
        Mode->Focus();
    }, 0.8f));
    auto Reference = MakeShared<TArray<FColor>>();
    for (int32 Step=0; Step<8; ++Step)
    {
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this,Reference,Step]
        {
            auto* Mode = VoxCrafter::WorkspaceState();
            if (!TestNotNull(TEXT("Editor remains open"),Mode)) return;
            auto Client = Mode->ViewClient.Pin();
            if (!Client || !Client->Viewport) { AddError(TEXT("Lost preview during edits")); return; }
            TArray<FColor> Frame;
            if (Client->Viewport->ReadPixels(Frame) && !Frame.IsEmpty())
            {
                if (FParse::Param(FCommandLine::Get(),TEXT("VoxCapture")))
                {
                    TArray64<uint8> Png;
                    const auto Size = Client->Viewport->GetSizeXY();
                    for (auto& Pixel : Frame) Pixel.A = 255;
                    FImageUtils::PNGCompressImageArray(Size.X,Size.Y,Frame,Png);
                    FFileHelper::SaveArrayToFile(Png,*(FPaths::ProjectSavedDir()/FString::Printf(TEXT("VoxelFrame%d.png"),Step)));
                }
                if (!Step)
                {
                    *Reference = MoveTemp(Frame);
                    TestTrue(TEXT("Rendered nonuniform scene"),Reference->ContainsByPredicate([&](FColor C)
                    {
                        return FMath::Abs(int32(C.R)-(*Reference)[0].R)>24;
                    }));
                }
                else if (Reference->Num()==Frame.Num())
                {
                    int32 Changed = 0;
                    for (int32 I=0; I<Frame.Num(); ++I)
                        if (FMath::Abs(int32(Frame[I].R)-(*Reference)[I].R)>24) ++Changed;
                    UE_LOG(LogTemp,Display,TEXT("Voxel frame %d: changed %d/%d"),Step,Changed,Frame.Num());
                    if (Step==6) TestTrue(TEXT("Hide redraws the visible mesh"),Changed > Frame.Num()/100);
                    else TestTrue(TEXT("Stable preview on edits and restore"),Changed < Frame.Num()/20);
                }
                else AddError(TEXT("Preview size changed during interior edits"));
            }
            else AddError(TEXT("Cannot read preview frame"));
            if (Step<5) UVoxelBlueprintLibrary::SetVoxel(Mode->Document(),0,FIntVector::ZeroValue,Step+1);
            else if (Step<=6) UVoxelBlueprintLibrary::SetLayerHidden(Mode->Document(),0,Step==5);
        },0.12f));
    }
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([]
    {
        auto* Mode = VoxCrafter::WorkspaceState();
        if (!Mode) return;
        Mode->bModified = false;
        GEditor->GetEditorSubsystem<UAssetEditorSubsystem>()->CloseAllEditorsForAsset(Mode->Document());
    }, 0.1f));
    return true;
}
#endif
