#include "World/SoulShell_AF.h"

#include "Characters/HeroCharacter_AF.h"
#include "Components/StaticMeshComponent.h"
#include "Core/GameMode_AF.h"
#include "Core/PlayerController_AF.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

ASoulShell_AF::ASoulShell_AF()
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

void ASoulShell_AF::SetOwnerHero(AHeroCharacter_AF* Hero)
{
	OwnerHero = Hero;
}

void ASoulShell_AF::BeginPlay()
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

void ASoulShell_AF::Tick(float DeltaSeconds)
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
	const AHeroCharacter_AF* Restorer = nullptr;
	if (const AGameMode_AF* GameMode = GetWorld()->GetAuthGameMode<AGameMode_AF>())
	{
		for (const AHeroCharacter_AF* Ally : GameMode->GetAllHeroes())
		{
			bool bHolds = Ally && Ally->IsInteractHeld();
#if WITH_DEV_AUTOMATION_TESTS
			bHolds |= bHeldByTest;
#endif
			if (Ally && Ally != OwnerHero && Ally->IsAlive() && bHolds && FVector::Dist2D(Ally->GetActorLocation(), GetActorLocation()) <= RestoreRadius)
			{
				bSomeoneRestoring = true;
				Restorer = Ally;
				break;
			}
		}
	}

	const float Rate = bSomeoneRestoring ? 1.0f / RestoreTime : -0.25f / RestoreTime;
	RestoreProgress = FMath::Clamp(RestoreProgress + Rate * DeltaSeconds, 0.0f, 1.0f);

	if (RestoreProgress >= 1.0f)
	{
		OwnerHero->ReviveAt(GetActorLocation(), RestoreHealthFraction);
		// The team chat tells who brought whom back (owner, 2026-11-16).
		if (const AGameMode_AF* GameMode = GetWorld()->GetAuthGameMode<AGameMode_AF>())
		{
			GameMode->TellTeam(ETeamEvent_AF::Restored, OwnerHero->GetPlayerState(), Restorer ? Restorer->GetPlayerState() : nullptr);
		}
		Destroy();
	}
}

void ASoulShell_AF::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ASoulShell_AF, OwnerHero);
	DOREPLIFETIME(ASoulShell_AF, RestoreProgress);
}
