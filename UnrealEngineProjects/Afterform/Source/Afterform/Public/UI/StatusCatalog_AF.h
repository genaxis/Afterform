#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Core/Types_AF.h"

class AHeroCharacter_AF;

/** What kind of state it is: good for the hero, bad, or just a mode. The HUD frames each kind differently. */
enum class EStatusKind_AF : uint8
{
	Buff,
	Debuff,
	Mode
};

/** One state the hero has right now, ready for the HUD: what to draw and what to say about it. */
struct AFTERFORM_API FActiveStatus_AF
{
	/** Icon name (T_Icon_<Icon>). */
	FName Icon;

	/** Name shown in the tooltip. */
	FText Name;

	/** What it does, in a sentence or two (the tooltip text). */
	FText Description;

	/** Buff, debuff or mode. */
	EStatusKind_AF Kind = EStatusKind_AF::Buff;

	/** Color category (GDD 21.6). */
	FLinearColor Color = FLinearColor::White;

	/** Tier 1..3 for negative effects (GDD 14.12), 0 for plain states. */
	int32 Tier = 0;

	/** Seconds left and the full length (both 0 for states that last while something holds them). */
	float TimeLeft = 0.0f;
	float Duration = 0.0f;

	/** Negative effects: buildup toward the next tier, 0..1 of the whole scale (300 points). */
	float Buildup = 0.0f;

	/** Dangerous states blink. */
	bool bBlink = false;

	/** Another effect makes this one stronger (GDD 14.12 synergies). */
	bool bSynergy = false;
};

/**
 * Every buff, debuff and mode the HUD can show for a hero (GDD 21.6), with icon, name and description,
 * so the status row can draw just icons and a tooltip can explain them (Left Alt shows the cursor).
 */
namespace StatusCatalog_AF
{
	/** The states the hero has right now: negative effects first, then debuffs, buffs and modes. */
	AFTERFORM_API TArray<FActiveStatus_AF> Gather(const AHeroCharacter_AF* Hero);

	/** Look and words of a negative effect (icon, name, color, what it does at this tier). */
	AFTERFORM_API FActiveStatus_AF DescribeEffect(EStatusEffect_AF Effect, int32 Tier);

	/** Roman numeral of a tier (the GDD names tiers I, II, III). */
	AFTERFORM_API const TCHAR* TierNumeral(int32 Tier);
}
