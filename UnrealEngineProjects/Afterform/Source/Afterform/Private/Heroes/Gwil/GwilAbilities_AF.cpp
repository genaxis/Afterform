#include "Heroes/Gwil/GwilAbilities_AF.h"

#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Core/ReturnTree_AF.h"

UAbilityGwilQuickShot_AF::UAbilityGwilQuickShot_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "GwilQuickShot", "Kasken");
	Shot.Hit.Damage = 9.0f;
	Shot.Hit.PostureDamage = 5.0f;
	Shot.Speed = 15600.0f;
	Shot.Radius = 24.0f;
	Shot.Range = 18000.0f;
	Shot.VisualLength = 240.0f;
	RecoveryTime = 0.28f;
}

UAbilityGwilChargedShot_AF::UAbilityGwilChargedShot_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "GwilChargedShot", "Drawn Shot");
	MinShot.Hit.Damage = 14.0f;
	MinShot.Hit.PostureDamage = 10.0f;
	FullHit.Damage = 32.0f;
	FullHit.PostureDamage = 30.0f;
	FullDrawTime = 0.8f;
	FocusedResourceCost = 25.0f;
	FocusedMaxTargets = 3;
}

float UAbilityGwilChargedShot_AF::GetWeakPointResourceBonus(float ChargeFraction) const
{
	// RT_GWIL_A01 "Kasken Returned".
	return ChargeFraction >= 1.0f && OwnerHasTag(GameplayTags_AF::ReturnTreeGwilA01) ? KaskenReturnedFocus : 0.0f;
}

float UAbilityGwilChargedShot_AF::GetEffectiveDrawTime() const
{
	return Super::GetEffectiveDrawTime() * (OwnerHasTag(ReturnTree_AF::StateTidalStep) ? TidalDrawShare : 1.0f);
}

UAbilityGwilAim_AF::UAbilityGwilAim_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "GwilAim", "Scout's Aim");
	MarkAimTime = 0.4f;
	MarkDuration = 8.0f;
	MarkRange = 13500.0f;
}

UAbilityGwilKick_AF::UAbilityGwilKick_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "GwilKick", "Kick");
	HudIcon = TEXT("Kick");

	Steps.Reset();
	FMeleeStep_AF Kick;
	Kick.Hit.Damage = 6.0f;
	Kick.Hit.PostureDamage = 18.0f;
	Kick.Hit.DamageType = GameplayTags_AF::DamageTypeWeapon;
	// A short, narrow kick straight ahead, all at once.
	Kick.Range = 560.0f;
	Kick.Radius = 300.0f;
	Kick.HitArc = 100.0f;
	Kick.ActiveTime = 0.0f;
	Kick.MaxTargets = 2;
	Kick.WindupTime = 0.12f;
	Kick.RecoveryTime = 0.35f;
	Kick.SwingArc = 60.0f;
	Steps.Add(Kick);

	CooldownDuration = 1.2f;
	CooldownTag = GameplayTags_AF::CooldownMelee;
}

UAbilityGwilDodge_AF::UAbilityGwilDodge_AF()
{
	// Backflip: up and back, away from where Gwil looks (2026-11-02).
	DodgeStyle = EDodgeStyle_AF::Flip;
	DodgeDistance = 1800.0f;
	DodgeDuration = 0.42f;
	DodgeHeight = 420.0f;
	DisplayName = NSLOCTEXT("Afterform", "GwilDodge", "Backflip");
	HudIcon = TEXT("Roll");
	CooldownDuration = 3.5f;
}

void UAbilityGwilDodge_AF::OnDodgeDone()
{
	UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem();
	if (AbilitySystem && CurrentActorInfo && CurrentActorInfo->IsNetAuthority() && OwnerHasTag(ReturnTree_AF::ReturnTreeGwilM01))
	{
		AbilitySystem->ApplyTimedTags(FGameplayTagContainer(ReturnTree_AF::StateTidalStep), TidalStepSeconds, true);
	}
}

UAbilityGwilFocus_AF::UAbilityGwilFocus_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "GwilFocus", "Focus");
	ResourcePerEvent.Add(GameplayTags_AF::EventWeakPointHit, 12.0f);
	ResourcePerEvent.Add(GameplayTags_AF::EventTargetMarked, 5.0f);
	ResourcePerEvent.Add(GameplayTags_AF::EventHitConfirmed, 1.0f);
}

float UAbilityGwilFocus_AF::GetEventGain(const FGameplayTag& Event, float Base) const
{
	return Event == GameplayTags_AF::EventWeakPointHit && OwnerHasTag(ReturnTree_AF::ReturnTreeGwilE01) ? FMath::Max(Base, SilentFocusCharge) : Base;
}
