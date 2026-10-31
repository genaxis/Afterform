#include "Heroes/Gark/ELGarkCharacter.h"

#include "AbilitySystem/Abilities/ELAbilityMovement.h"
#include "Core/ELGameplayTags.h"
#include "Heroes/Gark/ELGarkAbilities.h"
#include "Heroes/Gark/ELGarkSkills.h"

AELGarkCharacter::AELGarkCharacter()
{
	BodyColor = FLinearColor(0.3f, 0.16f, 0.32f);
	DefaultHeroName = NSLOCTEXT("Afterform", "GarkName", "Gark");
	DefaultResourceName = NSLOCTEXT("Afterform", "GarkResource", "Sentence");
	DefaultResourceColor = FLinearColor(0.86f, 0.18f, 0.38f);

	// Gark's starting values: tough and slow, the heaviest blows of the three.
	DefaultAttributes.MaxHealth = 130.0f;
	DefaultAttributes.MaxPosture = 110.0f;
	DefaultAttributes.MaxResource = 100.0f;
	DefaultAttributes.StartResource = 0.0f;
	DefaultAttributes.BlockReduction = 0.6f;
	DefaultAttributes.MoveSpeed = 1560.0f;

	// Replace Hans's kit inherited from the parent with Gark's.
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
	AddDefault(UELAbilityGarkTrionCombo::StaticClass(), ELGameplayTags::InputTagAttackPrimary);
	AddDefault(UELAbilityGarkHeavyBlow::StaticClass(), ELGameplayTags::InputTagAttackHeavy);
	AddDefault(UELAbilityGarkGuard::StaticClass(), ELGameplayTags::InputTagAttackSecondary);
	AddDefault(UELAbilityGarkSentence::StaticClass(), FGameplayTag());
	// Active abilities (Q, X, C) and the Awakening (Z): prototype kit of GDD 18.5.
	AddDefault(UELAbilityGarkStep::StaticClass(), ELGameplayTags::InputTagAbilityTwo);
	AddDefault(UELAbilityGarkMask::StaticClass(), ELGameplayTags::InputTagAbilityThree);
	AddDefault(UELAbilityGarkVerdict::StaticClass(), ELGameplayTags::InputTagSpecial);
	AddDefault(UELAbilityGarkLastSentence::StaticClass(), ELGameplayTags::InputTagUltimate);
}

TArray<FString> AELGarkCharacter::GetControlsHint() const
{
	return {
		TEXT("WASD|Move (jog)"),
		TEXT("Shift|Hold to run"),
		TEXT("N|Walk on / off"),
		TEXT("Space|Jump, climb a box or fence"),
		TEXT("LMB|Trion sweeps, press again to chain"),
		TEXT("Hold LMB|Executioner's Blow"),
		TEXT("RMB|Guard with the haft"),
		TEXT("E|Dodge"),
		TEXT("Q|Executioner's Step: cross to the wounded, execute"),
		TEXT("X|Mask of the Condemned: sentence a foe"),
		TEXT("C|Verdict: all Sentence into a sweep (30+)"),
		TEXT("Z|Awakening: Final Sentence"),
		TEXT("MMB|Ping a place or an enemy"),
		TEXT("F|Interact, restore ally, switch hero"),
	};
}

float AELGarkCharacter::GetExecutionThreshold(const AELCharacterBase* Target) const
{
	return ELGarkRules::ExecutionThreshold(this, Target);
}
