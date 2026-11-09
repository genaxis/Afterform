#pragma once

#include "CoreMinimal.h"

class UProfileSave_AF;

/** What a profile counts (FProfileStats_AF); sent as a byte from the server to a player's own machine. */
enum class EStat_AF : uint8
{
	/** An enemy this player finished (a common one). */
	EnemyDefeated,

	/** An elite this player finished (counts as an enemy too). */
	EliteDefeated,

	/** A boss this player finished (counts as an enemy too). */
	BossDefeated,

	/** The hero's health ran out. */
	Death,

	/** The goal of a dimension was reached. */
	DimensionCleared,

	/** A portal of the Abyss was passed. */
	PortalEntered,

	/** An artifact was taken. */
	ArtifactTaken,

	/** Echoes were earned (Amount = how many). */
	EchoesEarned
};

/** One achievement: what it is called, what it asks, and how much of its counter it needs. */
struct FAchievement_AF
{
	/** Id kept in the profile (never renamed: profiles keep it). */
	FName Id;

	/** Name and what it asks, for the profile page. */
	FText Name;
	FText Description;

	/** How much of its counter it needs. */
	int32 Goal = 1;
};

/**
 * The achievements of a profile (owner, 2026-11-09: profiles collect statistics of everything, achievements among them).
 * Each one reads one counter of the profile; Update gives every reached one to the profile. They live in the profile only:
 * the store's achievements need the game's own store page (a later step).
 */
namespace Achievements_AF
{
	/** Every achievement, in the order the profile page lists them. */
	AFTERFORM_API const TArray<FAchievement_AF>& GetAll();

	/** The counter an achievement reads, as the profile has it now. */
	AFTERFORM_API int32 GetProgress(const UProfileSave_AF* Profile, FName Id);

	/** Gives the profile every achievement it has reached and does not have yet; returns the new ones. */
	AFTERFORM_API TArray<const FAchievement_AF*> Update(UProfileSave_AF* Profile);

	/** Adds one event to the statistics of a profile (no achievements: Update does that). */
	AFTERFORM_API void AddStat(UProfileSave_AF* Profile, EStat_AF Stat, int32 Amount);
}
