#include "Heroes/Spite/ELSpiteAbilities.h"

#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "AbilitySystem/Attributes/ELResourceSet.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "Characters/ELCharacterBase.h"
#include "Core/ELGameplayTags.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "World/ELFlyingModel.h"
#include "World/ELSpiteTricks.h"

namespace ELSpiteAbilityHelpers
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
		const float Trick = AbilitySystem ? AbilitySystem->GetGameplayAttributeValue(UELResourceSet::GetResourceAttribute(), bFound) : 0.0f;
		return bFound ? FMath::FloorToInt(Trick + KINDA_SMALL_NUMBER) : 0;
	}
}

FVector ELSpiteThrow::FindLandingPoint(const UWorld* World, const AActor* Thrower, const FVector& Muzzle, const FVector& Direction, float Range)
{
	// Along the crosshair until a wall or the ground; at the end of the range it falls straight down to the ground.
	FHitResult Hit;
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(ELSpiteThrow), false, Thrower);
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

UELAbilitySpiteMoka::UELAbilitySpiteMoka()
{
	DisplayName = NSLOCTEXT("Afterform", "SpiteMoka", "Moka");
	HudIcon = TEXT("Moka");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilityAttackLight));
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDodging);
	MuzzleOffset = FVector(60.0f, 80.0f, 200.0f);

	Hit.Damage = 9.0f;
	Hit.PostureDamage = 6.0f;
	Hit.DamageType = ELGameplayTags::DamageTypeProjectile;
}

void UELAbilitySpiteMoka::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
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
	bTrick = InChain == 2 || ELSpiteRules::IsJoking(GetAvatarActorFromActorInfo());
	const float Arc = InChain == 0 ? 60.0f : (InChain == 1 ? -60.0f : 170.0f);
	PlaySwingEverywhere(InChain == 2 ? ThrowTime * 1.4f : ThrowTime, Arc, false);

	UAbilityTask_WaitDelay* ReleaseTask = UAbilityTask_WaitDelay::WaitDelay(this, InChain == 2 ? 0.22f : 0.15f);
	ReleaseTask->OnFinish.AddDynamic(this, &UELAbilitySpiteMoka::OnRelease);
	ReleaseTask->ReadyForActivation();
}

void UELAbilitySpiteMoka::OnRelease()
{
	AELCharacterBase* Spite = GetELCharacter();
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
	ImpactPoint = Target ? Target->GetActorLocation() : ELSpiteThrow::FindLandingPoint(GetWorld(), Spite, Muzzle, Direction, Range);
	const float FlightTime = FMath::Max(FVector::Dist(Muzzle, ImpactPoint) / FlightSpeed, 0.08f);

	if (CurrentActorInfo && CurrentActorInfo->IsNetAuthority())
	{
		// The thing in flight (a grenade-like trinket out of the bag), seen by everyone.
		if (UStaticMesh* Model = ELSpiteAbilityHelpers::LoadSpiteModel(TEXT("SM_ELKumo")))
		{
			const FTransform Transform((ImpactPoint - Muzzle).Rotation(), Muzzle);
			if (AELFlyingModel* Flight = GetWorld()->SpawnActorDeferred<AELFlyingModel>(AELFlyingModel::StaticClass(), Transform, Spite))
			{
				Flight->Configure(Model, Muzzle, ImpactPoint, FlightTime, 90.0f, bTrick ? 1.3f : 0.9f);
				Flight->FinishSpawning(Transform);
			}
		}
	}
	UAbilityTask_WaitDelay* ImpactTask = UAbilityTask_WaitDelay::WaitDelay(this, FlightTime);
	ImpactTask->OnFinish.AddDynamic(this, &UELAbilitySpiteMoka::OnImpact);
	ImpactTask->ReadyForActivation();
}

void UELAbilitySpiteMoka::OnImpact()
{
	AELCharacterBase* Spite = GetELCharacter();
	if (Spite && CurrentActorInfo && CurrentActorInfo->IsNetAuthority())
	{
		const AELCharacterBase* Target = Cast<AELCharacterBase>(ThrowTarget.Get());
		if (Target && Target->IsAlive())
		{
			ImpactPoint = Target->GetActorLocation();
			ApplyHitToTarget(ThrowTarget.Get(), Hit);
		}
		if (bTrick)
		{
			// One of the five chaotic effects, or a small doll that draws enemies for a moment.
			const int32 Pick = FMath::RandRange(0, ELSpiteRules::TrickCount);
			if (Pick == ELSpiteRules::TrickCount)
			{
				const FVector Ground = ImpactPoint - FVector(0.0f, 0.0f, Target ? Target->GetSimpleCollisionHalfHeight() : 0.0f);
				AELSpiteDecoy::SpawnDecoy(Spite, Ground + FVector(0.0f, 0.0f, Spite->GetSimpleCollisionHalfHeight()), Spite->GetActorRotation().Yaw + 180.0f, EELSpiteDecoyKind::Mini);
			}
			else
			{
				ELSpiteRules::ChaosBurst(Spite, ImpactPoint, TrickRadius, 1.0f, Pick);
			}
		}
	}
	UAbilityTask_WaitDelay* RestTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.1f);
	RestTask->OnFinish.AddDynamic(this, &UELAbilitySpiteMoka::OnFinished);
	RestTask->ReadyForActivation();
}

void UELAbilitySpiteMoka::OnFinished()
{
	if (IsActive())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
	}
}

// ------------------------------------------------------------------------------------------------
// Kumo
// ------------------------------------------------------------------------------------------------

UELAbilitySpiteKumo::UELAbilitySpiteKumo()
{
	DisplayName = NSLOCTEXT("Afterform", "SpiteKumo", "Kumo");
	HudIcon = TEXT("Kumo");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilityAttackHeavy));
	ActivationOwnedTags.AddTag(ELGameplayTags::StateAttacking);
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDodging);
	CancelAbilitiesWithTag.AddTag(ELGameplayTags::AbilityAttackLight);
	MuzzleOffset = FVector(60.0f, 80.0f, 230.0f);
	CooldownDuration = 1.2f;
	CooldownTag = ELGameplayTags::CooldownHeavy;
}

void UELAbilitySpiteKumo::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	FaceAimDirection();
	PlaySwingEverywhere(0.7f, 0.0f, true);

	UAbilityTask_WaitDelay* ThrowTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.33f);
	ThrowTask->OnFinish.AddDynamic(this, &UELAbilitySpiteKumo::OnThrow);
	ThrowTask->ReadyForActivation();
}

void UELAbilitySpiteKumo::OnThrow()
{
	AELCharacterBase* Spite = GetELCharacter();
	UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem();
	if (Spite && AbilitySystem && CurrentActorInfo && CurrentActorInfo->IsNetAuthority())
	{
		FVector Muzzle;
		FVector Direction;
		ComputeShot(ThrowRange, Muzzle, Direction);
		const FVector Landing = ELSpiteThrow::FindLandingPoint(GetWorld(), Spite, Muzzle, Direction, ThrowRange);

		// All the Trick goes into the grenade (Final Joke: a full charge for free).
		const bool bJoking = ELSpiteRules::IsJoking(Spite);
		const int32 Charges = bJoking ? ELSpiteRules::MaxTrick : ELSpiteAbilityHelpers::GetTrick(AbilitySystem);
		if (!bJoking && Charges > 0)
		{
			AbilitySystem->ChangeResource(-static_cast<float>(Charges));
		}
		const float Boost = 1.0f + 0.2f * Charges;
		const int32 Bonus = Charges >= ELSpiteRules::MaxTrick ? ELSpiteRules::RandomTrick() : -1;

		// The arc that lands on the spot: a longer throw flies a little longer.
		const float Gravity = GetWorld()->GetGravityZ() * 3.0f;
		const FVector Delta = Landing - Muzzle;
		const float FlightTime = 0.5f + Delta.Size2D() / 5000.0f;
		const FVector Velocity(Delta.X / FlightTime, Delta.Y / FlightTime, (Delta.Z - 0.5f * Gravity * FlightTime * FlightTime) / FlightTime);

		const FTransform Transform(Direction.Rotation(), Muzzle);
		if (AELSpiteGrenade* Grenade = GetWorld()->SpawnActorDeferred<AELSpiteGrenade>(AELSpiteGrenade::StaticClass(), Transform, Spite, Spite, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
		{
			Grenade->Configure(Spite, Velocity, BaseDamage * Boost, BaseRadius * Boost, Bonus);
			Grenade->FinishSpawning(Transform);
		}
	}
	UAbilityTask_WaitDelay* RestTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.3f);
	RestTask->OnFinish.AddDynamic(this, &UELAbilitySpiteKumo::OnFinished);
	RestTask->ReadyForActivation();
}

void UELAbilitySpiteKumo::OnFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// Aim, dodge, Trick
// ------------------------------------------------------------------------------------------------

UELAbilitySpiteAim::UELAbilitySpiteAim()
{
	DisplayName = NSLOCTEXT("Afterform", "SpiteAim", "Aim");
	// Spite aims his throws; he does not scout.
	MarkAimTime = 1000.0f;
}

UELAbilitySpiteDodge::UELAbilitySpiteDodge()
{
	DisplayName = NSLOCTEXT("Afterform", "SpiteDodge", "Crooked Bow");
	DodgeStyle = EELDodgeStyle::Vanish;
	DodgeDistance = 1500.0f;
	DodgeDuration = 0.3f;
	CooldownDuration = 5.0f;
}

void UELAbilitySpiteDodge::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	// The false silhouette stays where Spite stood, in the pose he had (only if the dodge really started).
	AELCharacterBase* Spite = GetELCharacter();
	const FVector Start = Spite ? Spite->GetActorLocation() : FVector::ZeroVector;
	const float Yaw = Spite ? Spite->GetActorRotation().Yaw : 0.0f;
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	if (Spite && IsActive() && ActorInfo->IsNetAuthority())
	{
		AELSpiteDecoy::SpawnDecoy(Spite, Start, Yaw, EELSpiteDecoyKind::Silhouette);
	}
}

UELAbilitySpiteTrick::UELAbilitySpiteTrick()
{
	DisplayName = NSLOCTEXT("Afterform", "SpiteTrick", "Trick");
	ActivationPolicy = EELAbilityActivationPolicy::OnSpawn;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	// A passive keeps listening whatever the hero's state is.
	ActivationBlockedTags.Reset();
}

void UELAbilitySpiteTrick::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	UAbilityTask_WaitGameplayEvent* FooledTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, ELGameplayTags::EventDecoyFooled, nullptr, false, true);
	FooledTask->EventReceived.AddDynamic(this, &UELAbilitySpiteTrick::OnFooled);
	FooledTask->ReadyForActivation();
}

void UELAbilitySpiteTrick::OnFooled(FGameplayEventData Payload)
{
	if (UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem())
	{
		AbilitySystem->ChangeResource(1.0f);
		// Wrong Exit: fooled by the silhouette, the enemy lets Spite slip away faster.
		if (Payload.EventMagnitude > 0.5f)
		{
			AbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateQuickened), QuickenedSeconds, true);
		}
	}
}
