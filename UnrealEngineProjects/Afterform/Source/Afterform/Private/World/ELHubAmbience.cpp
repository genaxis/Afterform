#include "World/ELHubAmbience.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace ELHubAmbienceLook
{
	/** Meters to cm. */
	static FVector M(float X, float Y, float Z) { return FVector(X, Y, Z) * 100.0f; }

	/** The memory fires of Tools/InterworldLook.py (meters): sparks rise from their crystals, 7 m up. */
	static const FVector2D Fires[] = { { -14.0f, -48.0f }, { 14.0f, -48.0f }, { -14.0f, 34.0f }, { 14.0f, 34.0f }, { -11.0f, 70.0f },
		{ 11.0f, 70.0f }, { -11.0f, 108.0f }, { 11.0f, 108.0f }, { 84.0f, -10.0f }, { 84.0f, 10.0f } };

	/** A stable pseudo-random number 0..1 from an index and a salt (the same picture on every machine). */
	static float Hash(int32 Index, int32 Salt)
	{
		return FMath::Frac(FMath::Sin(Index * 12.9898f + Salt * 78.233f) * 43758.5453f);
	}

	/** The winding way of the souls: x of the trace (m) at a given y, the same curve as InterworldLook.py's trace. */
	static float TraceX(float Y)
	{
		return FMath::Sin(Y * 0.07f) * 3.5f + FMath::Sin(Y * 0.19f + 1.3f) * 1.2f;
	}
}

AELHubAmbience::AELHubAmbience()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

UInstancedStaticMeshComponent* AELHubAmbience::MakeCubes(const TCHAR* Name, UMaterialInterface* Material)
{
	UInstancedStaticMeshComponent* Cubes = NewObject<UInstancedStaticMeshComponent>(this, Name);
	Cubes->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	Cubes->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Cubes->SetCanEverAffectNavigation(false);
	Cubes->SetCastShadow(false);
	Cubes->SetMobility(EComponentMobility::Movable);
	Cubes->SetupAttachment(RootComponent);
	Cubes->RegisterComponent();
	if (Material)
	{
		Cubes->SetMaterial(0, Material);
	}
	return Cubes;
}

UInstancedStaticMeshComponent* AELHubAmbience::MakeCloud(int32 Index, UMaterialInterface* Material)
{
	using namespace ELHubAmbienceLook;
	UInstancedStaticMeshComponent* Blocks = MakeCubes(*FString::Printf(TEXT("Cloud%d"), Index), Material);
	// A stylized cloud: a wide flat base, two or three smaller tiers stacked on it, all square blocks (the voxel look).
	const float Width = 2600.0f + Hash(Index, 1) * 2600.0f;
	const float Depth = Width * (0.45f + Hash(Index, 2) * 0.25f);
	float Tier = 1.0f;
	float Lift = 0.0f;
	for (int32 Level = 0; Level < 3 && Tier > 0.25f; ++Level)
	{
		const int32 Puffs = 3 - Level;
		for (int32 Puff = 0; Puff < Puffs; ++Puff)
		{
			const float Shift = (Puff - (Puffs - 1) * 0.5f) * Width * 0.28f * Tier + (Hash(Index * 7 + Puff, 3 + Level) - 0.5f) * Width * 0.15f;
			const FVector Size(Width * Tier * (0.55f + Hash(Index + Puff, 5 + Level) * 0.25f), Depth * Tier, 380.0f + Hash(Index, 9 + Level) * 260.0f);
			Blocks->AddInstance(FTransform(FRotator::ZeroRotator, FVector(Shift, 0.0f, Lift + Size.Z * 0.5f), Size / 100.0f));
		}
		Lift += 300.0f;
		Tier *= 0.62f;
	}
	return Blocks;
}

void AELHubAmbience::BeginPlay()
{
	Super::BeginPlay();
	using namespace ELHubAmbienceLook;

	// Clouds: pale lavender voxel stone that glows a little, so they read against the night of the Interworld.
	UMaterialInterface* Surface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Afterform/Materials/M_ELSurface.M_ELSurface"));
	UMaterialInstanceDynamic* CloudLook = Surface ? UMaterialInstanceDynamic::Create(Surface, this) : nullptr;
	if (CloudLook)
	{
		CloudLook->SetVectorParameterValue(TEXT("DarkColor"), FLinearColor(0.16f, 0.13f, 0.26f));
		CloudLook->SetVectorParameterValue(TEXT("LightColor"), FLinearColor(0.34f, 0.3f, 0.48f));
		CloudLook->SetVectorParameterValue(TEXT("GlowColor"), FLinearColor(0.42f, 0.36f, 0.7f));
		CloudLook->SetScalarParameterValue(TEXT("FlatGlow"), 0.12f);
		CloudLook->SetScalarParameterValue(TEXT("CrackGlow"), 0.0f);
	}
	for (int32 Index = 0; Index < CloudCount; ++Index)
	{
		FCloud Cloud;
		Cloud.Blocks = MakeCloud(Index, CloudLook);
		CloudComponents.Add(Cloud.Blocks);
		Cloud.Radius = 17000.0f + Hash(Index, 11) * 16000.0f;
		Cloud.Angle = Index * (UE_TWO_PI / CloudCount) + Hash(Index, 12);
		// Most clouds lie below the platform's edge, a few float high above it.
		Cloud.Height = Index % 4 == 0 ? 5000.0f + Hash(Index, 13) * 4000.0f : -9000.0f + Hash(Index, 13) * 6000.0f;
		Cloud.Speed = (0.006f + Hash(Index, 14) * 0.008f) * (Index % 3 == 0 ? -1.0f : 1.0f);
		Clouds.Add(Cloud);
	}

	Souls = MakeCubes(TEXT("Souls"), LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Afterform/Materials/MI_ELSoulTrace.MI_ELSoulTrace")));
	for (int32 Index = 0; Index < SoulCount; ++Index)
	{
		Souls->AddInstance(FTransform());
	}
	Sparks = MakeCubes(TEXT("Sparks"), LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Afterform/Materials/MI_ELMemoryFire.MI_ELMemoryFire")));
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Fires) * SparksPerFire; ++Index)
	{
		Sparks->AddInstance(FTransform());
	}
	Debris = MakeCubes(TEXT("Debris"), LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Afterform/Materials/MI_ELChaosFracture.MI_ELChaosFracture")));
	for (int32 Index = 0; Index < DebrisCount; ++Index)
	{
		Debris->AddInstance(FTransform());
	}
}

void AELHubAmbience::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	using namespace ELHubAmbienceLook;
	Clock += DeltaSeconds;

	// Clouds circle the platform, slowly, each at its own pace; their long side follows the way they go.
	for (FCloud& Cloud : Clouds)
	{
		Cloud.Angle += Cloud.Speed * DeltaSeconds;
		const FVector Place(FMath::Cos(Cloud.Angle) * Cloud.Radius, FMath::Sin(Cloud.Angle) * Cloud.Radius, Cloud.Height + FMath::Sin(Clock * 0.1f + Cloud.Radius) * 150.0f);
		Cloud.Blocks->SetRelativeLocationAndRotation(Place, FRotator(0.0f, FMath::RadiansToDegrees(Cloud.Angle) + 90.0f, 0.0f));
	}

	// Souls flow from the Circle to the Edge along the winding trace, rise and fall, grow and fade at both ends.
	for (int32 Index = 0; Index < SoulCount; ++Index)
	{
		const float Phase = FMath::Frac(Hash(Index, 21) + Clock * (0.018f + Hash(Index, 22) * 0.012f));
		const float Y = FMath::Lerp(-60.0f, 116.0f, Phase);
		const float X = TraceX(Y) + (Hash(Index, 23) - 0.5f) * 5.0f + FMath::Sin(Clock * 1.3f + Index) * 0.8f;
		const float Z = 1.5f + Hash(Index, 24) * 5.0f + FMath::Sin(Clock * 2.0f + Index * 1.7f) * 0.8f;
		const float Fade = FMath::Clamp(FMath::Min(Phase, 1.0f - Phase) * 8.0f, 0.0f, 1.0f);
		const float Size = (0.28f + Hash(Index, 25) * 0.3f) * Fade;
		Souls->UpdateInstanceTransform(Index, FTransform(FRotator(Clock * 40.0f + Index * 20.0f, Clock * 60.0f, 0.0f), M(X, Y, Z), FVector(Size)), true, false, true);
	}

	// Sparks rise from every memory fire and go out.
	int32 Spark = 0;
	for (int32 Fire = 0; Fire < UE_ARRAY_COUNT(Fires); ++Fire)
	{
		for (int32 Each = 0; Each < SparksPerFire; ++Each, ++Spark)
		{
			const float Life = FMath::Frac(Hash(Spark, 31) + Clock * (0.35f + Hash(Spark, 32) * 0.2f));
			const FVector Place(Fires[Fire].X + FMath::Sin(Clock * 3.0f + Spark) * 0.6f * Life, Fires[Fire].Y + FMath::Cos(Clock * 2.0f + Spark) * 0.6f * Life, 8.0f + Life * 7.0f);
			Sparks->UpdateInstanceTransform(Spark, FTransform(FRotator(0.0f, Clock * 120.0f + Spark * 30.0f, 45.0f), M(Place.X, Place.Y, Place.Z), FVector(0.22f * (1.0f - Life))), true, false, true);
		}
	}

	// Debris of other worlds turns and bobs in the air around the platform.
	for (int32 Index = 0; Index < DebrisCount; ++Index)
	{
		const float Angle = Index * 0.449f * UE_TWO_PI + Clock * 0.01f;
		const float Radius = 120.0f + Hash(Index, 41) * 60.0f;
		const FVector Place(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, 10.0f + Hash(Index, 42) * 40.0f + FMath::Sin(Clock * 0.5f + Index) * 3.0f);
		const float Size = 2.0f + Hash(Index, 43) * 5.0f;
		Debris->UpdateInstanceTransform(Index, FTransform(FRotator(Clock * (8.0f + Index), Clock * (12.0f + Index * 2.0f), Index * 30.0f), M(Place.X, Place.Y, Place.Z), FVector(Size, Size * 0.7f, Size * 0.5f)), true, false, true);
	}
	Souls->MarkRenderStateDirty();
	Sparks->MarkRenderStateDirty();
	Debris->MarkRenderStateDirty();
}
