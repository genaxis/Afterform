#include "World/ELSoulShell.h"

#include "Characters/ELHeroCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Core/ELGameMode.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

AELSoulShell::AELSoulShell()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicatingMovement(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	BaseMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BaseMesh"));
	RootComponent = BaseMesh;
	BaseMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BaseMesh->SetRelativeScale3D(FVector(4.2f, 4.2f, 0.15f));

	PillarMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PillarMesh"));
	PillarMesh->SetupAttachment(BaseMesh);
	PillarMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PillarMesh->SetAbsolute(false, false, true);
	PillarMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 0.0f));
	PillarMesh->SetWorldScale3D(FVector(0.24f, 0.24f, 36.0f));

	if (CylinderMesh.Succeeded())
	{
		BaseMesh->SetStaticMesh(CylinderMesh.Object);
		PillarMesh->SetStaticMesh(CylinderMesh.Object);
	}
	if (BasicMaterial.Succeeded())
	{
		BaseMesh->SetMaterial(0, BasicMaterial.Object);
		PillarMesh->SetMaterial(0, BasicMaterial.Object);
	}
}

void AELSoulShell::SetOwnerHero(AELHeroCharacter* Hero)
{
	OwnerHero = Hero;
}

void AELSoulShell::BeginPlay()
{
	Super::BeginPlay();

	if (UMaterialInterface* Material = BaseMesh->GetMaterial(0))
	{
		ShellMaterial = UMaterialInstanceDynamic::Create(Material, this);
		ShellMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.2f, 0.85f, 0.9f));
		BaseMesh->SetMaterial(0, ShellMaterial);
		PillarMesh->SetMaterial(0, ShellMaterial);
	}

	// The pillar stands up from the disc.
	PillarMesh->SetWorldLocation(GetActorLocation() + FVector(0.0f, 0.0f, 1800.0f));
}

void AELSoulShell::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (ShellMaterial)
	{
		// Brighter as restoration progresses.
		ShellMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor::LerpUsingHSV(FLinearColor(0.15f, 0.5f, 0.6f), FLinearColor(0.7f, 1.0f, 1.0f), RestoreProgress));
	}

	if (!HasAuthority())
	{
		return;
	}

	if (!OwnerHero || !OwnerHero->IsInSoulForm())
	{
		Destroy();
		return;
	}

	bool bSomeoneRestoring = false;
	if (const AELGameMode* GameMode = GetWorld()->GetAuthGameMode<AELGameMode>())
	{
		for (const AELHeroCharacter* Ally : GameMode->GetAllHeroes())
		{
			bool bHolds = Ally && Ally->IsInteractHeld();
#if WITH_DEV_AUTOMATION_TESTS
			bHolds |= bHeldByTest;
#endif
			if (Ally && Ally != OwnerHero && Ally->IsAlive() && bHolds && FVector::Dist2D(Ally->GetActorLocation(), GetActorLocation()) <= RestoreRadius)
			{
				bSomeoneRestoring = true;
				break;
			}
		}
	}

	const float Rate = bSomeoneRestoring ? 1.0f / RestoreTime : -0.25f / RestoreTime;
	RestoreProgress = FMath::Clamp(RestoreProgress + Rate * DeltaSeconds, 0.0f, 1.0f);

	if (RestoreProgress >= 1.0f)
	{
		OwnerHero->ReviveAt(GetActorLocation(), RestoreHealthFraction);
		Destroy();
	}
}

void AELSoulShell::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AELSoulShell, OwnerHero);
	DOREPLIFETIME(AELSoulShell, RestoreProgress);
}
