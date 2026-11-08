#include "Heroes/Zart/ZartCharacter_AF.h"

#include "AbilitySystem/Abilities/AbilityMovement_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Heroes/Zart/ZartAbilities_AF.h"
#include "Heroes/Zart/ZartSkills_AF.h"

AZartCharacter_AF::AZartCharacter_AF()
{
	BodyColor = FLinearColor(0.3f, 0.26f, 0.2f);
	DefaultHeroName = NSLOCTEXT("Afterform", "ZartName", "Zart");
	DefaultResourceName = NSLOCTEXT("Afterform", "ZartResource", "Stability");
	DefaultResourceColor = FLinearColor(0.85f, 0.8f, 0.5f);

	// Zart's starting values: sturdy, slowed down by the great pack.
	DefaultAttributes.MaxHealth = 115.0f;
	DefaultAttributes.MaxPosture = 95.0f;
	DefaultAttributes.MaxResource = 5.0f;
	DefaultAttributes.StartResource = 0.0f;
	DefaultAttributes.BlockReduction = 0.6f;
	DefaultAttributes.MoveSpeed = 1620.0f;

	// Replace Hans's kit inherited from the parent with Zart's.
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
	AddDefault(UAbilityZartDodge_AF::StaticClass(), GameplayTags_AF::InputTagAbilityOne);
	AddDefault(UAbilityZartNori_AF::StaticClass(), GameplayTags_AF::InputTagAttackPrimary);
	AddDefault(UAbilityZartSlam_AF::StaticClass(), GameplayTags_AF::InputTagAttackHeavy);
	AddDefault(UAbilityZartGuard_AF::StaticClass(), GameplayTags_AF::InputTagAttackSecondary);
	AddDefault(UAbilityZartStability_AF::StaticClass(), FGameplayTag());
	// Active abilities (Q, X), the special action (C) and the Awakening (Z): prototype kit of GDD 18.17.
	AddDefault(UAbilityZartCarpet_AF::StaticClass(), GameplayTags_AF::InputTagAbilityTwo);
	AddDefault(UAbilityZartSeal_AF::StaticClass(), GameplayTags_AF::InputTagAbilityThree);
	AddDefault(UAbilityZartCancel_AF::StaticClass(), GameplayTags_AF::InputTagSpecial);
	AddDefault(UAbilityZartProtocol_AF::StaticClass(), GameplayTags_AF::InputTagUltimate);
}

TArray<FString> AZartCharacter_AF::GetControlsHint() const
{
	return {
		FString(TEXT("WASD|")) + NSLOCTEXT("AfterformControls", "MoveJog", "Move (jog)").ToString(),
		FString(TEXT("Shift|")) + NSLOCTEXT("AfterformControls", "HoldToRun", "Hold to run").ToString(),
		FString(TEXT("N|")) + NSLOCTEXT("AfterformControls", "WalkOnOff", "Walk on / off").ToString(),
		FString(TEXT("Space|")) + NSLOCTEXT("AfterformControls", "JumpClimbABoxOrFence", "Jump, climb a box or fence").ToString(),
		FString(TEXT("LMB|")) + NSLOCTEXT("AfterformControls", "NoriTheThirdBlowStabilizesTheEnemy", "Nori: the third blow stabilizes the enemy").ToString(),
		FString(TEXT("Hold LMB|")) + NSLOCTEXT("AfterformControls", "SlamCleansesYouAndNearbyAllies", "Slam: cleanses you and nearby allies").ToString(),
		FString(TEXT("RMB|")) + NSLOCTEXT("AfterformControls", "Guard", "Guard").ToString(),
		FString(TEXT("E|")) + NSLOCTEXT("AfterformControls", "DodgeAcrossAZoneEdgeABriefShield", "Dodge (across a zone edge: a brief shield)").ToString(),
		FString(TEXT("Q|")) + NSLOCTEXT("AfterformControls", "MustaSCarpetASafePassage", "Musta's Carpet: a safe passage").ToString(),
		FString(TEXT("X|")) + NSLOCTEXT("AfterformControls", "SealStopsHazardZones", "Seal: stops hazard zones").ToString(),
		FString(TEXT("C|")) + NSLOCTEXT("AfterformControls", "CancelStopAnAttack2Stability", "Cancel: stop an attack (2 Stability)").ToString(),
		FString(TEXT("Z|")) + NSLOCTEXT("AfterformControls", "AwakeningClosedProtocol", "Awakening: Closed Protocol").ToString(),
		FString(TEXT("MMB|")) + NSLOCTEXT("AfterformControls", "PingAPlaceOrAnEnemy", "Ping a place or an enemy").ToString(),
		FString(TEXT("F|")) + NSLOCTEXT("AfterformControls", "InteractRestoreAllySwitchHero", "Interact, restore ally, switch hero").ToString(),
	};
}
