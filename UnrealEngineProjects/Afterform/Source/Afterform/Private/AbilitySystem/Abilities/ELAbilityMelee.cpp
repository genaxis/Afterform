#include "AbilitySystem/Abilities/ELAbilityMelee.h"

#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Abilities/Tasks/AbilityTask_WaitInputPress.h"
#include "AbilitySystem/Attributes/ELResourceSet.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "Characters/ELCharacterBase.h"
#include "Core/ELGameplayTags.h"

namespace ELMeleeHelpers
{
	/** Plays the swing locally for the controlling player and asks the server to show it to everybody else. */
	static void PlaySwing(const UGameplayAbility& Ability, AELCharacterBase* Character, float Duration, float Arc, bool bHeavy)
	{
		if (!Character)
		{
			return;
		}

		if (Character->IsLocallyControlled())
		{
			Character->PlayWeaponSwing(Duration, Arc, bHeavy);
		}

		const FGameplayAbilityActorInfo* ActorInfo = Ability.GetCurrentActorInfo();
		if (ActorInfo && ActorInfo->IsNetAuthority())
		{
			Character->MulticastPlayWeaponSwing(Duration, Arc, bHeavy);
		}
	}
}

// ------------------------------------------------------------------------------------------------
// Melee combo
// ------------------------------------------------------------------------------------------------

UELAbilityMeleeCombo::UELAbilityMeleeCombo()
{
	DisplayName = NSLOCTEXT("Afterform", "AbilityMeleeCombo", "Attack");
	HudIcon = TEXT("SwordLight");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilityAttackLight));
	ActivationOwnedTags.AddTag(ELGameplayTags::StateAttacking);
	ActivationBlockedTags.AddTag(ELGameplayTags::StateBlocking);
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDodging);

	FELMeleeStep DefaultStep;
	DefaultStep.Hit.Damage = 12.0f;
	DefaultStep.Hit.PostureDamage = 8.0f;
	DefaultStep.Hit.DamageType = ELGameplayTags::DamageTypeWeapon;
	Steps.Add(DefaultStep);
}

void UELAbilityMeleeCombo::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (Steps.IsEmpty() || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	CurrentStep = 0;
	StartStep();
}

void UELAbilityMeleeCombo::StartStep()
{
	bNextStepQueued = false;
	const FELMeleeStep Step = GetEffectiveStep(CurrentStep);

	AELCharacterBase* Character = GetELCharacter();
	if (Character)
	{
		// Attack where the player aims (GDD 4.2: the attack direction is always readable), then lean onto the enemy
		// closest to that line if there is one near (soft targeting: a swing should not miss by a hair).
		Character->FaceActionDirection();
		TurnTowardBestTarget(Step.Range * 1.4f, 50.0f);
	}
	ELMeleeHelpers::PlaySwing(*this, Character, Step.WindupTime + 0.12f, Step.SwingArc, false);

	// Listen for the next press during this whole strike (works on the server through replicated input events).
	UAbilityTask_WaitInputPress* InputTask = UAbilityTask_WaitInputPress::WaitInputPress(this, false);
	InputTask->OnPress.AddDynamic(this, &UELAbilityMeleeCombo::OnComboInputPressed);
	InputTask->ReadyForActivation();

	UAbilityTask_WaitDelay* ImpactTask = UAbilityTask_WaitDelay::WaitDelay(this, Step.WindupTime);
	ImpactTask->OnFinish.AddDynamic(this, &UELAbilityMeleeCombo::OnStepImpact);
	ImpactTask->ReadyForActivation();
}

void UELAbilityMeleeCombo::OnStepImpact()
{
	SweepSlice = 0;
	StrikeHitActors.Reset();
	OnStrikeImpact(GetEffectiveStep(CurrentStep));
	HitSweepSlice();
	OnSweepSlice();
}

void UELAbilityMeleeCombo::OnSweepSlice()
{
	const FELMeleeStep Step = GetEffectiveStep(CurrentStep);
	// A sweeping strike checks three slices, ActiveTime / 2 apart; an instant one is a single slice.
	if (Step.ActiveTime > 0.0f && SweepSlice < 2)
	{
		UAbilityTask_WaitDelay* SliceTask = UAbilityTask_WaitDelay::WaitDelay(this, Step.ActiveTime * 0.5f);
		SliceTask->OnFinish.AddDynamic(this, &UELAbilityMeleeCombo::OnSweepSliceTimer);
		SliceTask->ReadyForActivation();
		return;
	}
	UAbilityTask_WaitDelay* RecoveryTask = UAbilityTask_WaitDelay::WaitDelay(this, FMath::Max(Step.RecoveryTime - Step.ActiveTime, 0.05f));
	RecoveryTask->OnFinish.AddDynamic(this, &UELAbilityMeleeCombo::OnStepRecovered);
	RecoveryTask->ReadyForActivation();
}

void UELAbilityMeleeCombo::OnSweepSliceTimer()
{
	++SweepSlice;
	HitSweepSlice();
	OnSweepSlice();
}

void UELAbilityMeleeCombo::HitSweepSlice()
{
	if (!CurrentActorInfo || !CurrentActorInfo->IsNetAuthority())
	{
		return;
	}
	const FELMeleeStep Step = GetEffectiveStep(CurrentStep);
	// The swing goes from one side of the sector to the other (the side follows the sign of the cosmetic swing).
	const bool bSweep = Step.ActiveTime > 0.0f;
	const float SliceArc = bSweep ? Step.HitArc / 3.0f : Step.HitArc;
	const float Direction = Step.SwingArc >= 0.0f ? 1.0f : -1.0f;
	const float CenterYaw = bSweep ? Direction * (Step.HitArc / 3.0f) * (1 - SweepSlice) : 0.0f;
	const int32 Left = Step.MaxTargets - StrikeHitActors.Num();
	TArray<AActor*> Exclude;
	for (AActor* Hit : StrikeHitActors)
	{
		Exclude.Add(Hit);
	}
	for (AActor* Target : FindTargetsInArc(Step.Range, SliceArc, CenterYaw, Step.HeightReach, Left, Exclude))
	{
		StrikeHitActors.Add(Target);
		ApplyHitToTarget(Target, Step.Hit);
	}
}

void UELAbilityMeleeCombo::OnStepRecovered()
{
	if (bNextStepQueued && Steps.IsValidIndex(CurrentStep + 1))
	{
		++CurrentStep;
		StartStep();
		return;
	}

	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UELAbilityMeleeCombo::OnComboInputPressed(float TimeWaited)
{
	bNextStepQueued = true;
}

FELMeleeStep UELAbilityMeleeCombo::GetEffectiveStep(int32 StepIndex) const
{
	return Steps.IsValidIndex(StepIndex) ? Steps[StepIndex] : FELMeleeStep();
}

// ------------------------------------------------------------------------------------------------
// Heavy attack
// ------------------------------------------------------------------------------------------------

UELAbilityHeavyAttack::UELAbilityHeavyAttack()
{
	DisplayName = NSLOCTEXT("Afterform", "AbilityHeavyAttack", "Heavy Attack");
	HudIcon = TEXT("SwordHeavy");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilityAttackHeavy));
	ActivationOwnedTags.AddTag(ELGameplayTags::StateAttacking);
	ActivationBlockedTags.AddTag(ELGameplayTags::StateBlocking);
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDodging);

	// Holding the attack button turns the running light strike into the heavy one.
	CancelAbilitiesWithTag.AddTag(ELGameplayTags::AbilityAttackLight);

	Strike.Hit.Damage = 30.0f;
	Strike.Hit.PostureDamage = 40.0f;
	Strike.Hit.DamageType = ELGameplayTags::DamageTypeHeavy;
	// A blow from above: a narrow, long sector, all at once.
	Strike.Range = 740.0f;
	Strike.Radius = 390.0f;
	Strike.HitArc = 80.0f;
	Strike.ActiveTime = 0.0f;
	Strike.MaxTargets = 2;
	Strike.WindupTime = 0.5f;
	Strike.RecoveryTime = 0.55f;

	CooldownDuration = 0.3f;
	CooldownTag = ELGameplayTags::CooldownHeavy;
}

void UELAbilityHeavyAttack::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	AELCharacterBase* Character = GetELCharacter();
	if (Character)
	{
		Character->FaceActionDirection();
		TurnTowardBestTarget(Strike.Range * 1.3f, 40.0f);
	}
	ELMeleeHelpers::PlaySwing(*this, Character, Strike.WindupTime + 0.15f, 0.0f, true);

	UAbilityTask_WaitDelay* ImpactTask = UAbilityTask_WaitDelay::WaitDelay(this, Strike.WindupTime);
	ImpactTask->OnFinish.AddDynamic(this, &UELAbilityHeavyAttack::OnImpact);
	ImpactTask->ReadyForActivation();
}

void UELAbilityHeavyAttack::OnImpact()
{
	OnStrikeImpact(Strike);
	if (CurrentActorInfo && CurrentActorInfo->IsNetAuthority())
	{
		FELHitParameters Hit = Strike.Hit;

		// The personal resource is decided on the server, so the empowerment is decided here too.
		UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem();
		bool bFound = false;
		const float CurrentResource = AbilitySystem ? AbilitySystem->GetGameplayAttributeValue(UELResourceSet::GetResourceAttribute(), bFound) : 0.0f;
		const TArray<AActor*> Targets = FindTargetsInArc(Strike.Range, Strike.HitArc, 0.0f, Strike.HeightReach, Strike.MaxTargets);
		if (bFound && EmpowerResourceCost > 0.0f && CurrentResource >= EmpowerResourceCost && Targets.Num() > 0)
		{
			AbilitySystem->ChangeResource(-EmpowerResourceCost);
			Hit.Damage *= EmpowerDamageMultiplier;
			Hit.PostureDamage *= EmpowerPostureMultiplier;
		}

		for (AActor* Target : Targets)
		{
			if (ApplyHitToTarget(Target, Hit))
			{
				OnTargetStruck(Target);
			}
		}
	}

	UAbilityTask_WaitDelay* RecoveryTask = UAbilityTask_WaitDelay::WaitDelay(this, Strike.RecoveryTime);
	RecoveryTask->OnFinish.AddDynamic(this, &UELAbilityHeavyAttack::OnRecovered);
	RecoveryTask->ReadyForActivation();
}

void UELAbilityHeavyAttack::OnRecovered()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}
