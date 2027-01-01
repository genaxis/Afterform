#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "RouteData_AF.generated.h"

/** Enemies and timing of one invasion at an Instability level. */
USTRUCT(BlueprintType)
struct FInvasion_AF
{
	GENERATED_BODY()

	/** Seconds between invasions. Zero disables invasions. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Invasions", meta = (ClampMin = "0"))
	float Interval = 0.0f;

	/** Number of common enemies. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Invasions", meta = (ClampMin = "0"))
	int32 Commons = 0;

	/** Probability of an additional elite. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Invasions", meta = (ClampMin = "0", ClampMax = "1"))
	float EliteChance = 0.0f;
};

/** Localized HUD label and tooltip for one route level. */
USTRUCT(BlueprintType)
struct FRouteLevelText_AF
{
	GENERATED_BODY()

	/** Name on the route scale. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Route")
	FText Name;

	/** Description of this level in the tooltip. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Route")
	FText Effect;
};

/** Rewards and pressure at one Instability level. */
USTRUCT(BlueprintType)
struct FInstabilityRow_AF : public FRouteLevelText_AF
{
	GENERATED_BODY()

	/** Reward multiplier for Echoes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Instability")
	float EchoScale = 1.0f;

	/** Roll points promoted to Rare. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Instability")
	int32 RareBonus = 0;

	/** Roll points added to the cursed slot. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Instability")
	int32 CursedBonus = 0;

	/** Enemy negative status buildup multiplier. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Instability")
	float StatusScale = 1.0f;

	/** Invasion timing and composition at this level. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Instability")
	FInvasion_AF Invasion;
};

/** Transition Tempo and Route Instability (GDD 9.7–9.9, ECONOMY 19.19). */
UCLASS(BlueprintType)
class AFTERFORM_API URouteData_AF : public UDataAsset
{
	GENERATED_BODY()

public:
	URouteData_AF();

#if WITH_EDITOR
	/** Checks that all route levels and invasion distances are usable. */
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif

	/** Tempo at the start of a new attempt. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Tempo")
	int32 StartTempo = 20;

	/** Upper bound of the Tempo scale. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Tempo", meta = (ClampMin = "1"))
	int32 MaxTempo = 100;

	/** Lowest Tempo that grants the Stable level. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Tempo")
	int32 StableTempo = 20;

	/** Lowest Tempo that grants the Clean level. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Tempo")
	int32 CleanTempo = 40;

	/** Lowest Tempo that grants the Strong level. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Tempo")
	int32 StrongTempo = 60;

	/** Lowest Tempo that grants the Perfect level. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Tempo")
	int32 PerfectTempo = 80;

	/** Tempo gained for a fast goal. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Tempo")
	int32 TempoFastGoal = 15;

	/** Tempo gained for finishing the goal after a dangerous portal. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Tempo")
	int32 TempoRiskyPortal = 12;

	/** Tempo gained for finishing the goal without falling. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Tempo")
	int32 TempoNoFall = 10;

	/** Tempo gained for finishing the goal without spending a second chance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Tempo")
	int32 TempoNoSecondChance = 10;

	/** Tempo change after avoiding an open goal. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Tempo")
	int32 TempoAvoidedGoal = -8;

	/** Tempo change on crossing into Chaos. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Tempo")
	int32 TempoDangerCrossed = -10;

	/** Tempo change for another fall in the same dimension. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Tempo")
	int32 TempoRepeatedFall = -15;

	/** Latest goal completion that qualifies as fast, in seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Tempo")
	float FastGoalSeconds = 300.0f;

	/** Seconds an open goal can wait before the avoided-goal penalty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Tempo")
	float AvoidedGoalSeconds = 600.0f;

	/** Lowest portal risk tier that qualifies as dangerous. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Tempo")
	int32 RiskyPortalTier = 3;

	/** Upper bound of the Instability scale. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Instability", meta = (ClampMin = "1"))
	float MaxInstability = 100.0f;

	/** Lowest Instability that enters Cracks. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Instability")
	float CracksThreshold = 26.0f;

	/** Lowest Instability that enters Rift. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Instability")
	float RiftThreshold = 51.0f;

	/** Lowest Instability that enters Chaos. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Instability")
	float DangerThreshold = 76.0f;

	/** Lowest Instability that enters FormCollapse. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Instability")
	float FormCollapseThreshold = 91.0f;

	/** Instability added by a first fall. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Instability")
	float FallInstability = 5.0f;

	/** Instability added by a subsequent fall in the dimension. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Instability")
	float RepeatedFallInstability = 10.0f;

	/** Instability per minute while the goal is open. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Instability")
	float OpenGoalGrowth = 1.5f;

	/** Instability per minute after goal completion. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Instability")
	float CompletedGoalGrowth = 3.0f;

	/** Growth multiplier at Broken Tempo. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Instability")
	float BrokenGrowthScale = 1.5f;

	/** Instability the merchant removes and minimum required for the offer. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Instability")
	float StabilizeAmount = 10.0f;

	/** Base price of the merchant stabilization service. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Instability")
	int32 StabilizePrice = 130;

	/** Minimum horizontal spawn distance from the hero or exit, in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Invasions")
	float InvasionMinRadius = 2000.0f;

	/** Maximum horizontal spawn distance from the hero or exit, in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Invasions")
	float InvasionMaxRadius = 3200.0f;

	/** Distance in cm at which active enemies count towards the limit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Invasions")
	float InvasionNearRadius = 6000.0f;

	/** Maximum difference in elevation in cm for an invasion spawn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Invasions")
	float InvasionLevelGap = 1000.0f;

	/** Active enemy cap for a single player. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Invasions")
	int32 SoloEnemyLimit = 14;

	/** Additional active enemies allowed per additional player. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Invasions")
	int32 ExtraPlayerEnemyLimit = 4;

	/** HUD text at Broken Tempo. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Tempo")
	FRouteLevelText_AF TempoBroken;

	/** HUD text at Stable Tempo. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Tempo")
	FRouteLevelText_AF TempoStable;

	/** HUD text at Clean Tempo. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Tempo")
	FRouteLevelText_AF TempoClean;

	/** HUD text at Strong Tempo. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Tempo")
	FRouteLevelText_AF TempoStrong;

	/** HUD text at Perfect Tempo. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Tempo")
	FRouteLevelText_AF TempoPerfect;

	/** HUD text, rewards and pressure at Stable Instability. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Instability")
	FInstabilityRow_AF InstabilityStable;

	/** HUD text, rewards and pressure at Cracks Instability. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Instability")
	FInstabilityRow_AF InstabilityCracks;

	/** HUD text, rewards and pressure at Rift Instability. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Instability")
	FInstabilityRow_AF InstabilityRift;

	/** HUD text, rewards and pressure at Chaos Instability. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Instability")
	FInstabilityRow_AF InstabilityChaos;

	/** HUD text, rewards and pressure at FormCollapse Instability. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Instability")
	FInstabilityRow_AF InstabilityFormCollapse;
};
