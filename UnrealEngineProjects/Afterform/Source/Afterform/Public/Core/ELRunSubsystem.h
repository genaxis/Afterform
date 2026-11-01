#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "ELRunSubsystem.generated.h"

class AELHeroCharacter;
class APlayerState;

/**
 * What must survive a change of map: lives as long as the game runs, while a game mode dies with its map.
 * For now it remembers which hero each player chose in the Circle of Embodiment (GDD 8.1); the run's own state joins it later.
 */
UCLASS()
class AFTERFORM_API UELRunSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** The subsystem of the running game (null outside one). */
	static UELRunSubsystem* Get(const UObject* WorldContext);

	/** Remembers the hero this player plays now. */
	void RememberHero(const APlayerState* Player, TSubclassOf<AELHeroCharacter> HeroClass);

	/** The hero this player chose earlier, or null when the player has not chosen one. */
	UClass* FindHero(const APlayerState* Player) const;

private:
	/** A key for the player that stays the same on the next map: the player's name. */
	static FString MakePlayerKey(const APlayerState* Player);

	/** Chosen heroes by player key. */
	UPROPERTY(Transient)
	TMap<FString, TSubclassOf<AELHeroCharacter>> ChosenHeroes;
};
