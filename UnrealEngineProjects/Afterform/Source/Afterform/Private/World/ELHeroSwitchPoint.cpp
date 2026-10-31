#include "World/ELHeroSwitchPoint.h"

#include "Characters/ELHeroCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Core/ELGameMode.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

AELHeroSwitchPoint::AELHeroSwitchPoint()
{
	PrimaryActorTick.bCanEverTick = true;

	// The actor's location is the floor point under the pedestal.
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	BaseMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BaseMesh"));
	BaseMesh->SetupAttachment(RootComponent);
	BaseMesh->SetRelativeScale3D(FVector(3.6f, 3.6f, 1.5f));
	BaseMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 75.0f));

	CrystalMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CrystalMesh"));
	CrystalMesh->SetupAttachment(RootComponent);
	CrystalMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CrystalMesh->SetRelativeScale3D(FVector(1.35f, 1.35f, 1.35f));
	CrystalMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 600.0f));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (CylinderMesh.Succeeded())
	{
		BaseMesh->SetStaticMesh(CylinderMesh.Object);
	}
	if (CubeMesh.Succeeded())
	{
		CrystalMesh->SetStaticMesh(CubeMesh.Object);
	}
	if (BasicMaterial.Succeeded())
	{
		BaseMesh->SetMaterial(0, BasicMaterial.Object);
		CrystalMesh->SetMaterial(0, BasicMaterial.Object);
	}
}

void AELHeroSwitchPoint::BeginPlay()
{
	Super::BeginPlay();

	if (UMaterialInterface* Material = BaseMesh->GetMaterial(0))
	{
		UMaterialInstanceDynamic* BaseMaterial = UMaterialInstanceDynamic::Create(Material, this);
		BaseMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.15f, 0.15f, 0.17f));
		BaseMesh->SetMaterial(0, BaseMaterial);

		UMaterialInstanceDynamic* GlowMaterial = UMaterialInstanceDynamic::Create(Material, this);
		GlowMaterial->SetVectorParameterValue(TEXT("Color"), CrystalColor);
		CrystalMesh->SetMaterial(0, GlowMaterial);
	}
}

void AELHeroSwitchPoint::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// The crystal spins and bobs so the pedestal reads as interactive.
	const float Time = GetWorld()->GetTimeSeconds();
	CrystalMesh->SetRelativeRotation(FRotator(45.0f, Time * 60.0f, 45.0f));
	CrystalMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 600.0f + 45.0f * FMath::Sin(Time * 2.0f)));

	if (!HasAuthority() || !HeroClass || Time < NextAttemptTime)
	{
		return;
	}

	AELGameMode* GameMode = GetWorld()->GetAuthGameMode<AELGameMode>();
	if (!GameMode)
	{
		return;
	}

	for (TActorIterator<AELHeroCharacter> It(GetWorld()); It; ++It)
	{
		AELHeroCharacter* Hero = *It;
		if (Hero && Hero->IsInteractHeld() && !Hero->IsA(HeroClass)
			&& FVector::Dist2D(Hero->GetActorLocation(), GetActorLocation()) <= UseRadius)
		{
			NextAttemptTime = Time + 1.5f;
			GameMode->SwitchHero(Hero, HeroClass);

			// The hero list just changed; check again next frame.
			break;
		}
	}
}
