#pragma once

#include "CoreMinimal.h"
#include "Core/Artifacts_AF.h"
#include "Engine/DataAsset.h"
#include "World/AbyssTypes_AF.h"
#include "EconomyData_AF.generated.h"

/** Who pays a reward: the rows of ECONOMY 19.5. */
UENUM(BlueprintType)
enum class ERewardSource_AF : uint8
{
	/** Any enemy that is none of the others. */
	Common,

	/** An elite of the bestiary. */
	Elite,

	/** A mini-boss. */
	MiniBoss,

	/** The boss of a dimension. */
	Boss,

	/** A Dimension Guardian. */
	Guardian,

	/** The goal of a dimension (ECONOMY 19.9.4). */
	Goal
};

/** One row of the reward table: what one source pays to a player. */
USTRUCT(BlueprintType)
struct FRewardRow_AF
{
	GENERATED_BODY()

	/** Who pays. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Economy")
	ERewardSource_AF Source = ERewardSource_AF::Common;

	/** Chance that this source pays anything at all (1 = always). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Economy", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Chance = 1.0f;

	/** Echoes, the least. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Economy", meta = (ClampMin = "0"))
	int32 EchoesMin = 0;

	/** Echoes, the most. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Economy", meta = (ClampMin = "0"))
	int32 EchoesMax = 0;

	/** Chance of getting Memories. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Economy", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MemoriesChance = 0.0f;

	/** Memories, the least. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Economy", meta = (ClampMin = "0"))
	int32 MemoriesMin = 0;

	/** Memories, the most. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Economy", meta = (ClampMin = "0"))
	int32 MemoriesMax = 0;

	/** Sparks that always come. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Economy", meta = (ClampMin = "0"))
	int32 Sparks = 0;

	/** Chance of one more Spark. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Economy", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ExtraSparkChance = 0.0f;

	/** Chance of getting Seals. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Economy", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SealsChance = 0.0f;

	/** Seals, the least. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Economy", meta = (ClampMin = "0"))
	int32 SealsMin = 0;

	/** Seals, the most. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Economy", meta = (ClampMin = "0"))
	int32 SealsMax = 0;
};

/** The rarity row of the goals reached through one type of portal (ECONOMY 19.6). */
USTRUCT(BlueprintType)
struct FPortalOdds_AF
{
	GENERATED_BODY()

	/** The type of the portal. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Economy")
	EPortalType_AF Portal = EPortalType_AF::Normal;

	/** Its row. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Economy")
	FRarityOdds_AF Odds;
};

/**
 * The numbers of the reward economy (GDD 19; the document of these numbers is Afterform_GameData, sheet ECONOMY).
 * Data layer: one asset, /Game/Afterform/Data/DA_Economy, made by Utilities/CreateGameConfigs.py and edited in the editor.
 * The game logic (Artifacts_AF) only reads it; a change of a number never needs a change of code.
 */
UCLASS(BlueprintType, Const)
class AFTERFORM_API UEconomyData_AF : public UDataAsset
{
	GENERATED_BODY()

public:
	UEconomyData_AF();

	/** What each source pays (ECONOMY 19.5, 19.9.4, 19.9.7). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Economy")
	TArray<FRewardRow_AF> Rewards;

	/** Rarity row of the goal of a culmination (the boss): it wins over every other row. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Economy")
	FRarityOdds_AF BossOdds;

	/** Rarity row of a goal reached at Perfect Tempo: it wins over the portal's row. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Economy")
	FRarityOdds_AF PerfectTempoOdds;

	/** Rarity rows by the type of the entered portal; a type without a row uses the row of the Normal portal. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Economy")
	TArray<FPortalOdds_AF> PortalOdds;

	/** Share of the run's currencies that stays after a defeat (GDD 19.2); Seals always stay. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Economy", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DefeatKeeps = 0.25f;

	/** The row of one source (an empty row when the table has none). */
	const FRewardRow_AF& FindReward(ERewardSource_AF Source) const;

	/** The rarity row of a portal type (the Normal row when the type has none). */
	const FRarityOdds_AF& FindPortalOdds(EPortalType_AF Portal) const;
};
