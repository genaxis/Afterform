#pragma once

#include "CoreMinimal.h"
#include "AbyssTypes_AF.generated.h"

/** World a portal leads to (GDD 5.10, 11.2). */
UENUM(BlueprintType)
enum class EPortalWorld_AF : uint8
{
	/** The world of the living: warm, stable. */
	Eydora,

	/** The world of the dead: cold, ash, bells. */
	Mnemora,

	/** The world of chaos: torn, unstable. */
	NarKael
};

/** Scenario of a portal; each has its own shape (GDD 5.10, 11.2). */
UENUM(BlueprintType)
enum class EPortalType_AF : uint8
{
	/** Circle: an open fight, a goal, base rewards. */
	Normal,

	/** Square: more elites, a stronger reward. */
	Elite,

	/** Triangle: trade, risky deals. */
	Merchant,

	/** Star: a stronger reward, maybe a trap. */
	Treasure,

	/** Rhombus: an unusual condition, story. */
	Event,

	/** Spiked circle: a strong gain with a negative condition. */
	Cursed,

	/** Circle with missing parts: unknown or damaged passage. No longer generated (owner, 2026-11-08: it promised nothing); kept for old data. */
	Broken,

	/** Torn circle: fast Instability, rare events. */
	Unstable
};

/** What walking through a portal does (GDD 11.1, 11.5). */
UENUM(BlueprintType)
enum class EPortalAction_AF : uint8
{
	/** From the Abyss into a dimension. */
	Enter,

	/** From a dimension straight into the next one. No longer made (owner, 2026-11-09: every dimension leads back to the Abyss); kept for old saves. */
	Deeper,

	/** Back to the Interworld: safe, the attempt ends. */
	Return,

	/** From the Interworld back into an unfinished attempt (GDD 23.14). */
	Resume,

	/** From the Interworld into the Heart of the Rift (GDD 26.4): an attempt of its own, opened by three Guardians. */
	FinalRift,
	/** From a dimension back into the Abyss after its goal (owner, 2026-11-09): there the team picks the next portal or the way home. */
	ToAbyss
};

/** The states of GDD 11.7 the prototype uses. */
UENUM(BlueprintType)
enum class EPortalState_AF : uint8
{
	/** Visible as a future choice, not available: its world has no dimension yet. */
	Silhouette,

	/** Open for interaction. */
	Active,

	/** Gathering energy while the players hold F. */
	Charging,

	/** The players are moving through. */
	Transition
};

/** Everything a portal promises (Afterform_GameData, sheet PORTAL DATA). */
USTRUCT(BlueprintType)
struct FPortalSpec_AF
{
	GENERATED_BODY()

	/** What walking through it does. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Abyss")
	EPortalAction_AF Action = EPortalAction_AF::Enter;

	/** World the portal leads to. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Abyss")
	EPortalWorld_AF World = EPortalWorld_AF::Eydora;

	/** Scenario of the portal. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Abyss")
	EPortalType_AF Type = EPortalType_AF::Normal;

	/** True when the portal can be entered now. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Abyss")
	bool bActive = false;

	/** Index of the dimension it opens (AbyssGenerator_AF::GetDimensionMap); below zero when there is none yet. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Abyss")
	int32 Dimension = -1;

	/** Risk, 1 to 5. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Abyss")
	int32 RiskTier = 1;

	/** Expected reward, 1 to 5. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Abyss")
	int32 RewardTier = 1;

	/** Instability added by choosing it. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Abyss")
	int32 InstabilityDelta = 0;

	/** True when the card hides its details (GDD 11.9: only broken and chaotic portals may). */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Abyss")
	bool bHidden = false;

	/** Seed of the portal: what it looks like. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Abyss")
	int32 Seed = 0;

	/** Number in the attempt of the dimension a Resume portal returns to. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Abyss")
	int32 Depth = 0;

	/** Place of an Abyss portal in its layout (FAbyssLayout_AF::Portals); -1 for exits and hub portals. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Abyss")
	int32 Site = -1;

	/** True for an Abyss portal the team has already gone through in this attempt: it stays dark, its card says so. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Abyss")
	bool bSpent = false;
};
