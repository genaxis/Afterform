#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "AchievementData_AF.generated.h"

/** Source of the progress shown for an achievement. */
UENUM(BlueprintType)
enum class EAchievementProgress_AF : uint8
{
	/** All enemy defeats, including elites and bosses. */
	EnemiesDefeated,

	/** Elite enemies defeated. */
	ElitesDefeated,

	/** Bosses defeated. */
	BossesDefeated,

	/** Different Dimension Guardians defeated. */
	GuardiansDefeated,

	/** Dimensions whose objective was completed. */
	DimensionsCleared,

	/** Artifacts taken. */
	ArtifactsTaken,

	/** Attempts ended by returning alive or winning. */
	SafeReturns,

	/** Deaths recorded in the profile. */
	Deaths,

	/** Heart of the Rift victories. */
	FinalesWon
};

/** One achievement in the order shown on the profile page. */
USTRUCT(BlueprintType)
struct AFTERFORM_API FAchievement_AF
{
	GENERATED_BODY()

	/** Stable ID written into profiles. Keep it when changing the display text. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Achievement")
	FName Id;

	/** Name shown in the profile and unlock message. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Achievement")
	FText Name;

	/** Description of the unlock condition. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Achievement")
	FText Description;

	/** Counter value required to unlock this achievement. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Achievement", meta = (ClampMin = "1"))
	int32 Goal = 1;

	/** Profile counter checked against Goal. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Achievement")
	EAchievementProgress_AF Progress = EAchievementProgress_AF::EnemiesDefeated;
};

/** Profile achievement definitions edited in DA_Achievements. */
UCLASS(BlueprintType, Const)
class AFTERFORM_API UAchievementData_AF : public UDataAsset
{
	GENERATED_BODY()

public:
	/** Seeds a new asset with the existing profile achievement definitions. */
	UAchievementData_AF();

	/** Achievements in the display order used by the profile menu. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Achievements")
	TArray<FAchievement_AF> Achievements;
};
