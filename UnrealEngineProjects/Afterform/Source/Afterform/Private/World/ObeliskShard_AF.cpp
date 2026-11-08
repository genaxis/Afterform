#include "World/ObeliskShard_AF.h"

#include "Characters/HeroCharacter_AF.h"
#include "Components/StaticMeshComponent.h"
#include "Core/DebugSubsystem_AF.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

namespace ShardRules_AF
{
	/** Charge lost per second while nobody stands beside a shard. */
	constexpr float DecayPerSecond = 0.06f;
}

AObeliskShard_AF::AObeliskShard_AF()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicatingMovement(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Stone = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Stone"));
	Stone->SetupAttachment(Root);
	Stone->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, 700.0f), FRotator(0.0f, 45.0f, 0.0f));
	Stone->SetRelativeScale3D(FVector(2.2f, 2.2f, 14.0f));
	Stone->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Circle = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Circle"));
	Circle->SetupAttachment(Root);
	Circle->SetRelativeLocation(FVector(0.0f, 0.0f, 3.0f));
	Circle->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Circle->SetCastShadow(false);
	if (CubeMesh.Succeeded())
	{
		Stone->SetStaticMesh(CubeMesh.Object);
	}
	if (CylinderMesh.Succeeded())
	{
		Circle->SetStaticMesh(CylinderMesh.Object);
	}
}

void AObeliskShard_AF::BeginPlay()
{
	Super::BeginPlay();
	Circle->SetRelativeScale3D(FVector(Radius * 2.0f / 100.0f, Radius * 2.0f / 100.0f, 0.02f));
	if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
	{
		Glow = UMaterialInstanceDynamic::Create(Base, this);
		Stone->SetMaterial(0, Glow);
		Circle->SetMaterial(0, Glow);
	}
}

void AObeliskShard_AF::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Glow)
	{
		// Pale stone filling with the cold light of the Interworld; a full shard shines white.
		const FLinearColor Empty(0.18f, 0.2f, 0.26f);
		const FLinearColor Full(0.75f, 0.95f, 1.0f);
		Glow->SetVectorParameterValue(TEXT("Color"), IsCharged() ? FLinearColor(1.0f, 1.0f, 1.0f) : FMath::Lerp(Empty, Full, Charge));
	}
	if (!HasAuthority() || UDebugSubsystem_AF::AreEnemiesFrozen(this))
	{
		return;
	}
	bool bHeld = false;
	for (TActorIterator<AHeroCharacter_AF> It(GetWorld()); It && !bHeld; ++It)
	{
		bHeld = It->IsAlive() && FVector::Dist2D(It->GetActorLocation(), GetActorLocation()) <= Radius;
	}
	if (IsCharged())
	{
		return;
	}
	Charge = bHeld ? FMath::Min(Charge + DeltaSeconds / ChargeTime, 1.0f) : FMath::Max(Charge - ShardRules_AF::DecayPerSecond * DeltaSeconds, 0.0f);
}

void AObeliskShard_AF::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AObeliskShard_AF, Charge);
}
