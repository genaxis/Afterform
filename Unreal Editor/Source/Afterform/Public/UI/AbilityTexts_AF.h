#pragma once

#include "CoreMinimal.h"

/**
 * Descriptions of the heroes' abilities for the Left Alt tooltips, with marked words (<k> key term, <d> damage,
 * <p> protection, <c> control, <n> number). Written in Utilities/MakeAbilityTexts.py, which also gives them their Russian lines.
 */
namespace AbilityTexts_AF
{
	/** The description of an ability class (or of its nearest parent that has one); empty when there is none. */
	AFTERFORM_API FText Find(const UClass* AbilityClass);
}
