#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "World/AbyssTypes_AF.h"
#include "DimensionData_AF.generated.h"

class UWorld;

/** One dimension of the game: a place a portal leads to. */
USTRUCT(BlueprintType)
struct FDimensionRow_AF
{
	GENERATED_BODY()

	/** The number of the dimension. Saves and portals keep it, so a number once given never changes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Dimensions", meta = (ClampMin = "0"))
	int32 Index = 0;

	/** Name on the portal's card and on the goal panel. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Dimensions")
	FText Name;

	/** The map of the dimension (it must also stand in MapsToCook of DefaultGame.ini). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Dimensions")
	TSoftObjectPtr<UWorld> Map;

	/** The world the dimension belongs to: portals of that world lead here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Dimensions")
	EPortalWorld_AF World = EPortalWorld_AF::Eydora;

	/** True when the portals of the Abyss may lead here. False for a place with a way of its own (the Heart of the Rift). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Dimensions")
	bool bInDraw = true;
};

/** The name of one world. */
USTRUCT(BlueprintType)
struct FPortalWorldRow_AF
{
	GENERATED_BODY()

	/** The world. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Dimensions")
	EPortalWorld_AF World = EPortalWorld_AF::Eydora;

	/** Its name on cards. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Dimensions")
	FText Name;
};

/** One type of portal: what its card promises and what it changes in its dimension (GDD 11.2; GameData, sheet PORTAL DATA). */
USTRUCT(BlueprintType)
struct FPortalTypeRow_AF
{
	GENERATED_BODY()

	/** The type. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Portals")
	EPortalType_AF Type = EPortalType_AF::Normal;

	/** Its name on cards. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Portals")
	FText Name;

	/** The one line of its effect on the card and the goal panel (empty = it promises nothing special). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Portals")
	FText Effect;

	/** Risk, 1 to 5. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Portals", meta = (ClampMin = "1", ClampMax = "5"))
	int32 Risk = 1;

	/** Expected reward, 1 to 5. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Portals", meta = (ClampMin = "1", ClampMax = "5"))
	int32 Reward = 1;

	/** Instability added by choosing it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Portals", meta = (ClampMin = "0"))
	int32 Instability = 0;

	/** How often the Abyss draws this type for its extra portals, against the weights of the others (0 = never drawn this way). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Portals", meta = (ClampMin = "0"))
	int32 DrawWeight = 0;

	/** Echoes earned in its dimension are multiplied by this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Portals|Effect", meta = (ClampMin = "0.0"))
	float EchoesScale = 1.0f;

	/** More artifacts in the free choice after the goal. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Portals|Effect", meta = (ClampMin = "0"))
	int32 ExtraChoices = 0;

	/** Shop prices in its dimension are multiplied by this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Portals|Effect", meta = (ClampMin = "0.0"))
	float PriceScale = 1.0f;

	/** More artifact shelves in the shop. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Portals|Effect", meta = (ClampMin = "0"))
	int32 ExtraShelves = 0;

	/** The health of ordinary enemies in its dimension is multiplied by this; above 1 they are also Empowered. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Portals|Effect", meta = (ClampMin = "0.1"))
	float EnemyHealthScale = 1.0f;
};

/**
 * The dimensions, the worlds and the types of portals (GDD 10, 11; the document of the numbers is Afterform_GameData,
 * sheet PORTAL DATA). Data layer: one asset, /Game/Afterform/Data/DA_Dimensions, made by Utilities/CreateGameConfigs.py and
 * edited in the editor. A new dimension is a row here (a new number, its map, its world) and its map in MapsToCook.
 */
UCLASS(BlueprintType, Const)
class AFTERFORM_API UDimensionData_AF : public UDataAsset
{
	GENERATED_BODY()

public:
	UDimensionData_AF();

	/** Every dimension. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Dimensions")
	TArray<FDimensionRow_AF> Dimensions;

	/** Name shown for a portal that leads nowhere yet. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Dimensions")
	FText NoDimensionName;

	/** The names of the worlds. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Dimensions")
	TArray<FPortalWorldRow_AF> Worlds;

	/** The types of portals. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Portals")
	TArray<FPortalTypeRow_AF> Types;

	/** The row of a dimension; null when no dimension has this number. */
	const FDimensionRow_AF* FindDimension(int32 Index) const;

	/** The numbers of the dimensions the Abyss may lead to, in the order of the list. */
	TArray<int32> GetDrawn() const;

	/** The numbers of the drawn dimensions of one world, in the order of the list. */
	TArray<int32> GetDrawnOf(EPortalWorld_AF World) const;

	/** The row of a portal type (a row of plain values when the list has none). */
	const FPortalTypeRow_AF& FindType(EPortalType_AF Type) const;

	/** The name of a world. */
	FText GetWorldName(EPortalWorld_AF World) const;
};
