#include "World/LancerLine_AF.h"

#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "AbilitySystem/Effects/GameplayEffects_AF.h"
#include "Characters/EnemyCharacter_AF.h"
#include "Components/StaticMeshComponent.h"
#include "Core/GameplayTags_AF.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

namespace LancerLineStyle_AF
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

ALancerLine_AF::ALancerLine_AF()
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

void ALancerLine_AF::BeginPlay()
{
	Super::BeginPlay();
	SetLifeSpan(Duration);

	// A flat strip along the forward axis (the engine cube is 100 cm), with a thin bright core down its middle.
	const bool bTrail = Mode == ELancerLineMode_AF::Trail;
	StripMesh->SetRelativeLocation(FVector(Length * 0.5f, 0.0f, LancerLineStyle_AF::GroundOffset));
	StripMesh->SetRelativeScale3D(FVector(Length / 100.0f, Width * 2.0f / 100.0f, 0.03f));
	CoreMesh->SetRelativeLocation(FVector(Length * 0.5f, 0.0f, LancerLineStyle_AF::GroundOffset + 2.0f));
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
	const bool bFlash = Mode == ELancerLineMode_AF::Flash;
	Paint(StripMesh, bFlash ? LancerLineStyle_AF::FlashColor : bTrail ? LancerLineStyle_AF::TrailColor : LancerLineStyle_AF::BarrierColor);
	Paint(CoreMesh, bFlash ? LancerLineStyle_AF::FlashCore : bTrail ? LancerLineStyle_AF::TrailCore : LancerLineStyle_AF::BarrierCore);
}

bool ALancerLine_AF::IsOnLine(const FVector& Location, float Extra) const
{
	// In the line's own space: X along it, Y across it.
	const FVector Local = GetActorTransform().InverseTransformPosition(Location);
	return Local.X >= -Extra && Local.X <= Length + Extra && FMath::Abs(Local.Y) <= Width + Extra && FMath::Abs(Local.Z) <= 600.0f;
}

void ALancerLine_AF::DealHeroDamage(ACharacterBase_AF* Hero, AActor* Target, float Damage, float PostureDamage)
{
	UAbilitySystemComponent_AF* AbilitySystem = Hero ? Hero->GetELAbilitySystem() : nullptr;
	const ACharacterBase_AF* Victim = Cast<ACharacterBase_AF>(Target);
	UAbilitySystemComponent* TargetAbilitySystem = Victim ? Victim->GetAbilitySystemComponent() : nullptr;
	if (!AbilitySystem || !TargetAbilitySystem || !Hero->HasAuthority())
	{
		return;
	}
	FGameplayEffectContextHandle Context = AbilitySystem->MakeEffectContext();
	Context.AddOrigin(Hero->GetActorLocation());
	FGameplayEffectSpecHandle Spec = AbilitySystem->MakeOutgoingSpec(UDamageEffect_AF::StaticClass(), 1.0f, Context);
	if (!Spec.IsValid())
	{
		return;
	}
	Spec.Data->SetSetByCallerMagnitude(GameplayTags_AF::DataDamage, Damage);
	Spec.Data->SetSetByCallerMagnitude(GameplayTags_AF::DataPosture, PostureDamage);
	Spec.Data->AddDynamicAssetTag(GameplayTags_AF::DamageTypeWeapon);
	AbilitySystem->ApplyHitSpecToTarget(*Spec.Data.Get(), TargetAbilitySystem, false);
}

ALancerLine_AF* ALancerLine_AF::SpawnLine(ACharacterBase_AF* Hero, const FVector& Start, float Yaw, ELancerLineMode_AF InMode, float InLength, float InWidth, float InDuration)
{
	if (!Hero || !Hero->HasAuthority())
	{
		return nullptr;
	}
	const FTransform Transform(FRotator(0.0f, Yaw, 0.0f), Start);
	ALancerLine_AF* Line = Hero->GetWorld()->SpawnActorDeferred<ALancerLine_AF>(ALancerLine_AF::StaticClass(), Transform, Hero, Hero);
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

void ALancerLine_AF::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Elapsed += DeltaSeconds;

	// The strip thins out in its last half second.
	const float Fade = FMath::Clamp((Duration - Elapsed) / 0.5f, 0.0f, 1.0f);
	StripMesh->SetRelativeScale3D(FVector(Length / 100.0f, Width * 2.0f / 100.0f * FMath::Max(Fade, 0.05f), 0.03f));
	CoreMesh->SetRelativeScale3D(FVector(Length / 100.0f, Width * 0.5f / 100.0f * FMath::Max(Fade, 0.05f), 0.03f));

	ACharacterBase_AF* Lancer = Cast<ACharacterBase_AF>(GetInstigator());
	if (!HasAuthority() || !Lancer || Mode == ELancerLineMode_AF::Flash)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	const float Period = Mode == ELancerLineMode_AF::Trail ? DamagePeriod : 0.8f;
	// Which side Lancer stands on: the barrier throws enemies to the other one.
	const float LancerSide = FMath::Sign(GetActorTransform().InverseTransformPosition(Lancer->GetActorLocation()).Y);
	for (TActorIterator<AEnemyCharacter_AF> It(GetWorld()); It; ++It)
	{
		AEnemyCharacter_AF* Enemy = *It;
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

		if (Mode == ELancerLineMode_AF::Trail)
		{
			DealHeroDamage(Lancer, Enemy, Damage, PostureDamage);
			continue;
		}
		// Barrier: slowed, and thrown back across (a boss stands its ground).
		if (UAbilitySystemComponent_AF* EnemyAbilitySystem = Enemy->GetELAbilitySystem())
		{
			EnemyAbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateSlowed), SlowSeconds, true);
		}
		if (!Enemy->IsBoss())
		{
			const FVector Away = GetActorRightVector() * (LancerSide >= 0.0f ? -1.0f : 1.0f);
			Enemy->LaunchCharacter(Away * PushSpeed + FVector(0.0f, 0.0f, PushSpeed * 0.25f), true, true);
		}
	}
}

void ALancerLine_AF::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ALancerLine_AF, Mode, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ALancerLine_AF, Length, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ALancerLine_AF, Width, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ALancerLine_AF, Duration, COND_InitialOnly);
}
