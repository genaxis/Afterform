#include "World/ZartGear_AF.h"

#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Characters/CharacterBase_AF.h"
#include "Characters/EnemyCharacter_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Characters/StatusEffectsComponent_AF.h"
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
#include "World/StatusZone_AF.h"

namespace ZartGearRules_AF
{
	/** Seconds between two checks of a seal or the carpet, and how long what they give lasts (a little longer). */
	static constexpr float ScanSeconds = 0.25f;
	static constexpr float TagSeconds = 0.4f;

	/** Distortion a seal drains per second. */
	static constexpr float DistortionDrain = 80.0f;
}

// ------------------------------------------------------------------------------------------------
// Seal
// ------------------------------------------------------------------------------------------------

AZartSeal_AF::AZartSeal_AF()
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

void AZartSeal_AF::BeginPlay()
{
	Super::BeginPlay();
	SetLifeSpan(Seconds);
	// A thin disc the size of the seal (the engine cylinder is 100 cm wide), pale gold.
	DiscMesh->SetWorldScale3D(FVector(Radius / 50.0f, Radius / 50.0f, 0.04f));
	if (UMaterialInterface* Material = DiscMesh->GetMaterial(0))
	{
		DiscMaterial = UMaterialInstanceDynamic::Create(Material, this);
		DiscMaterial->SetVectorParameterValue(TEXT("Color"), bProtocol ? FLinearColor(0.75f, 0.62f, 0.25f) : FLinearColor(0.5f, 0.44f, 0.24f));
		DiscMesh->SetMaterial(0, DiscMaterial);
	}
}

bool AZartSeal_AF::IsInsideSeal(const UWorld* World, const FVector& Location)
{
	for (TActorIterator<AZartSeal_AF> It(World); It; ++It)
	{
		if (FVector::Dist2D(It->GetActorLocation(), Location) <= It->Radius)
		{
			return true;
		}
	}
	return false;
}

bool AZartSeal_AF::SuppressesZone(const AStatusZone_AF* Zone)
{
	return Zone && IsInsideSeal(Zone->GetWorld(), Zone->GetActorLocation());
}

void AZartSeal_AF::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasAuthority())
	{
		return;
	}
	ScanClock -= DeltaSeconds;
	if (ScanClock <= 0.0f)
	{
		ScanClock = ZartGearRules_AF::ScanSeconds;
		Scan();
	}
}

void AZartSeal_AF::Scan()
{
	const FVector Center = GetActorLocation();

	// Heroes inside: effects build up slower, Distortion fades; the great seal also shields them.
	for (TActorIterator<AHeroCharacter_AF> It(GetWorld()); It; ++It)
	{
		AHeroCharacter_AF* Hero = *It;
		if (!Hero->IsAlive() || FVector::Dist2D(Hero->GetActorLocation(), Center) > Radius)
		{
			continue;
		}
		if (UAbilitySystemComponent_AF* AbilitySystem = Hero->GetELAbilitySystem())
		{
			AbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateSealed), ZartGearRules_AF::TagSeconds, true);
			if (bProtocol)
			{
				AbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateClosedProtocol), ZartGearRules_AF::TagSeconds, true);
			}
		}
		if (UStatusEffectsComponent_AF* Status = Hero->GetStatusEffects())
		{
			Status->ReduceBuildup(EStatusEffect_AF::Distortion, ZartGearRules_AF::DistortionDrain * ZartGearRules_AF::ScanSeconds);
		}
	}

	// Every hazard zone it holds down counts once toward Stability.
	for (TActorIterator<AStatusZone_AF> It(GetWorld()); It; ++It)
	{
		AStatusZone_AF* Zone = *It;
		if (!Zone->bDrains && FVector::Dist2D(Zone->GetActorLocation(), Center) <= Radius && !CountedZones.Contains(Zone))
		{
			CountedZones.Add(Zone);
			if (UAbilitySystemComponent_AF* AbilitySystem = Zart ? Zart->GetELAbilitySystem() : nullptr)
			{
				AbilitySystem->ChangeResource(1.0f);
			}
		}
	}

	// The great seal: nothing false stands inside it.
	if (bProtocol && Zart)
	{
		TArray<AEnemyCharacter_AF*> Decoys;
		for (TActorIterator<AEnemyCharacter_AF> It(GetWorld()); It; ++It)
		{
			if (It->IsAlive() && It->IsDecoy() && FVector::Dist2D(It->GetActorLocation(), Center) <= Radius)
			{
				Decoys.Add(*It);
			}
		}
		for (AEnemyCharacter_AF* Decoy : Decoys)
		{
			ALancerLine_AF::DealHeroDamage(Zart, Decoy, 100000.0f, 0.0f);
		}
	}
}

void AZartSeal_AF::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AZartSeal_AF, Zart, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AZartSeal_AF, Radius, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AZartSeal_AF, Seconds, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AZartSeal_AF, bProtocol, COND_InitialOnly);
}

// ------------------------------------------------------------------------------------------------
// Carpet
// ------------------------------------------------------------------------------------------------

AZartCarpet_AF::AZartCarpet_AF()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	InitialLifeSpan = Lifetime;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	CarpetMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CarpetMesh"));
	CarpetMesh->SetupAttachment(Root);
	CarpetMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CarpetMesh->SetCanEverAffectNavigation(false);
	CarpetMesh->SetCastShadow(false);
}

void AZartCarpet_AF::BeginPlay()
{
	Super::BeginPlay();
	const TCHAR* Path = TEXT("/Game/Afterform/Art/Characters/Zart/SM_MustaCarpet.SM_MustaCarpet");
	if (UStaticMesh* Carpet = LoadObject<UStaticMesh>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		CarpetMesh->SetStaticMesh(Carpet);
	}
	// The model lies along its Y: a quarter turn puts its length along the actor's forward.
	CarpetMesh->SetRelativeRotation(FRotator(0.0f, 90.0f, 0.0f));
}

void AZartCarpet_AF::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;

	// It rolls out from Zart's feet in half a second (the model is 1.9 m wide and 3.3 m long; 5 cm above the ground).
	const float Unroll = FMath::Clamp(Age / 0.5f, 0.0f, 1.0f);
	const float Shown = FMath::Max(Length * Unroll, 1.0f);
	CarpetMesh->SetRelativeLocation(FVector(Shown * 0.5f, 0.0f, 5.0f));
	CarpetMesh->SetRelativeScale3D(FVector(Width / 190.0f, Shown / 330.0f, 1.0f));

	if (!HasAuthority())
	{
		return;
	}
	ScanClock -= DeltaSeconds;
	if (ScanClock > 0.0f)
	{
		return;
	}
	ScanClock = ZartGearRules_AF::ScanSeconds;

	// In the carpet's own axes: along it and to its sides.
	const FVector Forward = GetActorForwardVector().GetSafeNormal2D();
	for (TActorIterator<ACharacterBase_AF> It(GetWorld()); It; ++It)
	{
		ACharacterBase_AF* Character = *It;
		const FVector Offset = Character->GetActorLocation() - GetActorLocation();
		const float Along = FVector::DotProduct(FVector(Offset.X, Offset.Y, 0.0f), Forward);
		const float Side = FMath::Abs(FVector::CrossProduct(Forward, FVector(Offset.X, Offset.Y, 0.0f)).Z);
		UAbilitySystemComponent_AF* AbilitySystem = Character->GetELAbilitySystem();
		if (!AbilitySystem || !Character->IsAlive() || Along < -100.0f || Along > Shown + 100.0f || Side > Width * 0.5f + 60.0f || FMath::Abs(Offset.Z) > 700.0f)
		{
			continue;
		}
		const bool bHero = Character->GetTeam() == ETeam_AF::Heroes;
		AbilitySystem->ApplyTimedTags(FGameplayTagContainer(bHero ? GameplayTags_AF::StateSafePassage : GameplayTags_AF::StateSlowed), ZartGearRules_AF::TagSeconds, true);
	}
}

void AZartCarpet_AF::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AZartCarpet_AF, Zart, COND_InitialOnly);
}
