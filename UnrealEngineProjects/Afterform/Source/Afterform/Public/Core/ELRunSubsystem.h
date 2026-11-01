#pragma once

#include "CoreMinimal.h"
#include "Core/ELArtifacts.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "World/ELAbyssTypes.h"
#include "ELRunSubsystem.generated.h"

class AELEnemyCharacter;
class AELHeroCharacter;
class AELPlayerState;
class APlayerState;

/** How an attempt ended (GDD 9.1). */
UENUM(BlueprintType)
enum class EELAttemptOutcome : uint8
{
	/** No attempt has ended since the game started. */
	None,

	/** The team came back on its own: a controlled return. */
	Returned,

	/** The culmination was won. */
	Victory,

	/** Everyone fell. */
	Defeat
};

/** What one player carries through an attempt (GDD 9.5). */
USTRUCT(BlueprintType)
struct FELPlayerRun
{
	GENERATED_BODY()

	/** Currencies of the attempt. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Run")
	FELWallet Wallet;

	/** Artifacts of the attempt. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Run")
	TArray<EELArtifact> Artifacts;

	/** Health when the hero left the last map, 0..1; below zero = nothing stored yet. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Run")
	float HealthFraction = -1.0f;

	/** Resource when the hero left the last map. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Run")
	float Resource = 0.0f;

	/** Ultimate charge when the hero left the last map. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Run")
	float UltimateCharge = 0.0f;
};

/** The running attempt (GDD 9.5, 10.1): what the server knows about the route. */
USTRUCT(BlueprintType)
struct FELRunState
{
	GENERATED_BODY()

	/** Seed of the whole attempt, fixed at the jump; 0 = no attempt. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Run")
	int32 Seed = 0;

	/** Portals passed so far (RouteDepth of the sheet PORTAL DATA). */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Run")
	int32 RouteDepth = 0;

	/** The last portal entered. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Run")
	FELPortalSpec EnteredPortal;

	/** Dimensions already played in this attempt. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Run")
	TArray<int32> VisitedDimensions;

	/** True once the goal of the culmination is done. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Run")
	bool bCulminationDone = false;

	/** Each player's part of the attempt, by player key. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Run")
	TMap<FString, FELPlayerRun> Players;
};

/** Each part of an attempt draws its own seed from the attempt's seed (GDD 10.1). */
namespace ELRunSeeds
{
	/** Seed of the Abyss of an attempt. */
	inline int32 ForAbyss(int32 AttemptSeed)
	{
		return HashCombine(GetTypeHash(AttemptSeed), 0xAB1551) & MAX_int32;
	}
}

/**
 * What must survive a change of map: lives as long as the game runs, while a game mode dies with its map.
 * It remembers which hero each player chose in the Circle of Embodiment (GDD 8.1) and the state of the attempt.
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

	/** The jump: fixes a new attempt and its seed (the console value Afterform.Run.Seed fixes it for tests). */
	void BeginAttempt();

	/** The team went through a portal. */
	void EnterPortal(const FELPortalSpec& Portal);

	/** The running attempt. */
	const FELRunState& GetRun() const { return Run; }

	/** True between the first portal and the end of the attempt. */
	bool IsAttemptRunning() const { return Run.Seed != 0 && Run.RouteDepth > 0; }

	/** The next dimension of this attempt: one it has not played, drawn from its seed. */
	int32 PickNextDimension() const;

	/** The goal of the culmination is done. */
	void NoteCulminationDone() { Run.bCulminationDone = true; }

	/** Server: gives currency to one player. */
	void Earn(AELPlayerState* Player, const FELWallet& Reward);

	/** Server: gives currency to every player: rewards are personal, nobody shares by hand (GDD 19.9). */
	void EarnForEveryone(const UWorld* World, const FELWallet& Reward);

	/** Server: takes a price; false, and nothing taken, when the wallet cannot meet it. */
	bool Pay(AELPlayerState* Player, int32 Echoes, int32 Memories);

	/** Server: gives an artifact to one player. */
	void AddArtifact(AELPlayerState* Player, EELArtifact Artifact);

	/** Server: an enemy fell: pays the team and runs the artifacts that listen for kills. */
	void NoteEnemyDefeated(AELEnemyCharacter* Enemy, AActor* Killer);

	/** Server: remembers what the heroes carry before a change of map. */
	void StoreHeroes(const TArray<AELHeroCharacter*>& Heroes);

	/** Server: a player arrived on a map: gives back wallet, artifacts and the hero's state. */
	void RestorePlayer(AELPlayerState* Player, AELHeroCharacter* Hero);

	/** What this player has banked so far (GDD 19.2); the Return Tree spends it. */
	FELWallet GetBanked(const APlayerState* Player) const;

	/** The attempt is over: forgets it and remembers how it ended (GDD 9.1: a return to the Interworld always ends it). */
	void FinishAttempt(EELAttemptOutcome Outcome);

	/** How the last attempt ended. */
	EELAttemptOutcome GetLastOutcome() const { return LastOutcome; }

	/** Dimensions the last attempt reached. */
	int32 GetLastDepth() const { return LastDepth; }

	/** Dimensions in one attempt: the third is the culmination (GDD 9.1). */
	static constexpr int32 DimensionsPerAttempt = 3;

private:
	/** A key for the player that stays the same on the next map: the player's name. */
	static FString MakePlayerKey(const APlayerState* Player);

	/** The running attempt. */
	UPROPERTY(Transient)
	FELRunState Run;

	/** Banked currencies by player key: what the profile will store (task PRG-07). */
	UPROPERTY(Transient)
	TMap<FString, FELWallet> Banked;

	/** How the last attempt ended. */
	EELAttemptOutcome LastOutcome = EELAttemptOutcome::None;

	/** Dimensions the last attempt reached. */
	int32 LastDepth = 0;

	/** Chosen heroes by player key. */
	UPROPERTY(Transient)
	TMap<FString, TSubclassOf<AELHeroCharacter>> ChosenHeroes;
};
