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
