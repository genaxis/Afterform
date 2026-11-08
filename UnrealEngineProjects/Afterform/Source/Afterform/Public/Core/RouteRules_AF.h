#pragma once

#include "CoreMinimal.h"

/** Levels of the Transition Tempo: how cleanly the team moves (GDD 9.7). Each level keeps the gifts of the ones below. */
enum class ETempoLevel_AF : uint8
{
	/** 0-19: no bonus, and Instability grows faster. */
	Broken,

	/** 20-39: base rewards. */
	Stable,

	/** 40-59: one option of a free choice is a rarity better. */
	Clean,

	/** 60-79: one more option in a free choice. */
	Strong,

	/** 80 and more: the table of a perfect tempo. */
	Perfect
};

/** Levels of Route Instability: the pressure of the route (ECONOMY 19.8). */
enum class EInstabilityLevel_AF : uint8
{
	/** 0-25: base rewards, normal pressure. */
	Stable,

	/** 26-50: small invasions. */
	Cracks,

	/** 51-75: elites may come, negative effects build faster. */
	Rift,

	/** 76-90: elites come, strong pressure. */
	Chaos,

	/** 91 and more: the exit itself is defended. */
	FormCollapse
};

/** What one invasion brings at a level of Instability. */
struct FInvasion_AF
{
	/** Seconds between invasions; 0 = none at this level. */
	float Interval = 0.0f;

	/** Common enemies of one invasion. */
	int32 Commons = 0;

	/** Chance of an elite among them, 0..1. */
	float EliteChance = 0.0f;
};

/** Numbers of Tempo and Instability. Values: GDD 9.7, 9.8; Afterform_GameData, sheet ECONOMY, 19.19. */
namespace Route_AF
{
	/** Tempo of a new attempt: the bottom of the Stable level, so a clean start owes nothing. */
	inline constexpr int32 StartTempo = 20;

	/** Top of the scales. */
	inline constexpr int32 MaxTempo = 100;
	inline constexpr float MaxInstability = 100.0f;

	/** What moves the Tempo (GDD 9.7). */
	inline constexpr int32 TempoFastGoal = 15;
	inline constexpr int32 TempoRiskyPortal = 12;
	inline constexpr int32 TempoNoFall = 10;
	inline constexpr int32 TempoNoSecondChance = 10;
	inline constexpr int32 TempoAvoidedGoal = -8;
	inline constexpr int32 TempoDangerCrossed = -10;
	inline constexpr int32 TempoRepeatedFall = -15;

	/** A goal done within this many seconds counts as fast. */
	inline constexpr float FastGoalSeconds = 300.0f;

	/** A goal open for this many seconds counts as avoided. */
	inline constexpr float AvoidedGoalSeconds = 600.0f;

	/** Risk of a portal from which it counts as dangerous. */
	inline constexpr int32 RiskyPortalTier = 3;

	/** Instability from which crossing counts as the dangerous threshold of GDD 9.7. */
	inline constexpr float DangerThreshold = 76.0f;

	/** Instability of a fall and of a repeated fall in one dimension (GDD 9.8). */
	inline constexpr float FallInstability = 5.0f;
	inline constexpr float RepeatedFallInstability = 10.0f;

	/** The service of a shop (ECONOMY 19.11.3); it stands in the shop from this value. */
	inline constexpr float StabilizeAmount = 10.0f;
	inline constexpr int32 StabilizePrice = 130;

	/** Radius (cm) around a hero or an exit where an invasion comes through, and the distance at which enemies count as near it. */
	inline constexpr float InvasionMinRadius = 2000.0f;
	inline constexpr float InvasionMaxRadius = 3200.0f;
	inline constexpr float InvasionNearRadius = 6000.0f;

	/** Actor tag of invaders: the owner cannot say it, because an AI controller becomes the owner of its pawn. */
	inline constexpr const TCHAR* InvaderTag = TEXT("Invader");

	/** Largest difference in height (cm) of an invasion's ground: a roof above the hero is not the place of a fight. */
	inline constexpr float InvasionLevelGap = 1000.0f;

	/** Level of a Tempo value. */
	AFTERFORM_API ETempoLevel_AF GetTempoLevel(int32 Tempo);

	/** Level of an Instability value. */
	AFTERFORM_API EInstabilityLevel_AF GetInstabilityLevel(float Instability);

	/** Name of a Tempo level. */
	AFTERFORM_API FText GetTempoName(ETempoLevel_AF Level);

	/** What a Tempo level gives, for the tooltip. */
	AFTERFORM_API FText GetTempoEffect(ETempoLevel_AF Level);

	/** Name of an Instability level. */
	AFTERFORM_API FText GetInstabilityName(EInstabilityLevel_AF Level);

	/** What an Instability level does, for the tooltip. */
	AFTERFORM_API FText GetInstabilityEffect(EInstabilityLevel_AF Level);

	/** Multiplier of Echoes (ECONOMY 19.8). */
	AFTERFORM_API float GetEchoBonus(EInstabilityLevel_AF Level);

	/** Points of a rarity roll that go up to Rare (ECONOMY 19.8). */
	AFTERFORM_API int32 GetRareBonus(EInstabilityLevel_AF Level);

	/** Points added to the cursed slot (ECONOMY 19.8). */
	AFTERFORM_API int32 GetCursedBonus(EInstabilityLevel_AF Level);

	/** Multiplier of the negative effects of enemy attacks (GDD 15.7: composition and pressure, never health). */
	AFTERFORM_API float GetStatusScale(EInstabilityLevel_AF Level);

	/** Instability a minute: slow while the goal is open, faster in the final phase (GDD 26.2) and on a broken Tempo. */
	AFTERFORM_API float GetGrowthPerMinute(ETempoLevel_AF Tempo, bool bGoalDone);

	/** What invasions bring at a level. */
	AFTERFORM_API FInvasion_AF GetInvasion(EInstabilityLevel_AF Level);

	/** Hard limit of active enemies around a team (GDD 15.6). */
	AFTERFORM_API int32 GetEnemyLimit(int32 Players);
}
