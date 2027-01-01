#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/TimerHandle.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "OnlineSessionSettings.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SessionSubsystem_AF.generated.h"

class FOnlineLeaderboardRead;
class FOnlineSessionSearch;
class UNetDriver;
class UWorld;

/** One game found, as the co-op page lists it. */
struct FFoundGame_AF
{
	/** Name of the host (its nickname, or its computer's name for an older host). */
	FString HostName;

	/** Players in the game and the most it takes. */
	int32 Players = 0;
	int32 MaxPlayers = 4;

	/** Round trip to the host, milliseconds. */
	int32 Ping = 0;

	/** True for a Steam lobby (a friend's game over the internet), false for a game on this network. */
	bool bLobby = false;
};

/**
 * Playing together from the menu, with no console (task PRG-08).
 * - With Steam running (owner, 2026-11-09: Steam for invites, lobbies and leaderboards, LAN kept): "Host a game" opens a
 *   Steam lobby that friends join by invite (pause menu) or from "Find a game"; the connection goes through Steam's relay,
 *   so no port has to be opened. The deepest route of each profile goes to the Steam leaderboard "BestDepth".
 * - Always: "Host on this network" announces the game on the local network (UDP broadcast) and joining by address works as
 *   before. Both players need the same kind: both with Steam running, or both without it.
 * Without Steam (not installed, not running, -nosteam, the editor and its tests) the engine's Null subsystem does the network
 * part alone, as before. Steam's test application (480) stands in until the game has its own store page (DefaultEngine.ini).
 */
UCLASS()
class AFTERFORM_API USessionSubsystem_AF : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** The subsystem of the running game (null outside one). */
	static USessionSubsystem_AF* Get(const UObject* WorldContext);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** True when Steam's online service runs (lobbies, invites, leaderboards); false = the network alone. */
	bool HasStoreService() const;

	/** Opens the hub as a listen server; the game is announced once the map is loaded. bLocalNetwork = a game of this network only. */
	void HostGame(const FString& HubMap, bool bLocalNetwork = false);

	/** Starts looking for games: Steam lobbies of friends (with Steam) and games on this network. */
	void FindGames();

	/** Joins a found game by its place in the list. */
	void JoinFound(int32 Index);

	/** Joins a host by its address ("192.168.1.5" or "192.168.1.5:7777"). */
	void JoinAddress(const FString& Address);

	/** Announces the game of this listen server now (HostGame does it after the map loads). */
	void AnnounceGame();

	/** True while this machine's game is announced. */
	bool IsAnnounced() const;

	/** Takes the game off the network (leaving for the main menu, or before hosting or joining again). */
	void EndSession();

	/**
	 * Host: notes a player of the team by its key; true when the key is new in this game, so the team is told that the
	 * player joined (a map change brings every guest in again and must not say it twice). EndSession forgets the team.
	 */
	bool NoteTeamMember(const FString& PlayerKey);

	/** Opens Steam's overlay to invite friends into this game; false without Steam. */
	bool InviteFriends();

	/** True while a search runs. */
	bool IsSearching() const { return bSearching; }

	/** True once at least one search has ended. */
	bool HasSearched() const { return bSearched; }

	/** Games of the last search. */
	const TArray<FFoundGame_AF>& GetFoundGames() const { return Found; }

	/** What went wrong last (empty when nothing did); shown on the co-op page. */
	const FText& GetLastError() const { return LastError; }

	/** Asks Steam for the leaderboard of the deepest route among friends (the menu page refreshes when it comes). */
	void ReadLeaderboard();

	/** Lines of the leaderboard: "name<TAB>score". */
	const TArray<FString>& GetLeaderboardRows() const { return LeaderboardRows; }

	/** What the leaderboard page says above its lines (loading, needs Steam, empty). */
	const FText& GetLeaderboardState() const { return LeaderboardState; }

	/** Sends the deepest route of the profile at this machine to Steam's leaderboard (nothing without Steam). */
	void WriteBestDepth(int32 Depth);

	/**
	 * Guest: the host takes everyone to another map (Url = the full address of that map on the host). A host that is still
	 * loading refuses a guest who comes too early (Steam's relay does; a plain network socket waits), so from now on a
	 * refused connection is tried again until the host is ready (owner's co-op test of 2026-11-14 with two Steam accounts).
	 */
	void NoteHostTravel(const FString& Url);

	/** Guest: true while this machine is still on its way to the host's next map (tries are left). */
	bool IsFollowingHost() const;

	/** Guest: how many times a host refused this machine while it followed (since the game started; for tests and logs). */
	int32 GetRefusals() const { return Refusals; }

	/** The addresses of this computer on its networks (no loopback), for friends who join by address. */
	static TArray<FString> GetLocalAddresses();

	/** Called whenever the list, the search, the leaderboard or the error changes (the menu refreshes its page). */
	FSimpleMulticastDelegate OnChanged;

	/** Port of the game (the engine's default listen port). */
	static constexpr int32 GamePort = 7777;

	/** Players a game takes (GDD 17.3; the same as AGameMode_AF). */
	static constexpr int32 SessionPlayers = 4;

	/** Name of the Steam leaderboard of the deepest route. */
	static const FName LeaderboardName;

private:
	/** Host: keys of the players who have been in this game (NoteTeamMember). */
	TSet<FString> TeamKeys;

	/** A map has loaded: a host announces its game now (its net driver and port exist only now). */
	void OnMapLoaded(UWorld* World);

	/** The engine's answers. */
	void OnCreateDone(FName SessionName, bool bSuccess);
	void OnFindDone(bool bSuccess);
	void OnJoinDone(FName SessionName, EOnJoinSessionCompleteResult::Type Result);
	void OnInviteAccepted(const bool bWasSuccessful, const int32 ControllerId, FUniqueNetIdPtr UserId, const FOnlineSessionSearchResult& InviteResult);
	void OnLeaderboardRead(bool bWasSuccessful);

	/** The engine's word of a lost or refused connection: while following the host, the connection is tried again. */
	void OnNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type Failure, const FString& Error);

	/** Tries the host's next map once more. */
	void FollowHost();

	/** Stops following the host (arrived, gave up, or the player went elsewhere). */
	void StopFollowing();

	/** Starts one search: Steam lobbies (bLobbies) or this network. */
	bool StartSearch(bool bLobbies);

	/** Travels this machine's player to an address; bLocal adds the option of a game of this network. */
	void TravelTo(const FString& Address, bool bLocal);

	/** Joins one search result (a found game or an accepted invite). */
	void JoinResult(const FOnlineSessionSearchResult& Result);

	/** True while a hosted game waits for its map to be announced. */
	bool bAnnounceAfterLoad = false;

	/** True when the hosted game is a game of this network only (no Steam lobby). */
	bool bHostLocal = false;

	/** True while a search runs; true once one ended; true while the network search waits after the lobby one. */
	bool bSearching = false;
	bool bSearched = false;
	bool bSearchLocalNext = false;

	/** The running search. */
	TSharedPtr<FOnlineSessionSearch> Search;

	/** Every result of the last search, in the order of Found. */
	TArray<FOnlineSessionSearchResult> Results;

	/** The list shown to the player. */
	TArray<FFoundGame_AF> Found;

	/** What went wrong last. */
	FText LastError;

	/** The running leaderboard read. */
	TSharedPtr<FOnlineLeaderboardRead, ESPMode::ThreadSafe> LeaderboardRead;

	/** Lines and state of the leaderboard page. */
	TArray<FString> LeaderboardRows;
	FText LeaderboardState;

	/** Address of the map the host went to; empty when this machine follows nobody. */
	FString FollowUrl;

	/** Real time (seconds) after which the host is no longer followed, and the tries made so far. */
	double FollowUntil = 0.0;
	int32 FollowTries = 0;

	/** Refusals met while following a host, since the game started. */
	int32 Refusals = 0;

	/** Timer of the next try. */
	FTimerHandle FollowTimer;

	/** How long a guest keeps trying (seconds), the pause between tries, and the most tries. */
	static constexpr double FollowWindow = 90.0;
	static constexpr float FollowDelay = 2.0f;
	static constexpr int32 FollowMaxTries = 25;

	/** Handles of the engine's delegates. */
	FDelegateHandle CreateHandle;
	FDelegateHandle FindHandle;
	FDelegateHandle JoinHandle;
	FDelegateHandle MapHandle;
	FDelegateHandle InviteHandle;
	FDelegateHandle LeaderboardHandle;
	FDelegateHandle FailureHandle;
};
