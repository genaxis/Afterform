#include "Heroes/Spite/SpiteCharacter_AF.h"

#include "AbilitySystem/Abilities/AbilityMovement_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Heroes/Spite/SpiteAbilities_AF.h"
#include "Heroes/Spite/SpiteSkills_AF.h"

ASpiteCharacter_AF::ASpiteCharacter_AF()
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
	auto AddDefault = [this](TSubclassOf<UGameplayAbility_AF> AbilityClass, const FGameplayTag& InputTag)
	{
		FAbilitySetAbility_AF Entry;
		Entry.Ability = AbilityClass;
		Entry.InputTag = InputTag;
		DefaultAbilities.Add(Entry);
	};
	AddDefault(UAbilityJump_AF::StaticClass(), GameplayTags_AF::InputTagJump);
	AddDefault(UAbilityMantle_AF::StaticClass(), GameplayTags_AF::InputTagJump);
	AddDefault(UAbilitySpiteDodge_AF::StaticClass(), GameplayTags_AF::InputTagAbilityOne);
	AddDefault(UAbilitySpiteMoka_AF::StaticClass(), GameplayTags_AF::InputTagAttackPrimary);
	AddDefault(UAbilitySpiteKumo_AF::StaticClass(), GameplayTags_AF::InputTagAttackHeavy);
	AddDefault(UAbilitySpiteAim_AF::StaticClass(), GameplayTags_AF::InputTagAttackSecondary);
	AddDefault(UAbilitySpiteTrick_AF::StaticClass(), FGameplayTag());
	// Active abilities (Q, X), the special action (C) and the Awakening (Z): prototype kit of GDD 18.10.
	AddDefault(UAbilitySpiteSpring_AF::StaticClass(), GameplayTags_AF::InputTagAbilityTwo);
	AddDefault(UAbilitySpiteGift_AF::StaticClass(), GameplayTags_AF::InputTagAbilityThree);
	AddDefault(UAbilitySpiteTargetError_AF::StaticClass(), GameplayTags_AF::InputTagSpecial);
	AddDefault(UAbilitySpiteFinalJoke_AF::StaticClass(), GameplayTags_AF::InputTagUltimate);
}

TArray<FString> ASpiteCharacter_AF::GetControlsHint() const
{
	return {
		FString(TEXT("WASD|")) + NSLOCTEXT("AfterformControls", "MoveJog", "Move (jog)").ToString(),
		FString(TEXT("Shift|")) + NSLOCTEXT("AfterformControls", "HoldToRun", "Hold to run").ToString(),
		FString(TEXT("N|")) + NSLOCTEXT("AfterformControls", "WalkOnOff", "Walk on / off").ToString(),
		FString(TEXT("Space|")) + NSLOCTEXT("AfterformControls", "JumpClimbABoxOrFence", "Jump, climb a box or fence").ToString(),
		FString(TEXT("LMB|")) + NSLOCTEXT("AfterformControls", "MokaThrowsEveryThirdIsATrick", "Moka: throws, every third is a trick").ToString(),
		FString(TEXT("Hold LMB|")) + NSLOCTEXT("AfterformControls", "KumoGrenadeSpendsAllTrick", "Kumo: grenade, spends all Trick").ToString(),
		FString(TEXT("RMB|")) + NSLOCTEXT("AfterformControls", "AimAThrow", "Aim a throw").ToString(),
		FString(TEXT("E|")) + NSLOCTEXT("AfterformControls", "DodgeLeavesAFalseSilhouette", "Dodge, leaves a false silhouette").ToString(),
		FString(TEXT("Q|")) + NSLOCTEXT("AfterformControls", "JackInTheBoxSpringAwayLeaveATrap", "Jack-in-the-Box: spring away, leave a trap").ToString(),
		FString(TEXT("X|")) + NSLOCTEXT("AfterformControls", "WrongGiftADollThatDrawsEnemies", "Wrong Gift: a doll that draws enemies").ToString(),
		FString(TEXT("C|")) + NSLOCTEXT("AfterformControls", "TargetErrorEnemiesAttackTheMarkedOne", "Target Error: enemies attack the marked one").ToString(),
		FString(TEXT("Z|")) + NSLOCTEXT("AfterformControls", "AwakeningFinalJoke", "Awakening: Final Joke").ToString(),
		FString(TEXT("MMB|")) + NSLOCTEXT("AfterformControls", "PingAPlaceOrAnEnemy", "Ping a place or an enemy").ToString(),
		FString(TEXT("F|")) + NSLOCTEXT("AfterformControls", "InteractRestoreAllySwitchHero", "Interact, restore ally, switch hero").ToString(),
	};
}
