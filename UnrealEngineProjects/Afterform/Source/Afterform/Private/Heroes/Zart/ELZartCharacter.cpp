#include "Heroes/Zart/ELZartCharacter.h"

#include "AbilitySystem/Abilities/ELAbilityMovement.h"
#include "Core/ELGameplayTags.h"
#include "Heroes/Zart/ELZartAbilities.h"
#include "Heroes/Zart/ELZartSkills.h"

AELZartCharacter::AELZartCharacter()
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
	auto AddDefault = [this](TSubclassOf<UELGameplayAbility> AbilityClass, const FGameplayTag& InputTag)
	{
		FELAbilitySetAbility Entry;
		Entry.Ability = AbilityClass;
		Entry.InputTag = InputTag;
		DefaultAbilities.Add(Entry);
	};
	AddDefault(UELAbilityJump::StaticClass(), ELGameplayTags::InputTagJump);
	AddDefault(UELAbilityMantle::StaticClass(), ELGameplayTags::InputTagJump);
	AddDefault(UELAbilityZartDodge::StaticClass(), ELGameplayTags::InputTagAbilityOne);
	AddDefault(UELAbilityZartNori::StaticClass(), ELGameplayTags::InputTagAttackPrimary);
	AddDefault(UELAbilityZartSlam::StaticClass(), ELGameplayTags::InputTagAttackHeavy);
	AddDefault(UELAbilityZartGuard::StaticClass(), ELGameplayTags::InputTagAttackSecondary);
	AddDefault(UELAbilityZartStability::StaticClass(), FGameplayTag());
	// Active abilities (Q, X), the special action (C) and the Awakening (Z): prototype kit of GDD 18.17.
	AddDefault(UELAbilityZartCarpet::StaticClass(), ELGameplayTags::InputTagAbilityTwo);
	AddDefault(UELAbilityZartSeal::StaticClass(), ELGameplayTags::InputTagAbilityThree);
	AddDefault(UELAbilityZartCancel::StaticClass(), ELGameplayTags::InputTagSpecial);
	AddDefault(UELAbilityZartProtocol::StaticClass(), ELGameplayTags::InputTagUltimate);
}

TArray<FString> AELZartCharacter::GetControlsHint() const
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
