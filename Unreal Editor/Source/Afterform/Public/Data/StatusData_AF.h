#pragma once

#include "CoreMinimal.h"
#include "Core/Types_AF.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "StatusData_AF.generated.h"

/** How the HUD frames a status in the status row. */
UENUM(BlueprintType)
enum class EStatusKind_AF : uint8
{
	Buff,
	Debuff,
	Mode
};

/** The icon, text and color of one HUD status (GDD 21.6). */
USTRUCT(BlueprintType)
struct AFTERFORM_API FStatusLook_AF
{
	GENERATED_BODY()

	/** Icon name (T_Icon_<Icon>). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Status")
	FName Icon;

	/** Title shown in the tooltip. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Status")
	FText Name;

	/** Tooltip text, or the tier I format for a tiered effect. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Status")
	FText Description;

	/** Color of the status in the HUD. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Status")
	FLinearColor Color = FLinearColor::White;
};

/** Presentation of a status the hero has while carrying a gameplay tag. */
USTRUCT(BlueprintType)
struct AFTERFORM_API FTaggedStatusLook_AF
{
	GENERATED_BODY()

	/** Tag that makes this state visible. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Status")
	FGameplayTag Tag;

	/** What the HUD draws and says about this state. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Status")
	FStatusLook_AF Look;

	/** Frame style in the status row. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Status")
	EStatusKind_AF Kind = EStatusKind_AF::Buff;

	/** Whether to blink while this state is active. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Status")
	bool bBlink = false;
};

/** Presentation of a negative effect that has three tiers (GDD 14.12). */
USTRUCT(BlueprintType)
struct AFTERFORM_API FTieredStatusLook_AF
{
	GENERATED_BODY()

	/** Effect that uses this row. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Status")
	EStatusEffect_AF Effect = EStatusEffect_AF::None;

	/** Icon, name, color and tooltip used for tier I and while building up. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Status")
	FStatusLook_AF Look;

	/** Tier II tooltip format. Leave empty to use tier I. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Status")
	FText TierTwoDescription;

	/** Tier III tooltip format. Leave empty to use the nearest lower tier. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Status")
	FText TierThreeDescription;
};

/** Content for the HUD status row and tooltips. Gameplay effects are handled by the status component. */
UCLASS(BlueprintType)
class AFTERFORM_API UStatusData_AF : public UDataAsset
{
	GENERATED_BODY()

public:
	UStatusData_AF();

	/** Find the presentation row for an effect, or null if it has no row. */
	const FTieredStatusLook_AF* FindEffect(EStatusEffect_AF Effect) const;

	/** Statuses driven by gameplay tags, in the order the HUD displays them. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Status")
	TArray<FTaggedStatusLook_AF> TaggedStates;

	/** Presentation per negative effect. {0} is damage per second, Weakening damage percent, or Distortion dodge angle.
	 *  Distortion also takes the input delay as {1}. Shock uses plain text. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Status")
	TArray<FTieredStatusLook_AF> Effects;

	/** Status shown while the hero is in walk mode. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Status")
	FStatusLook_AF WalkMode;

	/** Tooltip wrapper for an effect that has yet to reach tier I. It takes the tier I description as {0}. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Status")
	FText BuildingDescription;
};
