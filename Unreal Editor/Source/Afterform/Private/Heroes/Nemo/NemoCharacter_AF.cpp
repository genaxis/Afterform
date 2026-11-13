#include "Heroes/Nemo/NemoCharacter_AF.h"

#include "AbilitySystem/Abilities/AbilityMovement_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Engine/World.h"
#include "Heroes/Nemo/NemoAbilities_AF.h"
#include "Heroes/Nemo/NemoSkills_AF.h"

ANemoCharacter_AF::ANemoCharacter_AF()
{
	BodyColor = FLinearColor(0.32f, 0.3f, 0.3f);
	DefaultHeroName = NSLOCTEXT("Afterform", "NemoName", "Nemo");
	DefaultResourceName = NSLOCTEXT("Afterform", "NemoResource", "Energy Cells");
	DefaultResourceColor = FLinearColor(1.0f, 0.18f, 0.12f);

	// Nemo's starting values: a sturdy frame, a guard that holds well; five cells, one ready.
	DefaultAttributes.MaxHealth = 105.0f;
	DefaultAttributes.MaxPosture = 90.0f;
	DefaultAttributes.MaxResource = 5.0f;
	DefaultAttributes.StartResource = 1.0f;
	DefaultAttributes.BlockReduction = 0.6f;
	DefaultAttributes.MoveSpeed = 1800.0f;

	// Replace Hans's kit inherited from the parent with Nemo's. LMB, hold LMB and RMB carry one ability per protocol.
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
	AddDefault(UAbilityNemoSpekCombo_AF::StaticClass(), GameplayTags_AF::InputTagAttackPrimary);
	AddDefault(UAbilityNemoVexShot_AF::StaticClass(), GameplayTags_AF::InputTagAttackPrimary);
	AddDefault(UAbilityNemoSpekCut_AF::StaticClass(), GameplayTags_AF::InputTagAttackHeavy);
	AddDefault(UAbilityNemoVexBeam_AF::StaticClass(), GameplayTags_AF::InputTagAttackHeavy);
	AddDefault(UAbilityNemoParry_AF::StaticClass(), GameplayTags_AF::InputTagAttackSecondary);
	AddDefault(UAbilityNemoVexAim_AF::StaticClass(), GameplayTags_AF::InputTagAttackSecondary);
	AddDefault(UAbilityNemoCells_AF::StaticClass(), FGameplayTag());
	// Active abilities (Q, X), the protocol switch (C) and the Awakening (Z): prototype kit of GDD 18.6.
	AddDefault(UAbilityNemoServoStep_AF::StaticClass(), GameplayTags_AF::InputTagAbilityTwo);
	AddDefault(UAbilityNemoTrueLine_AF::StaticClass(), GameplayTags_AF::InputTagAbilityThree);
	AddDefault(UAbilityNemoSwitch_AF::StaticClass(), GameplayTags_AF::InputTagSpecial);
	AddDefault(UAbilityNemoShellOverload_AF::StaticClass(), GameplayTags_AF::InputTagUltimate);
}

void ANemoCharacter_AF::NoteHit()
{
	LastHitTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
}

bool ANemoCharacter_AF::HitWithin(float Seconds) const
{
	return GetWorld() && GetWorld()->GetTimeSeconds() - LastHitTime <= Seconds;
}

TArray<FString> ANemoCharacter_AF::GetControlsHint() const
{
	return {
		FString(TEXT("WASD|")) + NSLOCTEXT("AfterformControls", "MoveJog", "Move (jog)").ToString(),
		FString(TEXT("Shift|")) + NSLOCTEXT("AfterformControls", "HoldToRun", "Hold to run").ToString(),
		FString(TEXT("N|")) + NSLOCTEXT("AfterformControls", "WalkOnOff", "Walk on / off").ToString(),
		FString(TEXT("Space|")) + NSLOCTEXT("AfterformControls", "JumpClimbABoxOrFence", "Jump, climb a box or fence").ToString(),
		FString(TEXT("C|")) + NSLOCTEXT("AfterformControls", "ProtocolSwitchVexSpek", "Protocol: switch Vex / Spek").ToString(),
		FString(TEXT("LMB|")) + NSLOCTEXT("AfterformControls", "VexBoltsSpekCombo", "Vex bolts / Spek combo").ToString(),
		FString(TEXT("Hold LMB|")) + NSLOCTEXT("AfterformControls", "VexBeamSpekArcCut1Cell", "Vex beam / Spek arc cut (1 cell)").ToString(),
		FString(TEXT("RMB|")) + NSLOCTEXT("AfterformControls", "VexAimSpekParry", "Vex aim / Spek parry").ToString(),
		FString(TEXT("Q|")) + NSLOCTEXT("AfterformControls", "ServoStepBlinkLeaveAFalseCopy", "Servo Step: blink, leave a false copy").ToString(),
		FString(TEXT("X|")) + NSLOCTEXT("AfterformControls", "TrueLineBreakDecoys1Cell", "True Line: break decoys (1 cell)").ToString(),
		FString(TEXT("Z|")) + NSLOCTEXT("AfterformControls", "AwakeningShellOverload", "Awakening: Shell Overload").ToString(),
		FString(TEXT("MMB|")) + NSLOCTEXT("AfterformControls", "PingAPlaceOrAnEnemy", "Ping a place or an enemy").ToString(),
		FString(TEXT("F|")) + NSLOCTEXT("AfterformControls", "InteractRestoreAllySwitchHero", "Interact, restore ally, switch hero").ToString(),
	};
}
