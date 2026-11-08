#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EnemySpawner_AF.generated.h"

class AEnemyCharacter_AF;
class UEnemyData_AF;
class USphereComponent;

/** One kind of enemy in a wave. */
USTRUCT(BlueprintType)
struct AFTERFORM_API FSpawnEntry_AF
{
	GENERATED_BODY()

	/** Archetype to spawn. Empty = the enemy class defaults. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Spawn")
	TObjectPtr<UEnemyData_AF> EnemyData;

	/** How many of them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Spawn", meta = (ClampMin = "1"))
	int32 Count = 1;
};

/**
 * Places a group of enemies around itself when play starts and, optionally, brings a new group
 * some seconds after the previous one was defeated. Used for test arenas until the Combat Director (GDD 14.11) exists.
 */
UCLASS()
class AFTERFORM_API AEnemySpawner_AF : public AActor
{
	GENERATED_BODY()

public:
	AEnemySpawner_AF();

	/** Spawns one full wave now (server only). */
	UFUNCTION(BlueprintCallable, Category = "Afterform|Spawn")
	void SpawnWave();

	/** Number of enemies of the current wave still alive. */
	UFUNCTION(BlueprintPure, Category = "Afterform|Spawn")
	int32 GetAliveCount() const { return AliveEnemies.Num(); }

	/** Composition of one wave. */
	const TArray<FSpawnEntry_AF>& GetWave() const { return Wave; }

	/** Enemy class to spawn. */
	TSubclassOf<AEnemyCharacter_AF> GetEnemyClass() const { return EnemyClass; }

protected:
	virtual void BeginPlay() override;

	/** Server: an enemy of this spawner died. */
	void HandleEnemyDied(AEnemyCharacter_AF* Enemy);

	/** Shows the spawn radius in the editor. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Spawn")
	TObjectPtr<USphereComponent> AreaPreview;

	/** Composition of one wave. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Spawn")
	TArray<FSpawnEntry_AF> Wave;

	/** Enemy class to spawn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Spawn")
	TSubclassOf<AEnemyCharacter_AF> EnemyClass;

	/** Enemies appear on a circle of this radius around the spawner (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Spawn", meta = (ClampMin = "0"))
	float SpawnRadius = 1500.0f;

	/** Spawn the first wave automatically when play starts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Spawn")
	bool bSpawnOnBeginPlay = true;

	/** Spawn a new wave after the current one is defeated. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Spawn")
	bool bRespawnWhenCleared = true;

	/** Seconds between the last kill and the next wave. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Spawn", meta = (ClampMin = "0"))
	float RespawnDelay = 6.0f;

private:
	/** Enemies of the current wave that are still alive. */
	TArray<TWeakObjectPtr<AEnemyCharacter_AF>> AliveEnemies;

	/** Timer for the next wave. */
	FTimerHandle RespawnTimer;
};
