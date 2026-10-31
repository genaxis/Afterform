#include "Heroes/Spite/ELSpiteCharacter.h"

#include "AbilitySystem/Abilities/ELAbilityMovement.h"
#include "Core/ELGameplayTags.h"
#include "Heroes/Spite/ELSpiteAbilities.h"
#include "Heroes/Spite/ELSpiteSkills.h"

AELSpiteCharacter::AELSpiteCharacter()
{
	BodyColor = FLinearColor(0.42f, 0.2f, 0.4f);
	DefaultHeroName = NSLOCTEXT("Afterform", "SpiteName", "Spite");
	DefaultResourceName = NSLOCTEXT("Afterform", "SpiteResource", "Trick");
	DefaultResourceColor = FLinearColor(0.8f, 0.45f, 1.0f);

	// Spite's starting values: light and quick, no guard; his tricks keep enemies off him.
	DefaultAttributes.MaxHealth = 90.0f;
	DefaultAttributes.MaxPosture = 70.0f;
	DefaultAttributes.MaxResource = 5.0f;
	DefaultAttributes.StartResource = 0.0f;
	DefaultAttributes.BlockReduction = 0.0f;
	DefaultAttributes.MoveSpeed = 1920.0f;

	// Replace Hans's kit inherited from the parent with Spite's.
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
	AddDefault(UELAbilitySpiteDodge::StaticClass(), ELGameplayTags::InputTagAbilityOne);
	AddDefault(UELAbilitySpiteMoka::StaticClass(), ELGameplayTags::InputTagAttackPrimary);
	AddDefault(UELAbilitySpiteKumo::StaticClass(), ELGameplayTags::InputTagAttackHeavy);
	AddDefault(UELAbilitySpiteAim::StaticClass(), ELGameplayTags::InputTagAttackSecondary);
	AddDefault(UELAbilitySpiteTrick::StaticClass(), FGameplayTag());
	// Active abilities (Q, X), the special action (C) and the Awakening (Z): prototype kit of GDD 18.10.
	AddDefault(UELAbilitySpiteSpring::StaticClass(), ELGameplayTags::InputTagAbilityTwo);
	AddDefault(UELAbilitySpiteGift::StaticClass(), ELGameplayTags::InputTagAbilityThree);
	AddDefault(UELAbilitySpiteTargetError::StaticClass(), ELGameplayTags::InputTagSpecial);
	AddDefault(UELAbilitySpiteFinalJoke::StaticClass(), ELGameplayTags::InputTagUltimate);
}

TArray<FString> AELSpiteCharacter::GetControlsHint() const
{
	return {
		TEXT("WASD|Move (jog)"),
		TEXT("Shift|Hold to run"),
		TEXT("N|Walk on / off"),
		TEXT("Space|Jump, climb a box or fence"),
		TEXT("LMB|Moka: throws, every third is a trick"),
		TEXT("Hold LMB|Kumo: grenade, spends all Trick"),
		TEXT("RMB|Aim a throw"),
		TEXT("E|Dodge, leaves a false silhouette"),
		TEXT("Q|Jack-in-the-Box: spring away, leave a trap"),
		TEXT("X|Wrong Gift: a doll that draws enemies"),
		TEXT("C|Target Error: enemies attack the marked one"),
		TEXT("Z|Awakening: Final Joke"),
		TEXT("MMB|Ping a place or an enemy"),
		TEXT("F|Interact, restore ally, switch hero"),
	};
}
