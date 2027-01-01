#include "Baking/VoxelStaticMesh.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "PhysicsEngine/AggregateGeom.h"
#include "StaticMeshAttributes.h"
#include "VoxelBlueprintLibrary.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVoxelStaticTest, "VoxCrafter.Baking.StaticGeometry",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVoxelStaticTest::RunTest(const FString& Parameters)
{
    using FAPI = UVoxelBlueprintLibrary;
    UVoxelModel* Model = FAPI::CreateModel();
    FAPI::SetVoxel(Model, 0, FIntVector(-1, 0, 0), 0);
    FAPI::AddLayer(Model, TEXT("Arm"));
    FAPI::SetVoxel(Model, 1, FIntVector::ZeroValue, 255);
    FMeshDescription Mesh;
    FKAggregateGeom Collision;
    if (!TestTrue(TEXT("Build"), VoxCrafter::MakeStaticGeometry(*Model, Mesh, Collision))) return false;
    TestEqual(TEXT("Welded corners"), Mesh.Vertices().Num(), 12);
    TestEqual(TEXT("Outer triangles"), Mesh.Triangles().Num(), 20);
    TestEqual(TEXT("Combined box"), Collision.BoxElems.Num(), 1);
    if (Collision.BoxElems.Num() == 1)
    {
        TestEqual(TEXT("Length"), Collision.BoxElems[0].X, 20.0f);
        TestTrue(TEXT("Center"), Collision.BoxElems[0].Center.Equals(FVector(-5, 0, 0)));
    }
    FStaticMeshAttributes Attr(Mesh);
    const auto Colors = Attr.GetVertexInstanceColors();
    const auto Normals = Attr.GetVertexInstanceNormals();
    const auto Positions = Attr.GetVertexPositions();
    int32 WhiteCount = 0;
    for (FTriangleID Triangle : Mesh.Triangles().GetElementIDs())
    {
        const auto V = Mesh.GetTriangleVertices(Triangle);
        const auto Instances = Mesh.GetTriangleVertexInstances(Triangle);
        const FVector3f N = (Positions[V[2]] - Positions[V[0]]).Cross(Positions[V[1]] - Positions[V[0]]).GetSafeNormal();
        for (auto Instance : Instances)
        {
            TestTrue(TEXT("Sharp normal"), Normals[Instance].Equals(N));
            TestTrue(TEXT("Color seam"), Colors[Instance] == Colors[Instances[0]]);
        }
        WhiteCount += Colors[Instances[0]].X == 1.0f;
    }
    TestEqual(TEXT("White triangles"), WhiteCount, 10);
    FAPI::SetVoxel(Model, 0, FIntVector(1, 1, 0), 1);
    FMeshDescription Diagonal;
    FKAggregateGeom SeparateBoxes;
    TestTrue(TEXT("Edge contact"), VoxCrafter::MakeStaticGeometry(*Model, Diagonal, SeparateBoxes));
    TestEqual(TEXT("Separate shells"), Diagonal.Vertices().Num(), 20);
    TestEqual(TEXT("No collision in gaps"), SeparateBoxes.BoxElems.Num(), 2);
    return true;
}
#endif
