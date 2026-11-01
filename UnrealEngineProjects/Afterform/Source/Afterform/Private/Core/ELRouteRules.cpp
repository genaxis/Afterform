#include "Core/ELRouteRules.h"

EELTempoLevel ELRoute::GetTempoLevel(int32 Tempo)
{
	return Tempo >= 80 ? EELTempoLevel::Perfect : Tempo >= 60 ? EELTempoLevel::Strong : Tempo >= 40 ? EELTempoLevel::Clean : Tempo >= 20 ? EELTempoLevel::Stable : EELTempoLevel::Broken;
}

EELInstabilityLevel ELRoute::GetInstabilityLevel(float Instability)
{
	return Instability >= 91.0f ? EELInstabilityLevel::FormCollapse : Instability >= DangerThreshold ? EELInstabilityLevel::Chaos
		: Instability >= 51.0f ? EELInstabilityLevel::Rift : Instability >= 26.0f ? EELInstabilityLevel::Cracks : EELInstabilityLevel::Stable;
}

FText ELRoute::GetTempoName(EELTempoLevel Level)
{
	switch (Level)
	{
	case EELTempoLevel::Perfect:
		return NSLOCTEXT("Afterform", "TempoPerfect", "Perfect");
	case EELTempoLevel::Strong:
		return NSLOCTEXT("Afterform", "TempoStrong", "Strong");
	case EELTempoLevel::Clean:
		return NSLOCTEXT("Afterform", "TempoClean", "Clean");
	case EELTempoLevel::Broken:
		return NSLOCTEXT("Afterform", "TempoBroken", "Broken");
	default:
		return NSLOCTEXT("Afterform", "TempoStable", "Stable");
	}
}

FText ELRoute::GetTempoEffect(EELTempoLevel Level)
{
	switch (Level)
	{
	case EELTempoLevel::Perfect:
		return NSLOCTEXT("Afterform", "TempoPerfectText", "Free rewards use the best table, with one more option and one a rarity better");
	case EELTempoLevel::Strong:
		return NSLOCTEXT("Afterform", "TempoStrongText", "One more option in a free reward, and one a rarity better");
	case EELTempoLevel::Clean:
		return NSLOCTEXT("Afterform", "TempoCleanText", "One option of a free reward is a rarity better");
	case EELTempoLevel::Broken:
		return NSLOCTEXT("Afterform", "TempoBrokenText", "No bonus, and Instability grows faster");
	default:
		return NSLOCTEXT("Afterform", "TempoStableText", "Base rewards");
	}
}

FText ELRoute::GetInstabilityName(EELInstabilityLevel Level)
{
	switch (Level)
	{
	case EELInstabilityLevel::FormCollapse:
		return NSLOCTEXT("Afterform", "UnstableCollapse", "Collapse of Form");
	case EELInstabilityLevel::Chaos:
		return NSLOCTEXT("Afterform", "UnstableChaos", "Chaos");
	case EELInstabilityLevel::Rift:
		return NSLOCTEXT("Afterform", "UnstableRift", "Rift");
	case EELInstabilityLevel::Cracks:
		return NSLOCTEXT("Afterform", "UnstableCracks", "Cracks");
	default:
		return NSLOCTEXT("Afterform", "UnstableStable", "Stable Zone");
	}
}

FText ELRoute::GetInstabilityEffect(EELInstabilityLevel Level)
{
	switch (Level)
	{
	case EELInstabilityLevel::FormCollapse:
		return NSLOCTEXT("Afterform", "UnstableCollapseText", "+40% Echoes, cursed offers likely. Invasions, and the exit is defended");
	case EELInstabilityLevel::Chaos:
		return NSLOCTEXT("Afterform", "UnstableChaosText", "+30% Echoes, better and cursed offers. Invasions with elites");
	case EELInstabilityLevel::Rift:
		return NSLOCTEXT("Afterform", "UnstableRiftText", "+20% Echoes, better offers. Invasions, negative effects build faster");
	case EELInstabilityLevel::Cracks:
		return NSLOCTEXT("Afterform", "UnstableCracksText", "+10% Echoes, slightly better offers. Small invasions");
	default:
		return NSLOCTEXT("Afterform", "UnstableStableText", "Base rewards, normal pressure");
	}
}

float ELRoute::GetEchoBonus(EELInstabilityLevel Level)
{
	return 1.0f + 0.1f * (int32)Level;
}

int32 ELRoute::GetRareBonus(EELInstabilityLevel Level)
{
	static const int32 Bonus[] = { 0, 3, 5, 8, 8 };
	return Bonus[(int32)Level];
}

int32 ELRoute::GetCursedBonus(EELInstabilityLevel Level)
{
	static const int32 Bonus[] = { 0, 0, 0, 10, 30 };
	return Bonus[(int32)Level];
}

float ELRoute::GetStatusScale(EELInstabilityLevel Level)
{
	static const float Scale[] = { 1.0f, 1.0f, 1.2f, 1.35f, 1.5f };
	return Scale[(int32)Level];
}

float ELRoute::GetGrowthPerMinute(EELTempoLevel Tempo, bool bGoalDone)
{
	return (bGoalDone ? 3.0f : 1.5f) * (Tempo == EELTempoLevel::Broken ? 1.5f : 1.0f);
}

FELInvasion ELRoute::GetInvasion(EELInstabilityLevel Level)
{
	switch (Level)
	{
	case EELInstabilityLevel::Cracks:
		return { 120.0f, 2, 0.0f };
	case EELInstabilityLevel::Rift:
		return { 90.0f, 3, 0.35f };
	case EELInstabilityLevel::Chaos:
		return { 60.0f, 3, 1.0f };
	case EELInstabilityLevel::FormCollapse:
		return { 45.0f, 4, 1.0f };
	default:
		return FELInvasion();
	}
}

int32 ELRoute::GetEnemyLimit(int32 Players)
{
	return 14 + 4 * (FMath::Clamp(Players, 1, 4) - 1);
}
