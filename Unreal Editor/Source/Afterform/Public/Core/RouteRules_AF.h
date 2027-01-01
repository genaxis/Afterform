#pragma once

#include "CoreMinimal.h"
#include "Data/RouteData_AF.h"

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

/** Gameplay queries for Transition Tempo and Route Instability. */
namespace Route_AF
{
	/** Actor tag of invaders: the owner cannot say it, because an AI controller becomes the owner of its pawn. */
	inline constexpr const TCHAR* InvaderTag = TEXT("Invader");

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
