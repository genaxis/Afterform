#include "VoxelBlueprintLibrary.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVoxelModelTest, "VoxCrafter.Data.LayerOwnership",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVoxelModelTest::RunTest(const FString& Parameters)
{
    using FAPI = UVoxelBlueprintLibrary;
    UVoxelModel* Model = FAPI::CreateModel();
    const FIntVector Position(-7, 0, 25);
    TestEqual(TEXT("Default layer"), Model->Layers.Num(), 1);
    TestEqual(TEXT("Palette size"), Model->Palette.Num(), 256);
    TestEqual(TEXT("Root reserved"), FAPI::AddLayer(Model, TEXT("Root")), INDEX_NONE);
    TestEqual(TEXT("Arm index"), FAPI::AddLayer(Model, TEXT("Arm")), 1);
    TestFalse(TEXT("Unique bone names"), FAPI::RenameLayer(Model, 0, TEXT("arm")));
    TestFalse(TEXT("Invalid palette index"), FAPI::SetVoxel(Model, 1, Position, 256));
    TestTrue(TEXT("Index zero is opaque"), FAPI::SetVoxel(Model, 1, Position, 0));
    TestFalse(TEXT("Single owner"), FAPI::SetVoxel(Model, 0, Position, 1));
    TestTrue(TEXT("Paint"), FAPI::SetVoxel(Model, 1, Position, 255));
    TestEqual(TEXT("Sample"), FAPI::GetVoxel(Model, 1, Position), 255);
    TestTrue(TEXT("Erase"), FAPI::EraseVoxel(Model, 1, Position));
    TestEqual(TEXT("Empty"), FAPI::GetVoxel(Model, 1, Position), INDEX_NONE);
    TestTrue(TEXT("Cell available"), FAPI::SetVoxel(Model, 0, Position, 1));
    TestTrue(TEXT("Remove arm"), FAPI::RemoveLayer(Model, 1));
    TestFalse(TEXT("Keep last layer"), FAPI::RemoveLayer(Model, 0));
    return true;
}
#endif
