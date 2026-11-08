#include "Heroes/Hans/HansAbilities_AF.h"

#include "Characters/CharacterBase_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Core/ReturnTree_AF.h"

UAbilityHansNeskCombo_AF::UAbilityHansNeskCombo_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "HansNeskCombo", "Nesk");

	Steps.Reset();

	FMeleeStep_AF First;
	First.Hit.Damage = 14.0f;
	First.Hit.PostureDamage = 9.0f;
	First.Hit.DamageType = GameplayTags_AF::DamageTypeWeapon;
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

	FMeleeStep_AF Second = First;
	Second.Hit.Damage = 16.0f;
	Second.Hit.PostureDamage = 11.0f;
	Second.SwingArc = -120.0f;
	Steps.Add(Second);

	FMeleeStep_AF Third = First;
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

FMeleeStep_AF UAbilityHansNeskCombo_AF::GetEffectiveStep(int32 StepIndex) const
{
	FMeleeStep_AF Step = Super::GetEffectiveStep(StepIndex);

	// RT_HANS_A01 "Nesk Returned": the third strike becomes a wide cleave.
	if (StepIndex == Steps.Num() - 1 && OwnerHasTag(GameplayTags_AF::ReturnTreeHansA01))
	{
		Step.Radius = WideCleaveRadius;
		Step.Range = FMath::Max(Step.Range, WideCleaveRadius * 1.15f);
		Step.MaxTargets = WideCleaveMaxTargets;
		Step.SwingArc = 220.0f;
		Step.HitArc = 220.0f;
	}
	return Step;
}

UAbilityHansHeavyStrike_AF::UAbilityHansHeavyStrike_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "HansHeavyStrike", "Heavy Strike");
	Strike.Hit.Damage = 32.0f;
	Strike.Hit.PostureDamage = 45.0f;
	Strike.WindupTime = 0.55f;
	Strike.RecoveryTime = 0.6f;
	EmpowerResourceCost = 30.0f;
}

void UAbilityHansHeavyStrike_AF::OnTargetStruck(AActor* Target)
{
	// RT_HANS_A02 "Weight of the Fallen Blade": three heavy strikes crack the carapace.
	ACharacterBase_AF* Struck = Cast<ACharacterBase_AF>(Target);
	if (Struck && OwnerHasTag(ReturnTree_AF::ReturnTreeHansA02))
	{
		Struck->AddFracture(1);
	}
}

UAbilityHansGuard_AF::UAbilityHansGuard_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "HansGuard", "Guard");
	PerfectBlockWindow = 0.22f;
	PerfectBlockCounterPosture = 40.0f;
}

UAbilityHansResolve_AF::UAbilityHansResolve_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "HansResolve", "Resolve");
	ResourcePerEvent.Add(GameplayTags_AF::EventPerfectBlock, 25.0f);
	ResourcePerEvent.Add(GameplayTags_AF::EventBlockedHit, 8.0f);
	ResourcePerEvent.Add(GameplayTags_AF::EventDamageTaken, 4.0f);
	ResourcePerEvent.Add(GameplayTags_AF::EventHitConfirmed, 2.0f);
}

float UAbilityHansResolve_AF::GetEventGain(const FGameplayTag& Event, float Base) const
{
	return Event == GameplayTags_AF::EventPerfectBlock && OwnerHasTag(ReturnTree_AF::ReturnTreeHansE01) ? Base + ImpactCharge : Base;
}
