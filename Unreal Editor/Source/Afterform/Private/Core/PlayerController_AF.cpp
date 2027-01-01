#include "Core/PlayerController_AF.h"

#include "Characters/HeroCharacter_AF.h"
#include "Core/PlayerState_AF.h"
#include "Core/RunSubsystem_AF.h"

#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Core/DebugSubsystem_AF.h"
#include "Core/PlayerState_AF.h"
#include "Core/SaveSubsystem_AF.h"
#include "UI/ControlsReference_AF.h"
#include "World/PingMarker_AF.h"
#include "World/VoidMist_AF.h"
#include "GameFramework/PlayerState.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Core/SessionSubsystem_AF.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Afterform.h"
#include "Misc/PackageName.h"
#include "PipelineStateCache.h"

const TCHAR* APlayerController_AF::HubMap = TEXT("/Game/Afterform/Maps/L_Interworld");

namespace MenuRules_AF
{
	/** 0 skips the main menu at the start (quick checks in the editor); the game always shows it. */
	static TAutoConsoleVariable<int32> CVarTitle(TEXT("Afterform.Menu.Title"), 1,
		TEXT("1 = the main menu greets the player at the start of the game, 0 = the game starts in the Interworld at once."));
}

void APlayerController_AF::ClientShowMessage_Implementation(const FText& Message, float Duration)
{
	CenterMessage = Message;
	CenterMessageEndTime = GetWorld() ? GetWorld()->GetTimeSeconds() + Duration : 0.0f;
}

void APlayerController_AF::ClientNoteStat_Implementation(uint8 Stat, int32 Amount)
{
	USaveSubsystem_AF* Save = USaveSubsystem_AF::Get(this);
	if (!Save || Stat > uint8(EStat_AF::EchoesEarned))
	{
		return;
	}
	for (const FAchievement_AF* Earned : Save->AddStat(EStat_AF(Stat), Amount))
	{
		ShowLocalMessage(FText::Format(NSLOCTEXT("Afterform", "AchievementEarned", "Achievement: {0}"), Earned->Name), 4.0f);
	}
}

void APlayerController_AF::ShareNickname()
{
	// The nickname of the open profile (owner, 2026-11-09): the player's name on every machine of the game.
	const USaveSubsystem_AF* Save = USaveSubsystem_AF::Get(this);
	if (IsLocalController() && Save && Save->IsProfileSaved())
	{
		SetName(Save->GetNickname());
	}
}

void APlayerController_AF::ShowLocalMessage(const FText& Message, float Duration)
{
	CenterMessage = Message;
	CenterMessageEndTime = GetWorld() ? GetWorld()->GetTimeSeconds() + Duration : 0.0f;
}

void APlayerController_AF::SetPersonalMark(AActor* Portal, bool bMarked)
{
	if (bMarked && Portal)
	{
		PersonalMarks.Add(Portal);
	}
	else
	{
		PersonalMarks.Remove(Portal);
	}
}

void APlayerController_AF::ShareReturnTree()
{
	const URunSubsystem_AF* Run = URunSubsystem_AF::Get(this);
	if (!Run || !IsLocalController())
	{
		return;
	}
	if (HasAuthority())
	{
		ServerSetTreeNodes_Implementation(Run->GetTreeNodes());
	}
	else
	{
		ServerSetTreeNodes(Run->GetTreeNodes());
	}
}

void APlayerController_AF::ServerSetTreeNodes_Implementation(const TArray<FString>& Nodes)
{
	if (APlayerState_AF* TreeOwner = GetPlayerState<APlayerState_AF>())
	{
		TreeOwner->SetTreeNodes(Nodes);
	}
}

void APlayerController_AF::ClientBankAttempt_Implementation(const FWallet_AF& Kept, const FString& RunId, int32 Depth, uint8 Outcome)
{
	if (URunSubsystem_AF* Run = URunSubsystem_AF::Get(this))
	{
		Run->BankForGuest(Kept, RunId, Depth, (EAttemptOutcome_AF)Outcome);
	}
}

void APlayerController_AF::ClientNoteGuardian_Implementation(FName Code)
{
	URunSubsystem_AF* Run = URunSubsystem_AF::Get(this);
	if (Run && Run->NoteGuardian(Code))
	{
		ClientShowMessage(NSLOCTEXT("Afterform", "FinaleOpened", "Three Guardians have fallen: the Heart of the Rift opens in the Interworld"), 6.0f);
	}
}

void APlayerController_AF::ClientNoteFinale_Implementation()
{
	if (URunSubsystem_AF* Run = URunSubsystem_AF::Get(this))
	{
		Run->NoteFinale();
	}
}

void APlayerController_AF::ClientCoverWithMist_Implementation(float Seconds)
{
	if (PlayerCameraManager)
	{
		PlayerCameraManager->StartCameraFade(0.0f, 1.0f, FMath::Max(Seconds, 0.05f), GetMistColor(), false, true);
	}
	// The game instance outlives the map: the next map's controller clears the mist it finds noted here.
	if (URunSubsystem_AF* Run = URunSubsystem_AF::Get(this))
	{
		Run->bArriveInMist = true;
	}
}

void APlayerController_AF::PawnLeavingGame()
{
	URunSubsystem_AF* Run = URunSubsystem_AF::Get(this);
	if (AHeroCharacter_AF* Hero = Cast<AHeroCharacter_AF>(GetPawn()); Run && Hero && HasAuthority())
	{
		Run->StoreHeroes({ Hero });
	}
	Super::PawnLeavingGame();
}

void APlayerController_AF::PreClientTravel(const FString& PendingURL, ETravelType TravelType, bool bIsSeamlessTravel)
{
	Super::PreClientTravel(PendingURL, TravelType, bIsSeamlessTravel);

	// The host's travel reaches a guest as a relative address (the same host, another map); a join of the player's own is absolute.
	USessionSubsystem_AF* Sessions = USessionSubsystem_AF::Get(this);
	if (Sessions && IsLocalController() && GetNetMode() == NM_Client && TravelType == TRAVEL_Relative && GEngine)
	{
		const FWorldContext* Context = GEngine->GetWorldContextFromWorld(GetWorld());
		FURL Base = Context ? Context->LastURL : GetWorld()->URL;
		const FURL Next(&Base, *PendingURL, TravelType);
		Sessions->NoteHostTravel(Next.ToString());
	}
}

namespace DamageNumbersSettings_AF
{
	/** GDD 21.22: damage numbers must be configurable (1 = shown, 0 = off). */
	static TAutoConsoleVariable<int32> CVarDamageNumbers(TEXT("Afterform.DamageNumbers"), 1,
		TEXT("Floating damage numbers of your own hits: 1 = shown, 0 = off (GDD 21.22)."));
}

void APlayerController_AF::ClientNotifyHit_Implementation(bool bWeakPoint, float Damage, FVector_NetQuantize Location, bool bBrokeGuard, AActor* Target)
{
	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	LastHitTime = Now;
	bLastHitWeakPoint = bWeakPoint;

	DamageNumbers.RemoveAll([Now](const FDamageNumber_AF& Number) { return Now - Number.Time > DamageNumberLifetime; });
	if (DamageNumbersSettings_AF::CVarDamageNumbers.GetValueOnGameThread() == 0 || Damage <= 0.0f)
	{
		return;
	}

	// A quick follow-up on the same target grows its number (and makes it pop again) instead of adding another.
	FDamageNumber_AF* Same = Target ? DamageNumbers.FindByPredicate([Target, Now](const FDamageNumber_AF& Number)
	{
		return Number.Target.Get() == Target && Now - Number.Time < DamageNumberMergeTime;
	}) : nullptr;
	if (Same)
	{
		Same->Damage += Damage;
		Same->Location = Location;
		Same->bWeakPoint |= bWeakPoint;
		Same->bBrokeGuard |= bBrokeGuard;
		Same->Time = Now;
		++Same->Hits;
		return;
	}

	// Numbers of different targets alive together sit at alternating sides so they do not cover each other.
	FDamageNumber_AF Number;
	Number.Location = Location;
	Number.Damage = Damage;
	Number.bWeakPoint = bWeakPoint;
	Number.bBrokeGuard = bBrokeGuard;
	Number.Time = Now;
	Number.StartTime = Now;
	Number.Target = Target;
	static const float Sides[] = { 50.0f, -50.0f, 110.0f, -110.0f };
	Number.Side = Sides[DamageNumbers.Num() % UE_ARRAY_COUNT(Sides)];
	DamageNumbers.Add(Number);
}

void APlayerController_AF::BeginPlay()
{
	Super::BeginPlay();

	// The co-op pages follow the network search of this machine.
	if (USessionSubsystem_AF* Sessions = IsLocalController() ? USessionSubsystem_AF::Get(this) : nullptr)
	{
		SessionsHandle = Sessions->OnChanged.AddUObject(this, &APlayerController_AF::OnSessionsChanged);
	}

	if (IsLocalController())
	{
		MenuSettings_AF::FitQualityOnce();
		MenuSettings_AF::KeepPictureSharp();
		// The mist under the place: every machine makes its own.
		AVoidMist_AF::EnsureFor(GetWorld());
	}

	// A new map has a new player state: it learns again what the player has returned, and the player's name.
	ShareReturnTree();
	ShareNickname();

	// GDD 4.2: the hero and the attack direction stay visible - no looking from under the floor or straight down.
	if (PlayerCameraManager)
	{
		PlayerCameraManager->ViewPitchMin = CameraPitchMin;
		PlayerCameraManager->ViewPitchMax = CameraPitchMax;
	}

	// The mist of the last map's way out clears slowly here: the move between maps reads as one motion.
	// A guest whose host was not ready yet waits in this machine's hub for the next try: the mist stays until it arrives.
	const USessionSubsystem_AF* Following = IsLocalController() ? USessionSubsystem_AF::Get(this) : nullptr;
	const bool bFollowing = Following && Following->IsFollowingHost() && GetNetMode() == NM_Standalone;
	URunSubsystem_AF* MistRun = IsLocalController() ? URunSubsystem_AF::Get(this) : nullptr;
	if (bFollowing && PlayerCameraManager)
	{
		PlayerCameraManager->StartCameraFade(1.0f, 1.0f, 0.05f, GetMistColor(), false, true);
	}
	else if (MistRun && MistRun->bArriveInMist && PlayerCameraManager)
	{
		MistRun->bArriveInMist = false;
		// The mist stays while the graphics card prepares what the new map draws (see UpdateArrivalMist): the work that used
		// to stutter in the first fight is done behind the cover.
		PlayerCameraManager->StartCameraFade(1.0f, 1.0f, 0.05f, GetMistColor(), false, true);
		bWarmingUp = true;
		WarmSeconds = 0.0f;
		QuietSeconds = 0.0f;
		StallSeconds = 0.0f;
		WarmStartCount = -1;
	}

	if (ShouldShowTitle())
	{
		OpenMenu(EMenuPage_AF::Title);
	}
	else if (USaveSubsystem_AF* Save = IsLocalController() ? USaveSubsystem_AF::Get(this) : nullptr)
	{
		// A game that started anywhere else (a map opened on its own, a test, a guest) has passed the main menu.
		Save->SetTitleDone(true);

		// The viewport keeps the input mode of the last map: after the menu (New game, Load, Join) the mouse would stay a
		// free cursor and the camera would not turn. A new map of play always starts in game input.
		bShowMouseCursor = false;
		SetInputMode(FInputModeGameOnly());

		// A failed join brings the player back here: say why, instead of a silent return.
		const FText Error = Save->TakeConnectionError();
		if (bFollowing)
		{
			ClientShowMessage(NSLOCTEXT("Afterform", "FollowingHost", "The host is opening the way: joining again..."), 6.0f);
		}
		else if (!Error.IsEmpty())
		{
			ClientShowMessage(Error, 8.0f);
		}
	}
}

bool APlayerController_AF::ShouldShowTitle() const
{
	const USaveSubsystem_AF* Save = USaveSubsystem_AF::Get(this);
	const UWorld* World = GetWorld();
	return IsLocalController() && Save && !Save->IsTitleDone() && !GIsAutomationTesting && World && GetNetMode() == NM_Standalone
		&& World->GetMapName().Contains(FPackageName::GetShortName(HubMap)) && MenuRules_AF::CVarTitle.GetValueOnGameThread() != 0
		&& !FString(FCommandLine::Get()).Contains(TEXT("SmokeRun"));
}

void APlayerController_AF::OpenMenu(EMenuPage_AF Page)
{
	const bool bWasOpen = Menu.IsOpen();
	if (Page == EMenuPage_AF::Title || Page == EMenuPage_AF::Pause)
	{
		Menu.SetInGame(Page == EMenuPage_AF::Pause);
	}
	Menu.Open(Page, this);
	if (Menu.IsOpen() && !bWasOpen)
	{
		SetFreeCursor(true);
		// Single player: a menu pauses the fight (GDD 21.15: Esc - pause). In co-op the game goes on.
		if (GetNetMode() == NM_Standalone && !IsPaused())
		{
			bPausedByMenu = SetPause(true);
		}
	}
	else if (!Menu.IsOpen() && bWasOpen)
	{
		bFreeCursorPinned = false;
		SetFreeCursor(false);
		if (bPausedByMenu)
		{
			SetPause(false);
			bPausedByMenu = false;
		}
	}
}

void APlayerController_AF::RunMenuLine(int32 Index, int32 Step)
{
	if (!Menu.GetItems().IsValidIndex(Index) || !Menu.GetItems()[Index].bEnabled)
	{
		return;
	}
	Menu.Select(Index);
	const FMenuItem_AF Item = Menu.GetItems()[Index];
	USaveSubsystem_AF* Save = USaveSubsystem_AF::Get(this);
	URunSubsystem_AF* Run = URunSubsystem_AF::Get(this);
	if (Item.bAdjustable)
	{
		// A setting changes only through its arrows (owner, 2026-11-09): choosing the line itself only picks it.
		if (Step != 0)
		{
			MenuSettings_AF::Change(Item.Command, Step, this);
			Menu.Refresh(this);
		}
		return;
	}
	switch (Item.Command)
	{
	case EMenuCommand_AF::Continue:
	{
		if (!Save)
		{
			return;
		}
		const TArray<FProfileEntry_AF> Profiles = Save->GetProfiles();
		StartGame(Save->IsProfileSaved() ? Save->GetActiveSlot() : Profiles.Num() > 0 ? Profiles[0].Slot : 1);
		break;
	}
	case EMenuCommand_AF::NewGame:
		// A profile is named first (owner, 2026-11-09): the offered name is this computer's user name.
		Menu.StartName(USaveSubsystem_AF::GetSuggestedNickname(), false);
		Menu.Open(EMenuPage_AF::NewProfile, this);
		break;
	case EMenuCommand_AF::Rename:
	{
		const UProfileSave_AF* Named = Save ? Save->PeekProfile(Menu.GetPendingSlot()) : nullptr;
		Menu.StartName(Named ? Named->Nickname : FString(), true);
	}
		Menu.Open(EMenuPage_AF::NewProfile, this);
		break;
	case EMenuCommand_AF::CreateProfile:
	{
		const FString Name = USaveSubsystem_AF::CleanNickname(Menu.GetTypedName()).TrimEnd();
		if (!Save || Name.IsEmpty())
		{
			break;
		}
		if (Menu.IsRenaming())
		{
			// The profile of the page is opened to be renamed; the open game stays as it is when it is the same one.
			const int32 Keep = Save->GetActiveSlot();
			if (Keep != Menu.GetPendingSlot())
			{
				Save->FlushStats();
				Save->LoadProfile(Menu.GetPendingSlot());
			}
			Save->SetNickname(Name);
			if (Keep != Menu.GetPendingSlot())
			{
				Save->LoadProfile(Keep);
			}
			ShareNickname();
			Menu.Open(EMenuPage_AF::Profile, this);
			break;
		}
		// Only made (owner, 2026-11-09: no "create and play"): the chosen profile stays chosen; the very first one becomes the
		// chosen one, so Continue has something to play. The list shows the new one picked.
		const bool bHadProfile = Save->IsProfileSaved();
		const int32 Keep = Save->GetActiveSlot();
		Save->FlushStats();
		const int32 Slot = Save->CreateProfile(Name);
		if (bHadProfile)
		{
			Save->LoadProfile(Keep);
		}
		else if (Run)
		{
			Run->UseProfile(Slot);
		}
		Menu.Open(EMenuPage_AF::Saves, this);
		for (int32 Line = 0; Line < Menu.GetItems().Num(); ++Line)
		{
			if (Menu.GetItems()[Line].Command == EMenuCommand_AF::OpenProfile && Menu.GetItems()[Line].Slot == Slot)
			{
				Menu.Select(Line);
			}
		}
		break;
	}
	case EMenuCommand_AF::ChooseProfile:
		// The chosen profile is the one Continue plays: the Interworld is built again from it, under the main menu.
		if (Save && Run && Item.Slot != Save->GetActiveSlot())
		{
			Save->FlushStats();
			if (Run->IsAttemptRunning())
			{
				Run->LeaveAttempt();
			}
			Run->UseProfile(Item.Slot);
			Save->SetTitleDone(false);
			UGameplayStatics::OpenLevel(this, FName(HubMap));
		}
		break;
	case EMenuCommand_AF::OpenProfile:
		Menu.SetPendingSlot(Item.Slot);
		Menu.Open(EMenuPage_AF::Profile, this);
		break;
	case EMenuCommand_AF::OpenAchievements:
		Menu.Open(EMenuPage_AF::Achievements, this);
		break;
	case EMenuCommand_AF::OpenLeaderboard:
		Menu.Open(EMenuPage_AF::Leaderboard, this);
		if (USessionSubsystem_AF* Sessions = USessionSubsystem_AF::Get(this))
		{
			Sessions->ReadLeaderboard();
		}
		break;
	case EMenuCommand_AF::InviteFriends:
		if (USessionSubsystem_AF* Sessions = USessionSubsystem_AF::Get(this))
		{
			if (!Sessions->InviteFriends())
			{
				ShowLocalMessage(NSLOCTEXT("Afterform", "InviteNeedsSteam", "Invites need the Steam overlay: Steam must be running"), 4.0f);
			}
		}
		break;
	case EMenuCommand_AF::LoadSave:
		StartGame(Item.Slot);
		break;
	case EMenuCommand_AF::OpenSaves:
		Menu.Open(EMenuPage_AF::Saves, this);
		break;
	case EMenuCommand_AF::DeleteSave:
		Menu.SetPendingSlot(Item.Slot);
		Menu.Open(EMenuPage_AF::ConfirmDelete, this);
		break;
	case EMenuCommand_AF::OpenCoop:
		Menu.Open(EMenuPage_AF::Coop, this);
		break;
	case EMenuCommand_AF::OpenJoin:
		Menu.Open(EMenuPage_AF::Join, this);
		break;
	case EMenuCommand_AF::OpenBrowse:
		Menu.Open(EMenuPage_AF::Browse, this);
		if (USessionSubsystem_AF* Sessions = USessionSubsystem_AF::Get(this))
		{
			Sessions->FindGames();
		}
		break;
	case EMenuCommand_AF::SearchAgain:
		if (USessionSubsystem_AF* Sessions = USessionSubsystem_AF::Get(this))
		{
			Sessions->FindGames();
		}
		break;
	case EMenuCommand_AF::PasteAddress:
	{
		FString Clipboard;
		FPlatformApplicationMisc::ClipboardPaste(Clipboard);
		Menu.SetAddress(Clipboard);
		Menu.Refresh(this);
		break;
	}
	case EMenuCommand_AF::Host:
	case EMenuCommand_AF::HostLocal:
	case EMenuCommand_AF::Join:
	case EMenuCommand_AF::JoinFound:
	case EMenuCommand_AF::Rejoin:
		if (Save)
		{
			// Each player's progress lives on their own machine (GDD 23.3): playing together needs a save here too.
			if (!Save->IsProfileSaved())
			{
				Save->CreateProfile(USaveSubsystem_AF::GetSuggestedNickname());
			}
			Save->SetTitleDone(true);
			if (Run)
			{
				Run->UseProfile(Save->GetActiveSlot());
			}
			USessionSubsystem_AF* Sessions = USessionSubsystem_AF::Get(this);
			if (Item.Command == EMenuCommand_AF::Host || Item.Command == EMenuCommand_AF::HostLocal)
			{
				// The hub as a listen server, announced once it is loaded: a Steam lobby, or a game of this network.
				if (Sessions)
				{
					Sessions->HostGame(HubMap, Item.Command == EMenuCommand_AF::HostLocal);
				}
				else
				{
					UGameplayStatics::OpenLevel(this, FName(HubMap), true, TEXT("listen"));
				}
			}
			else if (Item.Command == EMenuCommand_AF::JoinFound && Sessions)
			{
				Sessions->JoinFound(Item.Slot);
			}
			else if (Item.Command == EMenuCommand_AF::Rejoin)
			{
				if (Sessions)
				{
					Sessions->JoinAddress(Save->GetLastHost());
				}
				else
				{
					UGameplayStatics::OpenLevel(this, FName(*Save->GetLastHost()));
				}
			}
			else if (!Menu.GetAddress().IsEmpty())
			{
				// The same as the console's "open <address>": the engine connects and loads the host's map.
				if (Sessions)
				{
					Sessions->JoinAddress(Menu.GetAddress());
				}
				else
				{
					UGameplayStatics::OpenLevel(this, FName(*Menu.GetAddress()));
				}
			}
		}
		break;
	case EMenuCommand_AF::OpenSettings:
		Menu.Open(EMenuPage_AF::Settings, this);
		break;
	case EMenuCommand_AF::OpenControls:
		Menu.Open(EMenuPage_AF::Controls, this);
		break;
	case EMenuCommand_AF::Resume:
		OpenMenu(EMenuPage_AF::None);
		break;
	case EMenuCommand_AF::LeaveToTitle:
		Menu.Open(EMenuPage_AF::ConfirmLeave, this);
		break;
	case EMenuCommand_AF::Quit:
		UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
		break;
	case EMenuCommand_AF::Yes:
		if (Menu.GetPage() == EMenuPage_AF::ConfirmDelete && Save)
		{
			Save->DeleteProfile(Menu.GetPendingSlot());
			if (Run && !Run->IsAttemptRunning())
			{
				Run->ReloadProfile();
			}
			Menu.Open(Save->HasProfiles() ? EMenuPage_AF::Saves : EMenuPage_AF::Title, this);
		}
		else if (Menu.GetPage() == EMenuPage_AF::ConfirmLeave)
		{
			LeaveToTitle();
		}
		break;
	case EMenuCommand_AF::Back:
		OpenMenu(Menu.GetParentPage());
		break;
	default:
		break;
	}
}

void APlayerController_AF::StartGame(int32 Slot)
{
	USaveSubsystem_AF* Save = USaveSubsystem_AF::Get(this);
	URunSubsystem_AF* Run = URunSubsystem_AF::Get(this);
	if (!Save || !Run)
	{
		return;
	}
	Save->SetTitleDone(true);
	// The hub around the menu was built from the open save: playing that one needs no new map.
	if (Slot == Save->GetActiveSlot() && Save->IsProfileSaved() && !Run->IsAttemptRunning())
	{
		ShareNickname();
		OpenMenu(EMenuPage_AF::None);
		return;
	}
	if (Run->IsAttemptRunning())
	{
		Run->LeaveAttempt();
	}
	Run->UseProfile(Slot);
	UGameplayStatics::OpenLevel(this, FName(HubMap));
}

void APlayerController_AF::LeaveToTitle()
{
	if (URunSubsystem_AF* Run = URunSubsystem_AF::Get(this))
	{
		if (Run->IsAttemptRunning())
		{
			Run->LeaveAttempt();
		}
	}
	if (USaveSubsystem_AF* Save = USaveSubsystem_AF::Get(this))
	{
		Save->SetTitleDone(false);
	}
	// A host takes the others with it, a guest leaves the host: either way the next map is this machine's own hub.
	if (USessionSubsystem_AF* Sessions = USessionSubsystem_AF::Get(this))
	{
		Sessions->EndSession();
	}
	UGameplayStatics::OpenLevel(this, FName(HubMap));
}

bool APlayerController_AF::CanChat() const
{
	// Alone there is nobody to write to.
	return GetNetMode() != NM_Standalone;
}

void APlayerController_AF::SetChatOpen(bool bOpen, bool bSend)
{
	if (!bOpen && bSend)
	{
		const FString Line = ChatDraft.TrimStartAndEnd();
		if (!Line.IsEmpty())
		{
			ServerSayToTeam(Line);
		}
	}
	bChatOpen = bOpen && CanChat();
	ChatDraft.Reset();
}

void APlayerController_AF::ServerSayToTeam_Implementation(const FString& Text)
{
	// The server trusts no length: the line is cut here again.
	const FString Line = Text.TrimStartAndEnd().Left(MaxChatLength);
	if (Line.IsEmpty() || !PlayerState)
	{
		return;
	}
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (APlayerController_AF* Listener = Cast<APlayerController_AF>(It->Get()))
		{
			Listener->ClientHearTeam(PlayerState->GetPlayerName(), PlayerState->GetPlayerId(), Line);
		}
	}
}

void APlayerController_AF::ClientHearTeam_Implementation(const FString& Author, int32 AuthorId, const FString& Text)
{
	FChatLine_AF Line;
	Line.Author = Author;
	Line.Color = APingMarker_AF::GetPlayerColor(AuthorId);
	Line.Text = Text;
	Line.Time = FPlatformTime::Seconds();
	ChatLines.Add(Line);
	if (ChatLines.Num() > MaxChatLines)
	{
		ChatLines.RemoveAt(0);
	}
}

void APlayerController_AF::ClientHearTeamEvent_Implementation(ETeamEvent_AF Event, const FString& Who, int32 WhoId, const FString& Other)
{
	const FText Name = FText::FromString(Who);
	FText Text;
	switch (Event)
	{
	case ETeamEvent_AF::Joined:
		Text = FText::Format(NSLOCTEXT("Afterform", "TeamJoined", "{0}: joins the team"), Name);
		break;
	case ETeamEvent_AF::Left:
		Text = FText::Format(NSLOCTEXT("Afterform", "TeamLeft", "{0}: the thread is severed, the hero waits for a rejoin"), Name);
		break;
	case ETeamEvent_AF::Returned:
		Text = FText::Format(NSLOCTEXT("Afterform", "TeamReturned", "{0}: back, the thread holds again"), Name);
		break;
	case ETeamEvent_AF::Fell:
		Text = FText::Format(NSLOCTEXT("Afterform", "TeamFell", "{0}: the hero has fallen, the soul waits at its shell"), Name);
		break;
	case ETeamEvent_AF::Restored:
		Text = Other.IsEmpty() ? FText::Format(NSLOCTEXT("Afterform", "TeamRestoredAlone", "{0}: back in the shell"), Name)
			: FText::Format(NSLOCTEXT("Afterform", "TeamRestored", "{0}: back in the shell, restored by {1}"), Name, FText::FromString(Other));
		break;
	}
	FChatLine_AF Line;
	Line.Author = Who;
	Line.Color = APingMarker_AF::GetPlayerColor(WhoId);
	Line.Text = Text.ToString();
	Line.Time = FPlatformTime::Seconds();
	Line.bEvent = true;
	ChatLines.Add(Line);
	if (ChatLines.Num() > MaxChatLines)
	{
		ChatLines.RemoveAt(0);
	}
}

bool APlayerController_AF::HandleMenuChar(TCHAR Typed)
{
	// A line for the team: every printed character goes into it.
	if (bChatOpen)
	{
		if (Typed >= 32 && ChatDraft.Len() < MaxChatLength)
		{
			ChatDraft.AppendChar(Typed);
		}
		return true;
	}
	if (!Menu.IsTypingName() || Typed < 32)
	{
		return false;
	}
	Menu.TypeName(Typed);
	Menu.Refresh(this);
	return true;
}

bool APlayerController_AF::HandleMenuKey(const FKey& Key)
{
	// The nickname page: letters arrive as characters (HandleMenuChar), so letter keys never move the pick there.
	if (Menu.IsTypingName())
	{
		if (Key == EKeys::BackSpace)
		{
			Menu.EraseName();
			Menu.Refresh(this);
			return true;
		}
		const bool bNavigation = Key == EKeys::Up || Key == EKeys::Down || Key == EKeys::Enter || Key.IsMouseButton() || Key.IsGamepadKey();
		if (!bNavigation)
		{
			return true;
		}
	}
	// The wheel scrolls a long list and changes nothing (owner, 2026-11-09).
	if (Key == EKeys::MouseScrollUp || Key == EKeys::MouseScrollDown)
	{
		Menu.Scroll(Key == EKeys::MouseScrollUp ? -1 : 1);
		return true;
	}
	// Tabs of the settings: Q / E, Tab, the shoulder buttons.
	if (Menu.GetPage() == EMenuPage_AF::Settings)
	{
		const bool bPrevious = Key == EKeys::Q || Key == EKeys::Gamepad_LeftShoulder || (Key == EKeys::Tab && IsInputKeyDown(EKeys::LeftShift));
		const bool bNext = Key == EKeys::E || Key == EKeys::Gamepad_RightShoulder || (Key == EKeys::Tab && !IsInputKeyDown(EKeys::LeftShift));
		if (bPrevious || bNext)
		{
			Menu.TurnTab(bPrevious ? -1 : 1, this);
			return true;
		}
	}
	if (Menu.GetPage() == EMenuPage_AF::Join)
	{
		static const FKey DigitKeys[] = { EKeys::Zero, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
		static const FKey PadKeys[] = { EKeys::NumPadZero, EKeys::NumPadOne, EKeys::NumPadTwo, EKeys::NumPadThree, EKeys::NumPadFour, EKeys::NumPadFive,
			EKeys::NumPadSix, EKeys::NumPadSeven, EKeys::NumPadEight, EKeys::NumPadNine };
		for (int32 Digit = 0; Digit < 10; ++Digit)
		{
			if (Key == DigitKeys[Digit] || Key == PadKeys[Digit])
			{
				Menu.TypeAddress(TEXT('0') + Digit);
				Menu.Refresh(this);
				return true;
			}
		}
		if (Key == EKeys::Period || Key == EKeys::Decimal || Key == EKeys::Semicolon)
		{
			Menu.TypeAddress(Key == EKeys::Semicolon ? TEXT(':') : TEXT('.'));
			Menu.Refresh(this);
			return true;
		}
		if (Key == EKeys::BackSpace)
		{
			Menu.EraseAddress();
			Menu.Refresh(this);
			return true;
		}
		if (Key == EKeys::V && IsInputKeyDown(EKeys::LeftControl))
		{
			FString Clipboard;
			FPlatformApplicationMisc::ClipboardPaste(Clipboard);
			Menu.SetAddress(Clipboard);
			Menu.Refresh(this);
			return true;
		}
	}
	if (Key == EKeys::Up || Key == EKeys::W || Key == EKeys::Gamepad_DPad_Up || Key == EKeys::Gamepad_LeftStick_Up)
	{
		Menu.Move(-1);
		return true;
	}
	if (Key == EKeys::Down || Key == EKeys::S || Key == EKeys::Gamepad_DPad_Down || Key == EKeys::Gamepad_LeftStick_Down)
	{
		Menu.Move(1);
		return true;
	}
	const bool bLeft = Key == EKeys::Left || Key == EKeys::A || Key == EKeys::Gamepad_DPad_Left || Key == EKeys::Gamepad_LeftStick_Left;
	const bool bRight = Key == EKeys::Right || Key == EKeys::D || Key == EKeys::Gamepad_DPad_Right || Key == EKeys::Gamepad_LeftStick_Right;
	if ((bLeft || bRight) && Menu.GetPage() == EMenuPage_AF::Controls)
	{
		Menu.TurnTab(bLeft ? -1 : 1, this);
		return true;
	}
	if ((bLeft || bRight) && Menu.GetItems().IsValidIndex(Menu.GetSelected()) && Menu.GetItems()[Menu.GetSelected()].bAdjustable)
	{
		RunMenuLine(Menu.GetSelected(), bLeft ? -1 : 1);
		return true;
	}
	if (Key == EKeys::Enter || Key == EKeys::SpaceBar || Key == EKeys::Gamepad_FaceButton_Bottom)
	{
		RunMenuLine(Menu.GetSelected());
		return true;
	}
	if ((Key == EKeys::Delete || Key == EKeys::Gamepad_FaceButton_Top) && Menu.GetPage() == EMenuPage_AF::Saves && Menu.GetItems().IsValidIndex(Menu.GetSelected()))
	{
		const FMenuItem_AF& Item = Menu.GetItems()[Menu.GetSelected()];
		if (Item.Command == EMenuCommand_AF::OpenProfile)
		{
			Menu.SetPendingSlot(Item.Slot);
			Menu.Open(EMenuPage_AF::ConfirmDelete, this);
		}
		return true;
	}
	if (Key == EKeys::LeftMouseButton || Key == EKeys::RightMouseButton)
	{
		float MouseX = 0.0f;
		float MouseY = 0.0f;
		if (!GetMousePosition(MouseX, MouseY))
		{
			return true;
		}
		// A tab of the page.
		for (int32 Tab = 0; Key == EKeys::LeftMouseButton && Tab < Menu.TabBoxes.Num(); ++Tab)
		{
			if (Menu.TabBoxes[Tab].bIsValid && Menu.TabBoxes[Tab].IsInside(FVector2D(MouseX, MouseY)))
			{
				Menu.SetTab(Tab, this);
				return true;
			}
		}
		// The scroll bar of a long list: an arrow moves it by one line, a press on the track brings that part of the list.
		if (Key == EKeys::LeftMouseButton)
		{
			const FVector2D Point(MouseX, MouseY);
			if (Menu.ScrollUpBox.bIsValid && Menu.ScrollUpBox.IsInside(Point))
			{
				Menu.Scroll(-1);
				return true;
			}
			if (Menu.ScrollDownBox.bIsValid && Menu.ScrollDownBox.IsInside(Point))
			{
				Menu.Scroll(1);
				return true;
			}
			if (Menu.ScrollTrackBox.bIsValid && Menu.ScrollTrackBox.IsInside(Point))
			{
				const float Along = FMath::Clamp((MouseY - Menu.ScrollTrackBox.Min.Y) / FMath::Max(Menu.ScrollTrackBox.GetSize().Y, 1.0f), 0.0f, 1.0f);
				const int32 Hidden = FMath::Max(Menu.GetItems().Num() - FMenu_AF::VisibleLines, 0);
				Menu.Scroll(FMath::RoundToInt(Along * Hidden) - Menu.GetFirstVisible());
				return true;
			}
		}
		// The bar of a slider: the value goes where the mouse is, and follows it while the button is held.
		for (int32 Index = 0; Key == EKeys::LeftMouseButton && Index < Menu.SliderBoxes.Num(); ++Index)
		{
			if (Menu.SliderBoxes[Index].bIsValid && Menu.SliderBoxes[Index].IsInside(FVector2D(MouseX, MouseY)))
			{
				DraggedSlider = Index;
				DraggedBar = Menu.SliderBoxes[Index];
				Menu.Select(Index);
				DragSlider();
				return true;
			}
		}
		// The arrows of a setting (owner, 2026-11-09: settings change through the arrows, not by a click on the line).
		for (int32 Index = 0; Key == EKeys::LeftMouseButton && Index < Menu.LeftArrowBoxes.Num() && Index < Menu.RightArrowBoxes.Num(); ++Index)
		{
			const int32 Step = Menu.LeftArrowBoxes[Index].bIsValid && Menu.LeftArrowBoxes[Index].IsInside(FVector2D(MouseX, MouseY)) ? -1
				: Menu.RightArrowBoxes[Index].bIsValid && Menu.RightArrowBoxes[Index].IsInside(FVector2D(MouseX, MouseY)) ? 1 : 0;
			if (Step != 0)
			{
				RunMenuLine(Index, Step);
				return true;
			}
		}
		for (int32 Index = 0; Index < Menu.ItemBoxes.Num(); ++Index)
		{
			if (!Menu.ItemBoxes[Index].IsInside(FVector2D(MouseX, MouseY)))
			{
				continue;
			}
			const FMenuItem_AF& Item = Menu.GetItems()[Index];
			if (Key == EKeys::RightMouseButton)
			{
				if (Item.Command == EMenuCommand_AF::OpenProfile)
				{
					Menu.SetPendingSlot(Item.Slot);
					Menu.Open(EMenuPage_AF::ConfirmDelete, this);
				}
			}
			else
			{
				// A setting's line is only picked; any other line runs.
				RunMenuLine(Index);
			}
			break;
		}
		return true;
	}
	if (Key == EKeys::Gamepad_FaceButton_Right || (Key == EKeys::BackSpace && Menu.GetPage() != EMenuPage_AF::Join))
	{
		OpenMenu(Menu.GetParentPage());
		return true;
	}
	return false;
}

void APlayerController_AF::SetControlsOpen(bool bOpen)
{
	if (bControlsOpen == bOpen)
	{
		return;
	}
	bControlsOpen = bOpen;
	// Single player: reading the controls pauses the fight (GDD 21.15: Esc - pause). In co-op the game goes on.
	if (bOpen && GetNetMode() == NM_Standalone && !IsPaused())
	{
		bPausedByControls = SetPause(true);
	}
	else if (!bOpen && bPausedByControls)
	{
		SetPause(false);
		bPausedByControls = false;
	}
}

void APlayerController_AF::SetControlsPage(int32 Page)
{
	ControlsPage = (Page % ControlsReference_AF::PageCount + ControlsReference_AF::PageCount) % ControlsReference_AF::PageCount;
}

bool APlayerController_AF::HandleControlsKey(const FKey& Key)
{
	if (Key == EKeys::Right || Key == EKeys::D || Key == EKeys::MouseScrollDown || Key == EKeys::Gamepad_DPad_Right || Key == EKeys::PageDown)
	{
		SetControlsPage(ControlsPage + 1);
		return true;
	}
	if (Key == EKeys::Left || Key == EKeys::A || Key == EKeys::MouseScrollUp || Key == EKeys::Gamepad_DPad_Left || Key == EKeys::PageUp)
	{
		SetControlsPage(ControlsPage - 1);
		return true;
	}
	static const FKey PageKeys[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five };
	for (int32 Page = 0; Page < UE_ARRAY_COUNT(PageKeys) && Page < ControlsReference_AF::PageCount; ++Page)
	{
		if (Key == PageKeys[Page])
		{
			SetControlsPage(Page);
			return true;
		}
	}
	if (Key == EKeys::Gamepad_FaceButton_Right)
	{
		SetControlsOpen(false);
		return true;
	}
	return false;
}

void APlayerController_AF::SetFreeCursor(bool bShow)
{
	if (bFreeCursor == bShow)
	{
		return;
	}
	bFreeCursor = bShow;
	bShowMouseCursor = bShow;
	// The look input is a counter elsewhere in the engine; here it is set outright, so no press order can leave it stuck
	// (owner, 2026-11-09: many quick Alt presses once left the cursor out and the game without the mouse).
	ResetIgnoreLookInput();
	if (bShow)
	{
		SetIgnoreLookInput(true);
	}
	if (bShow)
	{
		// Game and UI: keys and clicks still reach the hero, and the cursor stays visible while a button is held.
		FInputModeGameAndUI Mode;
		Mode.SetHideCursorDuringCapture(false);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways);
		SetInputMode(Mode);
	}
	else
	{
		SetInputMode(FInputModeGameOnly());
	}
}

namespace ArrivalMist_AF
{
	/** The mist never waits longer than this for the graphics card (seconds): a slow computer still gets into the game. */
	static TAutoConsoleVariable<float> CVarMaxWarmSeconds(TEXT("Afterform.Warm.MaxSeconds"), 4.0f,
		TEXT("Longest wait in the mist of an arrival while the graphics card prepares the new map (seconds; 0 = no wait)."));

	/** The preparation counts as done when nothing has been waiting for this long (seconds): new work appears in bursts. */
	static constexpr float QuietTime = 0.2f;

	/**
	 * The wait also ends when the queue has not grown shorter for this long (seconds). A place that keeps building itself
	 * around the players (the far field of the Abyss) feeds the queue without end: waiting for it to empty gains nothing.
	 */
	static constexpr float StallTime = 0.8f;

	/** Seconds the mist takes to clear. */
	static constexpr float ClearTime = 1.8f;
}

void APlayerController_AF::UpdateArrivalMist(float DeltaTime)
{
	if (!bWarmingUp)
	{
		return;
	}
	// The engine prepares a pipeline state for everything a new map shows, in the background. Until one is ready its object
	// is not drawn, and one made in the middle of a fight costs a stutter: so the map is looked at only when the queue is empty.
	const int32 Waiting = int32(PipelineStateCache::NumActivePrecacheRequests());
	WarmSeconds += DeltaTime;
	QuietSeconds = Waiting == 0 ? QuietSeconds + DeltaTime : 0.0f;
	if (WarmStartCount < 0)
	{
		WarmStartCount = Waiting;
		WarmLowestCount = Waiting;
	}
	// The shortest queue seen so far: while it keeps getting shorter, the wait is worth it.
	StallSeconds = Waiting < WarmLowestCount ? 0.0f : StallSeconds + DeltaTime;
	WarmLowestCount = FMath::Min(WarmLowestCount, Waiting);

	const bool bQuiet = QuietSeconds >= ArrivalMist_AF::QuietTime;
	const bool bStalled = StallSeconds >= ArrivalMist_AF::StallTime;
	const bool bLate = WarmSeconds >= ArrivalMist_AF::CVarMaxWarmSeconds.GetValueOnGameThread();
	if (!bQuiet && !bStalled && !bLate)
	{
		return;
	}
	bWarmingUp = false;
	UE_LOG(LogAfterform, Display, TEXT("Arrival: the mist waited %.1f s for the graphics card (%s; queue %d at first, %d at the least, %d now)"), WarmSeconds,
		bQuiet ? TEXT("the queue is empty") : bStalled ? TEXT("the queue stopped getting shorter") : TEXT("the longest wait"), WarmStartCount, WarmLowestCount, Waiting);
	if (PlayerCameraManager)
	{
		PlayerCameraManager->StartCameraFade(1.0f, 0.0f, ArrivalMist_AF::ClearTime, GetMistColor(), false, false);
	}
}

void APlayerController_AF::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	if (!IsLocalController())
	{
		return;
	}
	UpdateArrivalMist(DeltaTime);

	// Left Alt by its real state (owner, 2026-11-09): a release lost to another window or to quick presses never leaves the
	// cursor out; a pinned cursor (a short tap) stays until the next press, a menu keeps it out anyway.
	const bool bAltHeld = FSlateApplication::IsInitialized() && FSlateApplication::Get().GetModifierKeys().IsLeftAltDown();
	if (!bAltHeld && FreeCursorPressTime >= 0.0 && FPlatformTime::Seconds() - FreeCursorPressTime > FreeCursorTapTime)
	{
		FreeCursorPressTime = -1.0;
	}
	const bool bWanted = Menu.IsOpen() || bFreeCursorPinned || bAltHeld;
	if (bWanted != bFreeCursor)
	{
		SetFreeCursor(bWanted);
	}

	// Time played counts for the open profile, outside the main menu.
	if (USaveSubsystem_AF* Save = USaveSubsystem_AF::Get(this))
	{
		if (Save->IsTitleDone() && !IsPaused())
		{
			Save->AddPlayTime(DeltaTime);
		}
	}
}

void APlayerController_AF::UpdateSliderDrag()
{
	if (DraggedSlider == INDEX_NONE)
	{
		return;
	}
	// The menu ate the press, so the game's own key state never saw the button go down (2026-11-12: the drag ended at once),
	// and a paused game does not tick the controller: the button is read from the system, every drawn frame.
	const bool bHeld = FSlateApplication::IsInitialized() && FSlateApplication::Get().GetPressedMouseButtons().Contains(EKeys::LeftMouseButton);
	if (Menu.IsOpen() && bHeld)
	{
		DragSlider();
	}
	else
	{
		DraggedSlider = INDEX_NONE;
	}
}

bool APlayerController_AF::IsDescribeHeld() const
{
	return bPadDescribe || (FSlateApplication::IsInitialized() && FSlateApplication::Get().GetModifierKeys().IsLeftAltDown());
}

void APlayerController_AF::DragSlider()
{
	float MouseX = 0.0f;
	float MouseY = 0.0f;
	if (GetMousePosition(MouseX, MouseY))
	{
		DragSliderTo(MouseX);
	}
}

void APlayerController_AF::DragSliderTo(float MouseX)
{
	if (!Menu.GetItems().IsValidIndex(DraggedSlider) || !Menu.GetItems()[DraggedSlider].bSlider || !DraggedBar.bIsValid)
	{
		DraggedSlider = INDEX_NONE;
		return;
	}
	// The bar as it stood at the press: the line may move under the mouse, the drag keeps its scale.
	MenuSettings_AF::SetFraction(Menu.GetItems()[DraggedSlider].Command, (MouseX - DraggedBar.Min.X) / FMath::Max(DraggedBar.GetSize().X, 1.0f), this);
	Menu.Refresh(this);
}

#if WITH_DEV_AUTOMATION_TESTS
bool APlayerController_AF::TestDragSlider(int32 Line, const FBox2D& Bar, float FromX, float ToX)
{
	DraggedSlider = Line;
	DraggedBar = Bar;
	DragSliderTo(FromX);
	// The drag lives on after the first step (it used to end with the press).
	const bool bAlive = DraggedSlider == Line;
	DragSliderTo(ToX);
	DraggedSlider = INDEX_NONE;
	return bAlive;
}
#endif

void APlayerController_AF::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (USessionSubsystem_AF* Sessions = USessionSubsystem_AF::Get(this))
	{
		Sessions->OnChanged.Remove(SessionsHandle);
	}
	Super::EndPlay(EndPlayReason);
}

void APlayerController_AF::OnSessionsChanged()
{
	if (Menu.GetPage() == EMenuPage_AF::Browse || Menu.GetPage() == EMenuPage_AF::Coop)
	{
		Menu.Refresh(this);
	}
}

void APlayerController_AF::NoteInputDevice(const FInputKeyEventArgs& Params)
{
	const bool bAnalog = Params.Key.IsAnalog();
	if (Params.Key.IsGamepadKey())
	{
		// A resting stick still sends tiny values: only a firm tilt or a button switches the prompts to the gamepad.
		if (!bAnalog ? Params.Event == IE_Pressed : FMath::Abs(Params.AmountDepressed) > 0.4f)
		{
			bUsingGamepad = true;
		}
	}
	else if (!bAnalog ? Params.Event == IE_Pressed : FMath::Abs(Params.AmountDepressed) > 2.0f)
	{
		bUsingGamepad = false;
	}
}

bool APlayerController_AF::InputKey(const FInputKeyEventArgs& Params)
{
	NoteInputDevice(Params);

	// Left Alt: the cursor comes out while it is held; a short tap keeps it out until the next press. A menu keeps it out anyway.
	if (Params.Key == EKeys::LeftAlt && Menu.IsOpen())
	{
		return true;
	}
	// LT held in a menu: what the picked setting does (the gamepad's Left Alt).
	if (Params.Key == EKeys::Gamepad_LeftTrigger && (Menu.IsOpen() || bPadDescribe))
	{
		bPadDescribe = Menu.IsOpen() && Params.Event != IE_Released;
		return true;
	}
	if (Params.Key == EKeys::LeftAlt)
	{
		// Presses only pin or unpin; whether the cursor is out is decided every frame from the real key (PlayerTick).
		const double Now = FPlatformTime::Seconds();
		if (Params.Event == IE_Pressed)
		{
			if (bFreeCursorPinned)
			{
				bFreeCursorPinned = false;
				FreeCursorPressTime = -1.0;
			}
			else
			{
				FreeCursorPressTime = Now;
			}
		}
		else if (Params.Event == IE_Released && FreeCursorPressTime >= 0.0)
		{
			bFreeCursorPinned = Now - FreeCursorPressTime < FreeCursorTapTime;
			FreeCursorPressTime = -1.0;
		}
		SetFreeCursor(Menu.IsOpen() || bFreeCursorPinned || (Params.Event != IE_Released && FreeCursorPressTime >= 0.0));
		return true;
	}

	// The controls reference: F2 opens and closes it, Esc closes it. While it is open, presses go to it, never to the hero
	// (releases still pass, so a key held when it opened does not stay "held" in the game).
	const bool bEscape = Params.Key == EKeys::Escape || Params.Key == EKeys::Gamepad_Special_Right;
	const bool bReferenceKey = Params.Key == EKeys::F2 || Params.Key == EKeys::Gamepad_Special_Left;
	if (Params.Event == IE_Pressed && ((bReferenceKey && !Menu.IsOpen()) || (bEscape && bControlsOpen)))
	{
		SetControlsOpen(!bControlsOpen);
		return true;
	}
	if (bControlsOpen && Params.Event != IE_Released && Params.Key != EKeys::F1)
	{
		if (Params.Event == IE_Pressed)
		{
			HandleControlsKey(Params.Key);
		}
		return true;
	}

	// The team chat: Enter starts a line and sends it, Esc drops it. While a line is typed, key presses go to it and
	// never to the hero (letters arrive as characters, HandleMenuChar); the mouse and the gamepad keep playing.
	const bool bTypingKey = !Params.Key.IsMouseButton() && !Params.Key.IsGamepadKey();
	if (bChatOpen && bTypingKey && Params.Event != IE_Released)
	{
		if (Params.Event == IE_Pressed && (Params.Key == EKeys::Enter || bEscape))
		{
			SetChatOpen(false, Params.Key == EKeys::Enter);
		}
		else if (Params.Key == EKeys::BackSpace && !ChatDraft.IsEmpty())
		{
			ChatDraft.LeftChopInline(1);
		}
		return true;
	}
	if (Params.Event == IE_Pressed && Params.Key == EKeys::Enter && !Menu.IsOpen() && CanChat())
	{
		SetChatOpen(true);
		return true;
	}

	// The menu: Esc opens the pause menu and steps back through pages; while a page is open, presses go to it.
	// The B button steps back in an open menu, like Esc (in the game it is the dodge).
	if (Params.Event == IE_Pressed && Params.Key == EKeys::Gamepad_FaceButton_Right && Menu.IsOpen() && Menu.GetParentPage() != Menu.GetPage())
	{
		OpenMenu(Menu.GetParentPage());
		return true;
	}
	if (Params.Event == IE_Pressed && bEscape)
	{
		OpenMenu(Menu.IsOpen() ? Menu.GetParentPage() : EMenuPage_AF::Pause);
		return true;
	}
	if (Menu.IsOpen() && Params.Event != IE_Released)
	{
		if (Params.Event == IE_Pressed || Params.Event == IE_Repeat)
		{
			HandleMenuKey(Params.Key);
		}
		return true;
	}

#if !UE_BUILD_SHIPPING
	UDebugSubsystem_AF* Debug = UDebugSubsystem_AF::Get(this);
	if (Debug && Params.Event == IE_Pressed)
	{
		// F1 is taken before the engine's debug bindings (which would switch the view to wireframe).
		if (Params.Key == EKeys::F1)
		{
			Debug->SetPanelOpen(!Debug->IsPanelOpen());
			return true;
		}
		static const FKey Digits[] = { EKeys::Zero, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
		for (int32 Digit = 0; Debug->IsPanelOpen() && Digit < 10; ++Digit)
		{
			if (Params.Key == Digits[Digit])
			{
				Debug->HandlePanelKey(Digit);
				return true;
			}
		}
	}
#endif
	return Super::InputKey(Params);
}

void APlayerController_AF::PostProcessInput(const float DeltaTime, const bool bGamePaused)
{
	if (UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem())
	{
		AbilitySystem->ProcessAbilityInput(DeltaTime, bGamePaused);
	}

	Super::PostProcessInput(DeltaTime, bGamePaused);
}

UAbilitySystemComponent_AF* APlayerController_AF::GetELAbilitySystem() const
{
	const APlayerState_AF* PlayerState_AF = GetPlayerState<APlayerState_AF>();
	return PlayerState_AF ? PlayerState_AF->GetELAbilitySystem() : nullptr;
}
