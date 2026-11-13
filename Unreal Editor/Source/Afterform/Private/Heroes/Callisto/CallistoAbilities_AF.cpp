#include "Heroes/Callisto/CallistoAbilities_AF.h"

#include "Abilities/Tasks/AbilityTask_ApplyRootMotionConstantForce.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Characters/CharacterBase_AF.h"
#include "Core/GameplayTags_AF.h"
#include "GameFramework/RootMotionSource.h"
#include "Heroes/Callisto/CallistoCharacter_AF.h"

// ------------------------------------------------------------------------------------------------
// Lasta
// ------------------------------------------------------------------------------------------------

UAbilityCallistoLasta_AF::UAbilityCallistoLasta_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "CallistoLasta", "Lasta");
	HudIcon = TEXT("Lasta");

	Steps.Reset();
	FMeleeStep_AF First;
	First.Hit.Damage = 12.0f;
	First.Hit.PostureDamage = 8.0f;
	First.Hit.DamageType = GameplayTags_AF::DamageTypeWeapon;
	First.Range = 850.0f;
	First.Radius = 220.0f;
	First.HitArc = 40.0f;
	First.ActiveTime = 0.0f;
	First.MaxTargets = 2;
	First.WindupTime = 0.2f;
	First.RecoveryTime = 0.28f;
	First.SwingArc = 20.0f;
	Steps.Add(First);

	FMeleeStep_AF Second = First;
	Second.Hit.Damage = 13.0f;
	Second.SwingArc = -20.0f;
	Steps.Add(Second);

	// The third blow is the wide sweep of the blade.
	FMeleeStep_AF Third = First;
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

void UAbilityCallistoLasta_AF::OnStrikeImpact(const FMeleeStep_AF& Step)
{
	ACallistoCharacter_AF* Callisto = Cast<ACallistoCharacter_AF>(GetAvatarActorFromActorInfo());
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

UAbilityCallistoJata_AF::UAbilityCallistoJata_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "CallistoJata", "Jata");
	HudIcon = TEXT("Jata");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilityAttackHeavy));
	ActivationOwnedTags.AddTag(GameplayTags_AF::StateAttacking);
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);
	CancelAbilitiesWithTag.AddTag(GameplayTags_AF::AbilityAttackLight);

	Hit.Damage = 18.0f;
	Hit.PostureDamage = 20.0f;
	Hit.DamageType = GameplayTags_AF::DamageTypeWeapon;

	CooldownDuration = 8.0f;
	CooldownTag = GameplayTags_AF::CooldownHeavy;
}

void UAbilityCallistoJata_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	ACharacterBase_AF* Character = GetELCharacter();
	if (!Character || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	const ACallistoCharacter_AF* Callisto = Cast<ACallistoCharacter_AF>(Character);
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
	StrikeTask->OnFinish.AddDynamic(this, &UAbilityCallistoJata_AF::OnStrike);
	StrikeTask->ReadyForActivation();
}

void UAbilityCallistoJata_AF::OnStrike()
{
	const ACharacterBase_AF* Character = GetELCharacter();
	if (Character && CurrentActorInfo && CurrentActorInfo->IsNetAuthority())
	{
		AActor* Target = LungeTarget.Get();
		const bool bReaches = Target && FVector::Dist2D(Target->GetActorLocation(), Character->GetActorLocation()) - Target->GetSimpleCollisionRadius() <= Reach;
		if (bReaches)
		{
			ApplyHitToTarget(Target, Hit);
			if (UAbilitySystemComponent_AF* TargetSystem = Cast<UAbilitySystemComponent_AF>(UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Target)))
			{
				TargetSystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateCommandWindow), WindowSeconds, true);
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
	RestTask->OnFinish.AddDynamic(this, &UAbilityCallistoJata_AF::OnFinished);
	RestTask->ReadyForActivation();
}

void UAbilityCallistoJata_AF::OnFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// Dirp
// ------------------------------------------------------------------------------------------------

UAbilityCallistoShield_AF::UAbilityCallistoShield_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "CallistoShield", "Dirp");
	HudIcon = TEXT("Shield");
	PerfectBlockWindow = 0.22f;
	PerfectBlockCounterPosture = 35.0f;
}

UAbilityCallistoDodge_AF::UAbilityCallistoDodge_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "CallistoDodge", "Shield Pivot");
	DodgeStyle = EDodgeStyle_AF::Spin;
}

bool UAbilityCallistoDodge_AF::CheckCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, FGameplayTagContainer* OptionalRelevantTags) const
{
	const UAbilitySystemComponent* AbilitySystem = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	return (AbilitySystem && AbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateShieldPivot)) || Super::CheckCooldown(Handle, ActorInfo, OptionalRelevantTags);
}

void UAbilityCallistoDodge_AF::ApplyCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const
{
	const UAbilitySystemComponent* AbilitySystem = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	if (!AbilitySystem || !AbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateShieldPivot))
	{
		Super::ApplyCooldown(Handle, ActorInfo, ActivationInfo);
	}
}

UAbilityCallistoCommand_AF::UAbilityCallistoCommand_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "CallistoCommand", "Command");
	ActivationPolicy = EAbilityActivationPolicy_AF::OnSpawn;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	// A passive keeps listening whatever the hero's state is.
	ActivationBlockedTags.Reset();
}

void UAbilityCallistoCommand_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	for (const FGameplayTag& Event : { GameplayTags_AF::EventBlockedHit.GetTag(), GameplayTags_AF::EventPerfectBlock.GetTag() })
	{
		UAbilityTask_WaitGameplayEvent* BlockTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, Event, nullptr, false, true);
		BlockTask->EventReceived.AddDynamic(this, &UAbilityCallistoCommand_AF::OnBlocked);
		BlockTask->ReadyForActivation();
	}
}

void UAbilityCallistoCommand_AF::OnBlocked(FGameplayEventData Payload)
{
	if (UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem())
	{
		AbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateShieldPivot), PivotSeconds, true);
	}
}
