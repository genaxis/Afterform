#include "Core/RouteRules_AF.h"

ETempoLevel_AF Route_AF::GetTempoLevel(int32 Tempo)
{
	return Tempo >= 80 ? ETempoLevel_AF::Perfect : Tempo >= 60 ? ETempoLevel_AF::Strong : Tempo >= 40 ? ETempoLevel_AF::Clean : Tempo >= 20 ? ETempoLevel_AF::Stable : ETempoLevel_AF::Broken;
}

EInstabilityLevel_AF Route_AF::GetInstabilityLevel(float Instability)
{
	return Instability >= 91.0f ? EInstabilityLevel_AF::FormCollapse : Instability >= DangerThreshold ? EInstabilityLevel_AF::Chaos
		: Instability >= 51.0f ? EInstabilityLevel_AF::Rift : Instability >= 26.0f ? EInstabilityLevel_AF::Cracks : EInstabilityLevel_AF::Stable;
}

FText Route_AF::GetTempoName(ETempoLevel_AF Level)
{
	switch (Level)
	{
	case ETempoLevel_AF::Perfect:
		return NSLOCTEXT("Afterform", "TempoPerfect", "Perfect");
	case ETempoLevel_AF::Strong:
		return NSLOCTEXT("Afterform", "TempoStrong", "Strong");
	case ETempoLevel_AF::Clean:
		return NSLOCTEXT("Afterform", "TempoClean", "Clean");
	case ETempoLevel_AF::Broken:
		return NSLOCTEXT("Afterform", "TempoBroken", "Broken");
	default:
		return NSLOCTEXT("Afterform", "TempoStable", "Stable");
	}
}

FText Route_AF::GetTempoEffect(ETempoLevel_AF Level)
{
	switch (Level)
	{
	case ETempoLevel_AF::Perfect:
		return NSLOCTEXT("Afterform", "TempoPerfectText", "Free rewards use the best table, with one more option and one a rarity better");
	case ETempoLevel_AF::Strong:
		return NSLOCTEXT("Afterform", "TempoStrongText", "One more option in a free reward, and one a rarity better");
	case ETempoLevel_AF::Clean:
		return NSLOCTEXT("Afterform", "TempoCleanText", "One option of a free reward is a rarity better");
	case ETempoLevel_AF::Broken:
		return NSLOCTEXT("Afterform", "TempoBrokenText", "No bonus, and Instability grows faster");
	default:
		return NSLOCTEXT("Afterform", "TempoStableText", "Base rewards");
	}
}

FText Route_AF::GetInstabilityName(EInstabilityLevel_AF Level)
{
	switch (Level)
	{
	case EInstabilityLevel_AF::FormCollapse:
		return NSLOCTEXT("Afterform", "UnstableCollapse", "Collapse of Form");
	case EInstabilityLevel_AF::Chaos:
		return NSLOCTEXT("Afterform", "UnstableChaos", "Chaos");
	case EInstabilityLevel_AF::Rift:
		return NSLOCTEXT("Afterform", "UnstableRift", "Rift");
	case EInstabilityLevel_AF::Cracks:
		return NSLOCTEXT("Afterform", "UnstableCracks", "Cracks");
	default:
		return NSLOCTEXT("Afterform", "UnstableStable", "Stable Zone");
	}
}

FText Route_AF::GetInstabilityEffect(EInstabilityLevel_AF Level)
{
	switch (Level)
	{
	case EInstabilityLevel_AF::FormCollapse:
		return NSLOCTEXT("Afterform", "UnstableCollapseText", "+40% Echoes, cursed offers likely. Invasions, and the exit is defended");
	case EInstabilityLevel_AF::Chaos:
		return NSLOCTEXT("Afterform", "UnstableChaosText", "+30% Echoes, better and cursed offers. Invasions with elites");
	case EInstabilityLevel_AF::Rift:
		return NSLOCTEXT("Afterform", "UnstableRiftText", "+20% Echoes, better offers. Invasions, negative effects build faster");
	case EInstabilityLevel_AF::Cracks:
		return NSLOCTEXT("Afterform", "UnstableCracksText", "+10% Echoes, slightly better offers. Small invasions");
	default:
		return NSLOCTEXT("Afterform", "UnstableStableText", "Base rewards, normal pressure");
	}
}

float Route_AF::GetEchoBonus(EInstabilityLevel_AF Level)
{
	return 1.0f + 0.1f * (int32)Level;
}

int32 Route_AF::GetRareBonus(EInstabilityLevel_AF Level)
{
	static const int32 Bonus[] = { 0, 3, 5, 8, 8 };
	return Bonus[(int32)Level];
}

int32 Route_AF::GetCursedBonus(EInstabilityLevel_AF Level)
{
	static const int32 Bonus[] = { 0, 0, 0, 10, 30 };
	return Bonus[(int32)Level];
}

float Route_AF::GetStatusScale(EInstabilityLevel_AF Level)
{
	static const float Scale[] = { 1.0f, 1.0f, 1.2f, 1.35f, 1.5f };
	return Scale[(int32)Level];
}

float Route_AF::GetGrowthPerMinute(ETempoLevel_AF Tempo, bool bGoalDone)
{
	return (bGoalDone ? 3.0f : 1.5f) * (Tempo == ETempoLevel_AF::Broken ? 1.5f : 1.0f);
}

FInvasion_AF Route_AF::GetInvasion(EInstabilityLevel_AF Level)
{
	switch (Level)
	{
	case EInstabilityLevel_AF::Cracks:
		return { 120.0f, 2, 0.0f };
	case EInstabilityLevel_AF::Rift:
		return { 90.0f, 3, 0.35f };
	case EInstabilityLevel_AF::Chaos:
		return { 60.0f, 3, 1.0f };
	case EInstabilityLevel_AF::FormCollapse:
		return { 45.0f, 4, 1.0f };
	default:
		return FInvasion_AF();
	}
}

int32 Route_AF::GetEnemyLimit(int32 Players)
{
	return 14 + 4 * (FMath::Clamp(Players, 1, 4) - 1);
}
