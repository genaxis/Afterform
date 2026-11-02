#include "Heroes/Hans/ELHansAbilities.h"

#include "Characters/ELCharacterBase.h"
#include "Core/ELGameplayTags.h"
#include "Core/ELReturnTree.h"

UELAbilityHansNeskCombo::UELAbilityHansNeskCombo()
{
	DisplayName = NSLOCTEXT("Afterform", "HansNeskCombo", "Nesk");

	Steps.Reset();

	FELMeleeStep First;
	First.Hit.Damage = 14.0f;
	First.Hit.PostureDamage = 9.0f;
	First.Hit.DamageType = ELGameplayTags::DamageTypeWeapon;
	// Nesk sweeps a wide sector 6.6 m deep (the same reach as the old round area), right to left, then back.
	First.Range = 660.0f;
	First.Radius = 345.0f;
	First.HitArc = 140.0f;
	First.ActiveTime = 0.08f;
	First.MaxTargets = 2;
	First.WindupTime = 0.2f;
	First.RecoveryTime = 0.3f;
	First.SwingArc = 120.0f;
	Steps.Add(First);

	FELMeleeStep Second = First;
	Second.Hit.Damage = 16.0f;
	Second.Hit.PostureDamage = 11.0f;
	Second.SwingArc = -120.0f;
	Steps.Add(Second);

	FELMeleeStep Third = First;
	Third.Hit.Damage = 24.0f;
	Third.Hit.PostureDamage = 20.0f;
	Third.MaxTargets = 1;
	Third.WindupTime = 0.32f;
	Third.RecoveryTime = 0.5f;
	Third.SwingArc = 170.0f;
	Third.HitArc = 170.0f;
	Third.ActiveTime = 0.1f;
	Steps.Add(Third);
}

FELMeleeStep UELAbilityHansNeskCombo::GetEffectiveStep(int32 StepIndex) const
{
	FELMeleeStep Step = Super::GetEffectiveStep(StepIndex);

	// RT_HANS_A01 "Nesk Returned": the third strike becomes a wide cleave.
	if (StepIndex == Steps.Num() - 1 && OwnerHasTag(ELGameplayTags::ReturnTreeHansA01))
	{
		Step.Radius = WideCleaveRadius;
		Step.Range = FMath::Max(Step.Range, WideCleaveRadius * 1.15f);
		Step.MaxTargets = WideCleaveMaxTargets;
		Step.SwingArc = 220.0f;
		Step.HitArc = 220.0f;
	}
	return Step;
}

UELAbilityHansHeavyStrike::UELAbilityHansHeavyStrike()
{
	DisplayName = NSLOCTEXT("Afterform", "HansHeavyStrike", "Heavy Strike");
	Strike.Hit.Damage = 32.0f;
	Strike.Hit.PostureDamage = 45.0f;
	Strike.WindupTime = 0.55f;
	Strike.RecoveryTime = 0.6f;
	EmpowerResourceCost = 30.0f;
}

void UELAbilityHansHeavyStrike::OnTargetStruck(AActor* Target)
{
	// RT_HANS_A02 "Weight of the Fallen Blade": three heavy strikes crack the carapace.
	AELCharacterBase* Struck = Cast<AELCharacterBase>(Target);
	if (Struck && OwnerHasTag(ELReturnTree::ReturnTreeHansA02))
	{
		Struck->AddFracture(1);
	}
}

UELAbilityHansGuard::UELAbilityHansGuard()
{
	DisplayName = NSLOCTEXT("Afterform", "HansGuard", "Guard");
	PerfectBlockWindow = 0.22f;
	PerfectBlockCounterPosture = 40.0f;
}

UELAbilityHansResolve::UELAbilityHansResolve()
{
	DisplayName = NSLOCTEXT("Afterform", "HansResolve", "Resolve");
	ResourcePerEvent.Add(ELGameplayTags::EventPerfectBlock, 25.0f);
	ResourcePerEvent.Add(ELGameplayTags::EventBlockedHit, 8.0f);
	ResourcePerEvent.Add(ELGameplayTags::EventDamageTaken, 4.0f);
	ResourcePerEvent.Add(ELGameplayTags::EventHitConfirmed, 2.0f);
}

float UELAbilityHansResolve::GetEventGain(const FGameplayTag& Event, float Base) const
{
	return Event == ELGameplayTags::EventPerfectBlock && OwnerHasTag(ELReturnTree::ReturnTreeHansE01) ? Base + ImpactCharge : Base;
}
