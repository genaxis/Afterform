#include "World/HeroSwitchPoint_AF.h"

#include "Animation/AnimSequence.h"
#include "Characters/CharacterData_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/GameMode_AF.h"
#include "Core/RunSubsystem_AF.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

AHeroSwitchPoint_AF::AHeroSwitchPoint_AF()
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

	// Voxel models look along their Y axis, so the same quarter turn as on a hero's body; the shell stands on the stone.
	ShellMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("ShellMesh"));
	ShellMesh->SetupAttachment(RootComponent);
	ShellMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ShellMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 150.0f));
	ShellMesh->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
	ShellMesh->SetVisibility(false);
	StaticShellMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StaticShellMesh"));
	StaticShellMesh->SetupAttachment(RootComponent);
	StaticShellMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	StaticShellMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 150.0f));
	StaticShellMesh->SetVisibility(false);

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

void AHeroSwitchPoint_AF::BeginPlay()
{
	Super::BeginPlay();

	// The crystals of the test maps are a tester's tool: during a run the hero stays the one chosen in the Interworld.
	// A guest never knows of the run (it lives on the host), and a built game reaches these maps only in a run, so both
	// drop them too (owner's co-op test of 2026-11-07: the guest saw pedestals in the dimensions).
	const URunSubsystem_AF* Run = URunSubsystem_AF::Get(this);
	const bool bInRun = (Run && Run->IsAttemptRunning()) || GetNetMode() == NM_Client || !GIsEditor;
	if (!bShowShell && bInRun)
	{
		Destroy();
		return;
	}

	if (UMaterialInterface* Material = BaseMesh->GetMaterial(0))
	{
		UMaterialInstanceDynamic* BaseMaterial = UMaterialInstanceDynamic::Create(Material, this);
		BaseMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.15f, 0.15f, 0.17f));
		BaseMesh->SetMaterial(0, BaseMaterial);

		UMaterialInstanceDynamic* GlowMaterial = UMaterialInstanceDynamic::Create(Material, this);
		GlowMaterial->SetVectorParameterValue(TEXT("Color"), CrystalColor);
		CrystalMesh->SetMaterial(0, GlowMaterial);
	}

	if (bShowShell)
	{
		SetupShell();
	}
}

void AHeroSwitchPoint_AF::SetupShell()
{
	const AHeroCharacter_AF* Hero = HeroClass ? HeroClass->GetDefaultObject<AHeroCharacter_AF>() : nullptr;
	const UHeroData_AF* Data = Hero ? Hero->GetHeroData() : nullptr;
	if (Data && Data->StaticBody && !Data->BodyModel)
	{
		// The static-mesh hero: the same pale look on every part.
		StaticShellMesh->SetStaticMesh(Data->StaticBody);
		StaticShellMesh->SetVisibility(true);
		CrystalMesh->SetVisibility(false);
		if (UMaterialInstanceDynamic* BodyMaterial = StaticShellMesh->CreateDynamicMaterialInstance(0))
		{
			BodyMaterial->SetVectorParameterValue(TEXT("TintColor"), FLinearColor(0.35f, 0.9f, 0.85f));
			BodyMaterial->SetScalarParameterValue(TEXT("TintAmount"), 0.45f);
			for (int32 Slot = 1; Slot < StaticShellMesh->GetNumMaterials(); ++Slot)
			{
				StaticShellMesh->SetMaterial(Slot, BodyMaterial);
			}
		}
		if (UMaterialInterface* Overlay = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Afterform/Materials/M_StatusOverlay.M_StatusOverlay")))
		{
			UMaterialInstanceDynamic* OverlayMaterial = UMaterialInstanceDynamic::Create(Overlay, this);
			OverlayMaterial->SetVectorParameterValue(TEXT("Color"), CrystalColor);
			OverlayMaterial->SetScalarParameterValue(TEXT("Strength"), 0.35f);
			StaticShellMesh->SetOverlayMaterial(OverlayMaterial);
		}
		return;
	}
	if (!Data || !Data->BodyModel)
	{
		return;
	}

	ShellMesh->SetSkeletalMeshAsset(Data->BodyModel);
	ShellMesh->SetVisibility(true);
	CrystalMesh->SetVisibility(false);
	if (UAnimSequence* Idle = Data->Animations.FindRef(TEXT("Idle")))
	{
		ShellMesh->PlayAnimation(Idle, true);
	}

	// The shell has no one inside yet: pale, in the color of souls, with a light along its edges.
	if (UMaterialInstanceDynamic* BodyMaterial = ShellMesh->CreateDynamicMaterialInstance(0))
	{
		BodyMaterial->SetVectorParameterValue(TEXT("TintColor"), FLinearColor(0.35f, 0.9f, 0.85f));
		BodyMaterial->SetScalarParameterValue(TEXT("TintAmount"), 0.45f);
	}
	if (UMaterialInterface* Overlay = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Afterform/Materials/M_StatusOverlay.M_StatusOverlay")))
	{
		UMaterialInstanceDynamic* OverlayMaterial = UMaterialInstanceDynamic::Create(Overlay, this);
		OverlayMaterial->SetVectorParameterValue(TEXT("Color"), CrystalColor);
		OverlayMaterial->SetScalarParameterValue(TEXT("Strength"), 0.35f);
		ShellMesh->SetOverlayMaterial(OverlayMaterial);
	}
}

void AHeroSwitchPoint_AF::Tick(float DeltaSeconds)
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

	AGameMode_AF* GameMode = GetWorld()->GetAuthGameMode<AGameMode_AF>();
	if (!GameMode)
	{
		return;
	}

	for (TActorIterator<AHeroCharacter_AF> It(GetWorld()); It; ++It)
	{
		AHeroCharacter_AF* Hero = *It;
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
