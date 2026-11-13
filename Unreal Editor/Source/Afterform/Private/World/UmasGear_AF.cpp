#include "World/UmasGear_AF.h"

#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Characters/CharacterBase_AF.h"
#include "Characters/EnemyCharacter_AF.h"
#include "Characters/VoxelAnimator_AF.h"
#include "Components/StaticMeshComponent.h"
#include "Core/GameplayTags_AF.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "World/LancerLine_AF.h"

namespace UmasGearHelpers_AF
{
	/** A model of Umas's (Utilities/ImportVoxelModels.py puts them under Art/Characters/Umas), or null. */
	static UStaticMesh* LoadUmasModel(const TCHAR* Name)
	{
		return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Afterform/Art/Characters/Umas/%s.%s"), Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
}

// ------------------------------------------------------------------------------------------------
// Kit
// ------------------------------------------------------------------------------------------------

AUmasKit_AF::AUmasKit_AF()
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

void AUmasKit_AF::BeginPlay()
{
	Super::BeginPlay();
	if (UStaticMesh* Gibson = UmasGearHelpers_AF::LoadUmasModel(TEXT("SM_Gibson")))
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

AUmasKit_AF* AUmasKit_AF::FindKitOf(const AActor* Umas)
{
	if (!Umas)
	{
		return nullptr;
	}
	for (TActorIterator<AUmasKit_AF> It(Umas->GetWorld()); It; ++It)
	{
		if (It->Umas == Umas && !It->IsActorBeingDestroyed())
		{
			return *It;
		}
	}
	return nullptr;
}

void AUmasKit_AF::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AUmasKit_AF, Umas, COND_InitialOnly);
}

// ------------------------------------------------------------------------------------------------
// Drone
// ------------------------------------------------------------------------------------------------

AUmasDrone_AF::AUmasDrone_AF()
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

void AUmasDrone_AF::BeginPlay()
{
	Super::BeginPlay();
	StartPoint = GetActorLocation();
	if (UStaticMesh* Exima = UmasGearHelpers_AF::LoadUmasModel(TEXT("SM_Exima")))
	{
		DroneMesh->SetStaticMesh(Exima);
	}
	SetBackDroneVisible(false);
}

void AUmasDrone_AF::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SetBackDroneVisible(true);
	Super::EndPlay(EndPlayReason);
}

void AUmasDrone_AF::SetBackDroneVisible(bool bVisible) const
{
	const UVoxelAnimator_AF* Animator = Umas ? Umas->GetVoxelAnimator() : nullptr;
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

void AUmasDrone_AF::Tick(float DeltaSeconds)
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

void AUmasDrone_AF::Scan()
{
	if (!Umas)
	{
		return;
	}
	TArray<AEnemyCharacter_AF*> Decoys;
	for (TActorIterator<AEnemyCharacter_AF> It(GetWorld()); It; ++It)
	{
		AEnemyCharacter_AF* Enemy = *It;
		if (!Enemy->IsAlive() || !Umas->IsHostileTo(Enemy) || FVector::Dist2D(Enemy->GetActorLocation(), HoverPoint) > ScanRadius)
		{
			continue;
		}
		// The lens sees the real body: a false one breaks, a real one is marked (its weak point shows to everyone).
		if (Enemy->IsDecoy())
		{
			Decoys.Add(Enemy);
		}
		else if (UAbilitySystemComponent_AF* EnemySystem = Enemy->GetELAbilitySystem())
		{
			EnemySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateMarked), 1.0f, true);
		}
	}
	for (AEnemyCharacter_AF* Decoy : Decoys)
	{
		ALancerLine_AF::DealHeroDamage(Umas, Decoy, 100000.0f, 0.0f);
	}
}

void AUmasDrone_AF::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AUmasDrone_AF, Umas, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AUmasDrone_AF, HoverPoint, COND_InitialOnly);
}
