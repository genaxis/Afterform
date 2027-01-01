#include "Preview/VoxelSurface.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "VoxelModel.h"

namespace VoxCrafter
{
    using namespace UE::Geometry;

    static FSurfaceFace MakeFace(FIntVector Cell, const FVector3d& Center, double Half,
        int32 Axis, int32 Sign, const FVector4f& Color, int32 LayerIndex, int32 Width = 1, int32 Height = 1)
    {
        FVector3d Normal = FVector3d::ZeroVector;
        Normal[Axis] = Sign;
        FVector3d U = FVector3d::ZeroVector;
        FVector3d V = FVector3d::ZeroVector;
        // UE uses (P2-P0) cross (P1-P0) as the outward triangle normal.
        U[(Axis + 2) % 3] = Sign * Half * Width;
        V[(Axis + 1) % 3] = Half * Height;
        const FVector3d Face = Center + Normal * Half;
        return {Cell, {Face-U-V, Face+U-V, Face+U+V, Face-U+V}, Normal, Color, LayerIndex};
    }

    static void AddFace(FDynamicMesh3& Mesh, const FSurfaceFace& Face)
    {
        auto* Normals = Mesh.Attributes()->PrimaryNormals();
        auto* Colors = Mesh.Attributes()->PrimaryColors();
        auto* TexCoords = Mesh.Attributes()->PrimaryUV();
        int32 Vertices[4], N[4], C[4], T[4];
        // Independent quads preserve sharp seams, including edge-only voxel contacts.
        for (int32 I = 0; I < 4; ++I)
        {
            Vertices[I] = Mesh.AppendVertex(Face.Points[I]);
            N[I] = Normals->AppendElement(FVector3f(Face.Normal));
            C[I] = Colors->AppendElement(Face.Color);
            T[I] = TexCoords->AppendElement(FSurfaceFace::UVs[I]);
        }
        for (int32 I = 1; I <= 2; ++I)
        {
            const int32 ID = Mesh.AppendTriangle(Vertices[0], Vertices[I], Vertices[I+1], Face.LayerIndex);
            Normals->SetTriangle(ID, FIndex3i(N[0], N[I], N[I+1]));
            Colors->SetTriangle(ID, FIndex3i(C[0], C[I], C[I+1]));
            TexCoords->SetTriangle(ID, FIndex3i(T[0], T[I], T[I+1]));
        }
    }

    bool VisitFaces(const UVoxelModel& Model, TSet<FIntVector>& Occupied,
        TFunctionRef<void(const FSurfaceFace&)> Visit, bool bSeparateLayers)
    {
        const double Size = Model.VoxelSizeCm;
        if (!FMath::IsFinite(Size) || Size <= 0)
        {
            return false;
        }
        Occupied.Reset();
        for (const FVoxelLayer& Layer : Model.Layers)
        {
            for (const auto& Cell : Layer.Voxels)
            {
                bool bDuplicate = false;
                Occupied.Add(Cell.Key, &bDuplicate);
                if (bDuplicate || !Model.Palette.IsValidIndex(Cell.Value))
                {
                    return false;
                }
            }
        }
        for (int32 L = 0; L < Model.Layers.Num(); ++L)
        {
            for (const auto& Cell : Model.Layers[L].Voxels)
            {
                const FLinearColor& Color = Model.Palette[Cell.Value];
                const FVector3d Center = FVector3d(Cell.Key) * Size;
                for (int32 Axis = 0; Axis < 3; ++Axis)
                {
                    for (int32 Sign : {-1, 1})
                    {
                        FIntVector Neighbor = Cell.Key;
                        if (Neighbor[Axis] != (Sign > 0 ? MAX_int32 : MIN_int32))
                        {
                            Neighbor[Axis] += Sign;
                            if (bSeparateLayers ? Model.Layers[L].Voxels.Contains(Neighbor) : Occupied.Contains(Neighbor))
                            {
                                continue;
                            }
                        }
                        Visit(MakeFace(Cell.Key, Center, Size * 0.5, Axis, Sign,
                            FVector4f(Color.R, Color.G, Color.B, 1.0f), L));
                    }
                }
            }
        }
        return true;
    }

    FIntVector ChunkKey(FIntVector Cell)
    {
        // Arithmetic right shift rounds negative coordinates toward minus infinity.
        static_assert(ChunkSide == 16);
        return FIntVector(Cell.X >> 4, Cell.Y >> 4, Cell.Z >> 4);
    }

    void AppendChunk(const UVoxelModel& Model, const FChunkCells& Cells,
        TFunctionRef<bool(FIntVector)> IsFilled, FDynamicMesh3& Mesh)
    {
        TArray<FIntVector> Sorted;
        Cells.GenerateKeyArray(Sorted);
        Sorted.Sort([](const FIntVector& A, const FIntVector& B)
        {
            if (A.Z != B.Z) return A.Z < B.Z;
            if (A.Y != B.Y) return A.Y < B.Y;
            return A.X < B.X;
        });
        const double Size = Model.VoxelSizeCm;
        TMap<FIntVector, FIntPoint> Faces;
        for (int32 Axis = 0; Axis < 3; ++Axis)
        for (int32 Sign : {-1, 1})
        {
            Faces.Reset();
            for (const auto& Cell : Cells)
            {
                FIntVector Neighbor = Cell.Key;
                if (Neighbor[Axis] != (Sign > 0 ? MAX_int32 : MIN_int32))
                {
                    Neighbor[Axis] += Sign;
                    if (IsFilled(Neighbor)) continue;
                }
                const int32 Index = Model.Layers[Cell.Value].Voxels.FindChecked(Cell.Key);
                Faces.Add(Cell.Key, FIntPoint(Cell.Value, Index));
            }
            const int32 U = (Axis + 2) % 3;
            const int32 V = (Axis + 1) % 3;
            for (const FIntVector& P : Sorted)
            {
                const FIntPoint* Entry = Faces.Find(P);
                if (!Entry) continue;
                const FIntPoint Key = *Entry;
                auto Matches = [&](int32 X, int32 Y)
                {
                    if (int64(P[U]) + X > MAX_int32 || int64(P[V]) + Y > MAX_int32) return false;
                    FIntVector Q = P;
                    Q[U] += X;
                    Q[V] += Y;
                    const auto* Other = Faces.Find(Q);
                    return Other && *Other == Key;
                };
                int32 W = 1, H = 1;
                while (Matches(W, 0)) ++W;
                for (;;)
                {
                    int32 X = 0;
                    while (X < W && Matches(X, H)) ++X;
                    if (X != W) break;
                    ++H;
                }
                for (int32 Y = 0; Y < H; ++Y)
                for (int32 X = 0; X < W; ++X)
                {
                    FIntVector Q = P;
                    Q[U] += X;
                    Q[V] += Y;
                    Faces.Remove(Q);
                }
                FVector Center(P);
                Center[U] += (W - 1) * 0.5;
                Center[V] += (H - 1) * 0.5;
                const auto& C = Model.Palette[Key.Y];
                AddFace(Mesh, MakeFace(P, Center * Size, Size * 0.5, Axis, Sign, FVector4f(C.R,C.G,C.B,1), Key.X, W,H));
            }
        }
    }

    bool BuildSurface(const UVoxelModel& Model, FDynamicMesh3& OutMesh)
    {
        FDynamicMesh3 Mesh;
        Mesh.EnableTriangleGroups();
        Mesh.EnableAttributes();
        Mesh.Attributes()->EnablePrimaryColors();
        TMap<FIntVector, FChunkCells> Chunks;
        if (Model.VoxelSizeCm <= 0 || !FMath::IsFinite(Model.VoxelSizeCm)) return false;
        for (int32 L = 0; L < Model.Layers.Num(); ++L)
        for (const auto& Cell : Model.Layers[L].Voxels)
        {
            if (Model.Layers[L].bHidden) continue;
            auto& Chunk = Chunks.FindOrAdd(ChunkKey(Cell.Key));
            if (Chunk.Contains(Cell.Key) || !Model.Palette.IsValidIndex(Cell.Value)) return false;
            Chunk.Add(Cell.Key, L);
        }
        for (const auto& Chunk : Chunks)
        {
            AppendChunk(Model, Chunk.Value, [&](FIntVector Cell)
            {
                const auto* Found = Chunks.Find(ChunkKey(Cell));
                return Found && Found->Contains(Cell);
            }, Mesh);
        }
        OutMesh = MoveTemp(Mesh);
        return true;
    }
}
