#include "Heroes/Frida/FridaCharacter_AF.h"

#include "AbilitySystem/Abilities/AbilityMovement_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Heroes/Frida/FridaAbilities_AF.h"
#include "Heroes/Frida/FridaSkills_AF.h"

AFridaCharacter_AF::AFridaCharacter_AF()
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
	auto AddDefault = [this](TSubclassOf<UGameplayAbility_AF> AbilityClass, const FGameplayTag& InputTag)
	{
		FAbilitySetAbility_AF Entry;
		Entry.Ability = AbilityClass;
		Entry.InputTag = InputTag;
		DefaultAbilities.Add(Entry);
	};
	AddDefault(UAbilityJump_AF::StaticClass(), GameplayTags_AF::InputTagJump);
	AddDefault(UAbilityMantle_AF::StaticClass(), GameplayTags_AF::InputTagJump);
	AddDefault(UAbilityFridaDodge_AF::StaticClass(), GameplayTags_AF::InputTagAbilityOne);
	AddDefault(UAbilityFridaOriss_AF::StaticClass(), GameplayTags_AF::InputTagAttackPrimary);
	AddDefault(UAbilityFridaMark_AF::StaticClass(), GameplayTags_AF::InputTagAttackHeavy);
	AddDefault(UAbilityFridaGuard_AF::StaticClass(), GameplayTags_AF::InputTagAttackSecondary);
	AddDefault(UAbilityFridaGrace_AF::StaticClass(), FGameplayTag());
	// Active abilities (Q, X), the special action (C) and the Awakening (Z): prototype kit of GDD 18.7.
	AddDefault(UAbilityFridaToll_AF::StaticClass(), GameplayTags_AF::InputTagAbilityTwo);
	AddDefault(UAbilityFridaVeil_AF::StaticClass(), GameplayTags_AF::InputTagAbilityThree);
	AddDefault(UAbilityFridaFilter_AF::StaticClass(), GameplayTags_AF::InputTagSpecial);
	AddDefault(UAbilityFridaLastBell_AF::StaticClass(), GameplayTags_AF::InputTagUltimate);
}

TArray<FString> AFridaCharacter_AF::GetControlsHint() const
{
	return {
		FString(TEXT("WASD|")) + NSLOCTEXT("AfterformControls", "MoveJog", "Move (jog)").ToString(),
		FString(TEXT("Shift|")) + NSLOCTEXT("AfterformControls", "HoldToRun", "Hold to run").ToString(),
		FString(TEXT("N|")) + NSLOCTEXT("AfterformControls", "WalkOnOff", "Walk on / off").ToString(),
		FString(TEXT("Space|")) + NSLOCTEXT("AfterformControls", "JumpClimbABoxOrFence", "Jump, climb a box or fence").ToString(),
		FString(TEXT("LMB|")) + NSLOCTEXT("AfterformControls", "OrissTheThirdSwingSendsAWaveOfLight", "Oriss: the third swing sends a wave of light").ToString(),
		FString(TEXT("Hold LMB|")) + NSLOCTEXT("AfterformControls", "AshenMarkStrikersGainAShield", "Ashen Mark: strikers gain a shield").ToString(),
		FString(TEXT("RMB|")) + NSLOCTEXT("AfterformControls", "VelaGuardEffectsBuildUpSlower", "Vela: guard, effects build up slower").ToString(),
		FString(TEXT("E|")) + NSLOCTEXT("AfterformControls", "DodgeLeavesATrailOfLight", "Dodge (leaves a trail of light)").ToString(),
		FString(TEXT("Q|")) + NSLOCTEXT("AfterformControls", "AshenTollLowersEffectsOnEveryone", "Ashen Toll: lowers effects on everyone").ToString(),
		FString(TEXT("X|")) + NSLOCTEXT("AfterformControls", "PrayerVeilAShieldOnAnAlly1Grace", "Prayer Veil: a shield on an ally (1 Grace)").ToString(),
		FString(TEXT("C|")) + NSLOCTEXT("AfterformControls", "LivingFilterTakeTheEffectsIn2Grace", "Living Filter: take the effects in (2 Grace)").ToString(),
		FString(TEXT("Z|")) + NSLOCTEXT("AfterformControls", "AwakeningSanctuaryOfTheLastBell", "Awakening: Sanctuary of the Last Bell").ToString(),
		FString(TEXT("MMB|")) + NSLOCTEXT("AfterformControls", "PingAPlaceOrAnEnemy", "Ping a place or an enemy").ToString(),
		FString(TEXT("F|")) + NSLOCTEXT("AfterformControls", "InteractRestoreAllySwitchHero", "Interact, restore ally, switch hero").ToString(),
	};
}
