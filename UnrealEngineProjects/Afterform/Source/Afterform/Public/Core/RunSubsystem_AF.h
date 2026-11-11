#pragma once

#include "CoreMinimal.h"
#include "Core/Achievements_AF.h"
#include "Core/Artifacts_AF.h"
#include "Core/ReturnTree_AF.h"
#include "Core/SaveData_AF.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "World/AbyssTypes_AF.h"
#include "RunSubsystem_AF.generated.h"

class AEnemyCharacter_AF;
class AHeroCharacter_AF;
class APlayerState_AF;
class APlayerState;

/** How a hero's fall was caught. */
enum class EFall_AF : uint8
{
	/** The Broken Halo took it. */
	Halo,

	/** The solo second chance took it. */
	SecondChance,

	/** The hero went on as a soul. */
	Soul
};

/** How an attempt ended (GDD 9.1). */
UENUM(BlueprintType)
enum class EAttemptOutcome_AF : uint8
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

/** Each part of an attempt draws its own seed from the attempt's seed (GDD 10.1). */
namespace RunSeeds_AF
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
class AFTERFORM_API URunSubsystem_AF : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** The subsystem of the running game (null outside one). */
	static URunSubsystem_AF* Get(const UObject* WorldContext);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Remembers the hero this player plays now. */
	void RememberHero(const APlayerState* Player, TSubclassOf<AHeroCharacter_AF> HeroClass);

	/** The hero this player chose earlier, or null when the player has not chosen one. */
	UClass* FindHero(const APlayerState* Player) const;

	/** The jump: fixes a new attempt and its seed (the console value Afterform.Run.Seed fixes it for tests); a suspended attempt counts as lost. */
	void BeginAttempt();

	/** True when an unfinished attempt waits in the profile (GDD 23.14). */
	bool HasSavedAttempt() const { return Saved.Seed != 0; }

	/** The unfinished attempt. */
	const FRunState_AF& GetSavedAttempt() const { return Saved; }

	/** Takes the unfinished attempt up again; false when there is none. */
	bool ResumeAttempt();

	/** Opens another profile; refused during an attempt. */
	bool UseProfile(int32 Slot);

	/** The player left for the main menu: the running attempt is forgotten here and waits in its file at the last checkpoint. */
	void LeaveAttempt();

	/** Takes banked currencies, hero and the unfinished attempt from the open profile (after the menu opened another save). */
	void ReloadProfile() { ApplyProfile(); }

	/** Server: a confirmed moment (GDD 23.14): the attempt as it stands now goes to the file; earlier unconfirmed gains join it. */
	void Checkpoint(const TArray<AHeroCharacter_AF*>& Heroes);

	/** Server: a hero fell: it costs the route, a crash must not give it back, and the file takes only that (GDD 23.14.1). */
	void NoteFall(const APlayerState* Player, EFall_AF Fall);

	/** Server: moves the Tempo; it stays inside its scale. */
	void AddTempo(int32 Amount);

	/** Server: moves Instability; crossing the dangerous threshold upward costs Tempo. */
	void AddInstability(float Amount);

	/** Server: the goal is done after this many seconds: pays the Tempo for how cleanly (GDD 9.7). */
	void NoteGoalDone(float Seconds);

	/** A reward as Instability changes it (ECONOMY 19.8). */
	FWallet_AF ScaleReward(const FWallet_AF& Reward) const;

	/** Level of the Tempo now. */
	ETempoLevel_AF GetTempoLevel() const { return Route_AF::GetTempoLevel(Run.Tempo); }

	/** Level of Instability now. */
	EInstabilityLevel_AF GetInstabilityLevel() const { return Route_AF::GetInstabilityLevel(Run.Instability); }

	/** True when the hero must arrive with the second chance of this dimension already spent. */
	bool IsSecondChanceSpent(const APlayerState* Player) const;

	/** True during an attempt when the goal of this dimension is done: the place stays cleared. */
	bool IsDimensionCleared() const { return IsAttemptRunning() && Run.Dimension.bGoalDone; }

	/** Server: the progress of this dimension, for the goal to fill. */
	FDimensionProgress_AF& EditDimension() { return Run.Dimension; }

	/** The team went through a portal. */
	void EnterPortal(const FPortalSpec_AF& Portal);

	/** The running attempt. */
	const FRunState_AF& GetRun() const { return Run; }

	/** Scenario of the portal this dimension was entered through (GDD 11.2; Normal outside an attempt): what the dimension does differently. */
	EPortalType_AF GetDimensionPortalType() const { return IsAttemptRunning() ? Run.EnteredPortal.Type : EPortalType_AF::Normal; }

	/** A key for the player that stays the same on the next map and in the next launch (the game mode greets a returning player by it). */
	static FString GetPlayerKey(const APlayerState* Player) { return MakePlayerKey(Player); }

	/** True when the Heart of the Rift is open (GDD 26.4): three Guardians defeated in attempts, or the console value Afterform.Finale.Open. */
	bool IsFinaleOpen() const;

	/** True once the person at this machine has closed the Heart of the Rift. */
	bool IsFinaleDone() const;

	/** Guardians the person at this machine has defeated in attempts. */
	int32 GetGuardiansDefeated() const;

	/** The person at this machine defeated a Guardian in an attempt; true when this opened the Heart of the Rift. */
	bool NoteGuardian(FName Code);

	/** The person at this machine closed the Heart of the Rift. */
	void NoteFinale();

	/** Server: the team enters the Heart of the Rift: an attempt of one dimension, which is its culmination. */
	void BeginFinale();

	/** This machine: the last map ended in the mist of a way out, so the next one clears it (APlayerController_AF). */
	bool bArriveInMist = false;

	/** True when the attempt that ended last closed the Heart of the Rift. */
	bool WasLastFinale() const { return bLastFinale; }

	/** Guardians that open the Heart of the Rift. */
	static constexpr int32 GuardiansForFinale = 3;

	/** True between the first portal and the end of the attempt. */
	bool IsAttemptRunning() const { return Run.Seed != 0 && Run.RouteDepth > 0; }

	/** The next dimension of this attempt: one it has not played, drawn from its seed. */
	int32 PickNextDimension() const;

	/**
	 * Server: the team leaves a finished dimension for the Abyss (owner, 2026-11-09); a resumed attempt starts there too.
	 * The dimension has ended, so its falls end with it: the scar goes and the second chance is whole again (GDD 14.16).
	 */
	void NoteBackInAbyss();

	/** True while the team stands in the Abyss between two dimensions. */
	bool IsBackInAbyss() const { return IsAttemptRunning() && Run.bInAbyss; }

	/** True once the attempt has no dimension left to enter: the culmination is done, only the way home remains. */
	bool IsRouteComplete() const { return Run.bCulminationDone || Run.RouteDepth >= DimensionsPerAttempt; }

	/**
	 * An Abyss portal as the team finds it on its way back (owner, 2026-11-09): a place already gone through is spent; a portal
	 * into a dimension already played leads to one of the same world it has not played, else to any other, else it is spent.
	 */
	FPortalSpec_AF GetAbyssPortal(const FPortalSpec_AF& Generated) const;

	/** The goal of the culmination is done. */
	void NoteCulminationDone() { Run.bCulminationDone = true; }

	/** Server: gives currency to one player. */
	void Earn(APlayerState_AF* Player, const FWallet_AF& Reward);

	/** Server: gives currency to every player: rewards are personal, nobody shares by hand (GDD 19.9). */
	void EarnForEveryone(const UWorld* World, const FWallet_AF& Reward);

	/** Server: takes a price; false, and nothing taken, when the wallet cannot meet it. */
	bool Pay(APlayerState_AF* Player, int32 Echoes, int32 Memories);

	/** Server: gives an artifact to one player. */
	void AddArtifact(APlayerState_AF* Player, EArtifact_AF Artifact);

	/** Server: an enemy fell: pays the team and runs the artifacts that listen for kills. */
	void NoteEnemyDefeated(AEnemyCharacter_AF* Enemy, AActor* Killer);

	/** Server: counts an event in the profile of one player, on that player's own machine (APlayerController_AF::ClientNoteStat). */
	static void NoteStat(const APlayerState* Player, EStat_AF Stat, int32 Amount = 1);

	/** Server: counts an event in the profile of every player of the world. */
	static void NoteStatForEveryone(const UWorld* World, EStat_AF Stat, int32 Amount = 1);

	/** Server: remembers what the heroes carry before a change of map. */
	void StoreHeroes(const TArray<AHeroCharacter_AF*>& Heroes);

	/** Server: a player arrived on a map: gives back wallet, artifacts and the hero's state. */
	void RestorePlayer(APlayerState_AF* Player, AHeroCharacter_AF* Hero);

	/** What this player has banked so far (GDD 19.2); the Return Tree spends it. */
	FWallet_AF GetBanked(const APlayerState* Player) const;

	/** Return Tree nodes of the person at this machine (the profile's). */
	const TArray<FString>& GetTreeNodes() const;

	/** Where a node stands for the person at this machine. */
	ETreeNodeState_AF GetNodeState(const FTreeNode_AF& Node) const;

	/** Returns a node with the bank of this machine's profile; false when it cannot be bought now. */
	bool BuyTreeNode(const FString& Id);

	/** Guest's machine: the host confirmed what this attempt left; it goes to this machine's own profile (GDD 23.3), once per attempt. */
	void BankForGuest(const FWallet_AF& Kept, const FString& RunId, int32 Depth, EAttemptOutcome_AF Outcome);

	/** The attempt is over: forgets it and remembers how it ended (GDD 9.1: a return to the Interworld always ends it). */
	void FinishAttempt(EAttemptOutcome_AF Outcome);

	/** How the last attempt ended. */
	EAttemptOutcome_AF GetLastOutcome() const { return LastOutcome; }

	/** Dimensions the last attempt reached. */
	int32 GetLastDepth() const { return LastDepth; }

	/** Dimensions in one attempt: the third is the culmination (GDD 9.1). */
	static constexpr int32 DimensionsPerAttempt = 3;

private:
	/** A key for the player that stays the same on the next map and in the next launch: the person at this machine, or a remote player's unique id. */
	static FString MakePlayerKey(const APlayerState* Player);

	/** Takes banked currencies, hero and the unfinished attempt from the open profile. */
	void ApplyProfile();

	/** Writes the last confirmed state of the attempt: solo only (GDD 23.26). */
	void WriteConfirmed();

	/** Writes a finished attempt into the open profile and then removes its run file. */
	void WriteBank(const FString& RunId, int32 Depth, EAttemptOutcome_AF Outcome);

	/** Moves Instability of one state of the attempt. */
	static void ChangeInstability(FRunState_AF& State, float Amount);

	/** Moves the Tempo of one state of the attempt. */
	static void ChangeTempo(FRunState_AF& State, int32 Amount);

	/** A dimension is left or entered: every player's second chance and Halo are whole again, the scar ends. */
	void ForgetFalls();

	/** The running attempt. */
	UPROPERTY(Transient)
	FRunState_AF Run;

	/** The attempt at its last confirmed moment: what a crash returns to. */
	UPROPERTY(Transient)
	FRunState_AF Confirmed;

	/** An unfinished attempt of the profile, not taken up yet. */
	UPROPERTY(Transient)
	FRunState_AF Saved;

	/** True while one player plays: only such an attempt has a run file. */
	bool bSoloRun = true;

	/** Banked currencies by player key; the local player's part lives in the profile. */
	UPROPERTY(Transient)
	TMap<FString, FWallet_AF> Banked;

	/** How the last attempt ended. */
	EAttemptOutcome_AF LastOutcome = EAttemptOutcome_AF::None;

	/** Dimensions the last attempt reached. */
	int32 LastDepth = 0;

	/** True when the attempt that ended last closed the Heart of the Rift. */
	bool bLastFinale = false;

	/** Chosen heroes by player key. */
	UPROPERTY(Transient)
	TMap<FString, TSubclassOf<AHeroCharacter_AF>> ChosenHeroes;
};
