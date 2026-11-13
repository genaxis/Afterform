#include "Heroes/Lancer/LancerCharacter_AF.h"

#include "Heroes/HeroDodges_AF.h"
#include "AbilitySystem/Abilities/AbilityMovement_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Heroes/Lancer/LancerAbilities_AF.h"
#include "Heroes/Lancer/LancerSkills_AF.h"

ALancerCharacter_AF::ALancerCharacter_AF()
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
	auto AddDefault = [this](TSubclassOf<UGameplayAbility_AF> AbilityClass, const FGameplayTag& InputTag)
	{
		FAbilitySetAbility_AF Entry;
		Entry.Ability = AbilityClass;
		Entry.InputTag = InputTag;
		DefaultAbilities.Add(Entry);
	};
	AddDefault(UAbilityJump_AF::StaticClass(), GameplayTags_AF::InputTagJump);
	AddDefault(UAbilityMantle_AF::StaticClass(), GameplayTags_AF::InputTagJump);
	AddDefault(UAbilityLancerDodge_AF::StaticClass(), GameplayTags_AF::InputTagAbilityOne);
	AddDefault(UAbilityLancerThrusts_AF::StaticClass(), GameplayTags_AF::InputTagAttackPrimary);
	AddDefault(UAbilityLancerPierce_AF::StaticClass(), GameplayTags_AF::InputTagAttackHeavy);
	AddDefault(UAbilityLancerBrace_AF::StaticClass(), GameplayTags_AF::InputTagAttackSecondary);
	AddDefault(UAbilityLancerImpulse_AF::StaticClass(), FGameplayTag());
	// Active abilities (Q, X, C) and the Awakening (Z): prototype kit of GDD 18.8.
	AddDefault(UAbilityLancerLunge_AF::StaticClass(), GameplayTags_AF::InputTagAbilityTwo);
	AddDefault(UAbilityLancerHoldLine_AF::StaticClass(), GameplayTags_AF::InputTagAbilityThree);
	AddDefault(UAbilityLancerThrow_AF::StaticClass(), GameplayTags_AF::InputTagSpecial);
	AddDefault(UAbilityLancerSkyPierce_AF::StaticClass(), GameplayTags_AF::InputTagUltimate);
}

TArray<FString> ALancerCharacter_AF::GetControlsHint() const
{
	return {
		FString(TEXT("WASD|")) + NSLOCTEXT("AfterformControls", "MoveJog", "Move (jog)").ToString(),
		FString(TEXT("Shift|")) + NSLOCTEXT("AfterformControls", "HoldToRun", "Hold to run").ToString(),
		FString(TEXT("N|")) + NSLOCTEXT("AfterformControls", "WalkOnOff", "Walk on / off").ToString(),
		FString(TEXT("Space|")) + NSLOCTEXT("AfterformControls", "JumpClimbABoxOrFence", "Jump, climb a box or fence").ToString(),
		FString(TEXT("LMB|")) + NSLOCTEXT("AfterformControls", "RaitoThrustsStrikeWithTheTipForImpulse", "Raito thrusts, strike with the tip for Impulse").ToString(),
		FString(TEXT("Hold LMB|")) + NSLOCTEXT("AfterformControls", "PiercingThrust", "Piercing Thrust").ToString(),
		FString(TEXT("RMB|")) + NSLOCTEXT("AfterformControls", "Brace", "Brace").ToString(),
		FString(TEXT("E|")) + NSLOCTEXT("AfterformControls", "Dodge", "Dodge").ToString(),
		FString(TEXT("Q|")) + NSLOCTEXT("AfterformControls", "ThrustThroughAshRush12MAlongTheSpear", "Thrust Through Ash: rush 12 m along the spear").ToString(),
		FString(TEXT("X|")) + NSLOCTEXT("AfterformControls", "HoldTheLineABarrierLine20Impulse", "Hold the Line: a barrier line (20 Impulse)").ToString(),
		FString(TEXT("C|")) + NSLOCTEXT("AfterformControls", "ThrownRaitoPierceFollowTheSpear30Impulse", "Thrown Raito: pierce, follow the spear (30 Impulse)").ToString(),
		FString(TEXT("Z|")) + NSLOCTEXT("AfterformControls", "AwakeningSkywardPierce", "Awakening: Skyward Pierce").ToString(),
		FString(TEXT("MMB|")) + NSLOCTEXT("AfterformControls", "PingAPlaceOrAnEnemy", "Ping a place or an enemy").ToString(),
		FString(TEXT("F|")) + NSLOCTEXT("AfterformControls", "InteractRestoreAllySwitchHero", "Interact, restore ally, switch hero").ToString(),
	};
}
