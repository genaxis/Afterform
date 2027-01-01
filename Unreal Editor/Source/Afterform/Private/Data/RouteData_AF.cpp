#include "Data/RouteData_AF.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

URouteData_AF::URouteData_AF()
{
	TempoBroken.Name = NSLOCTEXT("Afterform", "TempoBroken", "Broken");
	TempoBroken.Effect = NSLOCTEXT("Afterform", "TempoBrokenText", "No bonus, and Instability grows faster");

	TempoStable.Name = NSLOCTEXT("Afterform", "TempoStable", "Stable");
	TempoStable.Effect = NSLOCTEXT("Afterform", "TempoStableText", "Base rewards");

	TempoClean.Name = NSLOCTEXT("Afterform", "TempoClean", "Clean");
	TempoClean.Effect = NSLOCTEXT("Afterform", "TempoCleanText", "One option of a free reward is a rarity better");

	TempoStrong.Name = NSLOCTEXT("Afterform", "TempoStrong", "Strong");
	TempoStrong.Effect = NSLOCTEXT("Afterform", "TempoStrongText", "One more option in a free reward, and one a rarity better");

	TempoPerfect.Name = NSLOCTEXT("Afterform", "TempoPerfect", "Perfect");
	TempoPerfect.Effect = NSLOCTEXT("Afterform", "TempoPerfectText", "Free rewards use the best table, with one more option and one a rarity better");

	InstabilityStable.Name = NSLOCTEXT("Afterform", "UnstableStable", "Stable Zone");
	InstabilityStable.Effect = NSLOCTEXT("Afterform", "UnstableStableText", "Base rewards, normal pressure");

	InstabilityCracks.Name = NSLOCTEXT("Afterform", "UnstableCracks", "Cracks");
	InstabilityCracks.Effect = NSLOCTEXT("Afterform", "UnstableCracksText", "+10% Echoes, slightly better offers. Small invasions");
	InstabilityCracks.EchoScale = 1.1f;
	InstabilityCracks.RareBonus = 3;
	InstabilityCracks.Invasion.Interval = 120.0f;
	InstabilityCracks.Invasion.Commons = 2;

	InstabilityRift.Name = NSLOCTEXT("Afterform", "UnstableRift", "Rift");
	InstabilityRift.Effect = NSLOCTEXT("Afterform", "UnstableRiftText", "+20% Echoes, better offers. Invasions, negative effects build faster");
	InstabilityRift.EchoScale = 1.2f;
	InstabilityRift.RareBonus = 5;
	InstabilityRift.StatusScale = 1.2f;
	InstabilityRift.Invasion.Interval = 90.0f;
	InstabilityRift.Invasion.Commons = 3;
	InstabilityRift.Invasion.EliteChance = 0.35f;

	InstabilityChaos.Name = NSLOCTEXT("Afterform", "UnstableChaos", "Chaos");
	InstabilityChaos.Effect = NSLOCTEXT("Afterform", "UnstableChaosText", "+30% Echoes, better and cursed offers. Invasions with elites");
	InstabilityChaos.EchoScale = 1.3f;
	InstabilityChaos.RareBonus = 8;
	InstabilityChaos.CursedBonus = 10;
	InstabilityChaos.StatusScale = 1.35f;
	InstabilityChaos.Invasion.Interval = 60.0f;
	InstabilityChaos.Invasion.Commons = 3;
	InstabilityChaos.Invasion.EliteChance = 1.0f;

	InstabilityFormCollapse.Name = NSLOCTEXT("Afterform", "UnstableCollapse", "Collapse of Form");
	InstabilityFormCollapse.Effect = NSLOCTEXT("Afterform", "UnstableCollapseText", "+40% Echoes, cursed offers likely. Invasions, and the exit is defended");
	InstabilityFormCollapse.EchoScale = 1.4f;
	InstabilityFormCollapse.RareBonus = 8;
	InstabilityFormCollapse.CursedBonus = 30;
	InstabilityFormCollapse.StatusScale = 1.5f;
	InstabilityFormCollapse.Invasion.Interval = 45.0f;
	InstabilityFormCollapse.Invasion.Commons = 4;
	InstabilityFormCollapse.Invasion.EliteChance = 1.0f;
}

#if WITH_EDITOR
EDataValidationResult URouteData_AF::IsDataValid(FDataValidationContext& Context) const
{
	const uint32 PreviousErrors = Context.GetNumErrors();
	const EDataValidationResult ParentResult = Super::IsDataValid(Context);

	if (!(0 < StableTempo && StableTempo < CleanTempo && CleanTempo < StrongTempo
		&& StrongTempo < PerfectTempo && PerfectTempo <= MaxTempo))
	{
		Context.AddError(NSLOCTEXT("AfterformEditor", "RouteTempoThresholds",
			"Keep Tempo thresholds in this order: 0 < Stable Tempo < Clean Tempo < Strong Tempo < Perfect Tempo <= Max Tempo."));
	}

	if (StartTempo < 0 || StartTempo > MaxTempo)
	{
		Context.AddError(NSLOCTEXT("AfterformEditor", "RouteStartTempo",
			"Start Tempo must be between 0 and Max Tempo, inclusive."));
	}

	if (!FMath::IsFinite(MaxInstability) || !(0.0f < CracksThreshold && CracksThreshold < RiftThreshold
		&& RiftThreshold < DangerThreshold && DangerThreshold < FormCollapseThreshold
		&& FormCollapseThreshold <= MaxInstability))
	{
		Context.AddError(NSLOCTEXT("AfterformEditor", "RouteInstabilityThresholds",
			"Max Instability must be finite. Keep thresholds in this order: 0 < Cracks < Rift < Danger < Form Collapse <= Max Instability."));
	}

	if (!FMath::IsFinite(InvasionMaxRadius) || !(0.0f <= InvasionMinRadius && InvasionMinRadius <= InvasionMaxRadius))
	{
		Context.AddError(NSLOCTEXT("AfterformEditor", "RouteInvasionRadii",
			"Invasion radii must be finite and satisfy 0 <= Invasion Min Radius <= Invasion Max Radius."));
	}

	return ParentResult == EDataValidationResult::Invalid || Context.GetNumErrors() > PreviousErrors
		? EDataValidationResult::Invalid : EDataValidationResult::Valid;
}
#endif
