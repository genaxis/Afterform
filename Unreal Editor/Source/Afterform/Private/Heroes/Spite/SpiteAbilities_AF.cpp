#include "Heroes/Spite/SpiteAbilities_AF.h"

#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "AbilitySystem/Attributes/ResourceSet_AF.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Characters/CharacterBase_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "World/FlyingModel_AF.h"
#include "World/SpiteTricks_AF.h"

namespace SpiteAbilityHelpers_AF
{
	/** A model of Spite's, or null. */
	static UStaticMesh* LoadSpiteModel(const TCHAR* Name)
	{
		return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Afterform/Art/Characters/Spite/%s.%s"), Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	/** Spite's Trick now (whole charges). */
	static int32 GetTrick(const UAbilitySystemComponent* AbilitySystem)
	{
		bool bFound = false;
		const float Trick = AbilitySystem ? AbilitySystem->GetGameplayAttributeValue(UResourceSet_AF::GetResourceAttribute(), bFound) : 0.0f;
		return bFound ? FMath::FloorToInt(Trick + KINDA_SMALL_NUMBER) : 0;
	}
}

FVector SpiteThrow_AF::FindLandingPoint(const UWorld* World, const AActor* Thrower, const FVector& Muzzle, const FVector& Direction, float Range)
{
	// Along the crosshair until a wall or the ground; at the end of the range it falls straight down to the ground.
	FHitResult Hit;
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(SpiteThrow_AF), false, Thrower);
	const FVector End = Muzzle + Direction * Range;
	if (World->LineTraceSingleByObjectType(Hit, Muzzle, End, FCollisionObjectQueryParams(ECC_WorldStatic), Query))
	{
		return Hit.ImpactPoint;
	}
	if (World->LineTraceSingleByObjectType(Hit, End, End - FVector(0.0f, 0.0f, 5000.0f), FCollisionObjectQueryParams(ECC_WorldStatic), Query))
	{
		return Hit.ImpactPoint;
	}
	return End;
}

// ------------------------------------------------------------------------------------------------
// Moka
// ------------------------------------------------------------------------------------------------

UAbilitySpiteMoka_AF::UAbilitySpiteMoka_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "SpiteMoka", "Moka");
	HudIcon = TEXT("Moka");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilityAttackLight));
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);
	MuzzleOffset = FVector(60.0f, 80.0f, 200.0f);

	Hit.Damage = 9.0f;
	Hit.PostureDamage = 6.0f;
	Hit.DamageType = GameplayTags_AF::DamageTypeProjectile;
}

void UAbilitySpiteMoka_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	FaceAimDirection();

	// Overhand, sidearm, then the spinning third throw - the trick (every throw is one in Final Joke).
	++ThrowCount;
	const int32 InChain = (ThrowCount - 1) % 3;
	bTrick = InChain == 2 || SpiteRules_AF::IsJoking(GetAvatarActorFromActorInfo());
	const float Arc = InChain == 0 ? 60.0f : (InChain == 1 ? -60.0f : 170.0f);
	PlaySwingEverywhere(InChain == 2 ? ThrowTime * 1.4f : ThrowTime, Arc, false);

	UAbilityTask_WaitDelay* ReleaseTask = UAbilityTask_WaitDelay::WaitDelay(this, InChain == 2 ? 0.22f : 0.15f);
	ReleaseTask->OnFinish.AddDynamic(this, &UAbilitySpiteMoka_AF::OnRelease);
	ReleaseTask->ReadyForActivation();
}

void UAbilitySpiteMoka_AF::OnRelease()
{
	ACharacterBase_AF* Spite = GetELCharacter();
	if (!Spite)
	{
		OnFinished();
		return;
	}
	// At the enemy under the crosshair, or wherever the crosshair meets the ground.
	FVector Muzzle;
	FVector Direction;
	ComputeShot(Range, Muzzle, Direction);
	AActor* Target = FindAimedTarget(Range, 150.0f);
	ThrowTarget = Target;
	ImpactPoint = Target ? Target->GetActorLocation() : SpiteThrow_AF::FindLandingPoint(GetWorld(), Spite, Muzzle, Direction, Range);
	const float FlightTime = FMath::Max(FVector::Dist(Muzzle, ImpactPoint) / FlightSpeed, 0.08f);

	if (CurrentActorInfo && CurrentActorInfo->IsNetAuthority())
	{
		// The thing in flight (a grenade-like trinket out of the bag), seen by everyone.
		if (UStaticMesh* Model = SpiteAbilityHelpers_AF::LoadSpiteModel(TEXT("SM_Kumo")))
		{
			const FTransform Transform((ImpactPoint - Muzzle).Rotation(), Muzzle);
			if (AFlyingModel_AF* Flight = GetWorld()->SpawnActorDeferred<AFlyingModel_AF>(AFlyingModel_AF::StaticClass(), Transform, Spite))
			{
				Flight->Configure(Model, Muzzle, ImpactPoint, FlightTime, 90.0f, bTrick ? 1.3f : 0.9f);
				Flight->FinishSpawning(Transform);
			}
		}
	}
	UAbilityTask_WaitDelay* ImpactTask = UAbilityTask_WaitDelay::WaitDelay(this, FlightTime);
	ImpactTask->OnFinish.AddDynamic(this, &UAbilitySpiteMoka_AF::OnImpact);
	ImpactTask->ReadyForActivation();
}

void UAbilitySpiteMoka_AF::OnImpact()
{
	ACharacterBase_AF* Spite = GetELCharacter();
	if (Spite && CurrentActorInfo && CurrentActorInfo->IsNetAuthority())
	{
		const ACharacterBase_AF* Target = Cast<ACharacterBase_AF>(ThrowTarget.Get());
		if (Target && Target->IsAlive())
		{
			ImpactPoint = Target->GetActorLocation();
			ApplyHitToTarget(ThrowTarget.Get(), Hit);
		}
		if (bTrick)
		{
			// One of the five chaotic effects, or a small doll that draws enemies for a moment.
			const int32 Pick = FMath::RandRange(0, SpiteRules_AF::TrickCount);
			if (Pick == SpiteRules_AF::TrickCount)
			{
				const FVector Ground = ImpactPoint - FVector(0.0f, 0.0f, Target ? Target->GetSimpleCollisionHalfHeight() : 0.0f);
				ASpiteDecoy_AF::SpawnDecoy(Spite, Ground + FVector(0.0f, 0.0f, Spite->GetSimpleCollisionHalfHeight()), Spite->GetActorRotation().Yaw + 180.0f, ESpiteDecoyKind_AF::Mini);
			}
			else
			{
				SpiteRules_AF::ChaosBurst(Spite, ImpactPoint, TrickRadius, 1.0f, Pick);
			}
		}
	}
	UAbilityTask_WaitDelay* RestTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.1f);
	RestTask->OnFinish.AddDynamic(this, &UAbilitySpiteMoka_AF::OnFinished);
	RestTask->ReadyForActivation();
}

void UAbilitySpiteMoka_AF::OnFinished()
{
	if (IsActive())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
	}
}

// ------------------------------------------------------------------------------------------------
// Kumo
// ------------------------------------------------------------------------------------------------

UAbilitySpiteKumo_AF::UAbilitySpiteKumo_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "SpiteKumo", "Kumo");
	HudIcon = TEXT("Kumo");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilityAttackHeavy));
	ActivationOwnedTags.AddTag(GameplayTags_AF::StateAttacking);
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);
	CancelAbilitiesWithTag.AddTag(GameplayTags_AF::AbilityAttackLight);
	MuzzleOffset = FVector(60.0f, 80.0f, 230.0f);
	CooldownDuration = 1.2f;
	CooldownTag = GameplayTags_AF::CooldownHeavy;
}

void UAbilitySpiteKumo_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	FaceAimDirection();
	PlaySwingEverywhere(0.7f, 0.0f, true);

	UAbilityTask_WaitDelay* ThrowTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.33f);
	ThrowTask->OnFinish.AddDynamic(this, &UAbilitySpiteKumo_AF::OnThrow);
	ThrowTask->ReadyForActivation();
}

void UAbilitySpiteKumo_AF::OnThrow()
{
	ACharacterBase_AF* Spite = GetELCharacter();
	UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem();
	if (Spite && AbilitySystem && CurrentActorInfo && CurrentActorInfo->IsNetAuthority())
	{
		FVector Muzzle;
		FVector Direction;
		ComputeShot(ThrowRange, Muzzle, Direction);
		const FVector Landing = SpiteThrow_AF::FindLandingPoint(GetWorld(), Spite, Muzzle, Direction, ThrowRange);

		// All the Trick goes into the grenade (Final Joke: a full charge for free).
		const bool bJoking = SpiteRules_AF::IsJoking(Spite);
		const int32 Charges = bJoking ? SpiteRules_AF::MaxTrick : SpiteAbilityHelpers_AF::GetTrick(AbilitySystem);
		if (!bJoking && Charges > 0)
		{
			AbilitySystem->ChangeResource(-static_cast<float>(Charges));
		}
		const float Boost = 1.0f + 0.2f * Charges;
		const int32 Bonus = Charges >= SpiteRules_AF::MaxTrick ? SpiteRules_AF::RandomTrick() : -1;

		// The arc that lands on the spot: a longer throw flies a little longer.
		const float Gravity = GetWorld()->GetGravityZ() * 3.0f;
		const FVector Delta = Landing - Muzzle;
		const float FlightTime = 0.5f + Delta.Size2D() / 5000.0f;
		const FVector Velocity(Delta.X / FlightTime, Delta.Y / FlightTime, (Delta.Z - 0.5f * Gravity * FlightTime * FlightTime) / FlightTime);

		const FTransform Transform(Direction.Rotation(), Muzzle);
		if (ASpiteGrenade_AF* Grenade = GetWorld()->SpawnActorDeferred<ASpiteGrenade_AF>(ASpiteGrenade_AF::StaticClass(), Transform, Spite, Spite, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
		{
			Grenade->Configure(Spite, Velocity, BaseDamage * Boost, BaseRadius * Boost, Bonus);
			Grenade->FinishSpawning(Transform);
		}
	}
	UAbilityTask_WaitDelay* RestTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.3f);
	RestTask->OnFinish.AddDynamic(this, &UAbilitySpiteKumo_AF::OnFinished);
	RestTask->ReadyForActivation();
}

void UAbilitySpiteKumo_AF::OnFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// Aim, dodge, Trick
// ------------------------------------------------------------------------------------------------

UAbilitySpiteAim_AF::UAbilitySpiteAim_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "SpiteAim", "Aim");
	// Spite aims his throws; he does not scout.
	MarkAimTime = 1000.0f;
}

UAbilitySpiteDodge_AF::UAbilitySpiteDodge_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "SpiteDodge", "Crooked Bow");
	DodgeStyle = EDodgeStyle_AF::Vanish;
	DodgeDistance = 1500.0f;
	DodgeDuration = 0.3f;
	CooldownDuration = 5.0f;
}

void UAbilitySpiteDodge_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	// The false silhouette stays where Spite stood, in the pose he had (only if the dodge really started).
	ACharacterBase_AF* Spite = GetELCharacter();
	const FVector Start = Spite ? Spite->GetActorLocation() : FVector::ZeroVector;
	const float Yaw = Spite ? Spite->GetActorRotation().Yaw : 0.0f;
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	if (Spite && IsActive() && ActorInfo->IsNetAuthority())
	{
		ASpiteDecoy_AF::SpawnDecoy(Spite, Start, Yaw, ESpiteDecoyKind_AF::Silhouette);
	}
}

UAbilitySpiteTrick_AF::UAbilitySpiteTrick_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "SpiteTrick", "Trick");
	ActivationPolicy = EAbilityActivationPolicy_AF::OnSpawn;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	// A passive keeps listening whatever the hero's state is.
	ActivationBlockedTags.Reset();
}

void UAbilitySpiteTrick_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	UAbilityTask_WaitGameplayEvent* FooledTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, GameplayTags_AF::EventDecoyFooled, nullptr, false, true);
	FooledTask->EventReceived.AddDynamic(this, &UAbilitySpiteTrick_AF::OnFooled);
	FooledTask->ReadyForActivation();
}

void UAbilitySpiteTrick_AF::OnFooled(FGameplayEventData Payload)
{
	if (UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem())
	{
		AbilitySystem->ChangeResource(1.0f);
		// Wrong Exit: fooled by the silhouette, the enemy lets Spite slip away faster.
		if (Payload.EventMagnitude > 0.5f)
		{
			AbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateQuickened), QuickenedSeconds, true);
		}
	}
}
