#pragma once

#include "CoreMinimal.h"

class AHeroCharacter_AF;
class UInputConfig_AF;
struct FGameplayTag;
struct FKey;

/** One line of the controls reference: the keys, what they do, an optional HUD icon. */
struct FControlsRow_AF
{
	/** Keys as shown in the key cap ("LMB", "Hold Shift", "W A S D"). */
	FString Keys;

	/** What the keys do (for ability keys: the current hero's ability name). */
	FString Action;

	/** HUD icon of the ability on this key (None = no icon). */
	FName Icon;

	/** True draws the row dimmed (no row is dimmed since 2026-11-07: the reference lists only what the game has). */
	bool bPlanned = false;
};

/** One page of the controls reference. */
struct FControlsPage_AF
{
	/** Tab title. */
	FString Title;

	/** Lines of the page, top to bottom. */
	TArray<FControlsRow_AF> Rows;
};

/**
 * The controls reference (GDD 21.15 keyboard and mouse, 21.16 gamepad), built from the hero's real input layout
 * (UInputConfig_AF) and its abilities, so it always shows the keys that actually work. Reference only: remapping
 * (GDD 21.17) comes later.
 */
namespace ControlsReference_AF
{
	/** Number of pages: movement, combat, team and world, menus, gamepad. */
	constexpr int32 PageCount = 5;

	/** Builds every page for this hero (keys from its input layout, ability names from its ability system). */
	AFTERFORM_API TArray<FControlsPage_AF> BuildPages(const AHeroCharacter_AF* Hero);

	/** Short name of a key for a key cap ("LMB", "Shift", "Space", "RT", "LS", "D-up"). */
	AFTERFORM_API FString ShortKeyName(const FKey& Key);

	/** The gamepad buttons of keyboard keys as a hint writes them ("Hold LMB" -> "Hold RT", "Q" -> "RB", "F2" -> "View"); empty when the gamepad has none. */
	AFTERFORM_API FString GamepadKeys(const UInputConfig_AF* Config, const FString& KeyboardKeys);

	/** The first key of an input tag in the hero's layout, on the keyboard and mouse or on the gamepad ("E" / "B"). */
	AFTERFORM_API FString KeyFor(const AHeroCharacter_AF* Hero, const FGameplayTag& InputTag, bool bGamepad);
}
