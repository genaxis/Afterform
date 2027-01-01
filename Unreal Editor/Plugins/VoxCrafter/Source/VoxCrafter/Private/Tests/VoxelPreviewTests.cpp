#include "Preview/VoxelSurface.h"
#include "Preview/VoxelPreviewActor.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Components/DynamicMeshComponent.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Editor.h"
#include "Materials/Material.h"
#include "Misc/AutomationTest.h"
#include "VoxelBlueprintLibrary.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVoxelSurfaceTest, "VoxCrafter.Preview.Surface",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVoxelSurfaceTest::RunTest(const FString& Parameters)
{
    using FAPI = UVoxelBlueprintLibrary;
    UVoxelModel* Model = FAPI::CreateModel();
    UE::Geometry::FDynamicMesh3 Mesh;
    TestTrue(TEXT("Empty model"), VoxCrafter::BuildSurface(*Model, Mesh));
    TestEqual(TEXT("No faces"), Mesh.TriangleCount(), 0);
    FAPI::SetVoxel(Model, 0, FIntVector::ZeroValue, 0);
    TestTrue(TEXT("Single cell"), VoxCrafter::BuildSurface(*Model, Mesh));
    TestEqual(TEXT("Six quads"), Mesh.TriangleCount(), 12);
    TestTrue(TEXT("Valid overlays"), Mesh.CheckValidity());
    for (const int32 ID : Mesh.TriangleIndicesItr())
    {
        const auto* Normals = Mesh.Attributes()->PrimaryNormals();
        const FVector3d Normal(Normals->GetElement(Normals->GetTriangle(ID).A));
        TestTrue(TEXT("Outward normal"), FMath::IsNearlyEqual(Normal.Dot(Mesh.GetTriCentroid(ID)), 5.0));
        TestTrue(TEXT("Winding"), Normal.Equals(Mesh.GetTriNormal(ID)));
        TestTrue(TEXT("UV seam"), Mesh.Attributes()->PrimaryUV()->IsSetTriangle(ID));
    }
    FAPI::AddLayer(Model, TEXT("Arm"));
    FAPI::SetVoxel(Model, 1, FIntVector(-1, 0, 0), 255);
    TestTrue(TEXT("Shared side"), VoxCrafter::BuildSurface(*Model, Mesh));
    TestEqual(TEXT("Ten exterior quads"), Mesh.TriangleCount(), 20);
    int32 ArmTriangles = 0;
    for (const int32 ID : Mesh.TriangleIndicesItr())
    {
        ArmTriangles += Mesh.GetTriangleGroup(ID) == 1;
    }
    TestEqual(TEXT("Layer membership"), ArmTriangles, 10);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVoxelPreviewTest, "VoxCrafter.Preview.LiveChanges",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVoxelPreviewTest::RunTest(const FString& Parameters)
{
    using FAPI = UVoxelBlueprintLibrary;
    UVoxelModel* Model = FAPI::CreateModel();
    const FVector Origin(40, 50, 60);
    AActor* Actor = FAPI::ShowPreview(Model, Origin);
    if (!TestNotNull(TEXT("Preview actor"), Actor))
    {
        return false;
    }
    TestTrue(TEXT("Transient"), Actor->HasAnyFlags(RF_Transient));
    TestTrue(TEXT("Origin"), Actor->GetActorLocation().Equals(Origin));
    auto* Surface = Actor->FindComponentByClass<UDynamicMeshComponent>();
    if (TestNotNull(TEXT("Dynamic mesh component"), Surface))
    {
        TestTrue(TEXT("Voxel master"), Surface->GetMaterial(0) == FAPI::GetOrCreateVoxelMaster());
        FAPI::SetVoxel(Model, 0, FIntVector::ZeroValue, 7);
        TestEqual(TEXT("Live add"), Surface->GetMesh()->TriangleCount(), 12);
        FAPI::SetPaletteColor(Model, 7, FLinearColor::Red);
        Surface->ProcessMesh([this](const UE::Geometry::FDynamicMesh3& Mesh)
        {
            if (Mesh.TriangleCount() == 12)
            {
                const auto* Colors = Mesh.Attributes()->PrimaryColors();
                TestTrue(TEXT("Recolored"), Colors->GetElement(Colors->GetTriangle(0).A) == FVector4f(1,0,0,1));
            }
        });
        FAPI::EraseVoxel(Model, 0, FIntVector::ZeroValue);
        TestEqual(TEXT("Live erase"), Surface->GetMesh()->TriangleCount(), 0);
        if (FParse::Param(FCommandLine::Get(), TEXT("VoxTestUndo")))
        {
            TestTrue(TEXT("Undo"), GEditor->UndoTransaction());
            TestEqual(TEXT("Restored"), Surface->GetMesh()->TriangleCount(), 12);
            TestTrue(TEXT("Redo"), GEditor->RedoTransaction());
            TestEqual(TEXT("Removed again"), Surface->GetMesh()->TriangleCount(), 0);
        }
    }
    TestTrue(TEXT("Hide"), FAPI::HidePreview(Actor));
    TestFalse(TEXT("Unbound"), Model->OnModelChanged.IsBound());
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVoxelChunkTest, "VoxCrafter.Preview.Chunks",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVoxelChunkTest::RunTest(const FString& Parameters)
{
    using FAPI = UVoxelBlueprintLibrary;
    auto* Model = FAPI::CreateModel();
    const FIntVector Zero = FIntVector::ZeroValue;
    FAPI::ApplyBrush(Model, EVoxelTool::BoxFill, 0, Zero, FIntVector(15,15,15), 1);
    UE::Geometry::FDynamicMesh3 Mesh;
    TestTrue(TEXT("Build solid chunk"), VoxCrafter::BuildSurface(*Model, Mesh));
    TestEqual(TEXT("4096 cells merge into six quads"), Mesh.TriangleCount(), 12);
    TestTrue(TEXT("Valid attributes"), Mesh.CheckValidity());
    FAPI::SetVoxel(Model, 0, FIntVector(32,0,0), 2);
    auto* Actor = Cast<AVoxelPreviewActor>(FAPI::ShowPreview(Model, FVector::ZeroVector));
    if (!TestNotNull(TEXT("Chunk preview"), Actor)) return false;
    int32 Before = Actor->GetRebuildCount();
    FAPI::SetVoxel(Model, 0, FIntVector(1,1,1), 2);
    TestEqual(TEXT("Only touched chunk rebuilt"), Actor->GetRebuildCount()-Before, 1);
    Before = Actor->GetRebuildCount();
    FAPI::SetVoxel(Model, 0, FIntVector(-1,0,0), 1);
    TestEqual(TEXT("Both sides of boundary updated"), Actor->GetRebuildCount()-Before, 2);
    FIntVector Hit, Normal;
    TestTrue(TEXT("Ray from negative X"), Actor->TraceGrid(FVector(-40,0,0),FVector(1,0,0),Hit,Normal));
    TestEqual(TEXT("First hit"), Hit, FIntVector(-1,0,0));
    TestEqual(TEXT("Outward normal"), Normal, FIntVector(-1,0,0));
    FAPI::EraseVoxel(Model, 0, FIntVector(-1,0,0));
    TestTrue(TEXT("Ray after removal"), Actor->TraceGrid(FVector(-40,0,0),FVector(1,0,0),Hit,Normal));
    TestEqual(TEXT("Restored boundary"), Hit, Zero);
    TestTrue(TEXT("Ray across gap"), Actor->TraceGrid(FVector(18,0,0),FVector(1,0,0),Hit,Normal));
    TestEqual(TEXT("Distant hit"), Hit, FIntVector(32,0,0));
    TestFalse(TEXT("Parallel miss"), Actor->TraceGrid(FVector(18,25,0),FVector(1,0,0),Hit,Normal));
    FAPI::HidePreview(Actor);
    return true;
}
#endif
