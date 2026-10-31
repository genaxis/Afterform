#include "Heroes/Umas/ELUmasCharacter.h"

#include "AbilitySystem/Abilities/ELAbilityMovement.h"
#include "Core/ELGameplayTags.h"
#include "Engine/World.h"
#include "Heroes/Gwil/ELGwilAbilities.h"
#include "Heroes/Umas/ELUmasAbilities.h"
#include "Heroes/Umas/ELUmasSkills.h"

AELUmasCharacter::AELUmasCharacter()
{
	BodyColor = FLinearColor(0.24f, 0.3f, 0.24f);
	DefaultHeroName = NSLOCTEXT("Afterform", "UmasName", "Umas");
	DefaultResourceName = NSLOCTEXT("Afterform", "UmasResource", "Breath");
	DefaultResourceColor = FLinearColor(0.55f, 0.9f, 0.85f);

	// Umas's starting values: no guard and the slowest of the ranged heroes; he wins by preparation.
	DefaultAttributes.MaxHealth = 90.0f;
	DefaultAttributes.MaxPosture = 75.0f;
	DefaultAttributes.MaxResource = 100.0f;
	DefaultAttributes.StartResource = 0.0f;
	DefaultAttributes.BlockReduction = 0.0f;
	DefaultAttributes.MoveSpeed = 1740.0f;

	// Replace Hans's kit inherited from the parent with Umas's.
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
	AddDefault(UELAbilityGwilDodge::StaticClass(), ELGameplayTags::InputTagAbilityOne);
	AddDefault(UELAbilityUmasShot::StaticClass(), ELGameplayTags::InputTagAttackPrimary);
	AddDefault(UELAbilityUmasAim::StaticClass(), ELGameplayTags::InputTagAttackSecondary);
	AddDefault(UELAbilityUmasButt::StaticClass(), ELGameplayTags::InputTagAttackMelee);
	AddDefault(UELAbilityUmasBreath::StaticClass(), FGameplayTag());
	// Active abilities (Q, X), the special action (C) and the Awakening (Z): prototype kit of GDD 18.11.
	AddDefault(UELAbilityUmasRelocate::StaticClass(), ELGameplayTags::InputTagAbilityTwo);
	AddDefault(UELAbilityUmasKit::StaticClass(), ELGameplayTags::InputTagAbilityThree);
	AddDefault(UELAbilityUmasDrone::StaticClass(), ELGameplayTags::InputTagSpecial);
	AddDefault(UELAbilityUmasOneLine::StaticClass(), ELGameplayTags::InputTagUltimate);
}

void AELUmasCharacter::NoteStillness(float Seconds, bool bMoved)
{
	if (bMoved)
	{
		StillTime = 0.0f;
		bFirstBreathReady = false;
		return;
	}
	const bool bWasStill = StillTime >= 0.5f;
	StillTime += Seconds;
	// A complete stop arms the first shot; it stays spent until he moves and stops again.
	if (!bWasStill && StillTime >= 0.5f)
	{
		bFirstBreathReady = true;
	}
}

bool AELUmasCharacter::ConsumeFirstBreath()
{
	const bool bReady = bFirstBreathReady;
	bFirstBreathReady = false;
	return bReady;
}

void AELUmasCharacter::NotePrecisionShot(float Spent)
{
	PrecisionSpent = Spent;
	PrecisionTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	bLongRelocate = true;
}

float AELUmasCharacter::ConsumeFinalExhale()
{
	if (PrecisionSpent <= 0.0f || !GetWorld() || GetWorld()->GetTimeSeconds() - PrecisionTime > 1.5f)
	{
		return 0.0f;
	}
	const float Back = PrecisionSpent * 0.5f;
	PrecisionSpent = 0.0f;
	return Back;
}

bool AELUmasCharacter::ConsumeLongRelocate()
{
	const bool bLong = bLongRelocate;
	bLongRelocate = false;
	return bLong;
}

TArray<FString> AELUmasCharacter::GetControlsHint() const
{
	return {
		TEXT("WASD|Move (jog)"),
		TEXT("Shift|Hold to run"),
		TEXT("N|Walk on / off"),
		TEXT("Space|Jump, climb a box or fence"),
		TEXT("LMB|Lefo: a heavy shot (half without the scope)"),
		TEXT("RMB|Scope: 50+ Breath = precision shot"),
		TEXT("V|Rifle butt"),
		TEXT("E|Roll"),
		TEXT("Q|Relocate Cover: slide 10 m, enemies lose you"),
		TEXT("X|Gibson: kit, stay by it for faster Breath"),
		TEXT("C|Exima: drone shows weak points, breaks decoys"),
		TEXT("Z|Awakening: One Line"),
		TEXT("MMB|Ping a place or an enemy"),
		TEXT("F|Interact, restore ally, switch hero"),
	};
}
