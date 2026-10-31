#include "World/ELPingMarker.h"

#include "Characters/ELCharacterBase.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

namespace ELPingColors
{
	/** One color per player slot (co-op up to 4 players). Never red: red means enemy danger (GDD 14.15). */
	static const FLinearColor Players[] = {
		FLinearColor(0.35f, 0.85f, 1.0f),
		FLinearColor(1.0f, 0.85f, 0.3f),
		FLinearColor(0.6f, 1.0f, 0.45f),
		FLinearColor(0.85f, 0.55f, 1.0f),
	};
}

AELPingMarker::AELPingMarker()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	DiamondMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DiamondMesh"));
	DiamondMesh->SetupAttachment(RootComponent);
	DiamondMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	DiamondMesh->SetCastShadow(false);
	DiamondMesh->SetRelativeScale3D(FVector(0.6f));

	BeamMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BeamMesh"));
	BeamMesh->SetupAttachment(RootComponent);
	BeamMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BeamMesh->SetCastShadow(false);
	BeamMesh->SetRelativeScale3D(FVector(0.08f, 0.08f, 6.0f));
	BeamMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 300.0f));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (CubeMesh.Succeeded())
	{
		DiamondMesh->SetStaticMesh(CubeMesh.Object);
	}
	if (CylinderMesh.Succeeded())
	{
		BeamMesh->SetStaticMesh(CylinderMesh.Object);
	}
	if (BasicMaterial.Succeeded())
	{
		DiamondMesh->SetMaterial(0, BasicMaterial.Object);
		BeamMesh->SetMaterial(0, BasicMaterial.Object);
	}
}

void AELPingMarker::Configure(AELCharacterBase* InTarget, const FString& InOwnerName, int32 InPlayerId)
{
	Target = InTarget;
	OwnerName = InOwnerName;
	PlayerId = InPlayerId;
}

FLinearColor AELPingMarker::GetPingColor() const
{
	return GetPlayerColor(PlayerId);
}

FLinearColor AELPingMarker::GetPlayerColor(int32 InPlayerId)
{
	return ELPingColors::Players[FMath::Abs(InPlayerId) % UE_ARRAY_COUNT(ELPingColors::Players)];
}

void AELPingMarker::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		SetLifeSpan(PingLifetime);
	}

	if (UMaterialInterface* Material = DiamondMesh->GetMaterial(0))
	{
		PingMaterial = UMaterialInstanceDynamic::Create(Material, this);
		PingMaterial->SetVectorParameterValue(TEXT("Color"), GetPingColor());
		DiamondMesh->SetMaterial(0, PingMaterial);
		BeamMesh->SetMaterial(0, PingMaterial);
	}
}

void AELPingMarker::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;

	// An enemy ping rides above the enemy's head; a dead enemy ends it.
	if (AELCharacterBase* Followed = Target.Get())
	{
		if (!Followed->IsAlive())
		{
			if (HasAuthority())
			{
				Destroy();
			}
			return;
		}
		SetActorLocation(Followed->GetActorLocation() + FVector(0.0f, 0.0f, Followed->GetSimpleCollisionHalfHeight()));
		BeamMesh->SetVisibility(false);
	}

	// Pops in, then floats and spins.
	const float Pop = FMath::Min(Age / 0.2f, 1.0f);
	DiamondMesh->SetRelativeScale3D(FVector(0.6f * Pop));
	DiamondMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 650.0f + 40.0f * FMath::Sin(Age * 3.0f)));
	DiamondMesh->SetRelativeRotation(FRotator(45.0f, Age * 90.0f, 45.0f));
	if (PingMaterial)
	{
		PingMaterial->SetVectorParameterValue(TEXT("Color"), GetPingColor() * (Target.IsValid() ? FLinearColor(1.0f, 0.55f, 0.45f) : FLinearColor::White));
	}
}

void AELPingMarker::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AELPingMarker, Target, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AELPingMarker, OwnerName, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AELPingMarker, PlayerId, COND_InitialOnly);
}
