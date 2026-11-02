#include "Heroes/Umas/ELUmasCharacter.h"

#include "Heroes/ELHeroDodges.h"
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
	AddDefault(UELAbilityUmasDodge::StaticClass(), ELGameplayTags::InputTagAbilityOne);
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
		FString(TEXT("WASD|")) + NSLOCTEXT("AfterformControls", "MoveJog", "Move (jog)").ToString(),
		FString(TEXT("Shift|")) + NSLOCTEXT("AfterformControls", "HoldToRun", "Hold to run").ToString(),
		FString(TEXT("N|")) + NSLOCTEXT("AfterformControls", "WalkOnOff", "Walk on / off").ToString(),
		FString(TEXT("Space|")) + NSLOCTEXT("AfterformControls", "JumpClimbABoxOrFence", "Jump, climb a box or fence").ToString(),
		FString(TEXT("LMB|")) + NSLOCTEXT("AfterformControls", "LefoAHeavyShotHalfWithoutTheScope", "Lefo: a heavy shot (half without the scope)").ToString(),
		FString(TEXT("RMB|")) + NSLOCTEXT("AfterformControls", "Scope50BreathPrecisionShot", "Scope: 50+ Breath = precision shot").ToString(),
		FString(TEXT("V|")) + NSLOCTEXT("AfterformControls", "RifleButt", "Rifle butt").ToString(),
		FString(TEXT("E|")) + NSLOCTEXT("AfterformControls", "Roll", "Roll").ToString(),
		FString(TEXT("Q|")) + NSLOCTEXT("AfterformControls", "RelocateCoverSlide10MEnemiesLoseYou", "Relocate Cover: slide 10 m, enemies lose you").ToString(),
		FString(TEXT("X|")) + NSLOCTEXT("AfterformControls", "GibsonKitStayByItForFasterBreath", "Gibson: kit, stay by it for faster Breath").ToString(),
		FString(TEXT("C|")) + NSLOCTEXT("AfterformControls", "EximaDroneShowsWeakPointsBreaksDecoys", "Exima: drone shows weak points, breaks decoys").ToString(),
		FString(TEXT("Z|")) + NSLOCTEXT("AfterformControls", "AwakeningOneLine", "Awakening: One Line").ToString(),
		FString(TEXT("MMB|")) + NSLOCTEXT("AfterformControls", "PingAPlaceOrAnEnemy", "Ping a place or an enemy").ToString(),
		FString(TEXT("F|")) + NSLOCTEXT("AfterformControls", "InteractRestoreAllySwitchHero", "Interact, restore ally, switch hero").ToString(),
	};
}
