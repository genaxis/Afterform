#pragma once

#include "CoreMinimal.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SessionSubsystem_AF.generated.h"

class FOnlineSessionSearch;
class UWorld;

/** One game found on the network, as the co-op page lists it. */
struct FFoundGame_AF
{
	/** Name of the host's computer. */
	FString HostName;

	/** Players in the game and the most it takes. */
	int32 Players = 0;
	int32 MaxPlayers = 4;

	/** Round trip to the host, milliseconds. */
	int32 Ping = 0;
};

/**
 * Playing together from the menu, with no console (owner's request of 2026-11-07, task PRG-08): the host's game is
 * announced on the local network, a friend sees it under "Games nearby" and joins it with one press; joining by address
 * stays for the internet. Built on the engine's Null online subsystem (LAN sessions over UDP broadcast): no account,
 * no store and no money are needed. A virtual LAN (Radmin VPN, ZeroTier) makes "nearby" work over the internet too.
 * The listen server itself is the same as before (AGameMode_AF, ServerTravel).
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

	/** Opens the hub as a listen server; the game is announced on the network once the map is loaded. */
	void HostGame(const FString& HubMap);

	/** Starts looking for games on the local network (the list changes when the search ends). */
	void FindGames();

	/** Joins a found game by its place in the list. */
	void JoinFound(int32 Index);

	/** Joins a host by its address ("192.168.1.5" or "192.168.1.5:7777"). */
	void JoinAddress(const FString& Address);

	/** Announces the game of this listen server on the local network now (HostGame does it after the map loads). */
	void AnnounceGame();

	/** True while this machine's game is announced. */
	bool IsAnnounced() const;

	/** Takes the game off the network (leaving for the main menu, or before hosting or joining again). */
	void EndSession();

	/** True while a search runs. */
	bool IsSearching() const { return bSearching; }

	/** True once at least one search has ended. */
	bool HasSearched() const { return bSearched; }

	/** Games of the last search. */
	const TArray<FFoundGame_AF>& GetFoundGames() const { return Found; }

	/** What went wrong last (empty when nothing did); shown on the co-op page. */
	const FText& GetLastError() const { return LastError; }

	/** The addresses of this computer on its networks (no loopback), for friends who join by address. */
	static TArray<FString> GetLocalAddresses();

	/** Called whenever the list, the search or the error changes (the menu refreshes its page). */
	FSimpleMulticastDelegate OnChanged;

	/** Port of the game (the engine's default listen port). */
	static constexpr int32 GamePort = 7777;

	/** Players a game takes (GDD 17.3; the same as AGameMode_AF). */
	static constexpr int32 SessionPlayers = 4;

private:
	/** A map has loaded: a host announces its game now (its net driver and port exist only now). */
	void OnMapLoaded(UWorld* World);

	/** The engine's answers. */
	void OnCreateDone(FName SessionName, bool bSuccess);
	void OnFindDone(bool bSuccess);
	void OnJoinDone(FName SessionName, EOnJoinSessionCompleteResult::Type Result);

	/** Travels this machine's player to an address. */
	void TravelTo(const FString& Address);

	/** True while a hosted game waits for its map to be announced. */
	bool bAnnounceAfterLoad = false;

	/** True while a search runs; true once one ended. */
	bool bSearching = false;
	bool bSearched = false;

	/** The running or last search. */
	TSharedPtr<FOnlineSessionSearch> Search;

	/** The list shown to the player. */
	TArray<FFoundGame_AF> Found;

	/** What went wrong last. */
	FText LastError;

	/** Handles of the engine's delegates. */
	FDelegateHandle CreateHandle;
	FDelegateHandle FindHandle;
	FDelegateHandle JoinHandle;
	FDelegateHandle MapHandle;
};
