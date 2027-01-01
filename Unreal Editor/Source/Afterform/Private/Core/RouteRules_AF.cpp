#include "Core/RouteRules_AF.h"

#include "Data/GameData_AF.h"

namespace
{
	/** Looks up the configured Tempo row by its stable gameplay identity. */
	const FRouteLevelText_AF& GetTempoRow(ETempoLevel_AF Level)
	{
		const URouteData_AF* Route = GameData_AF::GetRoute();
		switch (Level)
		{
		case ETempoLevel_AF::Broken: return Route->TempoBroken;
		case ETempoLevel_AF::Clean: return Route->TempoClean;
		case ETempoLevel_AF::Strong: return Route->TempoStrong;
		case ETempoLevel_AF::Perfect: return Route->TempoPerfect;
		default: return Route->TempoStable;
		}
	}

	/** Looks up the configured Instability row by its stable gameplay identity. */
	const FInstabilityRow_AF& GetInstabilityRow(EInstabilityLevel_AF Level)
	{
		const URouteData_AF* Route = GameData_AF::GetRoute();
		switch (Level)
		{
		case EInstabilityLevel_AF::Cracks: return Route->InstabilityCracks;
		case EInstabilityLevel_AF::Rift: return Route->InstabilityRift;
		case EInstabilityLevel_AF::Chaos: return Route->InstabilityChaos;
		case EInstabilityLevel_AF::FormCollapse: return Route->InstabilityFormCollapse;
		default: return Route->InstabilityStable;
		}
	}
}

ETempoLevel_AF Route_AF::GetTempoLevel(int32 Tempo)
{
	const URouteData_AF* Route = GameData_AF::GetRoute();
	if (Tempo >= Route->PerfectTempo)
	{
		return ETempoLevel_AF::Perfect;
	}
	if (Tempo >= Route->StrongTempo)
	{
		return ETempoLevel_AF::Strong;
	}
	if (Tempo >= Route->CleanTempo)
	{
		return ETempoLevel_AF::Clean;
	}
	if (Tempo >= Route->StableTempo)
	{
		return ETempoLevel_AF::Stable;
	}
	return ETempoLevel_AF::Broken;
}

EInstabilityLevel_AF Route_AF::GetInstabilityLevel(float Instability)
{
	const URouteData_AF* Route = GameData_AF::GetRoute();
	if (Instability >= Route->FormCollapseThreshold)
	{
		return EInstabilityLevel_AF::FormCollapse;
	}
	if (Instability >= Route->DangerThreshold)
	{
		return EInstabilityLevel_AF::Chaos;
	}
	if (Instability >= Route->RiftThreshold)
	{
		return EInstabilityLevel_AF::Rift;
	}
	if (Instability >= Route->CracksThreshold)
	{
		return EInstabilityLevel_AF::Cracks;
	}
	return EInstabilityLevel_AF::Stable;
}

FText Route_AF::GetTempoName(ETempoLevel_AF Level)
{
	return GetTempoRow(Level).Name;
}

FText Route_AF::GetTempoEffect(ETempoLevel_AF Level)
{
	return GetTempoRow(Level).Effect;
}

FText Route_AF::GetInstabilityName(EInstabilityLevel_AF Level)
{
	return GetInstabilityRow(Level).Name;
}

FText Route_AF::GetInstabilityEffect(EInstabilityLevel_AF Level)
{
	return GetInstabilityRow(Level).Effect;
}

float Route_AF::GetEchoBonus(EInstabilityLevel_AF Level)
{
	return GetInstabilityRow(Level).EchoScale;
}

int32 Route_AF::GetRareBonus(EInstabilityLevel_AF Level)
{
	return GetInstabilityRow(Level).RareBonus;
}

int32 Route_AF::GetCursedBonus(EInstabilityLevel_AF Level)
{
	return GetInstabilityRow(Level).CursedBonus;
}

float Route_AF::GetStatusScale(EInstabilityLevel_AF Level)
{
	return GetInstabilityRow(Level).StatusScale;
}

FInvasion_AF Route_AF::GetInvasion(EInstabilityLevel_AF Level)
{
	return GetInstabilityRow(Level).Invasion;
}

float Route_AF::GetGrowthPerMinute(ETempoLevel_AF Tempo, bool bGoalDone)
{
	const URouteData_AF* Route = GameData_AF::GetRoute();
	const float Growth = bGoalDone ? Route->CompletedGoalGrowth : Route->OpenGoalGrowth;
	return Tempo == ETempoLevel_AF::Broken ? Growth * Route->BrokenGrowthScale : Growth;
}

int32 Route_AF::GetEnemyLimit(int32 Players)
{
	const URouteData_AF* Route = GameData_AF::GetRoute();
	return Route->SoloEnemyLimit + Route->ExtraPlayerEnemyLimit * (FMath::Clamp(Players, 1, 4) - 1);
}
