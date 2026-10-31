#include "Heroes/Frida/ELFridaCharacter.h"

#include "AbilitySystem/Abilities/ELAbilityMovement.h"
#include "Core/ELGameplayTags.h"
#include "Heroes/Frida/ELFridaAbilities.h"
#include "Heroes/Frida/ELFridaSkills.h"

AELFridaCharacter::AELFridaCharacter()
{
	BodyColor = FLinearColor(0.82f, 0.8f, 0.74f);
	DefaultHeroName = NSLOCTEXT("Afterform", "FridaName", "Frida");
	DefaultResourceName = NSLOCTEXT("Afterform", "FridaResource", "Grace");
	DefaultResourceColor = FLinearColor(0.95f, 0.85f, 0.55f);

	// Frida's starting values: frail, one charge of Grace ready.
	DefaultAttributes.MaxHealth = 95.0f;
	DefaultAttributes.MaxPosture = 80.0f;
	DefaultAttributes.MaxResource = 5.0f;
	DefaultAttributes.StartResource = 1.0f;
	DefaultAttributes.BlockReduction = 0.5f;
	DefaultAttributes.MoveSpeed = 1740.0f;

	// Replace Hans's kit inherited from the parent with Frida's.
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
	AddDefault(UELAbilityFridaDodge::StaticClass(), ELGameplayTags::InputTagAbilityOne);
	AddDefault(UELAbilityFridaOriss::StaticClass(), ELGameplayTags::InputTagAttackPrimary);
	AddDefault(UELAbilityFridaMark::StaticClass(), ELGameplayTags::InputTagAttackHeavy);
	AddDefault(UELAbilityFridaGuard::StaticClass(), ELGameplayTags::InputTagAttackSecondary);
	AddDefault(UELAbilityFridaGrace::StaticClass(), FGameplayTag());
	// Active abilities (Q, X), the special action (C) and the Awakening (Z): prototype kit of GDD 18.7.
	AddDefault(UELAbilityFridaToll::StaticClass(), ELGameplayTags::InputTagAbilityTwo);
	AddDefault(UELAbilityFridaVeil::StaticClass(), ELGameplayTags::InputTagAbilityThree);
	AddDefault(UELAbilityFridaFilter::StaticClass(), ELGameplayTags::InputTagSpecial);
	AddDefault(UELAbilityFridaLastBell::StaticClass(), ELGameplayTags::InputTagUltimate);
}

TArray<FString> AELFridaCharacter::GetControlsHint() const
{
	return {
		TEXT("WASD|Move (jog)"),
		TEXT("Shift|Hold to run"),
		TEXT("N|Walk on / off"),
		TEXT("Space|Jump, climb a box or fence"),
		TEXT("LMB|Oriss: the third swing sends a wave of light"),
		TEXT("Hold LMB|Ashen Mark: strikers gain a shield"),
		TEXT("RMB|Vela: guard, effects build up slower"),
		TEXT("E|Dodge (leaves a trail of light)"),
		TEXT("Q|Ashen Toll: lowers effects on everyone"),
		TEXT("X|Prayer Veil: a shield on an ally (1 Grace)"),
		TEXT("C|Living Filter: take the effects in (2 Grace)"),
		TEXT("Z|Awakening: Sanctuary of the Last Bell"),
		TEXT("MMB|Ping a place or an enemy"),
		TEXT("F|Interact, restore ally, switch hero"),
	};
}
