#include "Heroes/Callisto/ELCallistoAbilities.h"

#include "Abilities/Tasks/AbilityTask_ApplyRootMotionConstantForce.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Characters/ELCharacterBase.h"
#include "Core/ELGameplayTags.h"
#include "GameFramework/RootMotionSource.h"
#include "Heroes/Callisto/ELCallistoCharacter.h"

// ------------------------------------------------------------------------------------------------
// Lasta
// ------------------------------------------------------------------------------------------------

UELAbilityCallistoLasta::UELAbilityCallistoLasta()
{
	DisplayName = NSLOCTEXT("Afterform", "CallistoLasta", "Lasta");
	HudIcon = TEXT("Lasta");

	Steps.Reset();
	FELMeleeStep First;
	First.Hit.Damage = 12.0f;
	First.Hit.PostureDamage = 8.0f;
	First.Hit.DamageType = ELGameplayTags::DamageTypeWeapon;
	First.Range = 850.0f;
	First.Radius = 220.0f;
	First.HitArc = 40.0f;
	First.ActiveTime = 0.0f;
	First.MaxTargets = 2;
	First.WindupTime = 0.2f;
	First.RecoveryTime = 0.28f;
	First.SwingArc = 20.0f;
	Steps.Add(First);

	FELMeleeStep Second = First;
	Second.Hit.Damage = 13.0f;
	Second.SwingArc = -20.0f;
	Steps.Add(Second);

	// The third blow is the wide sweep of the blade.
	FELMeleeStep Third = First;
	Third.Hit.Damage = 20.0f;
	Third.Hit.PostureDamage = 16.0f;
	Third.Range = 800.0f;
	Third.HitArc = 170.0f;
	Third.ActiveTime = 0.1f;
	Third.MaxTargets = 4;
	Third.WindupTime = 0.3f;
	Third.RecoveryTime = 0.45f;
	Third.SwingArc = 170.0f;
	Steps.Add(Third);
}

void UELAbilityCallistoLasta::OnStrikeImpact(const FELMeleeStep& Step)
{
	AELCallistoCharacter* Callisto = Cast<AELCallistoCharacter>(GetAvatarActorFromActorInfo());
	if (!Callisto || !CurrentActorInfo || !CurrentActorInfo->IsNetAuthority() || GetCurrentStep() != 0 || Callisto->GetCommandTarget())
	{
		return;
	}
	const TArray<AActor*> Struck = FindTargetsInArc(Step.Range, Step.HitArc, 0.0f, Step.HeightReach, 1);
	if (Struck.Num() > 0)
	{
		Callisto->SetCommandTarget(Struck[0], TargetSeconds);
	}
}

// ------------------------------------------------------------------------------------------------
// Jata
// ------------------------------------------------------------------------------------------------

UELAbilityCallistoJata::UELAbilityCallistoJata()
{
	DisplayName = NSLOCTEXT("Afterform", "CallistoJata", "Jata");
	HudIcon = TEXT("Jata");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilityAttackHeavy));
	ActivationOwnedTags.AddTag(ELGameplayTags::StateAttacking);
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDodging);
	CancelAbilitiesWithTag.AddTag(ELGameplayTags::AbilityAttackLight);

	Hit.Damage = 18.0f;
	Hit.PostureDamage = 20.0f;
	Hit.DamageType = ELGameplayTags::DamageTypeWeapon;

	CooldownDuration = 8.0f;
	CooldownTag = ELGameplayTags::CooldownHeavy;
}

void UELAbilityCallistoJata::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	AELCharacterBase* Character = GetELCharacter();
	if (!Character || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	const AELCallistoCharacter* Callisto = Cast<AELCallistoCharacter>(Character);
	LungeTarget = Callisto ? Callisto->GetCommandTarget() : nullptr;

	// At the Target, stopping short of its body; otherwise straight ahead.
	float Distance = LungeDistance;
	if (const AActor* Target = LungeTarget.Get())
	{
		Character->FaceLocation(Target->GetActorLocation());
		const float Gap = FVector::Dist2D(Character->GetActorLocation(), Target->GetActorLocation()) - Target->GetSimpleCollisionRadius() - Character->GetSimpleCollisionRadius() - 120.0f;
		Distance = FMath::Clamp(Gap, 0.0f, LungeDistance);
	}
	else
	{
		Character->FaceActionDirection();
	}
	if (Distance > 20.0f)
	{
		const float LungeTime = 0.24f;
		UAbilityTask_ApplyRootMotionConstantForce* LungeTask = UAbilityTask_ApplyRootMotionConstantForce::ApplyRootMotionConstantForce(
			this, TEXT("JataLunge"), Character->GetActorForwardVector().GetSafeNormal2D(), Distance / LungeTime, LungeTime,
			false, nullptr, ERootMotionFinishVelocityMode::ClampVelocity, FVector::ZeroVector, 300.0f, false);
		LungeTask->ReadyForActivation();
	}
	PlaySwingEverywhere(0.7f, 0.0f, true);

	UAbilityTask_WaitDelay* StrikeTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.28f);
	StrikeTask->OnFinish.AddDynamic(this, &UELAbilityCallistoJata::OnStrike);
	StrikeTask->ReadyForActivation();
}

void UELAbilityCallistoJata::OnStrike()
{
	const AELCharacterBase* Character = GetELCharacter();
	if (Character && CurrentActorInfo && CurrentActorInfo->IsNetAuthority())
	{
		AActor* Target = LungeTarget.Get();
		const bool bReaches = Target && FVector::Dist2D(Target->GetActorLocation(), Character->GetActorLocation()) - Target->GetSimpleCollisionRadius() <= Reach;
		if (bReaches)
		{
			ApplyHitToTarget(Target, Hit);
			if (UELAbilitySystemComponent* TargetSystem = Cast<UELAbilitySystemComponent>(UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Target)))
			{
				TargetSystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateCommandWindow), WindowSeconds, true);
			}
		}
		else
		{
			const TArray<AActor*> Struck = FindTargetsInArc(Reach, 60.0f, 0.0f, 400.0f, 1);
			if (Struck.Num() > 0)
			{
				ApplyHitToTarget(Struck[0], Hit);
			}
		}
	}
	UAbilityTask_WaitDelay* RestTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.4f);
	RestTask->OnFinish.AddDynamic(this, &UELAbilityCallistoJata::OnFinished);
	RestTask->ReadyForActivation();
}

void UELAbilityCallistoJata::OnFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// Dirp
// ------------------------------------------------------------------------------------------------

UELAbilityCallistoShield::UELAbilityCallistoShield()
{
	DisplayName = NSLOCTEXT("Afterform", "CallistoShield", "Dirp");
	HudIcon = TEXT("Shield");
	PerfectBlockWindow = 0.22f;
	PerfectBlockCounterPosture = 35.0f;
}

UELAbilityCallistoDodge::UELAbilityCallistoDodge()
{
	DisplayName = NSLOCTEXT("Afterform", "CallistoDodge", "Shield Pivot");
	DodgeStyle = EELDodgeStyle::Spin;
}

bool UELAbilityCallistoDodge::CheckCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, FGameplayTagContainer* OptionalRelevantTags) const
{
	const UAbilitySystemComponent* AbilitySystem = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	return (AbilitySystem && AbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateShieldPivot)) || Super::CheckCooldown(Handle, ActorInfo, OptionalRelevantTags);
}

void UELAbilityCallistoDodge::ApplyCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const
{
	const UAbilitySystemComponent* AbilitySystem = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	if (!AbilitySystem || !AbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateShieldPivot))
	{
		Super::ApplyCooldown(Handle, ActorInfo, ActivationInfo);
	}
}

UELAbilityCallistoCommand::UELAbilityCallistoCommand()
{
	DisplayName = NSLOCTEXT("Afterform", "CallistoCommand", "Command");
	ActivationPolicy = EELAbilityActivationPolicy::OnSpawn;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	// A passive keeps listening whatever the hero's state is.
	ActivationBlockedTags.Reset();
}

void UELAbilityCallistoCommand::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	for (const FGameplayTag& Event : { ELGameplayTags::EventBlockedHit.GetTag(), ELGameplayTags::EventPerfectBlock.GetTag() })
	{
		UAbilityTask_WaitGameplayEvent* BlockTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, Event, nullptr, false, true);
		BlockTask->EventReceived.AddDynamic(this, &UELAbilityCallistoCommand::OnBlocked);
		BlockTask->ReadyForActivation();
	}
}

void UELAbilityCallistoCommand::OnBlocked(FGameplayEventData Payload)
{
	if (UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem())
	{
		AbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateShieldPivot), PivotSeconds, true);
	}
}
