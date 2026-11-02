#include "Heroes/Hans/ELHansSkills.h"

#include "GameFramework/CharacterMovementComponent.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "AbilitySystem/Attributes/ELResourceSet.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "Characters/ELHeroCharacter.h"
#include "Characters/ELVoxelAnimator.h"
#include "Core/ELGameplayTags.h"
#include "EngineUtils.h"
#include "World/ELChainZone.h"

// ------------------------------------------------------------------------------------------------
// Q - Anvil Strike
// ------------------------------------------------------------------------------------------------

UELAbilityHansAnvilStrike::UELAbilityHansAnvilStrike()
{
	DisplayName = NSLOCTEXT("Afterform", "HansAnvilStrike", "Anvil Strike");
	HudIcon = TEXT("Anvil");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilitySkill));
	ActivationOwnedTags.AddTag(ELGameplayTags::StateAttacking);
	ActivationBlockedTags.AddTag(ELGameplayTags::StateBlocking);
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDodging);
	CancelAbilitiesWithTag.AddTag(ELGameplayTags::AbilityAttackLight);

	Strike.Hit.Damage = 18.0f;
	Strike.Hit.PostureDamage = 40.0f;
	Strike.Hit.DamageType = ELGameplayTags::DamageTypeHeavy;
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
	CooldownTag = ELGameplayTags::CooldownSkillQ;
}

void UELAbilityHansAnvilStrike::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	AELCharacterBase* Character = GetELCharacter();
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
	PlayMotionEverywhere(ELVoxelClips::SkillAnvil, Strike.WindupTime / 0.62f);

	UAbilityTask_WaitDelay* ImpactTask = UAbilityTask_WaitDelay::WaitDelay(this, Strike.WindupTime);
	ImpactTask->OnFinish.AddDynamic(this, &UELAbilityHansAnvilStrike::OnImpact);
	ImpactTask->ReadyForActivation();
}

void UELAbilityHansAnvilStrike::OnImpact()
{
	if (CurrentActorInfo && CurrentActorInfo->IsNetAuthority())
	{
		for (AActor* Target : FindTargetsInArc(Strike.Range, Strike.HitArc, 0.0f, Strike.HeightReach, Strike.MaxTargets))
		{
			ApplyHitToTarget(Target, Strike.Hit);
			if (AELCharacterBase* Enemy = Cast<AELCharacterBase>(Target))
			{
				Enemy->AddFracture(FractureStacks);
			}
		}
	}

	UAbilityTask_WaitDelay* RecoveryTask = UAbilityTask_WaitDelay::WaitDelay(this, Strike.RecoveryTime);
	RecoveryTask->OnFinish.AddDynamic(this, &UELAbilityHansAnvilStrike::OnRecovered);
	RecoveryTask->ReadyForActivation();
}

void UELAbilityHansAnvilStrike::OnRecovered()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// X - Stand on the Bridge
// ------------------------------------------------------------------------------------------------

UELAbilityHansBridgeStance::UELAbilityHansBridgeStance()
{
	DisplayName = NSLOCTEXT("Afterform", "HansBridgeStance", "Stand on the Bridge");
	HudIcon = TEXT("Bridge");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilitySkill));
	ActivationOwnedTags.AddTag(ELGameplayTags::StateBlocking);
	ActivationOwnedTags.AddTag(ELGameplayTags::StateAllRoundGuard);
	ActivationBlockedTags.AddTag(ELGameplayTags::StateAttacking);
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDodging);

	ResourceCost = 25.0f;
	CooldownDuration = 14.0f;
	CooldownTag = ELGameplayTags::CooldownSkillX;
}

void UELAbilityHansBridgeStance::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	if (ActorInfo->IsNetAuthority())
	{
		// The first blow is stopped perfectly: the perfect window lasts until it happens (or the stance ends).
		if (UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem())
		{
			AbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StatePerfectBlockWindow), Duration, true);
		}
		UAbilityTask_WaitGameplayEvent* PerfectTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, ELGameplayTags::EventPerfectBlock, nullptr, true);
		PerfectTask->EventReceived.AddDynamic(this, &UELAbilityHansBridgeStance::OnPerfectBlock);
		PerfectTask->ReadyForActivation();
		OnShelterCheck();
	}

	// Nesk is planted in front and held there for the whole stance.
	PlayMotionEverywhere(ELVoxelClips::SkillBridge, Duration, true);

	UAbilityTask_WaitDelay* StanceTask = UAbilityTask_WaitDelay::WaitDelay(this, Duration);
	StanceTask->OnFinish.AddDynamic(this, &UELAbilityHansBridgeStance::OnStanceOver);
	StanceTask->ReadyForActivation();
}

void UELAbilityHansBridgeStance::OnPerfectBlock(FGameplayEventData Payload)
{
	UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem();
	if (!AbilitySystem)
	{
		return;
	}
	AbilitySystem->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(ELGameplayTags::StatePerfectBlockWindow));
	if (!AbilitySystem->IsAwakened())
	{
		AbilitySystem->ChangeResource(0.0f, 5.0f);
	}

	if (AActor* Attacker = const_cast<AActor*>(Payload.Instigator.Get()))
	{
		FELHitParameters Counter;
		Counter.Damage = 0.0f;
		Counter.PostureDamage = CounterPosture;
		Counter.DamageType = ELGameplayTags::DamageTypeUnblockable;
		ApplyHitToTarget(Attacker, Counter);
	}
}

void UELAbilityHansBridgeStance::OnShelterCheck()
{
	const AELCharacterBase* Hans = GetELCharacter();
	if (!IsActive() || !Hans)
	{
		return;
	}

	// Allies behind Hans's back, close enough, are sheltered by his stand.
	TArray<TWeakObjectPtr<UAbilitySystemComponent>> Wanted;
	const FVector Back = -Hans->GetActorForwardVector().GetSafeNormal2D();
	for (TActorIterator<AELHeroCharacter> It(Hans->GetWorld()); It; ++It)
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
	NextTask->OnFinish.AddDynamic(this, &UELAbilityHansBridgeStance::OnShelterCheck);
	NextTask->ReadyForActivation();
}

void UELAbilityHansBridgeStance::SyncSheltered(const TArray<TWeakObjectPtr<UAbilitySystemComponent>>& Wanted)
{
	for (const TWeakObjectPtr<UAbilitySystemComponent>& Old : Sheltered)
	{
		if (UAbilitySystemComponent* Valid = Old.Get(); Valid && !Wanted.Contains(Old))
		{
			Valid->RemoveLooseGameplayTag(ELGameplayTags::StateSheltered, 1, EGameplayTagReplicationState::TagOnly);
		}
	}
	for (const TWeakObjectPtr<UAbilitySystemComponent>& New : Wanted)
	{
		if (UAbilitySystemComponent* Valid = New.Get(); Valid && !Sheltered.Contains(New))
		{
			Valid->AddLooseGameplayTag(ELGameplayTags::StateSheltered, 1, EGameplayTagReplicationState::TagOnly);
		}
	}
	Sheltered = Wanted;
}

void UELAbilityHansBridgeStance::OnStanceOver()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UELAbilityHansBridgeStance::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (ActorInfo && ActorInfo->IsNetAuthority())
	{
		SyncSheltered(TArray<TWeakObjectPtr<UAbilitySystemComponent>>());
		if (UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem())
		{
			AbilitySystem->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(ELGameplayTags::StatePerfectBlockWindow));
		}
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

// ------------------------------------------------------------------------------------------------
// C - Sundering
// ------------------------------------------------------------------------------------------------

UELAbilityHansSunder::UELAbilityHansSunder()
{
	DisplayName = NSLOCTEXT("Afterform", "HansSunder", "Sundering");
	HudIcon = TEXT("Sunder");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilitySkill));
	ActivationOwnedTags.AddTag(ELGameplayTags::StateAttacking);
	ActivationBlockedTags.AddTag(ELGameplayTags::StateBlocking);
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDodging);
	CancelAbilitiesWithTag.AddTag(ELGameplayTags::AbilityAttackLight);

	ResourceCost = 30.0f;
	CooldownDuration = 10.0f;
	CooldownTag = ELGameplayTags::CooldownSkillC;
}

void UELAbilityHansSunder::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	AELCharacterBase* Character = GetELCharacter();
	if (!Character || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// The base cost is paid by the commit; the rest of the Resolve (up to ExtraResolve) goes into the blow too.
	ResolveSpent = ResourceCost;
	if (ActorInfo->IsNetAuthority())
	{
		if (UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem())
		{
			bool bFound = false;
			const float Left = AbilitySystem->GetGameplayAttributeValue(UELResourceSet::GetResourceAttribute(), bFound);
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
	PlayMotionEverywhere(ELVoxelClips::SkillSunder, WindupTime / 0.6f);
	UAbilityTask_WaitDelay* ImpactTask = UAbilityTask_WaitDelay::WaitDelay(this, WindupTime);
	ImpactTask->OnFinish.AddDynamic(this, &UELAbilityHansSunder::OnImpact);
	ImpactTask->ReadyForActivation();
}

void UELAbilityHansSunder::OnImpact()
{
	if (CurrentActorInfo && CurrentActorInfo->IsNetAuthority())
	{
		FELHitParameters Hit;
		Hit.Damage = BaseDamage + DamagePerResolve * ResolveSpent;
		Hit.PostureDamage = PosturePerResolve * ResolveSpent;
		Hit.DamageType = ELGameplayTags::DamageTypeHeavy;
		for (AActor* Target : FindTargetsAround(Radius, 8))
		{
			ApplyHitToTarget(Target, Hit);
			if (AELCharacterBase* Enemy = Cast<AELCharacterBase>(Target))
			{
				Enemy->AddFracture(1);
			}
		}
	}

	UAbilityTask_WaitDelay* RecoveryTask = UAbilityTask_WaitDelay::WaitDelay(this, RecoveryTime);
	RecoveryTask->OnFinish.AddDynamic(this, &UELAbilityHansSunder::OnRecovered);
	RecoveryTask->ReadyForActivation();
}

void UELAbilityHansSunder::OnRecovered()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// Z - Grace of the Fall
// ------------------------------------------------------------------------------------------------

UELAbilityHansGraceOfTheFall::UELAbilityHansGraceOfTheFall()
{
	DisplayName = NSLOCTEXT("Afterform", "HansGraceOfTheFall", "Grace of the Fall");
	HudIcon = TEXT("ChainZone");
	Duration = 10.0f;
	AwakenedTag = ELGameplayTags::StateAwakeningChain;
}

void UELAbilityHansGraceOfTheFall::OnAwaken()
{
	const AELCharacterBase* Hans = GetELCharacter();
	if (!Hans)
	{
		return;
	}
	const FVector Feet = Hans->GetActorLocation() - FVector(0.0f, 0.0f, Hans->GetSimpleCollisionHalfHeight());
	const FTransform ZoneTransform(FRotator::ZeroRotator, Feet + FVector(0.0f, 0.0f, 3.0f));
	if (AELChainZone* Zone = Hans->GetWorld()->SpawnActorDeferred<AELChainZone>(AELChainZone::StaticClass(), ZoneTransform))
	{
		Zone->Radius = ZoneRadius;
		Zone->Duration = Duration;
		Zone->FinishSpawning(ZoneTransform);
	}
}
