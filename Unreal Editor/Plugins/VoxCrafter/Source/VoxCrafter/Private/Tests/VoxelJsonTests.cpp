#include "VoxelBlueprintLibrary.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Editor.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVoxelJsonTest, "VoxCrafter.Serialization.RoundTrip",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVoxelJsonTest::RunTest(const FString& Parameters)
{
    using FAPI = UVoxelBlueprintLibrary;
    UVoxelModel* Model = FAPI::CreateModel();
    const FString Source = TEXT(R"({"layers":[{"name":"Arm","pivot":[0.5,0,-1],"voxels":[[2,0,0,0],[-1,0,3,1]]},{"name":"Hand","voxels":[]}],"palette":["#123456","#FF0011"],"version":1,"voxel_size":2.5})");
    const FString Result = FAPI::ImportJson(Model, Source);
    if (!TestEqual(TEXT("Import"), Result, FString())) return false;
    TestEqual(TEXT("Size"), Model->VoxelSizeCm, 2.5f);
    TestEqual(TEXT("Empty bone retained"), Model->Layers.Num(), 2);
    TestEqual(TEXT("Color"), Model->Palette[0].ToFColorSRGB(), FColor(18,52,86));
    TestEqual(TEXT("Negative coordinate"), FAPI::GetVoxel(Model, 0, FIntVector(-1,0,3)), 1);
    TestTrue(TEXT("Fractional pivot"), Model->Layers[0].Pivot.Equals(FVector(0.5,0,-1)));
    if (FParse::Param(FCommandLine::Get(), TEXT("VoxTestUndo")))
    {
        TestTrue(TEXT("Undo"), GEditor->UndoTransaction());
        TestEqual(TEXT("Original size"), Model->VoxelSizeCm, 10.0f);
        TestEqual(TEXT("Original layers"), Model->Layers.Num(), 1);
        TestTrue(TEXT("Redo"), GEditor->RedoTransaction());
        TestEqual(TEXT("Restored layers"), Model->Layers.Num(), 2);
    }
    FAPI::SetPaletteColor(Model, 255, FLinearColor(0.1234567f,0.2f,0.00001f));
    FAPI::SetVoxel(Model, 1, FIntVector(1,2,3), 255);
    const FString Json = FAPI::ExportJson(Model);
    TestTrue(TEXT("Sorted voxels"), Json.Contains(TEXT("[-1,0,3,1],[2,0,0,0]")));
    auto* Copy = FAPI::CreateModel();
    if (!TestEqual(TEXT("Reimport"), FAPI::ImportJson(Copy, Json), FString())) return false;
    TestEqual(TEXT("Stable output"), FAPI::ExportJson(Copy), Json);
    TestTrue(TEXT("Full palette precision"), Copy->Palette == Model->Palette);
    const FString Bad[] = {
        TEXT(""), TEXT("{"), Source + TEXT("[]"),
        Source.Replace(TEXT("\"version\":1"), TEXT("\"version\":2")),
        Source.Replace(TEXT("\"version\":1"), TEXT("\"version\":1,\"version\":1")),
        Source.Replace(TEXT("2.5"), TEXT("0")),
        Source.Replace(TEXT("#123456"), TEXT("#12345G")),
        Source.Replace(TEXT("Hand"), TEXT("Root")),
        Source.Replace(TEXT("Hand"), TEXT("arm")),
        Source.Replace(TEXT("[0.5,0,-1]"), TEXT("[0,1]")),
        Source.Replace(TEXT("[2,0,0,0]"), TEXT("[2,0,0,2]")),
        Source.Replace(TEXT("[2,0,0,0]"), TEXT("[2.2,0,0,0]")),
        Source.Replace(TEXT("[2,0,0,0]"), TEXT("[\"2\",0,0,0]")),
        Source.Replace(TEXT("[2,0,0,0]"), TEXT("[2,0,0,0,1]")),
        Source.Replace(TEXT("\"voxels\":[]"), TEXT("\"voxels\":[[-1,0,3,0]]"))
    };
    for (const FString& Invalid : Bad)
    {
        TestFalse(TEXT("Reject invalid document"), FAPI::ImportJson(Copy, Invalid).IsEmpty());
        TestTrue(TEXT("No partial changes"), FAPI::ExportJson(Copy) == Json);
    }
    return true;
}
#endif
