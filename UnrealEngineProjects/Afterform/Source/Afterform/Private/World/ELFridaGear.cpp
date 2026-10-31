#include "World/ELFridaGear.h"

#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "Characters/ELCharacterBase.h"
#include "Characters/ELEnemyCharacter.h"
#include "Characters/ELHeroCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Core/ELGameplayTags.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

namespace ELFridaGearRules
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

AELFridaCircle::AELFridaCircle()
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

void AELFridaCircle::Lay(AELCharacterBase* Frida, const FVector& Location, float InRadius, float InSeconds, bool bInSanctuary)
{
	if (!Frida || !Frida->HasAuthority())
	{
		return;
	}
	const FTransform Transform(FRotator::ZeroRotator, Location + FVector(0.0f, 0.0f, 3.0f));
	if (AELFridaCircle* Circle = Frida->GetWorld()->SpawnActorDeferred<AELFridaCircle>(AELFridaCircle::StaticClass(), Transform, Frida))
	{
		Circle->Radius = InRadius;
		Circle->Seconds = InSeconds;
		Circle->bSanctuary = bInSanctuary;
		Circle->FinishSpawning(Transform);
	}
}

void AELFridaCircle::BeginPlay()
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
	const TCHAR* Path = TEXT("/Game/Afterform/Art/Characters/Frida/SM_ELAshel.SM_ELAshel");
	UStaticMesh* Bell = bSanctuary ? LoadObject<UStaticMesh>(nullptr, Path) : nullptr;
	if (Bell)
	{
		BellMesh->SetStaticMesh(Bell);
		BellMesh->SetWorldScale3D(FVector(7.0f));
		BellMesh->SetWorldLocation(GetActorLocation() + FVector(0.0f, 0.0f, 1000.0f));
	}
}

void AELFridaCircle::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasAuthority())
	{
		return;
	}
	ScanClock -= DeltaSeconds;
	if (ScanClock <= 0.0f)
	{
		ScanClock = ELFridaGearRules::ScanSeconds;
		Scan();
	}
}

void AELFridaCircle::Scan()
{
	const FVector Center = GetActorLocation();
	const FGameplayTag HeroTag = bSanctuary ? ELGameplayTags::StateSanctuary.GetTag() : ELGameplayTags::StateLampTrail.GetTag();
	for (TActorIterator<AELHeroCharacter> It(GetWorld()); It; ++It)
	{
		UELAbilitySystemComponent* AbilitySystem = It->GetELAbilitySystem();
		if (AbilitySystem && It->IsAlive() && FVector::Dist2D(It->GetActorLocation(), Center) <= Radius)
		{
			AbilitySystem->ApplyTimedTags(FGameplayTagContainer(HeroTag), ELFridaGearRules::TagSeconds, true);
		}
	}
	if (!bSanctuary)
	{
		return;
	}
	for (TActorIterator<AELEnemyCharacter> It(GetWorld()); It; ++It)
	{
		UELAbilitySystemComponent* AbilitySystem = It->GetELAbilitySystem();
		if (AbilitySystem && It->IsAlive() && FVector::Dist2D(It->GetActorLocation(), Center) <= Radius)
		{
			AbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateSanctuaryExposed), ELFridaGearRules::TagSeconds, true);
		}
	}
}

void AELFridaCircle::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AELFridaCircle, Radius, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AELFridaCircle, Seconds, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AELFridaCircle, bSanctuary, COND_InitialOnly);
}

// ------------------------------------------------------------------------------------------------
// Pulse
// ------------------------------------------------------------------------------------------------

AELFridaPulse::AELFridaPulse()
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

void AELFridaPulse::Play(AELCharacterBase* Frida, const FVector& Location, float InRadius)
{
	if (!Frida || !Frida->HasAuthority())
	{
		return;
	}
	const FVector Feet(Location.X, Location.Y, Frida->GetActorLocation().Z - Frida->GetSimpleCollisionHalfHeight() + 12.0f);
	const FTransform Transform(FRotator::ZeroRotator, Feet);
	if (AELFridaPulse* Pulse = Frida->GetWorld()->SpawnActorDeferred<AELFridaPulse>(AELFridaPulse::StaticClass(), Transform, Frida))
	{
		Pulse->Radius = InRadius;
		Pulse->FinishSpawning(Transform);
	}
}

void AELFridaPulse::BeginPlay()
{
	Super::BeginPlay();
	SetLifeSpan(ELFridaGearRules::PulseSeconds);
	DiscMesh->SetWorldScale3D(FVector(0.2f, 0.2f, 0.03f));
	if (UMaterialInterface* Material = DiscMesh->GetMaterial(0))
	{
		UMaterialInstanceDynamic* Dynamic = UMaterialInstanceDynamic::Create(Material, this);
		Dynamic->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.95f, 0.88f, 0.62f));
		DiscMesh->SetMaterial(0, Dynamic);
	}
}

void AELFridaPulse::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	const float Scale = FMath::Clamp(Age / ELFridaGearRules::PulseSeconds, 0.05f, 1.0f) * Radius / 50.0f;
	DiscMesh->SetWorldScale3D(FVector(Scale, Scale, 0.03f));
}

void AELFridaPulse::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AELFridaPulse, Radius, COND_InitialOnly);
}
