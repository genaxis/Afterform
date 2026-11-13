#include "World/FridaGear_AF.h"

#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Characters/CharacterBase_AF.h"
#include "Characters/EnemyCharacter_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Components/StaticMeshComponent.h"
#include "Core/GameplayTags_AF.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

namespace FridaGearRules_AF
{
	/** Seconds between two checks of a circle, and how long what it gives lasts (a little longer). */
	static constexpr float ScanSeconds = 0.25f;
	static constexpr float TagSeconds = 0.4f;

	/** Seconds a pulse takes to open. */
	static constexpr float PulseSeconds = 0.5f;
}

// ------------------------------------------------------------------------------------------------
// Circle
// ------------------------------------------------------------------------------------------------

AFridaCircle_AF::AFridaCircle_AF()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	DiscMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DiscMesh"));
	RootComponent = DiscMesh;
	DiscMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	DiscMesh->SetCanEverAffectNavigation(false);
	DiscMesh->SetCastShadow(false);
	BellMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BellMesh"));
	BellMesh->SetupAttachment(DiscMesh);
	BellMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BellMesh->SetCanEverAffectNavigation(false);
	BellMesh->SetUsingAbsoluteScale(true);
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

void AFridaCircle_AF::Lay(ACharacterBase_AF* Frida, const FVector& Location, float InRadius, float InSeconds, bool bInSanctuary)
{
	if (!Frida || !Frida->HasAuthority())
	{
		return;
	}
	const FTransform Transform(FRotator::ZeroRotator, Location + FVector(0.0f, 0.0f, 3.0f));
	if (AFridaCircle_AF* Circle = Frida->GetWorld()->SpawnActorDeferred<AFridaCircle_AF>(AFridaCircle_AF::StaticClass(), Transform, Frida))
	{
		Circle->Radius = InRadius;
		Circle->Seconds = InSeconds;
		Circle->bSanctuary = bInSanctuary;
		Circle->FinishSpawning(Transform);
	}
}

void AFridaCircle_AF::BeginPlay()
{
	Super::BeginPlay();
	SetLifeSpan(Seconds);
	// A thin disc the size of the circle (the engine cylinder is 100 cm wide), ash white.
	DiscMesh->SetWorldScale3D(FVector(Radius / 50.0f, Radius / 50.0f, 0.04f));
	if (UMaterialInterface* Material = DiscMesh->GetMaterial(0))
	{
		DiscMaterial = UMaterialInstanceDynamic::Create(Material, this);
		DiscMaterial->SetVectorParameterValue(TEXT("Color"), bSanctuary ? FLinearColor(0.72f, 0.66f, 0.46f) : FLinearColor(0.6f, 0.56f, 0.44f));
		DiscMesh->SetMaterial(0, DiscMaterial);
	}

	// The great bell: Ashel's model, seven times its size, hanging over the middle.
	const TCHAR* Path = TEXT("/Game/Afterform/Art/Characters/Frida/SM_Ashel.SM_Ashel");
	UStaticMesh* Bell = bSanctuary ? LoadObject<UStaticMesh>(nullptr, Path) : nullptr;
	if (Bell)
	{
		BellMesh->SetStaticMesh(Bell);
		BellMesh->SetWorldScale3D(FVector(7.0f));
		BellMesh->SetWorldLocation(GetActorLocation() + FVector(0.0f, 0.0f, 1000.0f));
	}
}

void AFridaCircle_AF::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasAuthority())
	{
		return;
	}
	ScanClock -= DeltaSeconds;
	if (ScanClock <= 0.0f)
	{
		ScanClock = FridaGearRules_AF::ScanSeconds;
		Scan();
	}
}

void AFridaCircle_AF::Scan()
{
	const FVector Center = GetActorLocation();
	const FGameplayTag HeroTag = bSanctuary ? GameplayTags_AF::StateSanctuary.GetTag() : GameplayTags_AF::StateLampTrail.GetTag();
	for (TActorIterator<AHeroCharacter_AF> It(GetWorld()); It; ++It)
	{
		UAbilitySystemComponent_AF* AbilitySystem = It->GetELAbilitySystem();
		if (AbilitySystem && It->IsAlive() && FVector::Dist2D(It->GetActorLocation(), Center) <= Radius)
		{
			AbilitySystem->ApplyTimedTags(FGameplayTagContainer(HeroTag), FridaGearRules_AF::TagSeconds, true);
		}
	}
	if (!bSanctuary)
	{
		return;
	}
	for (TActorIterator<AEnemyCharacter_AF> It(GetWorld()); It; ++It)
	{
		UAbilitySystemComponent_AF* AbilitySystem = It->GetELAbilitySystem();
		if (AbilitySystem && It->IsAlive() && FVector::Dist2D(It->GetActorLocation(), Center) <= Radius)
		{
			AbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateSanctuaryExposed), FridaGearRules_AF::TagSeconds, true);
		}
	}
}

void AFridaCircle_AF::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AFridaCircle_AF, Radius, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AFridaCircle_AF, Seconds, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AFridaCircle_AF, bSanctuary, COND_InitialOnly);
}

// ------------------------------------------------------------------------------------------------
// Pulse
// ------------------------------------------------------------------------------------------------

AFridaPulse_AF::AFridaPulse_AF()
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

void AFridaPulse_AF::Play(ACharacterBase_AF* Frida, const FVector& Location, float InRadius)
{
	if (!Frida || !Frida->HasAuthority())
	{
		return;
	}
	const FVector Feet(Location.X, Location.Y, Frida->GetActorLocation().Z - Frida->GetSimpleCollisionHalfHeight() + 12.0f);
	const FTransform Transform(FRotator::ZeroRotator, Feet);
	if (AFridaPulse_AF* Pulse = Frida->GetWorld()->SpawnActorDeferred<AFridaPulse_AF>(AFridaPulse_AF::StaticClass(), Transform, Frida))
	{
		Pulse->Radius = InRadius;
		Pulse->FinishSpawning(Transform);
	}
}

void AFridaPulse_AF::BeginPlay()
{
	Super::BeginPlay();
	SetLifeSpan(FridaGearRules_AF::PulseSeconds);
	DiscMesh->SetWorldScale3D(FVector(0.2f, 0.2f, 0.03f));
	if (UMaterialInterface* Material = DiscMesh->GetMaterial(0))
	{
		UMaterialInstanceDynamic* Dynamic = UMaterialInstanceDynamic::Create(Material, this);
		Dynamic->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.95f, 0.88f, 0.62f));
		DiscMesh->SetMaterial(0, Dynamic);
	}
}

void AFridaPulse_AF::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	const float Scale = FMath::Clamp(Age / FridaGearRules_AF::PulseSeconds, 0.05f, 1.0f) * Radius / 50.0f;
	DiscMesh->SetWorldScale3D(FVector(Scale, Scale, 0.03f));
}

void AFridaPulse_AF::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AFridaPulse_AF, Radius, COND_InitialOnly);
}
