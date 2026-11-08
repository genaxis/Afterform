#include "Heroes/Gark/GarkCharacter_AF.h"

#include "Heroes/HeroDodges_AF.h"
#include "AbilitySystem/Abilities/AbilityMovement_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Heroes/Gark/GarkAbilities_AF.h"
#include "Heroes/Gark/GarkSkills_AF.h"

AGarkCharacter_AF::AGarkCharacter_AF()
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
	auto AddDefault = [this](TSubclassOf<UGameplayAbility_AF> AbilityClass, const FGameplayTag& InputTag)
	{
		FAbilitySetAbility_AF Entry;
		Entry.Ability = AbilityClass;
		Entry.InputTag = InputTag;
		DefaultAbilities.Add(Entry);
	};
	AddDefault(UAbilityJump_AF::StaticClass(), GameplayTags_AF::InputTagJump);
	AddDefault(UAbilityMantle_AF::StaticClass(), GameplayTags_AF::InputTagJump);
	AddDefault(UAbilityGarkDodge_AF::StaticClass(), GameplayTags_AF::InputTagAbilityOne);
	AddDefault(UAbilityGarkTrionCombo_AF::StaticClass(), GameplayTags_AF::InputTagAttackPrimary);
	AddDefault(UAbilityGarkHeavyBlow_AF::StaticClass(), GameplayTags_AF::InputTagAttackHeavy);
	AddDefault(UAbilityGarkGuard_AF::StaticClass(), GameplayTags_AF::InputTagAttackSecondary);
	AddDefault(UAbilityGarkSentence_AF::StaticClass(), FGameplayTag());
	// Active abilities (Q, X, C) and the Awakening (Z): prototype kit of GDD 18.5.
	AddDefault(UAbilityGarkStep_AF::StaticClass(), GameplayTags_AF::InputTagAbilityTwo);
	AddDefault(UAbilityGarkMask_AF::StaticClass(), GameplayTags_AF::InputTagAbilityThree);
	AddDefault(UAbilityGarkVerdict_AF::StaticClass(), GameplayTags_AF::InputTagSpecial);
	AddDefault(UAbilityGarkLastSentence_AF::StaticClass(), GameplayTags_AF::InputTagUltimate);
}

TArray<FString> AGarkCharacter_AF::GetControlsHint() const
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

float AGarkCharacter_AF::GetExecutionThreshold(const ACharacterBase_AF* Target) const
{
	return GarkRules_AF::ExecutionThreshold(this, Target);
}
