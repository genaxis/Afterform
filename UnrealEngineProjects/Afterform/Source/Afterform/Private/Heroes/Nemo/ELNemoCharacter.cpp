#include "Heroes/Nemo/ELNemoCharacter.h"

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
	AddDefault(UELAbilityDodge::StaticClass(), ELGameplayTags::InputTagAbilityOne);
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
		TEXT("WASD|Move (jog)"),
		TEXT("Shift|Hold to run"),
		TEXT("N|Walk on / off"),
		TEXT("Space|Jump, climb a box or fence"),
		TEXT("C|Protocol: switch Vex / Spek"),
		TEXT("LMB|Vex bolts / Spek combo"),
		TEXT("Hold LMB|Vex beam / Spek arc cut (1 cell)"),
		TEXT("RMB|Vex aim / Spek parry"),
		TEXT("E|Dodge"),
		TEXT("Q|Servo Step: blink, leave a false copy"),
		TEXT("X|True Line: break decoys (1 cell)"),
		TEXT("Z|Awakening: Shell Overload"),
		TEXT("MMB|Ping a place or an enemy"),
		TEXT("F|Interact, restore ally, switch hero"),
	};
}
