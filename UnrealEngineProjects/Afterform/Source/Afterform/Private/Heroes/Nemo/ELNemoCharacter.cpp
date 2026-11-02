#include "Heroes/Nemo/ELNemoCharacter.h"

#include "Heroes/ELHeroDodges.h"
#include "AbilitySystem/Abilities/ELAbilityMovement.h"
#include "Core/ELGameplayTags.h"
#include "Engine/World.h"
#include "Heroes/Nemo/ELNemoAbilities.h"
#include "Heroes/Nemo/ELNemoSkills.h"

AELNemoCharacter::AELNemoCharacter()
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
	auto AddDefault = [this](TSubclassOf<UELGameplayAbility> AbilityClass, const FGameplayTag& InputTag)
	{
		FELAbilitySetAbility Entry;
		Entry.Ability = AbilityClass;
		Entry.InputTag = InputTag;
		DefaultAbilities.Add(Entry);
	};
	AddDefault(UELAbilityJump::StaticClass(), ELGameplayTags::InputTagJump);
	AddDefault(UELAbilityMantle::StaticClass(), ELGameplayTags::InputTagJump);
	AddDefault(UELAbilityNemoDodge::StaticClass(), ELGameplayTags::InputTagAbilityOne);
	AddDefault(UELAbilityNemoSpekCombo::StaticClass(), ELGameplayTags::InputTagAttackPrimary);
	AddDefault(UELAbilityNemoVexShot::StaticClass(), ELGameplayTags::InputTagAttackPrimary);
	AddDefault(UELAbilityNemoSpekCut::StaticClass(), ELGameplayTags::InputTagAttackHeavy);
	AddDefault(UELAbilityNemoVexBeam::StaticClass(), ELGameplayTags::InputTagAttackHeavy);
	AddDefault(UELAbilityNemoParry::StaticClass(), ELGameplayTags::InputTagAttackSecondary);
	AddDefault(UELAbilityNemoVexAim::StaticClass(), ELGameplayTags::InputTagAttackSecondary);
	AddDefault(UELAbilityNemoCells::StaticClass(), FGameplayTag());
	// Active abilities (Q, X), the protocol switch (C) and the Awakening (Z): prototype kit of GDD 18.6.
	AddDefault(UELAbilityNemoServoStep::StaticClass(), ELGameplayTags::InputTagAbilityTwo);
	AddDefault(UELAbilityNemoTrueLine::StaticClass(), ELGameplayTags::InputTagAbilityThree);
	AddDefault(UELAbilityNemoSwitch::StaticClass(), ELGameplayTags::InputTagSpecial);
	AddDefault(UELAbilityNemoShellOverload::StaticClass(), ELGameplayTags::InputTagUltimate);
}

void AELNemoCharacter::NoteHit()
{
	LastHitTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
}

bool AELNemoCharacter::HitWithin(float Seconds) const
{
	return GetWorld() && GetWorld()->GetTimeSeconds() - LastHitTime <= Seconds;
}

TArray<FString> AELNemoCharacter::GetControlsHint() const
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
		FString(TEXT("E|")) + NSLOCTEXT("AfterformControls", "Dodge", "Dodge").ToString(),
		FString(TEXT("Q|")) + NSLOCTEXT("AfterformControls", "ServoStepBlinkLeaveAFalseCopy", "Servo Step: blink, leave a false copy").ToString(),
		FString(TEXT("X|")) + NSLOCTEXT("AfterformControls", "TrueLineBreakDecoys1Cell", "True Line: break decoys (1 cell)").ToString(),
		FString(TEXT("Z|")) + NSLOCTEXT("AfterformControls", "AwakeningShellOverload", "Awakening: Shell Overload").ToString(),
		FString(TEXT("MMB|")) + NSLOCTEXT("AfterformControls", "PingAPlaceOrAnEnemy", "Ping a place or an enemy").ToString(),
		FString(TEXT("F|")) + NSLOCTEXT("AfterformControls", "InteractRestoreAllySwitchHero", "Interact, restore ally, switch hero").ToString(),
	};
}
