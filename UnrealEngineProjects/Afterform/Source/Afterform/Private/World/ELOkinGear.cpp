#include "World/ELOkinGear.h"

#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Characters/ELCharacterBase.h"
#include "Characters/ELHeroCharacter.h"
#include "Characters/ELStatusEffectsComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/ELGameplayTags.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Heroes/Okin/ELOkinCharacter.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

namespace ELOkinGearRules
{
	/** Seconds between two checks of the circle, and how long what it gives lasts (a little longer). */
	static constexpr float ScanSeconds = 0.25f;
	static constexpr float TagSeconds = 0.4f;

	/** Seconds the mark stays on after a check inside the zone. */
	static constexpr float MarkSeconds = 1.0f;

	/** Seconds the arm stays out. */
	static constexpr float TetherSeconds = 0.3f;
}

// ------------------------------------------------------------------------------------------------
// The circle
// ------------------------------------------------------------------------------------------------

AELOkinField::AELOkinField()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	DiscMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DiscMesh"));
	RootComponent = DiscMesh;
	DiscMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	DiscMesh->SetCanEverAffectNavigation(false);
	DiscMesh->SetCastShadow(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (CylinderMesh.Succeeded())
	{
		DiscMesh->SetStaticMesh(CylinderMesh.Object);
	}
	if (BasicMaterial.Succeeded())
	{
		DiscMesh->SetMaterial(0, BasicMaterial.Object);
	}
}

void AELOkinField::BeginPlay()
{
	Super::BeginPlay();
	// A thin disc the size of the circle (the engine cylinder is 100 cm wide): rust for the order, pale steel for the cover.
	DiscMesh->SetWorldScale3D(FVector(Radius / 50.0f, Radius / 50.0f, 0.04f));
	if (UMaterialInterface* Material = DiscMesh->GetMaterial(0))
	{
		DiscMaterial = UMaterialInstanceDynamic::Create(Material, this);
		DiscMaterial->SetVectorParameterValue(TEXT("Color"), bRift ? FLinearColor(0.5f, 0.12f, 0.08f) : FLinearColor(0.42f, 0.4f, 0.36f));
		DiscMesh->SetMaterial(0, DiscMaterial);
	}
}

void AELOkinField::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Okin)
	{
		// It walks with him, on the ground under his feet.
		SetActorLocation(Okin->GetActorLocation() - FVector(0.0f, 0.0f, Okin->GetSimpleCollisionHalfHeight() - 3.0f));
	}
	if (!HasAuthority())
	{
		return;
	}
	Age += DeltaSeconds;
	if (!Okin || Age >= Seconds)
	{
		if (bRift && Okin)
		{
			Okin->ReleaseRiftStrike();
		}
		Destroy();
		return;
	}
	ScanClock -= DeltaSeconds;
	if (ScanClock <= 0.0f)
	{
		ScanClock = ELOkinGearRules::ScanSeconds;
		Scan();
	}
}

void AELOkinField::Scan()
{
	const FVector Center = GetActorLocation();
	if (bRift)
	{
		// The mark does not fall off inside the zone.
		AActor* Mark = Okin->GetMark();
		if (Mark && FVector::Dist2D(Mark->GetActorLocation(), Center) <= Radius)
		{
			Okin->SetMark(Mark, ELOkinGearRules::MarkSeconds);
		}
		return;
	}
	for (TActorIterator<AELHeroCharacter> It(GetWorld()); It; ++It)
	{
		AELHeroCharacter* Hero = *It;
		if (!Hero->IsAlive() || FVector::Dist2D(Hero->GetActorLocation(), Center) > Radius)
		{
			continue;
		}
		if (UELAbilitySystemComponent* AbilitySystem = Hero->GetELAbilitySystem())
		{
			AbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateArmCover), ELOkinGearRules::TagSeconds, true);
		}
		if (UELStatusEffectsComponent* Status = Hero->GetStatusEffects())
		{
			Status->ClearEffect(EELStatusEffect::Distortion);
		}
	}
}

void AELOkinField::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AELOkinField, Okin, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AELOkinField, Radius, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AELOkinField, Seconds, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AELOkinField, bRift, COND_InitialOnly);
}

// ------------------------------------------------------------------------------------------------
// The arm flung out
// ------------------------------------------------------------------------------------------------

AELOkinTether::AELOkinTether()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	LineMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LineMesh"));
	RootComponent = LineMesh;
	LineMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LineMesh->SetCanEverAffectNavigation(false);
	LineMesh->SetCastShadow(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (CubeMesh.Succeeded())
	{
		LineMesh->SetStaticMesh(CubeMesh.Object);
	}
	if (BasicMaterial.Succeeded())
	{
		LineMesh->SetMaterial(0, BasicMaterial.Object);
	}
}

void AELOkinTether::Show(AELCharacterBase* Okin, AActor* Target)
{
	if (!Okin || !Target || !Okin->HasAuthority())
	{
		return;
	}
	const FTransform Transform(FRotator::ZeroRotator, Okin->GetActorLocation());
	if (AELOkinTether* Tether = Okin->GetWorld()->SpawnActorDeferred<AELOkinTether>(AELOkinTether::StaticClass(), Transform, Okin))
	{
		Tether->From = Okin;
		Tether->To = Target;
		Tether->FinishSpawning(Transform);
	}
}

void AELOkinTether::BeginPlay()
{
	Super::BeginPlay();
	SetLifeSpan(ELOkinGearRules::TetherSeconds);
	if (UMaterialInterface* Material = LineMesh->GetMaterial(0))
	{
		UMaterialInstanceDynamic* Dynamic = UMaterialInstanceDynamic::Create(Material, this);
		Dynamic->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.32f, 0.26f, 0.22f));
		LineMesh->SetMaterial(0, Dynamic);
	}
}

void AELOkinTether::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!From || !To)
	{
		return;
	}
	// From the shoulder to the enemy's middle.
	const FVector Start = From->GetActorLocation() + FVector(0.0f, 0.0f, 120.0f);
	const FVector End = To->GetActorLocation();
	const FVector Line = End - Start;
	SetActorLocationAndRotation(Start + Line * 0.5f, Line.Rotation());
	SetActorScale3D(FVector(Line.Size() / 100.0f, 0.5f, 0.5f));
}

void AELOkinTether::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AELOkinTether, From, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AELOkinTether, To, COND_InitialOnly);
}
