#include "Baking/VoxelSkeletalMesh.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "ReferenceSkeleton.h"
#include "SkeletalMeshAttributes.h"
#include "VoxelBlueprintLibrary.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVoxelSkeletalTest, "VoxCrafter.Baking.RigidLayers",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVoxelSkeletalTest::RunTest(const FString& Parameters)
{
    using FAPI = UVoxelBlueprintLibrary;
    UVoxelModel* Model = FAPI::CreateModel();
    FAPI::RenameLayer(Model, 0, TEXT("Body"));
    FAPI::AddLayer(Model, TEXT("Arm"));
    FAPI::AddLayer(Model, TEXT("Socket"));
    FAPI::SetLayerPivot(Model, 1, FVector(0.5, 0, 0));
    FAPI::SetVoxel(Model, 0, FIntVector(0, 0, 0), 0);
    FAPI::SetVoxel(Model, 1, FIntVector(1, 0, 0), 255);
    FAPI::SetVoxel(Model, 1, FIntVector(2, 0, 0), 255);
    FMeshDescription Mesh;
    FReferenceSkeleton Ref;
    if (!TestTrue(TEXT("Build rig"), VoxCrafter::MakeSkeletalGeometry(*Model, Mesh, Ref))) return false;
    FSkeletalMeshAttributes Attr(Mesh);
    TestEqual(TEXT("Root and three layers"), Ref.GetNum(), 4);
    TestEqual(TEXT("Editable bones"), Attr.GetNumBones(), 4);
    TestEqual(TEXT("Empty layer retained"), Ref.FindBoneIndex(TEXT("Socket")), 3);
    TestEqual(TEXT("Arm parent"), Ref.GetParentIndex(2), 0);
    TestTrue(TEXT("Pivot in cm"), Ref.GetRefBonePose()[2].GetTranslation().Equals(FVector(5, 0, 0)));
    TestEqual(TEXT("Independent shells"), Mesh.Vertices().Num(), 20);
    TestEqual(TEXT("Only same-layer interfaces culled"), Mesh.Triangles().Num(), 32);
    for (FEdgeID Edge : Mesh.Edges().GetElementIDs())
    {
        TestEqual(TEXT("Closed layer surface"), Mesh.GetNumEdgeConnectedTriangles(Edge), 2);
    }
    const auto Weights = Attr.GetVertexSkinWeights();
    const auto Colors = Attr.GetVertexInstanceColors();
    for (FVertexInstanceID ID : Mesh.VertexInstances().GetElementIDs())
    {
        const auto Influences = Weights.Get(Mesh.GetVertexInstanceVertex(ID));
        TestEqual(TEXT("One influence"), Influences.Num(), 1);
        for (const auto Influence : Influences)
        {
            TestEqual(TEXT("Rigid weight"), Influence.GetWeight(), 1.0f);
            TestEqual(TEXT("Color matches bone"), int32(Influence.GetBoneIndex()), Colors[ID].X == 1 ? 1 : 2);
        }
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVoxelHierarchyTest, "VoxCrafter.Baking.Hierarchy",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVoxelHierarchyTest::RunTest(const FString& Parameters)
{
    using FAPI = UVoxelBlueprintLibrary;
    auto* Model = FAPI::CreateModel();
    FAPI::RenameLayer(Model, 0, TEXT("Hand"));
    FAPI::AddLayer(Model, TEXT("Arm"));
    FAPI::AddLayer(Model, TEXT("Body"));
    FAPI::SetLayerPivot(Model, 0, FVector(3,0,0));
    FAPI::SetLayerPivot(Model, 1, FVector(1,0,0));
    TestTrue(TEXT("Parent later in array"), FAPI::SetLayerParent(Model, 0, TEXT("Arm")));
    TestTrue(TEXT("Grandparent"), FAPI::SetLayerParent(Model, 1, TEXT("Body")));
    TestFalse(TEXT("Reject cycle"), FAPI::SetLayerParent(Model, 2, TEXT("Hand")));
    TestFalse(TEXT("Unknown parent"), FAPI::SetLayerParent(Model, 1, TEXT("Missing")));
    FAPI::SetVoxel(Model, 0, FIntVector(3,0,0), 0);
    auto* Copy = FAPI::CreateModel();
    if (!TestTrue(TEXT("JSON hierarchy"), FAPI::ImportJson(Copy, FAPI::ExportJson(Model)).IsEmpty())) return false;
    FMeshDescription Mesh;
    FReferenceSkeleton Ref;
    if (!TestTrue(TEXT("Build chain"), VoxCrafter::MakeSkeletalGeometry(*Copy, Mesh, Ref))) return false;
    TestEqual(TEXT("Hand index"), Ref.FindBoneIndex(TEXT("Hand")), 3);
    TestEqual(TEXT("Hand parent"), Ref.GetParentIndex(3), 2);
    TestTrue(TEXT("Local pivot"), Ref.GetRefBonePose()[3].GetTranslation().Equals(FVector(20,0,0)));
    FSkeletalMeshAttributes Attr(Mesh);
    for (FVertexID ID : Mesh.Vertices().GetElementIDs())
        for (auto W : Attr.GetVertexSkinWeights().Get(ID))
            TestEqual(TEXT("Remapped skin weights"), int32(W.GetBoneIndex()), 3);
    FAPI::RenameLayer(Copy, 1, TEXT("UpperArm"));
    TestEqual(TEXT("Rename propagates"), Copy->Layers[0].Parent, FName(TEXT("UpperArm")));
    FAPI::RemoveLayer(Copy, 1);
    TestEqual(TEXT("Reparent on deletion"), Copy->Layers[0].Parent, FName(TEXT("Body")));
    return true;
}
#endif
