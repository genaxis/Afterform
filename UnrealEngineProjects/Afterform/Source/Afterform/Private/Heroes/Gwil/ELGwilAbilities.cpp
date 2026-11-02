#include "Heroes/Gwil/ELGwilAbilities.h"

#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "Core/ELGameplayTags.h"
#include "Core/ELReturnTree.h"

UELAbilityGwilQuickShot::UELAbilityGwilQuickShot()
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

UELAbilityGwilChargedShot::UELAbilityGwilChargedShot()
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

float UELAbilityGwilChargedShot::GetWeakPointResourceBonus(float ChargeFraction) const
{
	// RT_GWIL_A01 "Kasken Returned".
	return ChargeFraction >= 1.0f && OwnerHasTag(ELGameplayTags::ReturnTreeGwilA01) ? KaskenReturnedFocus : 0.0f;
}

float UELAbilityGwilChargedShot::GetEffectiveDrawTime() const
{
	return Super::GetEffectiveDrawTime() * (OwnerHasTag(ELReturnTree::StateTidalStep) ? TidalDrawShare : 1.0f);
}

UELAbilityGwilAim::UELAbilityGwilAim()
{
	DisplayName = NSLOCTEXT("Afterform", "GwilAim", "Scout's Aim");
	MarkAimTime = 0.4f;
	MarkDuration = 8.0f;
	MarkRange = 13500.0f;
}

UELAbilityGwilKick::UELAbilityGwilKick()
{
	DisplayName = NSLOCTEXT("Afterform", "GwilKick", "Kick");
	HudIcon = TEXT("Kick");

	Steps.Reset();
	FELMeleeStep Kick;
	Kick.Hit.Damage = 6.0f;
	Kick.Hit.PostureDamage = 18.0f;
	Kick.Hit.DamageType = ELGameplayTags::DamageTypeWeapon;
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
	CooldownTag = ELGameplayTags::CooldownMelee;
}

UELAbilityGwilDodge::UELAbilityGwilDodge()
{
	// Backflip: up and back, away from where Gwil looks (2026-11-02).
	DodgeStyle = EELDodgeStyle::Flip;
	DodgeDistance = 1800.0f;
	DodgeDuration = 0.42f;
	DodgeHeight = 420.0f;
	DisplayName = NSLOCTEXT("Afterform", "GwilDodge", "Backflip");
	HudIcon = TEXT("Roll");
	CooldownDuration = 0.7f;
}

void UELAbilityGwilDodge::OnDodgeDone()
{
	UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem();
	if (AbilitySystem && CurrentActorInfo && CurrentActorInfo->IsNetAuthority() && OwnerHasTag(ELReturnTree::ReturnTreeGwilM01))
	{
		AbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELReturnTree::StateTidalStep), TidalStepSeconds, true);
	}
}

UELAbilityGwilFocus::UELAbilityGwilFocus()
{
	DisplayName = NSLOCTEXT("Afterform", "GwilFocus", "Focus");
	ResourcePerEvent.Add(ELGameplayTags::EventWeakPointHit, 12.0f);
	ResourcePerEvent.Add(ELGameplayTags::EventTargetMarked, 5.0f);
	ResourcePerEvent.Add(ELGameplayTags::EventHitConfirmed, 1.0f);
}

float UELAbilityGwilFocus::GetEventGain(const FGameplayTag& Event, float Base) const
{
	return Event == ELGameplayTags::EventWeakPointHit && OwnerHasTag(ELReturnTree::ReturnTreeGwilE01) ? FMath::Max(Base, SilentFocusCharge) : Base;
}
