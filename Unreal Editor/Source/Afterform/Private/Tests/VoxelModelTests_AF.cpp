// Checks of the imported voxel art (Utilities/VoxToGltf.py + Utilities/ImportVoxelModels.py):
// the hero skeletons have the bones the procedural animation needs, the meshes keep their painted colors,
// the size follows GDD 5.6 (1 voxel = 10 cm) and the hero data points at the models. It also checks that the masters of the world
// and of the models (M_Surface, M_Voxel) find every value of their material parameter collections: a lost value makes the
// engine draw its grey default material instead, in the editor and in a built game (owner, 2026-11-09: "where are all the textures").

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Characters/CharacterData_AF.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCollectionParameter.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialParameterCollection.h"
#include "MeshDescription.h"
#include "Rendering/SkeletalMeshLODModel.h"
#include "Rendering/SkeletalMeshModel.h"
#include "StaticMeshAttributes.h"

namespace VoxelModelTestUtils_AF
{
	/** Share of vertex colors that are not plain white in a static mesh (0 when the colors were lost on import). */
	static float PaintedShare(const UStaticMesh* Mesh)
	{
		const FMeshDescription* Description = Mesh ? Mesh->GetMeshDescription(0) : nullptr;
		if (!Description)
		{
			return 0.0f;
		}

		const FStaticMeshConstAttributes Attributes(*Description);
		const TVertexInstanceAttributesConstRef<FVector4f> Colors = Attributes.GetVertexInstanceColors();
		int32 Painted = 0;
		int32 Total = 0;
		for (const FVertexInstanceID Instance : Description->VertexInstances().GetElementIDs())
		{
			const FVector4f Color = Colors[Instance];
			Painted += (Color.X < 0.99f || Color.Y < 0.99f || Color.Z < 0.99f) ? 1 : 0;
			++Total;
		}
		return Total > 0 ? float(Painted) / float(Total) : 0.0f;
	}

	/** Same for a skeletal mesh, read from its imported source model. */
	static float PaintedShare(USkeletalMesh* Mesh)
	{
		const FSkeletalMeshModel* Model = Mesh ? Mesh->GetImportedModel() : nullptr;
		if (!Model || Model->LODModels.IsEmpty())
		{
			return 0.0f;
		}

		int32 Painted = 0;
		int32 Total = 0;
		TSet<FColor> Distinct;
		for (const FSkelMeshSection& Section : Model->LODModels[0].Sections)
		{
			for (const FSoftSkinVertex& Vertex : Section.SoftVertices)
			{
				Painted += (Vertex.Color.R < 252 || Vertex.Color.G < 252 || Vertex.Color.B < 252) ? 1 : 0;
				++Total;
				if (Distinct.Num() < 12)
				{
					Distinct.Add(Vertex.Color);
				}
			}
		}

		// A few of the stored colors, to compare with the MagicaVoxel palette when tuning the pipeline.
		FString Sample;
		for (const FColor& Color : Distinct)
		{
			Sample += FString::Printf(TEXT(" (%d,%d,%d,%d)"), Color.R, Color.G, Color.B, Color.A);
		}
		UE_LOG(LogTemp, Display, TEXT("[VoxelColors] %s:%s"), *Mesh->GetName(), *Sample);
		return Total > 0 ? float(Painted) / float(Total) : 0.0f;
	}

	/** True if the faces on the very top of the model point up (outward) and none point down (inside-out mesh). */
	static bool HasOutwardTopFaces(USkeletalMesh* Mesh)
	{
		const FSkeletalMeshModel* Model = Mesh ? Mesh->GetImportedModel() : nullptr;
		if (!Model || Model->LODModels.IsEmpty())
		{
			return false;
		}

		float TopZ = -UE_BIG_NUMBER;
		for (const FSkelMeshSection& Section : Model->LODModels[0].Sections)
		{
			for (const FSoftSkinVertex& Vertex : Section.SoftVertices)
			{
				TopZ = FMath::Max(TopZ, Vertex.Position.Z);
			}
		}

		bool bUp = false;
		bool bDown = false;
		for (const FSkelMeshSection& Section : Model->LODModels[0].Sections)
		{
			for (const FSoftSkinVertex& Vertex : Section.SoftVertices)
			{
				if (FMath::IsNearlyEqual(Vertex.Position.Z, TopZ, 0.1f))
				{
					const FVector3f Normal(Vertex.TangentZ);
					bUp |= Normal.Z > 0.9f;
					bDown |= Normal.Z < -0.9f;
				}
			}
		}
		return bUp && !bDown;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVoxelModelTest_AF, "Afterform.Art.VoxelModels",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FVoxelModelTest_AF::RunTest(const FString& Parameters)
{
	using namespace VoxelModelTestUtils_AF;

	static const TCHAR* RequiredBones[] = { TEXT("root"), TEXT("pelvis"), TEXT("spine_01"), TEXT("spine_02"), TEXT("neck_01"), TEXT("head"),
		TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l"), TEXT("upperarm_r"), TEXT("lowerarm_r"), TEXT("hand_r"),
		TEXT("thumb_01_l"), TEXT("thumb_02_l"), TEXT("index_01_l"), TEXT("index_02_l"), TEXT("pinky_02_l"),
		TEXT("thumb_01_r"), TEXT("index_02_r"), TEXT("pinky_02_r"),
		TEXT("thigh_l"), TEXT("calf_l"), TEXT("foot_l"), TEXT("ball_l"), TEXT("thigh_r"), TEXT("calf_r"), TEXT("foot_r"), TEXT("ball_r") };

	struct FHeroCase
	{
		const TCHAR* DataPath;
		const TCHAR* Name;
		float HeightCm;
	};
	// Heights from the art bible (GDD 5.6.3): Hans 58 voxels, Gwil 58 voxels.
	const FHeroCase Heroes[] = {
		{ TEXT("/Game/Afterform/Data/Heroes/DA_HeroHans.DA_HeroHans"), TEXT("Hans"), 580.0f },
		{ TEXT("/Game/Afterform/Data/Heroes/DA_HeroGwil.DA_HeroGwil"), TEXT("Gwil"), 580.0f },
	};

	for (const FHeroCase& Hero : Heroes)
	{
		const UHeroData_AF* Data = LoadObject<UHeroData_AF>(nullptr, Hero.DataPath);
		if (!TestNotNull(FString::Printf(TEXT("%s data exists"), Hero.Name), Data))
		{
			continue;
		}

		// Since 2026-11-08 the body is one Static Mesh: every part a material slot, a socket at every joint.
		UStaticMesh* Body = Data->StaticBody;
		if (!TestNotNull(FString::Printf(TEXT("%s has a voxel model"), Hero.Name), Body))
		{
			continue;
		}
		for (const TCHAR* Bone : RequiredBones)
		{
			TestNotNull(FString::Printf(TEXT("%s has a socket at %s"), Hero.Name, Bone), Body->FindSocket(Bone));
		}
		TestTrue(FString::Printf(TEXT("%s keeps its palm as its own part"), Hero.Name), Body->GetMaterialIndex(TEXT("Hand_R")) != INDEX_NONE);
		const UMaterialInterface* BodyMaterial = Body->GetMaterial(0);
		TestTrue(FString::Printf(TEXT("%s uses the voxel material"), Hero.Name), BodyMaterial && BodyMaterial->GetName() == TEXT("M_Voxel"));
		const float Height = Body->GetBounds().BoxExtent.Z * 2.0f;
		TestTrue(FString::Printf(TEXT("%s is %.0f cm tall (GDD: %.0f)"), Hero.Name, Height, Hero.HeightCm), FMath::IsNearlyEqual(Height, Hero.HeightCm, 15.0f));
		const float Painted = PaintedShare(Body);
		TestTrue(FString::Printf(TEXT("%s keeps its painted colors (%.0f%% colored vertices)"), Hero.Name, Painted * 100.0f), Painted > 0.5f);

		TestTrue(FString::Printf(TEXT("%s carries its weapons"), Hero.Name), Data->Weapons.Num() > 0);
		for (const FWeaponModel_AF& Weapon : Data->Weapons)
		{
			if (TestNotNull(FString::Printf(TEXT("%s weapon mesh is set"), Hero.Name), Weapon.Mesh.Get()))
			{
				TestNotNull(FString::Printf(TEXT("%s weapon socket %s exists"), Hero.Name, *Weapon.Bone.ToString()), Body->FindSocket(Weapon.Bone));
				const UMaterialInterface* WeaponMaterial = Weapon.Mesh->GetMaterial(0);
				TestTrue(FString::Printf(TEXT("%s weapon %s uses the voxel material"), Hero.Name, *Weapon.Mesh->GetName()), WeaponMaterial && WeaponMaterial->GetName() == TEXT("M_Voxel"));
				const float WeaponPainted = PaintedShare(Weapon.Mesh.Get());
				TestTrue(FString::Printf(TEXT("%s weapon %s keeps its colors (%.0f%%)"), Hero.Name, *Weapon.Mesh->GetName(), WeaponPainted * 100.0f), WeaponPainted > 0.5f);
			}
		}
	}

	// Every collection node of the masters names a value its collection really has (and holds that value's id).
	const TCHAR* const Masters[] = { TEXT("/Game/Afterform/Materials/M_Surface.M_Surface"), TEXT("/Game/Afterform/Art/Materials/M_Voxel.M_Voxel") };
	for (const TCHAR* Path : Masters)
	{
		const UMaterial* Master = LoadObject<UMaterial>(nullptr, Path);
		if (!TestNotNull(FString::Printf(TEXT("%s exists"), Path), Master))
		{
			continue;
		}
		for (const UMaterialExpression* Expression : Master->GetExpressions())
		{
			const UMaterialExpressionCollectionParameter* Node = Cast<UMaterialExpressionCollectionParameter>(Expression);
			if (!Node)
			{
				continue;
			}
			const bool bBound = Node->Collection && !Node->ParameterName.IsNone() && Node->Collection->GetParameterId(Node->ParameterName) == Node->ParameterId;
			TestTrue(FString::Printf(TEXT("%s: collection value %s is found (else the master falls back to grey)"), Path, *Node->ParameterName.ToString()), bBound);
		}
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
