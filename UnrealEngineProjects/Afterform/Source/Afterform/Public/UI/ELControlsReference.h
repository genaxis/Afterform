#pragma once

#include "CoreMinimal.h"

class AELHeroCharacter;
struct FKey;

/** One line of the controls reference: the keys, what they do, an optional HUD icon. */
struct FELControlsRow
{
	/** Keys as shown in the key cap ("LMB", "Hold Shift", "W A S D"). */
	FString Keys;

	/** What the keys do (for ability keys: the current hero's ability name). */
	FString Action;

	/** HUD icon of the ability on this key (None = no icon). */
	FName Icon;

	/** True for controls the GDD plans but the prototype does not have yet (drawn dimmed). */
	bool bPlanned = false;
};

/** One page of the controls reference. */
struct FELControlsPage
{
	/** Tab title. */
	FString Title;

	/** Lines of the page, top to bottom. */
	TArray<FELControlsRow> Rows;
};

/**
 * The controls reference (GDD 21.15 keyboard and mouse, 21.16 gamepad), built from the hero's real input layout
 * (UELInputConfig) and its abilities, so it always shows the keys that actually work. Reference only: remapping
 * (GDD 21.17) comes later.
 */
namespace ELControlsReference
{
	/** Number of pages: movement, combat, team and world, menus, gamepad. */
	constexpr int32 PageCount = 5;

	/** Builds every page for this hero (keys from its input layout, ability names from its ability system). */
	AFTERFORM_API TArray<FELControlsPage> BuildPages(const AELHeroCharacter* Hero);

	/** Short name of a key for a key cap ("LMB", "Shift", "Space", "RT", "Left stick"). */
	AFTERFORM_API FString ShortKeyName(const FKey& Key);
}
