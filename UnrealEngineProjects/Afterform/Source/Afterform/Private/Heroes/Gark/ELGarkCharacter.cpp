#include "Heroes/Gark/ELGarkCharacter.h"

#include "Heroes/ELHeroDodges.h"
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
	AddDefault(UELAbilityGarkDodge::StaticClass(), ELGameplayTags::InputTagAbilityOne);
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
		FString(TEXT("WASD|")) + NSLOCTEXT("AfterformControls", "MoveJog", "Move (jog)").ToString(),
		FString(TEXT("Shift|")) + NSLOCTEXT("AfterformControls", "HoldToRun", "Hold to run").ToString(),
		FString(TEXT("N|")) + NSLOCTEXT("AfterformControls", "WalkOnOff", "Walk on / off").ToString(),
		FString(TEXT("Space|")) + NSLOCTEXT("AfterformControls", "JumpClimbABoxOrFence", "Jump, climb a box or fence").ToString(),
		FString(TEXT("LMB|")) + NSLOCTEXT("AfterformControls", "TrionSweepsPressAgainToChain", "Trion sweeps, press again to chain").ToString(),
		FString(TEXT("Hold LMB|")) + NSLOCTEXT("AfterformControls", "ExecutionerSBlow", "Executioner's Blow").ToString(),
		FString(TEXT("RMB|")) + NSLOCTEXT("AfterformControls", "GuardWithTheHaft", "Guard with the haft").ToString(),
		FString(TEXT("E|")) + NSLOCTEXT("AfterformControls", "Dodge", "Dodge").ToString(),
		FString(TEXT("Q|")) + NSLOCTEXT("AfterformControls", "ExecutionerSStepCrossToTheWoundedExecute", "Executioner's Step: cross to the wounded, execute").ToString(),
		FString(TEXT("X|")) + NSLOCTEXT("AfterformControls", "MaskOfTheCondemnedSentenceAFoe", "Mask of the Condemned: sentence a foe").ToString(),
		FString(TEXT("C|")) + NSLOCTEXT("AfterformControls", "VerdictAllSentenceIntoASweep30", "Verdict: all Sentence into a sweep (30+)").ToString(),
		FString(TEXT("Z|")) + NSLOCTEXT("AfterformControls", "AwakeningFinalSentence", "Awakening: Final Sentence").ToString(),
		FString(TEXT("MMB|")) + NSLOCTEXT("AfterformControls", "PingAPlaceOrAnEnemy", "Ping a place or an enemy").ToString(),
		FString(TEXT("F|")) + NSLOCTEXT("AfterformControls", "InteractRestoreAllySwitchHero", "Interact, restore ally, switch hero").ToString(),
	};
}

float AELGarkCharacter::GetExecutionThreshold(const AELCharacterBase* Target) const
{
	return ELGarkRules::ExecutionThreshold(this, Target);
}
