#include "Heroes/Lancer/ELLancerCharacter.h"

#include "AbilitySystem/Abilities/ELAbilityMovement.h"
#include "Core/ELGameplayTags.h"
#include "Heroes/Lancer/ELLancerAbilities.h"
#include "Heroes/Lancer/ELLancerSkills.h"

AELLancerCharacter::AELLancerCharacter()
{
	BodyColor = FLinearColor(0.22f, 0.3f, 0.4f);
	DefaultHeroName = NSLOCTEXT("Afterform", "LancerName", "Lancer");
	DefaultResourceName = NSLOCTEXT("Afterform", "LancerResource", "Impulse");
	DefaultResourceColor = FLinearColor(0.45f, 0.8f, 1.0f);

	// Lancer's starting values: between Hans and Gwil; quick on his feet.
	DefaultAttributes.MaxHealth = 100.0f;
	DefaultAttributes.MaxPosture = 85.0f;
	DefaultAttributes.MaxResource = 100.0f;
	DefaultAttributes.StartResource = 0.0f;
	DefaultAttributes.BlockReduction = 0.5f;
	DefaultAttributes.MoveSpeed = 1800.0f;

	// Replace Hans's kit inherited from the parent with Lancer's.
	DefaultAbilities.Reset();
	auto AddDefault = [this](TSubclassOf<UELGameplayAbility> AbilityClass, const FGameplayTag& InputTag)
	{
		FELAbilitySetAbility Entry;
		Entry.Ability = AbilityClass;
		Entry.InputTag = InputTag;
		DefaultAbilities.Add(Entry);
	};
	AddDefault(UELAbilityJump::StaticClass(), ELGameplayTags::InputTagJump);
	AddDefault(UELAbilityMantle::StaticClass(), ELGameplayTags::InputTagJump);
	AddDefault(UELAbilityDodge::StaticClass(), ELGameplayTags::InputTagAbilityOne);
	AddDefault(UELAbilityLancerThrusts::StaticClass(), ELGameplayTags::InputTagAttackPrimary);
	AddDefault(UELAbilityLancerPierce::StaticClass(), ELGameplayTags::InputTagAttackHeavy);
	AddDefault(UELAbilityLancerBrace::StaticClass(), ELGameplayTags::InputTagAttackSecondary);
	AddDefault(UELAbilityLancerImpulse::StaticClass(), FGameplayTag());
	// Active abilities (Q, X, C) and the Awakening (Z): prototype kit of GDD 18.8.
	AddDefault(UELAbilityLancerLunge::StaticClass(), ELGameplayTags::InputTagAbilityTwo);
	AddDefault(UELAbilityLancerHoldLine::StaticClass(), ELGameplayTags::InputTagAbilityThree);
	AddDefault(UELAbilityLancerThrow::StaticClass(), ELGameplayTags::InputTagSpecial);
	AddDefault(UELAbilityLancerSkyPierce::StaticClass(), ELGameplayTags::InputTagUltimate);
}

TArray<FString> AELLancerCharacter::GetControlsHint() const
{
	return {
		TEXT("WASD|Move (jog)"),
		TEXT("Shift|Hold to run"),
		TEXT("N|Walk on / off"),
		TEXT("Space|Jump, climb a box or fence"),
		TEXT("LMB|Raito thrusts, strike with the tip for Impulse"),
		TEXT("Hold LMB|Piercing Thrust"),
		TEXT("RMB|Brace"),
		TEXT("E|Dodge"),
		TEXT("Q|Thrust Through Ash: rush 12 m along the spear"),
		TEXT("X|Hold the Line: a barrier line (20 Impulse)"),
		TEXT("C|Thrown Raito: pierce, follow the spear (30 Impulse)"),
		TEXT("Z|Awakening: Skyward Pierce"),
		TEXT("MMB|Ping a place or an enemy"),
		TEXT("F|Interact, restore ally, switch hero"),
	};
}
