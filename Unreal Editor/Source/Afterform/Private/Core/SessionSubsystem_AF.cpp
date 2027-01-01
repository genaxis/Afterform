#include "Core/SessionSubsystem_AF.h"

#include "Afterform.h"
#include "Core/SaveSubsystem_AF.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Interfaces/OnlineExternalUIInterface.h"
#include "Interfaces/OnlineIdentityInterface.h"
#include "Interfaces/OnlineLeaderboardInterface.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "Kismet/GameplayStatics.h"
#include "Online/OnlineSessionNames.h"
#include "OnlineSessionSettings.h"
#include "OnlineStats.h"
#include "OnlineSubsystem.h"
#include "OnlineSubsystemNames.h"
#include "OnlineSubsystemUtils.h"
#include "SocketSubsystem.h"
#include "TimerManager.h"
#include "IPAddress.h"
#include "UObject/UObjectGlobals.h"

const FName USessionSubsystem_AF::LeaderboardName(TEXT("BestDepth"));

namespace SessionKeys_AF
{
	/** Session setting with the host's name. */
	static const FName HostName(TEXT("HOSTNAME_AF"));

	/** Every game of Afterform carries this setting, so a lobby search never lists other games of Steam's test application. */
	static const FName GameKey(TEXT("AFTERFORM_AF"));

	/** The session interface of the world of a game instance (each Play In Editor window has its own). */
	static IOnlineSessionPtr GetSessions(const UGameInstance* GameInstance)
	{
		const UWorld* World = GameInstance ? GameInstance->GetWorld() : nullptr;
		return World ? Online::GetSessionInterface(World) : nullptr;
	}

	/** The online subsystem of the world of a game instance. */
	static IOnlineSubsystem* GetOnline(const UGameInstance* GameInstance)
	{
		const UWorld* World = GameInstance ? GameInstance->GetWorld() : nullptr;
		return World ? Online::GetSubsystem(World) : IOnlineSubsystem::Get();
	}
}

USessionSubsystem_AF* USessionSubsystem_AF::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<USessionSubsystem_AF>() : nullptr;
}

void USessionSubsystem_AF::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	MapHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &USessionSubsystem_AF::OnMapLoaded);
	if (GEngine)
	{
		FailureHandle = GEngine->OnNetworkFailure().AddUObject(this, &USessionSubsystem_AF::OnNetworkFailure);
	}
	// A Steam invite accepted in the overlay (or the launch through an invite) brings the player into the friend's game.
	if (const IOnlineSubsystem* Online = IOnlineSubsystem::Get())
	{
		if (IOnlineSessionPtr Sessions = Online->GetSessionInterface())
		{
			InviteHandle = Sessions->AddOnSessionUserInviteAcceptedDelegate_Handle(FOnSessionUserInviteAcceptedDelegate::CreateUObject(this, &USessionSubsystem_AF::OnInviteAccepted));
		}
	}
}

void USessionSubsystem_AF::Deinitialize()
{
	FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(MapHandle);
	if (GEngine)
	{
		GEngine->OnNetworkFailure().Remove(FailureHandle);
	}
	StopFollowing();
	if (const IOnlineSubsystem* Online = IOnlineSubsystem::Get())
	{
		if (IOnlineSessionPtr Sessions = Online->GetSessionInterface())
		{
			Sessions->ClearOnSessionUserInviteAcceptedDelegate_Handle(InviteHandle);
		}
	}
	EndSession();
	Super::Deinitialize();
}

bool USessionSubsystem_AF::HasStoreService() const
{
	const IOnlineSubsystem* Online = SessionKeys_AF::GetOnline(GetGameInstance());
	if (!Online || Online->GetSubsystemName() != STEAM_SUBSYSTEM)
	{
		return false;
	}
	const IOnlineIdentityPtr Identity = Online->GetIdentityInterface();
	return Identity.IsValid() && Identity->GetLoginStatus(0) == ELoginStatus::LoggedIn;
}

void USessionSubsystem_AF::HostGame(const FString& HubMap, bool bLocalNetwork)
{
	EndSession();
	StopFollowing();
	LastError = FText::GetEmpty();
	bAnnounceAfterLoad = true;
	// A game of this network listens on the plain address (a LAN socket even under Steam); a Steam game listens on Steam's relay.
	bHostLocal = bLocalNetwork || !HasStoreService();
	UGameplayStatics::OpenLevel(GetGameInstance(), FName(*HubMap), true, bHostLocal ? TEXT("listen?bIsLanMatch=1") : TEXT("listen"));
}

void USessionSubsystem_AF::OnMapLoaded(UWorld* World)
{
	// A guest that stands on the host's map has arrived: nothing to follow any more.
	if (World && World->GetGameInstance() == GetGameInstance() && World->GetNetMode() == NM_Client)
	{
		StopFollowing();
	}
	if (!bAnnounceAfterLoad || !World || World->GetGameInstance() != GetGameInstance() || World->GetNetMode() != NM_ListenServer)
	{
		return;
	}
	bAnnounceAfterLoad = false;
	AnnounceGame();
}

bool USessionSubsystem_AF::IsAnnounced() const
{
	IOnlineSessionPtr Sessions = SessionKeys_AF::GetSessions(GetGameInstance());
	return Sessions.IsValid() && Sessions->GetNamedSession(NAME_GameSession) != nullptr;
}

void USessionSubsystem_AF::AnnounceGame()
{
	IOnlineSessionPtr Sessions = SessionKeys_AF::GetSessions(GetGameInstance());
	if (!Sessions.IsValid())
	{
		// Without an online subsystem the game still works by address.
		return;
	}
	if (Sessions->GetNamedSession(NAME_GameSession))
	{
		Sessions->DestroySession(NAME_GameSession);
	}
	// The name others see: the host's nickname (the profile), or the computer's name before a profile exists.
	const USaveSubsystem_AF* Save = GetGameInstance()->GetSubsystem<USaveSubsystem_AF>();
	const FString Name = Save && Save->IsProfileSaved() ? Save->GetNickname() : FString(FPlatformProcess::ComputerName());
	const bool bLobby = !bHostLocal && HasStoreService();

	FOnlineSessionSettings Settings;
	Settings.bIsLANMatch = !bLobby;
	Settings.NumPublicConnections = SessionPlayers;
	Settings.bShouldAdvertise = true;
	Settings.bAllowJoinInProgress = true;
	// A Steam lobby: friends see it, invites and joining through a friend's profile work.
	Settings.bUsesPresence = bLobby;
	Settings.bUseLobbiesIfAvailable = bLobby;
	Settings.bAllowInvites = bLobby;
	Settings.bAllowJoinViaPresence = bLobby;
	Settings.Set(SessionKeys_AF::HostName, Name, EOnlineDataAdvertisementType::ViaOnlineService);
	Settings.Set(SessionKeys_AF::GameKey, 1, EOnlineDataAdvertisementType::ViaOnlineService);
	CreateHandle = Sessions->AddOnCreateSessionCompleteDelegate_Handle(FOnCreateSessionCompleteDelegate::CreateUObject(this, &USessionSubsystem_AF::OnCreateDone));
	if (!Sessions->CreateSession(0, NAME_GameSession, Settings))
	{
		OnCreateDone(NAME_GameSession, false);
	}
}

void USessionSubsystem_AF::OnCreateDone(FName SessionName, bool bSuccess)
{
	if (IOnlineSessionPtr Sessions = SessionKeys_AF::GetSessions(GetGameInstance()))
	{
		Sessions->ClearOnCreateSessionCompleteDelegate_Handle(CreateHandle);
	}
	if (!bSuccess)
	{
		LastError = NSLOCTEXT("Afterform", "HostNotAnnounced", "The game could not be shown on the network: friends can still join by address.");
		OnChanged.Broadcast();
	}
}

bool USessionSubsystem_AF::StartSearch(bool bLobbies)
{
	IOnlineSessionPtr Sessions = SessionKeys_AF::GetSessions(GetGameInstance());
	if (!Sessions.IsValid())
	{
		return false;
	}
	Search = MakeShared<FOnlineSessionSearch>();
	Search->bIsLanQuery = !bLobbies;
	Search->MaxSearchResults = bLobbies ? 50 : 20;
	Search->PingBucketSize = 50;
	if (bLobbies)
	{
		Search->QuerySettings.Set(SEARCH_LOBBIES, true, EOnlineComparisonOp::Equals);
		Search->QuerySettings.Set(SessionKeys_AF::GameKey, 1, EOnlineComparisonOp::Equals);
	}
	FindHandle = Sessions->AddOnFindSessionsCompleteDelegate_Handle(FOnFindSessionsCompleteDelegate::CreateUObject(this, &USessionSubsystem_AF::OnFindDone));
	if (!Sessions->FindSessions(0, Search.ToSharedRef()))
	{
		Sessions->ClearOnFindSessionsCompleteDelegate_Handle(FindHandle);
		return false;
	}
	return true;
}

void USessionSubsystem_AF::FindGames()
{
	if (bSearching)
	{
		return;
	}
	LastError = FText::GetEmpty();
	bSearching = true;
	Found.Reset();
	Results.Reset();
	OnChanged.Broadcast();
	// With Steam: friends' lobbies first, then this network; without it: this network.
	const bool bLobbies = HasStoreService();
	bSearchLocalNext = bLobbies;
	if (!StartSearch(bLobbies))
	{
		bSearchLocalNext = false;
		if (!bLobbies || !StartSearch(false))
		{
			OnFindDone(false);
		}
	}
}

void USessionSubsystem_AF::OnFindDone(bool bSuccess)
{
	if (IOnlineSessionPtr Sessions = SessionKeys_AF::GetSessions(GetGameInstance()))
	{
		Sessions->ClearOnFindSessionsCompleteDelegate_Handle(FindHandle);
	}
	if (bSuccess && Search.IsValid())
	{
		for (const FOnlineSessionSearchResult& Result : Search->SearchResults)
		{
			int32 Ours = 0;
			// Lobbies of other games of Steam's test application are not ours (games nearby always are).
			if (!Search->bIsLanQuery && (!Result.Session.SessionSettings.Get(SessionKeys_AF::GameKey, Ours) || Ours != 1))
			{
				continue;
			}
			FFoundGame_AF Game;
			if (!Result.Session.SessionSettings.Get(SessionKeys_AF::HostName, Game.HostName) || Game.HostName.IsEmpty())
			{
				Game.HostName = Result.Session.OwningUserName;
			}
			Game.MaxPlayers = FMath::Max(Result.Session.SessionSettings.NumPublicConnections, 1);
			Game.Players = FMath::Clamp(Game.MaxPlayers - Result.Session.NumOpenPublicConnections, 1, Game.MaxPlayers);
			Game.Ping = FMath::Max(Result.PingInMs, 0);
			Game.bLobby = !Search->bIsLanQuery;
			Found.Add(Game);
			Results.Add(Result);
		}
	}
	else if (!bSearchLocalNext)
	{
		LastError = NSLOCTEXT("Afterform", "SearchFailed", "The search did not work: try again, or join by address.");
	}
	if (bSearchLocalNext)
	{
		bSearchLocalNext = false;
		if (StartSearch(false))
		{
			OnChanged.Broadcast();
			return;
		}
	}
	bSearching = false;
	bSearched = true;
	OnChanged.Broadcast();
}

void USessionSubsystem_AF::JoinFound(int32 Index)
{
	if (Results.IsValidIndex(Index))
	{
		JoinResult(Results[Index]);
	}
}

void USessionSubsystem_AF::JoinResult(const FOnlineSessionSearchResult& Result)
{
	IOnlineSessionPtr Sessions = SessionKeys_AF::GetSessions(GetGameInstance());
	if (!Sessions.IsValid())
	{
		return;
	}
	if (Sessions->GetNamedSession(NAME_GameSession))
	{
		Sessions->DestroySession(NAME_GameSession);
	}
	LastError = FText::GetEmpty();
	JoinHandle = Sessions->AddOnJoinSessionCompleteDelegate_Handle(FOnJoinSessionCompleteDelegate::CreateUObject(this, &USessionSubsystem_AF::OnJoinDone));
	if (!Sessions->JoinSession(0, NAME_GameSession, Result))
	{
		OnJoinDone(NAME_GameSession, EOnJoinSessionCompleteResult::UnknownError);
	}
}

void USessionSubsystem_AF::OnJoinDone(FName SessionName, EOnJoinSessionCompleteResult::Type Result)
{
	IOnlineSessionPtr Sessions = SessionKeys_AF::GetSessions(GetGameInstance());
	if (Sessions.IsValid())
	{
		Sessions->ClearOnJoinSessionCompleteDelegate_Handle(JoinHandle);
	}
	FString Address;
	if (Result != EOnJoinSessionCompleteResult::Success || !Sessions.IsValid() || !Sessions->GetResolvedConnectString(SessionName, Address))
	{
		LastError = NSLOCTEXT("Afterform", "JoinFoundFailed", "Could not join this game: it may be full or gone. Search again, or join by address.");
		OnChanged.Broadcast();
		return;
	}
	// A Steam lobby gives a Steam address (steam.<id>); a game nearby gives a plain one.
	const FNamedOnlineSession* Joined = Sessions->GetNamedSession(SessionName);
	TravelTo(Address, Joined ? Joined->SessionSettings.bIsLANMatch : !Address.StartsWith(TEXT("steam.")));
}

void USessionSubsystem_AF::OnInviteAccepted(const bool bWasSuccessful, const int32 ControllerId, FUniqueNetIdPtr UserId, const FOnlineSessionSearchResult& InviteResult)
{
	if (!bWasSuccessful || !InviteResult.IsValid())
	{
		return;
	}
	// Each player's progress lives on their own machine (GDD 23.3): a profile is made here first if there is none.
	if (USaveSubsystem_AF* Save = GetGameInstance()->GetSubsystem<USaveSubsystem_AF>())
	{
		if (!Save->IsProfileSaved())
		{
			Save->CreateProfile(USaveSubsystem_AF::GetSuggestedNickname());
		}
		Save->SetTitleDone(true);
	}
	JoinResult(InviteResult);
}

void USessionSubsystem_AF::JoinAddress(const FString& Address)
{
	if (Address.IsEmpty())
	{
		return;
	}
	EndSession();
	// A remembered Steam host (steam.<id>) is reached through Steam's relay again; a typed address is a plain socket.
	TravelTo(Address, !Address.StartsWith(TEXT("steam.")));
}

void USessionSubsystem_AF::NoteHostTravel(const FString& Url)
{
	FollowUrl = Url;
	FollowUntil = FPlatformTime::Seconds() + FollowWindow;
	FollowTries = 0;
	GetGameInstance()->GetTimerManager().ClearTimer(FollowTimer);
}

bool USessionSubsystem_AF::IsFollowingHost() const
{
	return !FollowUrl.IsEmpty() && FPlatformTime::Seconds() < FollowUntil && FollowTries < FollowMaxTries;
}

void USessionSubsystem_AF::StopFollowing()
{
	FollowUrl.Reset();
	FollowTries = 0;
	if (const UGameInstance* GameInstance = GetGameInstance())
	{
		GameInstance->GetTimerManager().ClearTimer(FollowTimer);
	}
}

void USessionSubsystem_AF::OnNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type Failure, const FString& Error)
{
	// A refused connection has no world of its own yet, so no world is as good as this game's world.
	// The host can refuse in several ways: its relay turns the guest away (PendingConnectionFailure), the host itself answers
	// "not now" (FailureReceived), or nothing answers in time. While the guest follows its host, each of them means "try again".
	const bool bRefused = Failure == ENetworkFailure::PendingConnectionFailure || Failure == ENetworkFailure::FailureReceived
		|| Failure == ENetworkFailure::ConnectionTimeout || Failure == ENetworkFailure::ConnectionLost;
	if ((World && World->GetGameInstance() != GetGameInstance()) || !bRefused)
	{
		return;
	}
	if (!IsFollowingHost())
	{
		StopFollowing();
		return;
	}
	// The engine now opens the hub of this machine; the next try goes out from there.
	++Refusals;
	UE_LOG(LogAfterform, Display, TEXT("The host was not ready (%s): try %d of %d in %.1f s"), *Error, FollowTries + 1, FollowMaxTries, FollowDelay);
	GetGameInstance()->GetTimerManager().SetTimer(FollowTimer, this, &USessionSubsystem_AF::FollowHost, FollowDelay, false);
}

void USessionSubsystem_AF::FollowHost()
{
	if (!IsFollowingHost())
	{
		StopFollowing();
		return;
	}
	APlayerController* Player = GetGameInstance()->GetFirstLocalPlayerController();
	if (!Player)
	{
		// The hub of this machine is still loading: look again shortly.
		GetGameInstance()->GetTimerManager().SetTimer(FollowTimer, this, &USessionSubsystem_AF::FollowHost, 0.5f, false);
		return;
	}
	++FollowTries;
	Player->ClientTravel(FollowUrl, TRAVEL_Absolute);
}

void USessionSubsystem_AF::TravelTo(const FString& Address, bool bLocal)
{
	// The player chose where to go: the host of before is not followed any more.
	StopFollowing();
	// A port of 0 (an announcement made before the server listened) means the game's default port.
	FString Host = Address;
	FString Port;
	if (Address.Split(TEXT(":"), &Host, &Port, ESearchCase::IgnoreCase, ESearchDir::FromEnd) && (Port.IsEmpty() || Port == TEXT("0")))
	{
		Port = FString::FromInt(GamePort);
	}
	const FString Url = Port.IsEmpty() ? Host : Host + TEXT(":") + Port;
	// GDD 22.13: the co-op page can bring this machine back to the game it joined.
	if (USaveSubsystem_AF* Save = GetGameInstance()->GetSubsystem<USaveSubsystem_AF>())
	{
		Save->SetLastHost(Url);
	}
	if (APlayerController* Player = GetGameInstance()->GetFirstLocalPlayerController())
	{
		// A game of this network: a plain socket on both sides, also when Steam runs.
		Player->ClientTravel(bLocal ? Url + TEXT("?bIsLanMatch=1") : Url, TRAVEL_Absolute);
	}
}

bool USessionSubsystem_AF::NoteTeamMember(const FString& PlayerKey)
{
	bool bKnown = false;
	TeamKeys.Add(PlayerKey, &bKnown);
	return !bKnown;
}

void USessionSubsystem_AF::EndSession()
{
	TeamKeys.Reset();
	bAnnounceAfterLoad = false;
	StopFollowing();
	IOnlineSessionPtr Sessions = SessionKeys_AF::GetSessions(GetGameInstance());
	if (Sessions.IsValid() && Sessions->GetNamedSession(NAME_GameSession))
	{
		Sessions->DestroySession(NAME_GameSession);
	}
}

bool USessionSubsystem_AF::InviteFriends()
{
	const IOnlineSubsystem* Online = SessionKeys_AF::GetOnline(GetGameInstance());
	const IOnlineExternalUIPtr Overlay = Online && HasStoreService() ? Online->GetExternalUIInterface() : nullptr;
	return Overlay.IsValid() && Overlay->ShowInviteUI(0, NAME_GameSession);
}

void USessionSubsystem_AF::ReadLeaderboard()
{
	LeaderboardRows.Reset();
	const IOnlineSubsystem* Online = SessionKeys_AF::GetOnline(GetGameInstance());
	const IOnlineLeaderboardsPtr Leaderboards = Online && HasStoreService() ? Online->GetLeaderboardsInterface() : nullptr;
	if (!Leaderboards.IsValid())
	{
		LeaderboardState = NSLOCTEXT("Afterform", "LeaderboardNeedsSteam", "The leaderboard needs Steam running");
		OnChanged.Broadcast();
		return;
	}
	LeaderboardState = NSLOCTEXT("Afterform", "LeaderboardLoading", "Loading...");
	LeaderboardRead = MakeShared<FOnlineLeaderboardRead, ESPMode::ThreadSafe>();
	LeaderboardRead->LeaderboardName = LeaderboardName.ToString();
	LeaderboardRead->SortedColumn = LeaderboardName.ToString();
	LeaderboardRead->ColumnMetadata.Add(FColumnMetaData(LeaderboardName.ToString(), EOnlineKeyValuePairDataType::Int32));
	LeaderboardHandle = Leaderboards->AddOnLeaderboardReadCompleteDelegate_Handle(FOnLeaderboardReadCompleteDelegate::CreateUObject(this, &USessionSubsystem_AF::OnLeaderboardRead));
	FOnlineLeaderboardReadRef Read = LeaderboardRead.ToSharedRef();
	if (!Leaderboards->ReadLeaderboardsForFriends(0, Read))
	{
		OnLeaderboardRead(false);
	}
	OnChanged.Broadcast();
}

void USessionSubsystem_AF::OnLeaderboardRead(bool bWasSuccessful)
{
	const IOnlineSubsystem* Online = SessionKeys_AF::GetOnline(GetGameInstance());
	if (const IOnlineLeaderboardsPtr Leaderboards = Online ? Online->GetLeaderboardsInterface() : nullptr)
	{
		Leaderboards->ClearOnLeaderboardReadCompleteDelegate_Handle(LeaderboardHandle);
	}
	LeaderboardRows.Reset();
	if (bWasSuccessful && LeaderboardRead.IsValid())
	{
		TArray<FOnlineStatsRow> Rows = LeaderboardRead->Rows;
		Rows.Sort([](const FOnlineStatsRow& A, const FOnlineStatsRow& B) { return A.Rank < B.Rank; });
		for (const FOnlineStatsRow& Row : Rows)
		{
			int32 Depth = 0;
			if (const FVariantData* Value = Row.Columns.Find(LeaderboardName.ToString()))
			{
				Value->GetValue(Depth);
			}
			LeaderboardRows.Add(FString::Printf(TEXT("%d. %s\t%d"), Row.Rank, *Row.NickName, Depth));
		}
	}
	LeaderboardState = !bWasSuccessful ? NSLOCTEXT("Afterform", "LeaderboardFailed", "Steam did not answer: try again later")
		: LeaderboardRows.Num() == 0 ? NSLOCTEXT("Afterform", "LeaderboardEmpty", "No results yet: finish an attempt") : FText::GetEmpty();
	OnChanged.Broadcast();
}

void USessionSubsystem_AF::WriteBestDepth(int32 Depth)
{
	const IOnlineSubsystem* Online = SessionKeys_AF::GetOnline(GetGameInstance());
	const IOnlineLeaderboardsPtr Leaderboards = Online && HasStoreService() ? Online->GetLeaderboardsInterface() : nullptr;
	const IOnlineIdentityPtr Identity = Online ? Online->GetIdentityInterface() : nullptr;
	const FUniqueNetIdPtr Player = Identity.IsValid() ? Identity->GetUniquePlayerId(0) : nullptr;
	if (!Leaderboards.IsValid() || !Player.IsValid() || Depth <= 0)
	{
		return;
	}
	FOnlineLeaderboardWrite Write;
	Write.LeaderboardNames.Add(LeaderboardName.ToString());
	Write.RatedStat = LeaderboardName.ToString();
	Write.SortMethod = ELeaderboardSort::Descending;
	Write.DisplayFormat = ELeaderboardFormat::Number;
	Write.UpdateMethod = ELeaderboardUpdateMethod::KeepBest;
	Write.SetIntStat(LeaderboardName.ToString(), Depth);
	Leaderboards->WriteLeaderboards(NAME_GameSession, *Player, Write);
	Leaderboards->FlushLeaderboards(NAME_GameSession);
}

TArray<FString> USessionSubsystem_AF::GetLocalAddresses()
{
	TArray<FString> Addresses;
	ISocketSubsystem* Sockets = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	TArray<TSharedPtr<FInternetAddr>> Adapters;
	if (Sockets && Sockets->GetLocalAdapterAddresses(Adapters))
	{
		for (const TSharedPtr<FInternetAddr>& Adapter : Adapters)
		{
			const FString Text = Adapter.IsValid() ? Adapter->ToString(false) : FString();
			// IPv4 only, no loopback and no self-assigned addresses: what a friend could type.
			if (!Text.IsEmpty() && !Text.Contains(TEXT(":")) && !Text.StartsWith(TEXT("127.")) && !Text.StartsWith(TEXT("169.254.")))
			{
				Addresses.AddUnique(Text);
			}
		}
	}
	return Addresses;
}
