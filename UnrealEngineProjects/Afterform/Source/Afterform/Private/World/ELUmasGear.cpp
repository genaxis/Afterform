#include "World/ELUmasGear.h"

#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "Characters/ELCharacterBase.h"
#include "Characters/ELEnemyCharacter.h"
#include "Characters/ELVoxelAnimator.h"
#include "Components/StaticMeshComponent.h"
#include "Core/ELGameplayTags.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "World/ELLancerLine.h"

namespace ELUmasGearHelpers
{
	/** A model of Umas's (Tools/ImportVoxelModels.py puts them under Art/Characters/Umas), or null. */
	static UStaticMesh* LoadUmasModel(const TCHAR* Name)
	{
		return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Afterform/Art/Characters/Umas/%s.%s"), Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
}

// ------------------------------------------------------------------------------------------------
// Kit
// ------------------------------------------------------------------------------------------------

AELUmasKit::AELUmasKit()
{
	bReplicates = true;
	InitialLifeSpan = 20.0f;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	KitMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("KitMesh"));
	KitMesh->SetupAttachment(Root);
	KitMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	KitMesh->SetCanEverAffectNavigation(false);

	RingMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RingMesh"));
	RingMesh->SetupAttachment(Root);
	RingMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RingMesh->SetCanEverAffectNavigation(false);
	RingMesh->SetCastShadow(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (CylinderMesh.Succeeded())
	{
		RingMesh->SetStaticMesh(CylinderMesh.Object);
	}
	if (BasicMaterial.Succeeded())
	{
		RingMesh->SetMaterial(0, BasicMaterial.Object);
	}
	// A flat disc as wide as the settled area (the engine cylinder is 100 cm wide and tall).
	RingMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 2.0f));
	RingMesh->SetRelativeScale3D(FVector(KitRadius * 2.0f / 100.0f, KitRadius * 2.0f / 100.0f, 0.02f));
}

void AELUmasKit::BeginPlay()
{
	Super::BeginPlay();
	if (UStaticMesh* Gibson = ELUmasGearHelpers::LoadUmasModel(TEXT("SM_ELGibson")))
	{
		KitMesh->SetStaticMesh(Gibson);
	}
	if (UMaterialInterface* Material = RingMesh->GetMaterial(0))
	{
		UMaterialInstanceDynamic* Dynamic = UMaterialInstanceDynamic::Create(Material, this);
		Dynamic->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.12f, 0.2f, 0.16f));
		RingMesh->SetMaterial(0, Dynamic);
	}
}

AELUmasKit* AELUmasKit::FindKitOf(const AActor* Umas)
{
	if (!Umas)
	{
		return nullptr;
	}
	for (TActorIterator<AELUmasKit> It(Umas->GetWorld()); It; ++It)
	{
		if (It->Umas == Umas && !It->IsActorBeingDestroyed())
		{
			return *It;
		}
	}
	return nullptr;
}

void AELUmasKit::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AELUmasKit, Umas, COND_InitialOnly);
}

// ------------------------------------------------------------------------------------------------
// Drone
// ------------------------------------------------------------------------------------------------

AELUmasDrone::AELUmasDrone()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicatingMovement(false);
	InitialLifeSpan = Lifetime + 0.7f;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	DroneMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DroneMesh"));
	DroneMesh->SetupAttachment(Root);
	DroneMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	DroneMesh->SetCanEverAffectNavigation(false);
}

void AELUmasDrone::BeginPlay()
{
	Super::BeginPlay();
	StartPoint = GetActorLocation();
	if (UStaticMesh* Exima = ELUmasGearHelpers::LoadUmasModel(TEXT("SM_ELExima")))
	{
		DroneMesh->SetStaticMesh(Exima);
	}
	SetBackDroneVisible(false);
}

void AELUmasDrone::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SetBackDroneVisible(true);
	Super::EndPlay(EndPlayReason);
}

void AELUmasDrone::SetBackDroneVisible(bool bVisible) const
{
	const UELVoxelAnimator* Animator = Umas ? Umas->GetVoxelAnimator() : nullptr;
	if (!Animator)
	{
		return;
	}
	for (UStaticMeshComponent* Weapon : Animator->GetWeaponComponents())
	{
		if (Weapon && Weapon->GetStaticMesh() && Weapon->GetStaticMesh()->GetName().Contains(TEXT("Exima")))
		{
			Weapon->SetVisibility(bVisible);
		}
	}
}

void AELUmasDrone::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;

	// The flight from Umas's back (0.6 s), then a slow hover with a sway (every machine moves it the same way).
	const float Flight = FMath::Clamp(Age / 0.6f, 0.0f, 1.0f);
	const FVector Bob(0.0f, 0.0f, 25.0f * FMath::Sin(Age * 2.5f));
	SetActorLocation(FMath::Lerp(StartPoint, HoverPoint, FMath::InterpEaseOut(0.0f, 1.0f, Flight, 2.0f)) + Bob * Flight);
	DroneMesh->SetRelativeRotation(FRotator(0.0f, Age * 40.0f, 4.0f * FMath::Sin(Age * 3.0f)));

	if (!HasAuthority() || Flight < 1.0f)
	{
		return;
	}
	ScanClock -= DeltaSeconds;
	if (ScanClock <= 0.0f)
	{
		ScanClock = 0.5f;
		Scan();
	}
	if (Age >= Lifetime + 0.6f)
	{
		Destroy();
	}
}

void AELUmasDrone::Scan()
{
	if (!Umas)
	{
		return;
	}
	TArray<AELEnemyCharacter*> Decoys;
	for (TActorIterator<AELEnemyCharacter> It(GetWorld()); It; ++It)
	{
		AELEnemyCharacter* Enemy = *It;
		if (!Enemy->IsAlive() || !Umas->IsHostileTo(Enemy) || FVector::Dist2D(Enemy->GetActorLocation(), HoverPoint) > ScanRadius)
		{
			continue;
		}
		// The lens sees the real body: a false one breaks, a real one is marked (its weak point shows to everyone).
		if (Enemy->IsDecoy())
		{
			Decoys.Add(Enemy);
		}
		else if (UELAbilitySystemComponent* EnemySystem = Enemy->GetELAbilitySystem())
		{
			EnemySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateMarked), 1.0f, true);
		}
	}
	for (AELEnemyCharacter* Decoy : Decoys)
	{
		AELLancerLine::DealHeroDamage(Umas, Decoy, 100000.0f, 0.0f);
	}
}

void AELUmasDrone::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AELUmasDrone, Umas, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AELUmasDrone, HoverPoint, COND_InitialOnly);
}
