#include "Core/SessionSubsystem_AF.h"

#include "Core/SaveSubsystem_AF.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "Kismet/GameplayStatics.h"
#include "OnlineSessionSettings.h"
#include "OnlineSubsystem.h"
#include "OnlineSubsystemUtils.h"
#include "SocketSubsystem.h"
#include "IPAddress.h"
#include "UObject/UObjectGlobals.h"

namespace SessionKeys_AF
{
	/** Session setting with the host's computer name. */
	static const FName HostName(TEXT("HOSTNAME_AF"));

	/** The session interface of the world of a game instance (each Play In Editor window has its own). */
	static IOnlineSessionPtr GetSessions(const UGameInstance* GameInstance)
	{
		const UWorld* World = GameInstance ? GameInstance->GetWorld() : nullptr;
		return World ? Online::GetSessionInterface(World) : nullptr;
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
}

void USessionSubsystem_AF::Deinitialize()
{
	FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(MapHandle);
	EndSession();
	Super::Deinitialize();
}

void USessionSubsystem_AF::HostGame(const FString& HubMap)
{
	EndSession();
	LastError = FText::GetEmpty();
	bAnnounceAfterLoad = true;
	UGameplayStatics::OpenLevel(GetGameInstance(), FName(*HubMap), true, TEXT("listen"));
}

void USessionSubsystem_AF::OnMapLoaded(UWorld* World)
{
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
	FOnlineSessionSettings Settings;
	Settings.bIsLANMatch = true;
	Settings.NumPublicConnections = SessionPlayers;
	Settings.bShouldAdvertise = true;
	Settings.bAllowJoinInProgress = true;
	Settings.bUsesPresence = false;
	Settings.bAllowJoinViaPresence = false;
	Settings.Set(SessionKeys_AF::HostName, FString(FPlatformProcess::ComputerName()), EOnlineDataAdvertisementType::ViaOnlineService);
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

void USessionSubsystem_AF::FindGames()
{
	IOnlineSessionPtr Sessions = SessionKeys_AF::GetSessions(GetGameInstance());
	if (!Sessions.IsValid() || bSearching)
	{
		return;
	}
	LastError = FText::GetEmpty();
	Search = MakeShared<FOnlineSessionSearch>();
	Search->bIsLanQuery = true;
	Search->MaxSearchResults = 20;
	Search->PingBucketSize = 50;
	bSearching = true;
	Found.Reset();
	FindHandle = Sessions->AddOnFindSessionsCompleteDelegate_Handle(FOnFindSessionsCompleteDelegate::CreateUObject(this, &USessionSubsystem_AF::OnFindDone));
	OnChanged.Broadcast();
	if (!Sessions->FindSessions(0, Search.ToSharedRef()))
	{
		OnFindDone(false);
	}
}

void USessionSubsystem_AF::OnFindDone(bool bSuccess)
{
	if (IOnlineSessionPtr Sessions = SessionKeys_AF::GetSessions(GetGameInstance()))
	{
		Sessions->ClearOnFindSessionsCompleteDelegate_Handle(FindHandle);
	}
	bSearching = false;
	bSearched = true;
	Found.Reset();
	if (bSuccess && Search.IsValid())
	{
		for (const FOnlineSessionSearchResult& Result : Search->SearchResults)
		{
			FFoundGame_AF Game;
			if (!Result.Session.SessionSettings.Get(SessionKeys_AF::HostName, Game.HostName) || Game.HostName.IsEmpty())
			{
				Game.HostName = Result.Session.OwningUserName;
			}
			Game.MaxPlayers = FMath::Max(Result.Session.SessionSettings.NumPublicConnections, 1);
			Game.Players = FMath::Clamp(Game.MaxPlayers - Result.Session.NumOpenPublicConnections, 1, Game.MaxPlayers);
			Game.Ping = FMath::Max(Result.PingInMs, 0);
			Found.Add(Game);
		}
	}
	else
	{
		LastError = NSLOCTEXT("Afterform", "SearchFailed", "The search did not work: try again, or join by address.");
	}
	OnChanged.Broadcast();
}

void USessionSubsystem_AF::JoinFound(int32 Index)
{
	IOnlineSessionPtr Sessions = SessionKeys_AF::GetSessions(GetGameInstance());
	if (!Sessions.IsValid() || !Search.IsValid() || !Search->SearchResults.IsValidIndex(Index))
	{
		return;
	}
	if (Sessions->GetNamedSession(NAME_GameSession))
	{
		Sessions->DestroySession(NAME_GameSession);
	}
	LastError = FText::GetEmpty();
	JoinHandle = Sessions->AddOnJoinSessionCompleteDelegate_Handle(FOnJoinSessionCompleteDelegate::CreateUObject(this, &USessionSubsystem_AF::OnJoinDone));
	if (!Sessions->JoinSession(0, NAME_GameSession, Search->SearchResults[Index]))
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
		LastError = NSLOCTEXT("Afterform", "JoinFailed", "Could not join this game: it may be full or gone. Search again, or join by address.");
		OnChanged.Broadcast();
		return;
	}
	TravelTo(Address);
}

void USessionSubsystem_AF::JoinAddress(const FString& Address)
{
	if (Address.IsEmpty())
	{
		return;
	}
	EndSession();
	TravelTo(Address);
}

void USessionSubsystem_AF::TravelTo(const FString& Address)
{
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
		Player->ClientTravel(Url, TRAVEL_Absolute);
	}
}

void USessionSubsystem_AF::EndSession()
{
	bAnnounceAfterLoad = false;
	IOnlineSessionPtr Sessions = SessionKeys_AF::GetSessions(GetGameInstance());
	if (Sessions.IsValid() && Sessions->GetNamedSession(NAME_GameSession))
	{
		Sessions->DestroySession(NAME_GameSession);
	}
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
