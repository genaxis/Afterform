#include "Heroes/Rice/ELRiceCharacter.h"

#include "Heroes/ELHeroDodges.h"
#include "AbilitySystem/Abilities/ELAbilityMovement.h"
#include "Core/ELGameplayTags.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Heroes/Rice/ELRiceAbilities.h"
#include "Heroes/Rice/ELRiceSkills.h"

AELRiceCharacter::AELRiceCharacter()
{
	BodyColor = FLinearColor(0.45f, 0.3f, 0.2f);
	DefaultHeroName = NSLOCTEXT("Afterform", "RiceName", "Rice");
	DefaultResourceName = NSLOCTEXT("Afterform", "RiceResource", "Heat");
	DefaultResourceColor = FLinearColor(1.0f, 0.62f, 0.15f);

	// Rice's starting values: light and fast, no guard at all; the pistols start cold.
	DefaultAttributes.MaxHealth = 85.0f;
	DefaultAttributes.MaxPosture = 65.0f;
	DefaultAttributes.MaxResource = 100.0f;
	DefaultAttributes.StartResource = 0.0f;
	DefaultAttributes.BlockReduction = 0.0f;
	DefaultAttributes.MoveSpeed = 1980.0f;

	// Replace Hans's kit inherited from the parent with Rice's.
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
	AddDefault(UELAbilityRiceDodge::StaticClass(), ELGameplayTags::InputTagAbilityOne);
	AddDefault(UELAbilityRiceShot::StaticClass(), ELGameplayTags::InputTagAttackPrimary);
	AddDefault(UELAbilityRiceStream::StaticClass(), ELGameplayTags::InputTagAttackHeavy);
	AddDefault(UELAbilityRiceAim::StaticClass(), ELGameplayTags::InputTagAttackSecondary);
	AddDefault(UELAbilityRiceKick::StaticClass(), ELGameplayTags::InputTagAttackMelee);
	AddDefault(UELAbilityRiceHeat::StaticClass(), FGameplayTag());
	// Active abilities (Q, X, C) and the Awakening (Z): prototype kit of GDD 18.9.
	AddDefault(UELAbilityRiceJetShift::StaticClass(), ELGameplayTags::InputTagAbilityTwo);
	AddDefault(UELAbilityRiceCrossfire::StaticClass(), ELGameplayTags::InputTagAbilityThree);
	AddDefault(UELAbilityRiceAmberBurst::StaticClass(), ELGameplayTags::InputTagSpecial);
	AddDefault(UELAbilityRiceAmberRain::StaticClass(), ELGameplayTags::InputTagUltimate);
}

void AELRiceCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Sessil's hover: while State.Hovering lasts in the air, gravity lets go and the fall (or the rise) eases to a stop.
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (!Movement)
	{
		return;
	}
	const bool bHover = HasGameplayTag(ELGameplayTags::StateHovering) && Movement->IsFalling();
	if (bHover && !bHoverApplied)
	{
		NormalGravityScale = Movement->GravityScale;
		Movement->GravityScale = 0.0f;
		bHoverApplied = true;
	}
	else if (!bHover && bHoverApplied)
	{
		Movement->GravityScale = NormalGravityScale;
		bHoverApplied = false;
	}
	if (bHover)
	{
		Movement->Velocity.Z = FMath::FInterpTo(Movement->Velocity.Z, 0.0f, DeltaSeconds, 4.0f);
	}
}

void AELRiceCharacter::NoteShot(float HeatAfter)
{
	LastShotTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	HeatAtLastShot = HeatAfter;
	bColdReleaseGiven = false;
}

float AELRiceCharacter::GetSecondsSinceShot() const
{
	return GetWorld() ? GetWorld()->GetTimeSeconds() - LastShotTime : 100.0f;
}

TArray<FString> AELRiceCharacter::GetControlsHint() const
{
	return {
		FString(TEXT("WASD|")) + NSLOCTEXT("AfterformControls", "MoveJog", "Move (jog)").ToString(),
		FString(TEXT("Shift|")) + NSLOCTEXT("AfterformControls", "HoldToRun", "Hold to run").ToString(),
		FString(TEXT("N|")) + NSLOCTEXT("AfterformControls", "WalkOnOff", "Walk on / off").ToString(),
		FString(TEXT("Space|")) + NSLOCTEXT("AfterformControls", "JumpClimbABoxOrFence", "Jump, climb a box or fence").ToString(),
		FString(TEXT("LMB|")) + NSLOCTEXT("AfterformControls", "LexonDikonShotsAddHeat", "Lexon & Dikon: shots add Heat").ToString(),
		FString(TEXT("Hold LMB|")) + NSLOCTEXT("AfterformControls", "FireWithoutPause100HeatJams", "Fire without pause (100 Heat jams)").ToString(),
		FString(TEXT("RMB|")) + NSLOCTEXT("AfterformControls", "Aim", "Aim").ToString(),
		FString(TEXT("V|")) + NSLOCTEXT("AfterformControls", "Kick", "Kick").ToString(),
		FString(TEXT("E|")) + NSLOCTEXT("AfterformControls", "Dodge", "Dodge").ToString(),
		FString(TEXT("Q|")) + NSLOCTEXT("AfterformControls", "ReactiveShiftDash9MHoverInTheAir", "Reactive Shift: dash 9 m, hover in the air").ToString(),
		FString(TEXT("X|")) + NSLOCTEXT("AfterformControls", "CrossVolleyAFanOf1030Heat", "Cross Volley: a fan of 10 (+30 Heat)").ToString(),
		FString(TEXT("C|")) + NSLOCTEXT("AfterformControls", "AmberBurst8Shots20Heat", "Amber Burst: 8 shots (20+ Heat)").ToString(),
		FString(TEXT("Z|")) + NSLOCTEXT("AfterformControls", "AwakeningAmberRain", "Awakening: Amber Rain").ToString(),
		FString(TEXT("MMB|")) + NSLOCTEXT("AfterformControls", "PingAPlaceOrAnEnemy", "Ping a place or an enemy").ToString(),
		FString(TEXT("F|")) + NSLOCTEXT("AfterformControls", "InteractRestoreAllySwitchHero", "Interact, restore ally, switch hero").ToString(),
	};
}
