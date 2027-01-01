#include "VoxelBlueprintLibrary.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Editor.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "Preview/VoxelSurface.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVoxelModelingTest,"VoxCrafter.Editing.Modeling",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FVoxelModelingTest::RunTest(const FString&)
{
    using API=UVoxelBlueprintLibrary;
    auto* M=API::CreateModel();
    const FIntVector O(0), X(1,0,0);
    API::SetVoxel(M,0,O,2);
    API::SetVoxel(M,0,X,5);
    const auto Added=API::ExtrudeSelection(M,0,{O,X},2,-2);
    TestEqual(TEXT("Two faces"),Added.Num(),4);
    TestEqual(TEXT("Preserve color"),API::GetVoxel(M,0,FIntVector(1,0,-2)),5);
    TestEqual(TEXT("Separate"),API::SeparateSelection(M,0,Added,TEXT("Body")),1);
    TestTrue(TEXT("Atomic collision"),API::ExtrudeSelection(M,0,{O,X},2,-1).IsEmpty());
    TestEqual(TEXT("Reject empty side"),API::SliceLayer(M,1,2,-2,TEXT("Bad")),-1);
    TestEqual(TEXT("Cut"),API::SliceLayer(M,1,2,-1,TEXT("Top")),2);
    TestEqual(TEXT("Cut boundary"),API::GetVoxel(M,2,FIntVector(1,0,-1)),5);
    if (FParse::Param(FCommandLine::Get(),TEXT("VoxTestUndo")))
    {
        TestTrue(TEXT("Undo cut"),GEditor->UndoTransaction());
        TestEqual(TEXT("Restore layer"),M->Layers.Num(),2);
        TestEqual(TEXT("Restore cells"),M->Layers[1].Voxels.Num(),4);
        TestTrue(TEXT("Redo cut"),GEditor->RedoTransaction());
    }
    API::SetLayerLocked(M,0,true);
    TestEqual(TEXT("Protect locked layer"),API::SeparateSelection(M,0,{O},TEXT("Denied")),-1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVoxelShadingTest,"VoxCrafter.Editing.Shading",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FVoxelShadingTest::RunTest(const FString&)
{
    using API=UVoxelBlueprintLibrary;
    auto* M=API::CreateModel();
    const FIntVector O(0), End(15,0,0);
    API::ApplyBrush(M,EVoxelTool::Line,0,O,End,99);
    auto Cells=API::SelectRegion(M,0,O,End);
    TestTrue(TEXT("Gradient"),API::ShadeSelection(M,0,Cells,0,0,255)>0);
    TestEqual(TEXT("Start"),API::GetVoxel(M,0,O),0);
    TestEqual(TEXT("End"),API::GetVoxel(M,0,End),255);
    TestEqual(TEXT("Flat axis"),API::ShadeSelection(M,0,Cells,1,0,255),-1);
    TestTrue(TEXT("Noise"),API::ShadeSelection(M,0,Cells,0,0,255,4,42)>0);
    TestEqual(TEXT("Repeatable seed"),API::ShadeSelection(M,0,Cells,0,0,255,4,42),0);
    TestTrue(TEXT("Different seed"),API::ShadeSelection(M,0,Cells,0,0,255,4,43)>0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVoxelClipboardTest,"VoxCrafter.Editing.Clipboard",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FVoxelClipboardTest::RunTest(const FString&)
{
    if (!FParse::Param(FCommandLine::Get(),TEXT("VoxTestMode"))) return true;
    using API=UVoxelBlueprintLibrary;
    using Op=EVoxelCombine;
    auto* A=API::CreateModel();
    auto* B=API::CreateModel();
    const FIntVector O(0), X(1,0,0);
    API::SetPaletteColor(A,1,FLinearColor::Red);
    API::SetPaletteColor(B,7,FLinearColor::Red);
    API::SetVoxel(A,0,O,1);
    API::SetVoxel(A,0,X,4);
    TestTrue(TEXT("Copy"),API::CopyVoxels(A,0,{O,X}));
    API::EraseVoxel(A,0,O);
    TestEqual(TEXT("Snapshot"),API::CombineClipboard(B,0,O,Op::Paste),2);
    TestEqual(TEXT("Palette remap"),API::GetVoxel(B,0,O),7);
    TestEqual(TEXT("Paste collision"),API::CombineClipboard(B,0,X,Op::Paste),-1);
    TestEqual(TEXT("Union"),API::CombineClipboard(B,0,X,Op::Union),1);
    TestEqual(TEXT("Preserve target"),API::GetVoxel(B,0,X),4);
    TestEqual(TEXT("Intersect"),API::CombineClipboard(B,0,X,Op::Intersect),1);
    TestEqual(TEXT("Subtract"),API::CombineClipboard(B,0,O,Op::Subtract),1);
    TestEqual(TEXT("Remaining"),B->Layers[0].Voxels.Num(),1);
    TestEqual(TEXT("Translated cell"),API::GetVoxel(B,0,FIntVector(2,0,0)),4);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVoxelShapesTest,"VoxCrafter.Editing.Shapes",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FVoxelShapesTest::RunTest(const FString&)
{
    using API = UVoxelBlueprintLibrary;
    auto* M = API::CreateModel();
    const auto O = FIntVector::ZeroValue;
    TestEqual(TEXT("Unit sphere"),API::ApplyBrush(M,EVoxelTool::Sphere,0,O,FIntVector(1,0,0),1),7);
    TestEqual(TEXT("Descending cylinder"),API::ApplyBrush(M,EVoxelTool::Cylinder,0,FIntVector(6,0,0),FIntVector(7,0,-2),1),15);
    TestEqual(TEXT("Diagonal line"),API::ApplyBrush(M,EVoxelTool::Line,0,FIntVector(-4,0,0),FIntVector(-7,3,3),1),4);
    TestEqual(TEXT("Flood only connected voxels"),API::FloodFill(M,0,O,2),7);
    TestEqual(TEXT("Diagonal not connected"),API::FloodFill(M,0,FIntVector(-4,0,0),2),1);
    TestEqual(TEXT("Oversized rejected"),API::ApplyBrush(M,EVoxelTool::Sphere,0,O,FIntVector(1000,0,0),3),-1);
    TestEqual(TEXT("Mirror line"),API::ApplyBrush(M,EVoxelTool::Line,0,FIntVector(8,0,0),FIntVector(10,0,0),5,1),6);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVoxelTransformTest,"VoxCrafter.Editing.SelectionLayers",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FVoxelTransformTest::RunTest(const FString&)
{
    using API = UVoxelBlueprintLibrary;
    auto* M = API::CreateModel();
    const auto O = FIntVector::ZeroValue;
    const FIntVector X(1,0,0), Y(0,1,0);
    API::SetVoxel(M,0,O,1);
    API::SetVoxel(M,0,X,2);
    auto Cells = API::SelectRegion(M,0,X,O);
    TestEqual(TEXT("Reverse corners"),Cells.Num(),2);
    Cells = API::TransformSelection(M,0,Cells,O,O,2);
    TestEqual(TEXT("Rotate Z"),API::GetVoxel(M,0,Y),2);
    Cells = API::TransformSelection(M,0,Cells,Y,O);
    TestEqual(TEXT("Move overlapping cells"),API::GetVoxel(M,0,Y),1);
    TestTrue(TEXT("Copy collision"),API::TransformSelection(M,0,Cells,Y,O,-1,true).IsEmpty());
    auto Clone = API::TransformSelection(M,0,Cells,X,O,-1,true);
    TestEqual(TEXT("Copy"),Clone.Num(),2);
    TestTrue(TEXT("Delete copy"),API::DeleteSelection(M,0,Clone));
    TestEqual(TEXT("Duplicate conflict"),API::DuplicateLayer(M,0,TEXT("Copy"),O),-1);
    TestEqual(TEXT("Duplicate"),API::DuplicateLayer(M,0,TEXT("Copy"),X),1);
    API::SetLayerLocked(M,1,true);
    TestFalse(TEXT("Protect locked layer"),API::EraseVoxel(M,1,X+Y));
    TestFalse(TEXT("Cannot merge locked layer"),API::MergeLayers(M,1,0));
    API::SetLayerHidden(M,1,true);
    UE::Geometry::FDynamicMesh3 Mesh;
    TestTrue(TEXT("Preview"),VoxCrafter::BuildSurface(*M,Mesh));
    TestEqual(TEXT("Hidden layer excluded"),Mesh.TriangleCount(),20);
    auto* Other = API::CreateModel();
    if (!TestTrue(TEXT("JSON flags"),API::ImportJson(Other,API::ExportJson(M)).IsEmpty())) return false;
    TestTrue(TEXT("Restored flags"),Other->Layers[1].bHidden && Other->Layers[1].bLocked);
    API::SetLayerHidden(M,1,false);
    API::SetLayerLocked(M,1,false);
    TestTrue(TEXT("Merge"),API::MergeLayers(M,1,0));
    TestEqual(TEXT("Merged cells"),M->Layers[0].Voxels.Num(),4);
    if (FParse::Param(FCommandLine::Get(),TEXT("VoxTestUndo")))
    {
        TestTrue(TEXT("Undo merge"),GEditor->UndoTransaction());
        TestEqual(TEXT("Two layers"),M->Layers.Num(),2);
        TestTrue(TEXT("Redo merge"),GEditor->RedoTransaction());
        TestEqual(TEXT("One layer"),M->Layers.Num(),1);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVoxelFormatTest,"VoxCrafter.Serialization.MagicaVoxel",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FVoxelFormatTest::RunTest(const FString&)
{
    using API = UVoxelBlueprintLibrary;
    auto* M = API::CreateModel();
    const FString File = FPaths::ProjectSavedDir() / (FGuid::NewGuid().ToString()+TEXT(".vox"));
    const FIntVector A(-12,3,0), B(243,4,0);
    API::SetVoxel(M,0,A,255);
    API::SetVoxel(M,0,B,0);
    TestTrue(TEXT("Write VOX"),API::ExportVoxFile(M,File).IsEmpty());
    TestFalse(TEXT("No overwrite"),API::ExportVoxFile(M,File).IsEmpty());
    auto* Copy = API::CreateModel();
    TestEqual(TEXT("Read VOX"),API::ImportVoxFile(Copy,File),FString());
    TestEqual(TEXT("Signed coordinates"),API::GetVoxel(Copy,0,A),0);
    TestEqual(TEXT("Width 256"),API::GetVoxel(Copy,0,B),1);
    TestEqual(TEXT("Color"),Copy->Palette[0].ToFColorSRGB(),M->Palette[255].ToFColorSRGB());
    API::SetVoxel(M,0,FIntVector(244,4,0),2);
    TestFalse(TEXT("Reject width 257"),API::ExportVoxFile(M,File,true).IsEmpty());
    const FString Before = API::ExportJson(Copy);
    TArray<uint8> Bytes;
    FFileHelper::LoadFileToArray(Bytes,*File);
    if (Bytes.Num()>60)
    {
        Bytes[60+3] = 0;
        FFileHelper::SaveArrayToFile(Bytes,*File);
        TestFalse(TEXT("Reject reserved color"),API::ImportVoxFile(Copy,File).IsEmpty());
        Bytes.SetNum(49);
        FFileHelper::SaveArrayToFile(Bytes,*File);
        TestFalse(TEXT("Reject truncated file"),API::ImportVoxFile(Copy,File).IsEmpty());
        TestTrue(TEXT("No partial import"),Before==API::ExportJson(Copy));
    }
    IFileManager::Get().Delete(*File);
    return true;
}
#endif
