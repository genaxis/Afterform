#include "World/ELLancerLine.h"

#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "AbilitySystem/Effects/ELGameplayEffects.h"
#include "Characters/ELEnemyCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Core/ELGameplayTags.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

namespace ELLancerLineStyle
{
	/** Pale sky-steel of the barrier (Raito's line), warm light of the trails (Sky Pierce). */
	static const FLinearColor BarrierColor(0.35f, 0.75f, 1.0f);
	static const FLinearColor BarrierCore(0.85f, 0.97f, 1.0f);
	static const FLinearColor TrailColor(1.0f, 0.82f, 0.4f);
	static const FLinearColor TrailCore(1.0f, 0.97f, 0.85f);

	/** Nemo's red energy (the glow of his cells). */
	static const FLinearColor FlashColor(1.0f, 0.18f, 0.22f);
	static const FLinearColor FlashCore(1.0f, 0.85f, 0.85f);

	/** Height of the strip above the ground (no flicker with the floor). */
	static constexpr float GroundOffset = 3.0f;
}

AELLancerLine::AELLancerLine()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicatingMovement(false);

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	StripMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StripMesh"));
	StripMesh->SetupAttachment(Root);
	CoreMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CoreMesh"));
	CoreMesh->SetupAttachment(Root);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	for (UStaticMeshComponent* Mesh : { StripMesh.Get(), CoreMesh.Get() })
	{
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->SetCastShadow(false);
		if (CubeMesh.Succeeded())
		{
			Mesh->SetStaticMesh(CubeMesh.Object);
		}
		if (BasicMaterial.Succeeded())
		{
			Mesh->SetMaterial(0, BasicMaterial.Object);
		}
	}
}

void AELLancerLine::BeginPlay()
{
	Super::BeginPlay();
	SetLifeSpan(Duration);

	// A flat strip along the forward axis (the engine cube is 100 cm), with a thin bright core down its middle.
	const bool bTrail = Mode == EELLancerLineMode::Trail;
	StripMesh->SetRelativeLocation(FVector(Length * 0.5f, 0.0f, ELLancerLineStyle::GroundOffset));
	StripMesh->SetRelativeScale3D(FVector(Length / 100.0f, Width * 2.0f / 100.0f, 0.03f));
	CoreMesh->SetRelativeLocation(FVector(Length * 0.5f, 0.0f, ELLancerLineStyle::GroundOffset + 2.0f));
	CoreMesh->SetRelativeScale3D(FVector(Length / 100.0f, Width * 0.5f / 100.0f, 0.03f));
	auto Paint = [this](UStaticMeshComponent* Mesh, const FLinearColor& Color)
	{
		if (UMaterialInterface* Material = Mesh->GetMaterial(0))
		{
			UMaterialInstanceDynamic* Dynamic = UMaterialInstanceDynamic::Create(Material, this);
			Dynamic->SetVectorParameterValue(TEXT("Color"), Color);
			Mesh->SetMaterial(0, Dynamic);
		}
	};
	const bool bFlash = Mode == EELLancerLineMode::Flash;
	Paint(StripMesh, bFlash ? ELLancerLineStyle::FlashColor : bTrail ? ELLancerLineStyle::TrailColor : ELLancerLineStyle::BarrierColor);
	Paint(CoreMesh, bFlash ? ELLancerLineStyle::FlashCore : bTrail ? ELLancerLineStyle::TrailCore : ELLancerLineStyle::BarrierCore);
}

bool AELLancerLine::IsOnLine(const FVector& Location, float Extra) const
{
	// In the line's own space: X along it, Y across it.
	const FVector Local = GetActorTransform().InverseTransformPosition(Location);
	return Local.X >= -Extra && Local.X <= Length + Extra && FMath::Abs(Local.Y) <= Width + Extra && FMath::Abs(Local.Z) <= 600.0f;
}

void AELLancerLine::DealHeroDamage(AELCharacterBase* Hero, AActor* Target, float Damage, float PostureDamage)
{
	UELAbilitySystemComponent* AbilitySystem = Hero ? Hero->GetELAbilitySystem() : nullptr;
	const AELCharacterBase* Victim = Cast<AELCharacterBase>(Target);
	UAbilitySystemComponent* TargetAbilitySystem = Victim ? Victim->GetAbilitySystemComponent() : nullptr;
	if (!AbilitySystem || !TargetAbilitySystem || !Hero->HasAuthority())
	{
		return;
	}
	FGameplayEffectContextHandle Context = AbilitySystem->MakeEffectContext();
	Context.AddOrigin(Hero->GetActorLocation());
	FGameplayEffectSpecHandle Spec = AbilitySystem->MakeOutgoingSpec(UELDamageEffect::StaticClass(), 1.0f, Context);
	if (!Spec.IsValid())
	{
		return;
	}
	Spec.Data->SetSetByCallerMagnitude(ELGameplayTags::DataDamage, Damage);
	Spec.Data->SetSetByCallerMagnitude(ELGameplayTags::DataPosture, PostureDamage);
	Spec.Data->AddDynamicAssetTag(ELGameplayTags::DamageTypeWeapon);
	AbilitySystem->ApplyHitSpecToTarget(*Spec.Data.Get(), TargetAbilitySystem, false);
}

AELLancerLine* AELLancerLine::SpawnLine(AELCharacterBase* Hero, const FVector& Start, float Yaw, EELLancerLineMode InMode, float InLength, float InWidth, float InDuration)
{
	if (!Hero || !Hero->HasAuthority())
	{
		return nullptr;
	}
	const FTransform Transform(FRotator(0.0f, Yaw, 0.0f), Start);
	AELLancerLine* Line = Hero->GetWorld()->SpawnActorDeferred<AELLancerLine>(AELLancerLine::StaticClass(), Transform, Hero, Hero);
	if (Line)
	{
		Line->Mode = InMode;
		Line->Length = InLength;
		Line->Width = InWidth;
		Line->Duration = InDuration;
		Line->FinishSpawning(Transform);
	}
	return Line;
}

void AELLancerLine::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Elapsed += DeltaSeconds;

	// The strip thins out in its last half second.
	const float Fade = FMath::Clamp((Duration - Elapsed) / 0.5f, 0.0f, 1.0f);
	StripMesh->SetRelativeScale3D(FVector(Length / 100.0f, Width * 2.0f / 100.0f * FMath::Max(Fade, 0.05f), 0.03f));
	CoreMesh->SetRelativeScale3D(FVector(Length / 100.0f, Width * 0.5f / 100.0f * FMath::Max(Fade, 0.05f), 0.03f));

	AELCharacterBase* Lancer = Cast<AELCharacterBase>(GetInstigator());
	if (!HasAuthority() || !Lancer || Mode == EELLancerLineMode::Flash)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	const float Period = Mode == EELLancerLineMode::Trail ? DamagePeriod : 0.8f;
	// Which side Lancer stands on: the barrier throws enemies to the other one.
	const float LancerSide = FMath::Sign(GetActorTransform().InverseTransformPosition(Lancer->GetActorLocation()).Y);
	for (TActorIterator<AELEnemyCharacter> It(GetWorld()); It; ++It)
	{
		AELEnemyCharacter* Enemy = *It;
		const FVector Feet = Enemy->GetActorLocation() - FVector(0.0f, 0.0f, Enemy->GetSimpleCollisionHalfHeight());
		if (!Enemy->IsAlive() || !Lancer->IsHostileTo(Enemy) || !IsOnLine(Feet, Enemy->GetSimpleCollisionRadius()))
		{
			continue;
		}
		const float* Last = LastTouch.Find(Enemy);
		if (Last && Now - *Last < Period)
		{
			continue;
		}
		LastTouch.Add(Enemy, Now);

		if (Mode == EELLancerLineMode::Trail)
		{
			DealHeroDamage(Lancer, Enemy, Damage, PostureDamage);
			continue;
		}
		// Barrier: slowed, and thrown back across (a boss stands its ground).
		if (UELAbilitySystemComponent* EnemyAbilitySystem = Enemy->GetELAbilitySystem())
		{
			EnemyAbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateSlowed), SlowSeconds, true);
		}
		if (!Enemy->IsBoss())
		{
			const FVector Away = GetActorRightVector() * (LancerSide >= 0.0f ? -1.0f : 1.0f);
			Enemy->LaunchCharacter(Away * PushSpeed + FVector(0.0f, 0.0f, PushSpeed * 0.25f), true, true);
		}
	}
}

void AELLancerLine::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AELLancerLine, Mode, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AELLancerLine, Length, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AELLancerLine, Width, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AELLancerLine, Duration, COND_InitialOnly);
}
