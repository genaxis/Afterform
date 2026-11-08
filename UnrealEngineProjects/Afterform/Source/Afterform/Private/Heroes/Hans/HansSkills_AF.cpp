#include "Heroes/Hans/HansSkills_AF.h"

#include "GameFramework/CharacterMovementComponent.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "AbilitySystem/Attributes/ResourceSet_AF.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Characters/VoxelAnimator_AF.h"
#include "Core/GameplayTags_AF.h"
#include "EngineUtils.h"
#include "World/ChainZone_AF.h"

// ------------------------------------------------------------------------------------------------
// Q - Anvil Strike
// ------------------------------------------------------------------------------------------------

UAbilityHansAnvilStrike_AF::UAbilityHansAnvilStrike_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "HansAnvilStrike", "Anvil Strike");
	HudIcon = TEXT("Anvil");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilitySkill));
	ActivationOwnedTags.AddTag(GameplayTags_AF::StateAttacking);
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateBlocking);
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);
	CancelAbilitiesWithTag.AddTag(GameplayTags_AF::AbilityAttackLight);

	Strike.Hit.Damage = 18.0f;
	Strike.Hit.PostureDamage = 40.0f;
	Strike.Hit.DamageType = GameplayTags_AF::DamageTypeHeavy;
	// The anvil blow lands at the end of the lunge on the whole front half: the lunge may carry Hans past the side of
	// an enemy, and the blow must still find it.
	Strike.Range = 800.0f;
	Strike.Radius = 420.0f;
	Strike.HitArc = 180.0f;
	Strike.ActiveTime = 0.0f;
	Strike.MaxTargets = 3;
	Strike.WindupTime = 0.35f;
	Strike.RecoveryTime = 0.4f;

	CooldownDuration = 8.0f;
	CooldownTag = GameplayTags_AF::CooldownSkillQ;
}

void UAbilityHansAnvilStrike_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	ACharacterBase_AF* Character = GetELCharacter();
	if (!Character || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// The lunge carries Hans into the blow (both machines move him: the owner predicts, the server decides),
	// leaning onto the enemy nearest to the line of the attack.
	Character->FaceActionDirection();
	TurnTowardBestTarget(Strike.Range * 1.4f, 40.0f);
	// Heroes fall faster since 2026-11-02 (gravity x5 instead of x3): the flight is shorter, so it goes faster to cover the same ground.
	Character->LaunchCharacter(Character->GetActorForwardVector().GetSafeNormal2D() * LungeSpeed * Character->GetCharacterMovement()->GravityScale / 3.0f + FVector(0.0f, 0.0f, LungeUpSpeed), true, true);
	// The motion's blade comes down at ~62% of it: stretched so that moment is the impact.
	PlayMotionEverywhere(VoxelClips_AF::SkillAnvil, Strike.WindupTime / 0.62f);

	UAbilityTask_WaitDelay* ImpactTask = UAbilityTask_WaitDelay::WaitDelay(this, Strike.WindupTime);
	ImpactTask->OnFinish.AddDynamic(this, &UAbilityHansAnvilStrike_AF::OnImpact);
	ImpactTask->ReadyForActivation();
}

void UAbilityHansAnvilStrike_AF::OnImpact()
{
	if (CurrentActorInfo && CurrentActorInfo->IsNetAuthority())
	{
		for (AActor* Target : FindTargetsInArc(Strike.Range, Strike.HitArc, 0.0f, Strike.HeightReach, Strike.MaxTargets))
		{
			ApplyHitToTarget(Target, Strike.Hit);
			if (ACharacterBase_AF* Enemy = Cast<ACharacterBase_AF>(Target))
			{
				Enemy->AddFracture(FractureStacks);
			}
		}
	}

	UAbilityTask_WaitDelay* RecoveryTask = UAbilityTask_WaitDelay::WaitDelay(this, Strike.RecoveryTime);
	RecoveryTask->OnFinish.AddDynamic(this, &UAbilityHansAnvilStrike_AF::OnRecovered);
	RecoveryTask->ReadyForActivation();
}

void UAbilityHansAnvilStrike_AF::OnRecovered()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// X - Stand on the Bridge
// ------------------------------------------------------------------------------------------------

UAbilityHansBridgeStance_AF::UAbilityHansBridgeStance_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "HansBridgeStance", "Stand on the Bridge");
	HudIcon = TEXT("Bridge");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilitySkill));
	ActivationOwnedTags.AddTag(GameplayTags_AF::StateBlocking);
	ActivationOwnedTags.AddTag(GameplayTags_AF::StateAllRoundGuard);
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateAttacking);
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);

	ResourceCost = 25.0f;
	CooldownDuration = 14.0f;
	CooldownTag = GameplayTags_AF::CooldownSkillX;
}

void UAbilityHansBridgeStance_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	if (ActorInfo->IsNetAuthority())
	{
		// The first blow is stopped perfectly: the perfect window lasts until it happens (or the stance ends).
		if (UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem())
		{
			AbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StatePerfectBlockWindow), Duration, true);
		}
		UAbilityTask_WaitGameplayEvent* PerfectTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, GameplayTags_AF::EventPerfectBlock, nullptr, true);
		PerfectTask->EventReceived.AddDynamic(this, &UAbilityHansBridgeStance_AF::OnPerfectBlock);
		PerfectTask->ReadyForActivation();
		OnShelterCheck();
	}

	// Nesk is planted in front and held there for the whole stance.
	PlayMotionEverywhere(VoxelClips_AF::SkillBridge, Duration, true);

	UAbilityTask_WaitDelay* StanceTask = UAbilityTask_WaitDelay::WaitDelay(this, Duration);
	StanceTask->OnFinish.AddDynamic(this, &UAbilityHansBridgeStance_AF::OnStanceOver);
	StanceTask->ReadyForActivation();
}

void UAbilityHansBridgeStance_AF::OnPerfectBlock(FGameplayEventData Payload)
{
	UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem();
	if (!AbilitySystem)
	{
		return;
	}
	AbilitySystem->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(GameplayTags_AF::StatePerfectBlockWindow));
	if (!AbilitySystem->IsAwakened())
	{
		AbilitySystem->ChangeResource(0.0f, 5.0f);
	}

	if (AActor* Attacker = const_cast<AActor*>(Payload.Instigator.Get()))
	{
		FHitParameters_AF Counter;
		Counter.Damage = 0.0f;
		Counter.PostureDamage = CounterPosture;
		Counter.DamageType = GameplayTags_AF::DamageTypeUnblockable;
		ApplyHitToTarget(Attacker, Counter);
	}
}

void UAbilityHansBridgeStance_AF::OnShelterCheck()
{
	const ACharacterBase_AF* Hans = GetELCharacter();
	if (!IsActive() || !Hans)
	{
		return;
	}

	// Allies behind Hans's back, close enough, are sheltered by his stand.
	TArray<TWeakObjectPtr<UAbilitySystemComponent>> Wanted;
	const FVector Back = -Hans->GetActorForwardVector().GetSafeNormal2D();
	for (TActorIterator<AHeroCharacter_AF> It(Hans->GetWorld()); It; ++It)
	{
		const FVector ToAlly = It->GetActorLocation() - Hans->GetActorLocation();
		if (*It != Hans && It->IsAlive() && !Hans->IsHostileTo(*It) && ToAlly.Size2D() <= ShelterRadius
			&& FVector::DotProduct(ToAlly.GetSafeNormal2D(), Back) >= ShelterDot && It->GetAbilitySystemComponent())
		{
			Wanted.Add(It->GetAbilitySystemComponent());
		}
	}
	SyncSheltered(Wanted);

	UAbilityTask_WaitDelay* NextTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.1f);
	NextTask->OnFinish.AddDynamic(this, &UAbilityHansBridgeStance_AF::OnShelterCheck);
	NextTask->ReadyForActivation();
}

void UAbilityHansBridgeStance_AF::SyncSheltered(const TArray<TWeakObjectPtr<UAbilitySystemComponent>>& Wanted)
{
	for (const TWeakObjectPtr<UAbilitySystemComponent>& Old : Sheltered)
	{
		if (UAbilitySystemComponent* Valid = Old.Get(); Valid && !Wanted.Contains(Old))
		{
			Valid->RemoveLooseGameplayTag(GameplayTags_AF::StateSheltered, 1, EGameplayTagReplicationState::TagOnly);
		}
	}
	for (const TWeakObjectPtr<UAbilitySystemComponent>& New : Wanted)
	{
		if (UAbilitySystemComponent* Valid = New.Get(); Valid && !Sheltered.Contains(New))
		{
			Valid->AddLooseGameplayTag(GameplayTags_AF::StateSheltered, 1, EGameplayTagReplicationState::TagOnly);
		}
	}
	Sheltered = Wanted;
}

void UAbilityHansBridgeStance_AF::OnStanceOver()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UAbilityHansBridgeStance_AF::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (ActorInfo && ActorInfo->IsNetAuthority())
	{
		SyncSheltered(TArray<TWeakObjectPtr<UAbilitySystemComponent>>());
		if (UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem())
		{
			AbilitySystem->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(GameplayTags_AF::StatePerfectBlockWindow));
		}
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

// ------------------------------------------------------------------------------------------------
// C - Sundering
// ------------------------------------------------------------------------------------------------

UAbilityHansSunder_AF::UAbilityHansSunder_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "HansSunder", "Sundering");
	HudIcon = TEXT("Sunder");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilitySkill));
	ActivationOwnedTags.AddTag(GameplayTags_AF::StateAttacking);
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateBlocking);
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);
	CancelAbilitiesWithTag.AddTag(GameplayTags_AF::AbilityAttackLight);

	ResourceCost = 30.0f;
	CooldownDuration = 10.0f;
	CooldownTag = GameplayTags_AF::CooldownSkillC;
}

void UAbilityHansSunder_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	ACharacterBase_AF* Character = GetELCharacter();
	if (!Character || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// The base cost is paid by the commit; the rest of the Resolve (up to ExtraResolve) goes into the blow too.
	ResolveSpent = ResourceCost;
	if (ActorInfo->IsNetAuthority())
	{
		if (UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem())
		{
			bool bFound = false;
			const float Left = AbilitySystem->GetGameplayAttributeValue(UResourceSet_AF::GetResourceAttribute(), bFound);
			const float Extra = FMath::Clamp(Left, 0.0f, ExtraResolve);
			if (Extra > 0.0f)
			{
				AbilitySystem->ChangeResource(-Extra);
				ResolveSpent += Extra;
			}
		}
	}

	Character->FaceActionDirection();
	// The blade hits the ground at ~60% of the motion: stretched so that moment is the impact.
	PlayMotionEverywhere(VoxelClips_AF::SkillSunder, WindupTime / 0.6f);
	UAbilityTask_WaitDelay* ImpactTask = UAbilityTask_WaitDelay::WaitDelay(this, WindupTime);
	ImpactTask->OnFinish.AddDynamic(this, &UAbilityHansSunder_AF::OnImpact);
	ImpactTask->ReadyForActivation();
}

void UAbilityHansSunder_AF::OnImpact()
{
	if (CurrentActorInfo && CurrentActorInfo->IsNetAuthority())
	{
		FHitParameters_AF Hit;
		Hit.Damage = BaseDamage + DamagePerResolve * ResolveSpent;
		Hit.PostureDamage = PosturePerResolve * ResolveSpent;
		Hit.DamageType = GameplayTags_AF::DamageTypeHeavy;
		for (AActor* Target : FindTargetsAround(Radius, 8))
		{
			ApplyHitToTarget(Target, Hit);
			if (ACharacterBase_AF* Enemy = Cast<ACharacterBase_AF>(Target))
			{
				Enemy->AddFracture(1);
			}
		}
	}

	UAbilityTask_WaitDelay* RecoveryTask = UAbilityTask_WaitDelay::WaitDelay(this, RecoveryTime);
	RecoveryTask->OnFinish.AddDynamic(this, &UAbilityHansSunder_AF::OnRecovered);
	RecoveryTask->ReadyForActivation();
}

void UAbilityHansSunder_AF::OnRecovered()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// Z - Grace of the Fall
// ------------------------------------------------------------------------------------------------

UAbilityHansGraceOfTheFall_AF::UAbilityHansGraceOfTheFall_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "HansGraceOfTheFall", "Grace of the Fall");
	HudIcon = TEXT("ChainZone");
	Duration = 10.0f;
	AwakenedTag = GameplayTags_AF::StateAwakeningChain;
}

void UAbilityHansGraceOfTheFall_AF::OnAwaken()
{
	const ACharacterBase_AF* Hans = GetELCharacter();
	if (!Hans)
	{
		return;
	}
	const FVector Feet = Hans->GetActorLocation() - FVector(0.0f, 0.0f, Hans->GetSimpleCollisionHalfHeight());
	const FTransform ZoneTransform(FRotator::ZeroRotator, Feet + FVector(0.0f, 0.0f, 3.0f));
	if (AChainZone_AF* Zone = Hans->GetWorld()->SpawnActorDeferred<AChainZone_AF>(AChainZone_AF::StaticClass(), ZoneTransform))
	{
		Zone->Radius = ZoneRadius;
		Zone->Duration = Duration;
		Zone->FinishSpawning(ZoneTransform);
	}
}
