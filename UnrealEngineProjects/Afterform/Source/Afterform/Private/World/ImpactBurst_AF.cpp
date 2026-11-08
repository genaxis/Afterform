#include "World/ImpactBurst_AF.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace ImpactStyle_AF
{
	/** Gravity on the sparks (the world's gravity is x3: GDD 5.6), cm/s^2. */
	static constexpr float Gravity = 2940.0f;

	/** The engine cube is 100 cm wide. */
	static constexpr float CubeUnit = 100.0f;
}

AImpactBurst_AF::AImpactBurst_AF()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;

	Cubes = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Cubes"));
	RootComponent = Cubes;
	Cubes->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Cubes->SetCastShadow(false);
	Cubes->SetCanEverAffectNavigation(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (CubeMesh.Succeeded())
	{
		Cubes->SetStaticMesh(CubeMesh.Object);
	}
	if (BasicMaterial.Succeeded())
	{
		Cubes->SetMaterial(0, BasicMaterial.Object);
	}
}

AImpactBurst_AF* AImpactBurst_AF::Spawn(UWorld* World, const FVector& Location, const FVector& Direction, const FLinearColor& Color, int32 Count, float Size, float Speed)
{
	if (!World || World->GetNetMode() == NM_DedicatedServer || Count <= 0)
	{
		return nullptr;
	}
	FActorSpawnParameters Parameters;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AImpactBurst_AF* Burst = World->SpawnActor<AImpactBurst_AF>(AImpactBurst_AF::StaticClass(), FTransform(Location), Parameters);
	if (Burst)
	{
		Burst->Start(Direction, Color, Count, Size, Speed);
	}
	return Burst;
}

void AImpactBurst_AF::Start(const FVector& Direction, const FLinearColor& Color, int32 Count, float Size, float Speed)
{
	BitSize = Size;
	if (UMaterialInterface* Base = Cubes->GetMaterial(0))
	{
		Material = UMaterialInstanceDynamic::Create(Base, this);
		Material->SetVectorParameterValue(TEXT("Color"), Color);
		Cubes->SetMaterial(0, Material);
	}

	// Mostly along the blow, spread in a wide cone and a little upward, so the burst reads from any camera angle.
	const FVector Forward = Direction.IsNearlyZero() ? FVector::UpVector : Direction.GetSafeNormal();
	Bits.SetNum(Count);
	for (FBit& Bit : Bits)
	{
		const FVector Spread = FMath::VRandCone(Forward, FMath::DegreesToRadians(65.0f));
		Bit.Velocity = (Spread + FVector(0.0f, 0.0f, 0.45f)).GetSafeNormal() * Speed * FMath::FRandRange(0.5f, 1.2f);
		Bit.Rotation = FRotator(FMath::FRandRange(0.0f, 360.0f), FMath::FRandRange(0.0f, 360.0f), 0.0f);
		Bit.Spin = FRotator(FMath::FRandRange(-720.0f, 720.0f), FMath::FRandRange(-720.0f, 720.0f), 0.0f);
		Cubes->AddInstance(FTransform(Bit.Rotation, FVector::ZeroVector, FVector(BitSize / ImpactStyle_AF::CubeUnit)));
	}
	SetLifeSpan(Lifetime + 0.1f);
}

void AImpactBurst_AF::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;

	// The cubes fly, fall and spin; they shrink to nothing over the burst's life.
	const float Scale = FMath::Max(1.0f - Age / Lifetime, 0.0f) * BitSize / ImpactStyle_AF::CubeUnit;
	for (int32 Index = 0; Index < Bits.Num(); ++Index)
	{
		FBit& Bit = Bits[Index];
		Bit.Velocity.Z -= ImpactStyle_AF::Gravity * DeltaSeconds;
		Bit.Velocity *= FMath::Max(1.0f - 2.5f * DeltaSeconds, 0.0f);
		Bit.Position += Bit.Velocity * DeltaSeconds;
		Bit.Rotation += Bit.Spin * DeltaSeconds;
		Cubes->UpdateInstanceTransform(Index, FTransform(Bit.Rotation, Bit.Position, FVector(Scale)), false, Index == Bits.Num() - 1, true);
	}
}
