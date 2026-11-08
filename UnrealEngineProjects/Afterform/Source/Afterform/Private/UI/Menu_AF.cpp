#include "UI/Menu_AF.h"

#include "Characters/CharacterData_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Core/Language_AF.h"
#include "Core/SaveSubsystem_AF.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerController.h"
#include "Core/SessionSubsystem_AF.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/KismetSystemLibrary.h"
#include "UI/ControlsReference_AF.h"
#include "UObject/SoftObjectPath.h"

#define LOCTEXT_NAMESPACE "AfterformMenu"

namespace MenuText_AF
{
	/** A whole number without group separators (the pixel font has no narrow space). */
	static FText Num(int32 Value)
	{
		static const FNumberFormattingOptions NoGrouping = FNumberFormattingOptions::DefaultNoGrouping();
		return FText::AsNumber(Value, &NoGrouping);
	}

	/** On / Off. */
	static FText OnOff(bool bOn)
	{
		return bOn ? LOCTEXT("On", "On") : LOCTEXT("Off", "Off");
	}

	/** The name of a save: saves have numbers, not names. */
	static FText SaveName(int32 Slot)
	{
		return FText::Format(LOCTEXT("SaveName", "Save {0}"), Num(Slot));
	}

	/** One line about a save: when, which hero, how deep, how much banked. */
	static FText SaveDetail(const FProfileEntry_AF& Entry)
	{
		FString When;
		FDateTime Utc;
		if (FDateTime::ParseIso8601(*Entry.LastSavedUtc, Utc))
		{
			// The file keeps UTC; the player reads the clock of this machine.
			When = (Utc + (FDateTime::Now() - FDateTime::UtcNow())).ToString(TEXT("%Y-%m-%d %H:%M"));
		}
		FText Hero = LOCTEXT("NoHero", "no hero yet");
		if (const UClass* HeroClass = Entry.HeroPath.IsEmpty() ? nullptr : FSoftClassPath(Entry.HeroPath).TryLoadClass<AHeroCharacter_AF>())
		{
			const UHeroData_AF* Data = GetDefault<AHeroCharacter_AF>(const_cast<UClass*>(HeroClass))->GetHeroData();
			Hero = Data ? Data->DisplayName : Hero;
		}
		return FText::Format(LOCTEXT("SaveDetail", "{0}   {1}   attempts {2}   depth {3}   Echoes {4}"),
			FText::FromString(When), Hero, Num(Entry.AttemptsTotal), Num(Entry.BestDepth), Num(Entry.Echoes));
	}

	/** A plain line. */
	static FMenuItem_AF Line(const FText& Label, EMenuCommand_AF Command, bool bEnabled = true)
	{
		FMenuItem_AF Item;
		Item.Label = Label;
		Item.Command = Command;
		Item.bEnabled = bEnabled;
		return Item;
	}

	/** A setting line: its value comes from MenuSettings_AF. */
	static FMenuItem_AF Setting(const FText& Label, EMenuCommand_AF Command)
	{
		FMenuItem_AF Item = Line(Label, Command);
		Item.Value = MenuSettings_AF::Describe(Command);
		Item.bAdjustable = true;
		return Item;
	}
}

void FMenu_AF::Open(EMenuPage_AF NewPage, const APlayerController* Owner)
{
	Page = NewPage;
	Selected = 0;
	FirstVisible = 0;
	ItemBoxes.Reset();
	Build(Owner);
	Select(0);
}

void FMenu_AF::Refresh(const APlayerController* Owner)
{
	const int32 Keep = Selected;
	Build(Owner);
	Selected = FMath::Clamp(Keep, 0, FMath::Max(Items.Num() - 1, 0));
}

void FMenu_AF::Build(const APlayerController* Owner)
{
	using namespace MenuText_AF;
	Items.Reset();
	const USaveSubsystem_AF* Save = USaveSubsystem_AF::Get(Owner);
	const bool bHasSaves = Save && Save->HasProfiles();

	switch (Page)
	{
	case EMenuPage_AF::Title:
	{
		FMenuItem_AF Continue = Line(LOCTEXT("Continue", "Continue"), EMenuCommand_AF::Continue, bHasSaves);
		if (bHasSaves)
		{
			// The save Continue opens: the one played last.
			const TArray<FProfileEntry_AF> Profiles = Save->GetProfiles();
			const FProfileEntry_AF* Last = Profiles.FindByPredicate([Save](const FProfileEntry_AF& Entry) { return Entry.Slot == Save->GetActiveSlot(); });
			Last = Last ? Last : &Profiles[0];
			Continue.Detail = FText::Format(LOCTEXT("ContinueDetail", "{0}   {1}"), SaveName(Last->Slot), SaveDetail(*Last));
		}
		Items.Add(Continue);
		Items.Add(Line(LOCTEXT("NewGame", "New game"), EMenuCommand_AF::NewGame));
		Items.Add(Line(LOCTEXT("LoadGame", "Load game"), EMenuCommand_AF::OpenSaves, bHasSaves));
		Items.Add(Line(LOCTEXT("Coop", "Co-op"), EMenuCommand_AF::OpenCoop));
		Items.Add(Line(LOCTEXT("Settings", "Settings"), EMenuCommand_AF::OpenSettings));
		Items.Add(Line(LOCTEXT("Controls", "Controls"), EMenuCommand_AF::OpenControls));
		Items.Add(Line(LOCTEXT("Quit", "Quit"), EMenuCommand_AF::Quit));
		break;
	}
	case EMenuPage_AF::Pause:
		Items.Add(Line(LOCTEXT("Resume", "Resume"), EMenuCommand_AF::Resume));
		// A host sees how friends reach it (the game is announced as a game nearby; the address is for the internet).
		if (Owner && Owner->GetWorld() && Owner->GetWorld()->GetNetMode() == NM_ListenServer)
		{
			const TArray<FString> Addresses = USessionSubsystem_AF::GetLocalAddresses();
			FMenuItem_AF Hosting = Line(LOCTEXT("Hosting", "You host this game"), EMenuCommand_AF::None, false);
			Hosting.Detail = Addresses.Num() > 0 ? FText::Format(LOCTEXT("HostingDetail", "Friends: Co-op - Games nearby, or the address {0}"), FText::FromString(FString::Join(Addresses, TEXT(", "))))
				: LOCTEXT("HostingDetailNoNet", "Friends: Co-op - Games nearby");
			Items.Add(Hosting);
		}
		Items.Add(Line(LOCTEXT("Controls", "Controls"), EMenuCommand_AF::OpenControls));
		Items.Add(Line(LOCTEXT("Settings", "Settings"), EMenuCommand_AF::OpenSettings));
		Items.Add(Line(LOCTEXT("MainMenu", "Main menu"), EMenuCommand_AF::LeaveToTitle));
		Items.Add(Line(LOCTEXT("Quit", "Quit"), EMenuCommand_AF::Quit));
		break;
	case EMenuPage_AF::Saves:
		for (const FProfileEntry_AF& Entry : Save ? Save->GetProfiles() : TArray<FProfileEntry_AF>())
		{
			FMenuItem_AF Item = Line(SaveName(Entry.Slot), EMenuCommand_AF::LoadSave);
			Item.Detail = SaveDetail(Entry);
			Item.Slot = Entry.Slot;
			Items.Add(Item);
		}
		Items.Add(Line(LOCTEXT("Back", "Back"), EMenuCommand_AF::Back));
		break;
	case EMenuPage_AF::Coop:
	{
		// Playing together without the console (owner, 2026-11-07): host, find a game nearby, or type an address.
		FMenuItem_AF HostLine = Line(LOCTEXT("Host", "Host a game"), EMenuCommand_AF::Host);
		const TArray<FString> Addresses = USessionSubsystem_AF::GetLocalAddresses();
		HostLine.Detail = Addresses.Num() > 0 ? FText::Format(LOCTEXT("HostDetail", "Friends see it under Games nearby; by address: {0}"), FText::FromString(FString::Join(Addresses, TEXT(", "))))
			: LOCTEXT("HostDetailNoNet", "Friends see it under Games nearby");
		Items.Add(HostLine);
		FMenuItem_AF BrowseLine = Line(LOCTEXT("Browse", "Games nearby"), EMenuCommand_AF::OpenBrowse);
		BrowseLine.Detail = LOCTEXT("BrowseDetail", "The same network, or a virtual one (Radmin VPN, ZeroTier) over the internet");
		Items.Add(BrowseLine);
		Items.Add(Line(LOCTEXT("JoinGame", "Join by address"), EMenuCommand_AF::OpenJoin));
		// GDD 22.13: back into the game whose thread was severed.
		const USaveSubsystem_AF* LastGame = USaveSubsystem_AF::Get(Owner);
		if (LastGame && !LastGame->GetLastHost().IsEmpty())
		{
			FMenuItem_AF RejoinLine = Line(LOCTEXT("Rejoin", "Rejoin the last game"), EMenuCommand_AF::Rejoin);
			RejoinLine.Detail = FText::Format(LOCTEXT("RejoinDetail", "{0}: your hero comes back as it left"), FText::FromString(LastGame->GetLastHost()));
			Items.Add(RejoinLine);
		}
		Items.Add(Line(LOCTEXT("Back", "Back"), EMenuCommand_AF::Back));
		break;
	}
	case EMenuPage_AF::Browse:
	{
		const USessionSubsystem_AF* Sessions = USessionSubsystem_AF::Get(Owner);
		if (Sessions && Sessions->IsSearching())
		{
			Items.Add(Line(LOCTEXT("Searching", "Looking for games..."), EMenuCommand_AF::None, false));
		}
		else if (Sessions)
		{
			const TArray<FFoundGame_AF>& Games = Sessions->GetFoundGames();
			for (int32 Index = 0; Index < Games.Num(); ++Index)
			{
				FMenuItem_AF Game = Line(FText::FromString(Games[Index].HostName), EMenuCommand_AF::JoinFound, Games[Index].Players < Games[Index].MaxPlayers);
				Game.Detail = FText::Format(LOCTEXT("FoundDetail", "Players: {0} of {1}   ping {2} ms"), MenuText_AF::Num(Games[Index].Players), MenuText_AF::Num(Games[Index].MaxPlayers), MenuText_AF::Num(Games[Index].Ping));
				Game.Slot = Index;
				Items.Add(Game);
			}
			if (Games.Num() == 0 && Sessions->HasSearched())
			{
				FMenuItem_AF None = Line(LOCTEXT("NoGames", "No games found"), EMenuCommand_AF::None, false);
				None.Detail = LOCTEXT("NoGamesDetail", "The host picks Host a game first; a firewall may ask to let the game through");
				Items.Add(None);
			}
		}
		if (Sessions && !Sessions->GetLastError().IsEmpty())
		{
			Items.Add(Line(Sessions->GetLastError(), EMenuCommand_AF::None, false));
		}
		Items.Add(Line(LOCTEXT("SearchAgain", "Search again"), EMenuCommand_AF::SearchAgain, !Sessions || !Sessions->IsSearching()));
		Items.Add(Line(LOCTEXT("Back", "Back"), EMenuCommand_AF::Back));
		break;
	}
	case EMenuPage_AF::Join:
	{
		// The typed address with a cursor mark after it.
		FMenuItem_AF AddressLine = Line(LOCTEXT("Address", "Host address"), EMenuCommand_AF::Join);
		AddressLine.Value = FText::FromString(Address + TEXT("_"));
		AddressLine.Detail = LOCTEXT("AddressDetailPlain", "The host sees the address on its Co-op page (Host a game); the port is 7777");
		Items.Add(AddressLine);
		Items.Add(Line(LOCTEXT("PasteAddress", "Paste the address (Ctrl + V)"), EMenuCommand_AF::PasteAddress));
		Items.Add(Line(LOCTEXT("Back", "Back"), EMenuCommand_AF::Back));
		break;
	}
	case EMenuPage_AF::Settings:
		Items.Add(Setting(LOCTEXT("Language", "Language"), EMenuCommand_AF::Language));
		Items.Add(Setting(LOCTEXT("WindowMode", "Screen"), EMenuCommand_AF::WindowMode));
		Items.Add(Setting(LOCTEXT("Resolution", "Resolution"), EMenuCommand_AF::Resolution));
		Items.Add(Setting(LOCTEXT("VSync", "Vertical sync"), EMenuCommand_AF::VSync));
		Items.Add(Setting(LOCTEXT("HudScale", "Interface size"), EMenuCommand_AF::HudScale));
		Items.Add(Setting(LOCTEXT("CameraShake", "Camera shake"), EMenuCommand_AF::CameraShake));
		Items.Add(Setting(LOCTEXT("DamageNumbers", "Damage numbers"), EMenuCommand_AF::DamageNumbers));
		Items.Add(Setting(LOCTEXT("Prompts", "Button prompts"), EMenuCommand_AF::Prompts));
		Items.Add(Setting(LOCTEXT("PadDeadZone", "Stick dead zone"), EMenuCommand_AF::PadDeadZone));
		Items.Add(Setting(LOCTEXT("PadLookSpeed", "Stick camera speed"), EMenuCommand_AF::PadLookSpeed));
		Items.Add(Setting(LOCTEXT("PadInvertY", "Invert stick up / down"), EMenuCommand_AF::PadInvertY));
		Items.Add(Line(LOCTEXT("Back", "Back"), EMenuCommand_AF::Back));
		break;
	case EMenuPage_AF::ConfirmDelete:
		Items.Add(Line(LOCTEXT("DeleteYes", "Remove"), EMenuCommand_AF::Yes));
		Items.Add(Line(LOCTEXT("DeleteNo", "Keep"), EMenuCommand_AF::Back));
		break;
	case EMenuPage_AF::ConfirmLeave:
		Items.Add(Line(LOCTEXT("LeaveYes", "Leave"), EMenuCommand_AF::Yes));
		Items.Add(Line(LOCTEXT("LeaveNo", "Stay"), EMenuCommand_AF::Back));
		break;
	case EMenuPage_AF::Controls:
	{
		// The same pages as the F2 reference, built from the real layout and the hero's abilities.
		const TArray<FControlsPage_AF> Pages = ControlsReference_AF::BuildPages(Owner ? Cast<AHeroCharacter_AF>(Owner->GetPawn()) : nullptr);
		ControlsTabNames.Reset();
		for (const FControlsPage_AF& Each : Pages)
		{
			ControlsTabNames.Add(Each.Title);
		}
		ControlsTab = Pages.Num() > 0 ? FMath::Clamp(ControlsTab, 0, Pages.Num() - 1) : 0;
		if (Pages.IsValidIndex(ControlsTab))
		{
			for (const FControlsRow_AF& Row : Pages[ControlsTab].Rows)
			{
				FMenuItem_AF Item = Line(FText::FromString(Row.Action), EMenuCommand_AF::None, !Row.bPlanned);
				Item.Value = FText::FromString(Row.Keys);
				Item.bKeyValue = true;
				Items.Add(Item);
			}
		}
		Items.Add(Line(LOCTEXT("Back", "Back"), EMenuCommand_AF::Back));
		break;
	}
	default:
		break;
	}
}

FText FMenu_AF::GetTitle() const
{
	switch (Page)
	{
	case EMenuPage_AF::Pause:
		return LOCTEXT("PauseTitle", "Pause");
	case EMenuPage_AF::Saves:
		return LOCTEXT("SavesTitle", "Saves");
	case EMenuPage_AF::Coop:
		return LOCTEXT("CoopTitle", "Co-op");
	case EMenuPage_AF::Join:
		return LOCTEXT("JoinTitle", "Join by address");
	case EMenuPage_AF::Browse:
		return LOCTEXT("BrowseTitle", "Games nearby");
	case EMenuPage_AF::Settings:
		return LOCTEXT("SettingsTitle", "Settings");
	case EMenuPage_AF::ConfirmDelete:
		return FText::Format(LOCTEXT("DeleteTitle", "Remove {0} for good?"), MenuText_AF::SaveName(PendingSlot));
	case EMenuPage_AF::ConfirmLeave:
		return LOCTEXT("LeaveTitle", "Leave for the main menu?");
	case EMenuPage_AF::Controls:
		return LOCTEXT("ControlsTitle", "Controls");
	default:
		return FText::GetEmpty();
	}
}

FText FMenu_AF::GetHint(bool bGamepad) const
{
	if (bGamepad)
	{
		switch (Page)
		{
		case EMenuPage_AF::Saves:
			return LOCTEXT("PadHintSaves", "A: load   Y: remove   B: back");
		case EMenuPage_AF::Join:
			return LOCTEXT("PadHintJoin", "A: join   B: back");
		case EMenuPage_AF::Settings:
			return LOCTEXT("PadHintSettings", "D-pad up / down: choose   left / right: change   B: back");
		case EMenuPage_AF::ConfirmLeave:
			return LOCTEXT("HintLeave", "The attempt waits at its last checkpoint: continue it from the Interworld");
		case EMenuPage_AF::Title:
			return LOCTEXT("PadHintTitle", "D-pad: choose   A: confirm");
		case EMenuPage_AF::Controls:
			return LOCTEXT("PadHintControls", "D-pad left / right: another group   B: back");
		default:
			return LOCTEXT("PadHintDefault", "A: choose   B: back");
		}
	}
	switch (Page)
	{
	case EMenuPage_AF::Saves:
		return LOCTEXT("HintSaves", "Enter: load   Delete or RMB: remove   Esc: back");
	case EMenuPage_AF::Join:
		return LOCTEXT("HintJoinPaste", "Digits and dots: address   Ctrl + V: paste   Enter: join   Esc: back");
	case EMenuPage_AF::Browse:
		return LOCTEXT("HintBrowse", "W S: choose   Enter: join   Esc: back");
	case EMenuPage_AF::Settings:
		return LOCTEXT("HintSettings", "W S: choose   A D: change   Esc: back");
	case EMenuPage_AF::ConfirmLeave:
		return LOCTEXT("HintLeave", "The attempt waits at its last checkpoint: continue it from the Interworld");
	case EMenuPage_AF::Title:
		return LOCTEXT("HintTitle", "W S: choose   Enter: confirm");
	case EMenuPage_AF::Controls:
		return LOCTEXT("HintControls", "A D: another group   Esc: back");
	default:
		return LOCTEXT("HintMenu", "W S: choose   Enter: confirm   Esc: back");
	}
}

EMenuPage_AF FMenu_AF::GetParentPage() const
{
	switch (Page)
	{
	case EMenuPage_AF::Saves:
	case EMenuPage_AF::Coop:
		return EMenuPage_AF::Title;
	case EMenuPage_AF::Join:
	case EMenuPage_AF::Browse:
		return EMenuPage_AF::Coop;
	case EMenuPage_AF::ConfirmDelete:
		return EMenuPage_AF::Saves;
	case EMenuPage_AF::Settings:
	case EMenuPage_AF::Controls:
		return bInGame ? EMenuPage_AF::Pause : EMenuPage_AF::Title;
	case EMenuPage_AF::ConfirmLeave:
		return EMenuPage_AF::Pause;
	case EMenuPage_AF::Pause:
		return EMenuPage_AF::None;
	default:
		// The main menu has nothing behind it: the game starts from one of its lines.
		return Page;
	}
}

void FMenu_AF::Select(int32 Index, int32 Direction)
{
	if (Items.Num() == 0)
	{
		Selected = 0;
		return;
	}
	Index = FMath::Clamp(Index, 0, Items.Num() - 1);
	for (int32 Tries = 0; Tries < Items.Num() && !Items[Index].bEnabled; ++Tries)
	{
		Index = ((Index + Direction) % Items.Num() + Items.Num()) % Items.Num();
	}
	Selected = Index;
	FirstVisible = FMath::Clamp(FirstVisible, FMath::Max(Selected - VisibleLines + 1, 0), Selected);
}

void FMenu_AF::Move(int32 Direction)
{
	if (Items.Num() > 0)
	{
		Select(((Selected + Direction) % Items.Num() + Items.Num()) % Items.Num(), Direction);
	}
}

void FMenu_AF::TurnControlsTab(int32 Step, const APlayerController* Owner)
{
	const int32 Count = FMath::Max(ControlsTabNames.Num(), 1);
	ControlsTab = ((ControlsTab + Step) % Count + Count) % Count;
	Build(Owner);
	Select(0);
}

void FMenu_AF::TypeAddress(TCHAR Character)
{
	if (Address.Len() < 40 && (FChar::IsDigit(Character) || Character == TEXT('.') || Character == TEXT(':')))
	{
		Address.AppendChar(Character);
	}
}

void FMenu_AF::SetAddress(const FString& Text)
{
	Address.Reset();
	for (const TCHAR Character : Text.TrimStartAndEnd())
	{
		TypeAddress(Character);
	}
}

void FMenu_AF::EraseAddress()
{
	Address.LeftChopInline(1);
}

// ---------------------------------------------------------------------------------------------------------------------
// Settings
// ---------------------------------------------------------------------------------------------------------------------

namespace MenuSettings_AF
{
	/** Window modes in the order the arrows go. */
	static const EWindowMode::Type WindowModes[] = { EWindowMode::Fullscreen, EWindowMode::WindowedFullscreen, EWindowMode::Windowed };

	/** Camera shake strengths in the order the arrows go. */
	static const float ShakeSteps[] = { 0.0f, 0.5f, 1.0f };

	/** Dead zones of the sticks in the order the arrows go. */
	static const float DeadZoneSteps[] = { 0.1f, 0.15f, 0.2f, 0.25f, 0.3f, 0.35f };

	/** Camera speeds of the right stick in the order the arrows go. */
	static const float LookSpeedSteps[] = { 0.5f, 0.75f, 1.0f, 1.25f, 1.5f, 2.0f };

	/** Moves a console value one step along a list (no wrap: a speed stops at its ends). */
	template <int32 Count>
	static bool StepValue(const TCHAR* Name, const float (&Steps)[Count], int32 Step);

	/** A console value (settings of the game live there and the save subsystem keeps them). */
	static IConsoleVariable* FindValue(const TCHAR* Name)
	{
		return IConsoleManager::Get().FindConsoleVariable(Name);
	}

	/** Index of the step nearest to a value. */
	template <int32 Count>
	static int32 NearestStep(const float (&Steps)[Count], float Value)
	{
		int32 Best = 0;
		for (int32 Index = 1; Index < Count; ++Index)
		{
			Best = FMath::Abs(Steps[Index] - Value) < FMath::Abs(Steps[Best] - Value) ? Index : Best;
		}
		return Best;
	}

	/** Applies the screen settings in a built game; in the editor they are only kept, so the editor window stays as it is. */
	static void ApplyScreen(UGameUserSettings* Settings)
	{
		if (!GIsEditor)
		{
			Settings->ApplySettings(false);
		}
	}

	/** Resolutions the screen offers, smallest first. */
	static TArray<FIntPoint> GetResolutions()
	{
		TArray<FIntPoint> Resolutions;
		UKismetSystemLibrary::GetSupportedFullscreenResolutions(Resolutions);
		if (Resolutions.Num() == 0)
		{
			Resolutions = { FIntPoint(1280, 720), FIntPoint(1600, 900), FIntPoint(1920, 1080), FIntPoint(2560, 1440), FIntPoint(3840, 2160) };
		}
		return Resolutions;
	}

	template <int32 Count>
	static bool StepValue(const TCHAR* Name, const float (&Steps)[Count], int32 Step)
	{
		IConsoleVariable* Value = FindValue(Name);
		if (!Value)
		{
			return false;
		}
		const int32 Index = FMath::Clamp(NearestStep(Steps, Value->GetFloat()) + Step, 0, Count - 1);
		Value->Set(Steps[Index], ECVF_SetByConsole);
		return true;
	}

	bool Change(EMenuCommand_AF Setting, int32 Step, const APlayerController* Owner)
	{
		UGameUserSettings* Screen = GEngine ? GEngine->GetGameUserSettings() : nullptr;
		bool bConsoleValue = false;
		switch (Setting)
		{
		case EMenuCommand_AF::Language:
			Language_AF::SetLanguage(Language_AF::GetNextLanguage(Step));
			break;
		case EMenuCommand_AF::WindowMode:
		{
			if (!Screen)
			{
				return false;
			}
			int32 Index = 0;
			for (int32 Mode = 0; Mode < UE_ARRAY_COUNT(WindowModes); ++Mode)
			{
				Index = WindowModes[Mode] == Screen->GetFullscreenMode() ? Mode : Index;
			}
			const int32 Count = UE_ARRAY_COUNT(WindowModes);
			Screen->SetFullscreenMode(WindowModes[((Index + Step) % Count + Count) % Count]);
			ApplyScreen(Screen);
			break;
		}
		case EMenuCommand_AF::Resolution:
		{
			if (!Screen)
			{
				return false;
			}
			const TArray<FIntPoint> Resolutions = GetResolutions();
			const FIntPoint Current = Screen->GetScreenResolution();
			int32 Index = Resolutions.IndexOfByKey(Current);
			Index = Index == INDEX_NONE ? Resolutions.Num() - 1 : FMath::Clamp(Index + Step, 0, Resolutions.Num() - 1);
			Screen->SetScreenResolution(Resolutions[Index]);
			ApplyScreen(Screen);
			break;
		}
		case EMenuCommand_AF::VSync:
			if (!Screen)
			{
				return false;
			}
			Screen->SetVSyncEnabled(!Screen->IsVSyncEnabled());
			ApplyScreen(Screen);
			break;
		case EMenuCommand_AF::HudScale:
			if (IConsoleVariable* Value = FindValue(TEXT("Afterform.HUDScale")))
			{
				// 0 = by screen height, then fixed sizes 1..4.
				Value->Set((Value->GetInt() + Step + 5) % 5, ECVF_SetByConsole);
				bConsoleValue = true;
			}
			break;
		case EMenuCommand_AF::CameraShake:
			if (IConsoleVariable* Value = FindValue(TEXT("Afterform.CameraShake")))
			{
				const int32 Count = UE_ARRAY_COUNT(ShakeSteps);
				const int32 Index = NearestStep(ShakeSteps, Value->GetFloat());
				Value->Set(ShakeSteps[((Index + Step) % Count + Count) % Count], ECVF_SetByConsole);
				bConsoleValue = true;
			}
			break;
		case EMenuCommand_AF::DamageNumbers:
			if (IConsoleVariable* Value = FindValue(TEXT("Afterform.DamageNumbers")))
			{
				Value->Set(Value->GetInt() != 0 ? 0 : 1, ECVF_SetByConsole);
				bConsoleValue = true;
			}
			break;
		case EMenuCommand_AF::Prompts:
			if (IConsoleVariable* Value = FindValue(TEXT("Afterform.Prompts")))
			{
				Value->Set(((Value->GetInt() + Step) % 3 + 3) % 3, ECVF_SetByConsole);
				bConsoleValue = true;
			}
			break;
		case EMenuCommand_AF::PadDeadZone:
			bConsoleValue = StepValue(TEXT("Afterform.Pad.DeadZone"), DeadZoneSteps, Step);
			break;
		case EMenuCommand_AF::PadLookSpeed:
			bConsoleValue = StepValue(TEXT("Afterform.Pad.LookSpeed"), LookSpeedSteps, Step);
			break;
		case EMenuCommand_AF::PadInvertY:
			if (IConsoleVariable* Value = FindValue(TEXT("Afterform.Pad.InvertY")))
			{
				Value->Set(Value->GetInt() != 0 ? 0 : 1, ECVF_SetByConsole);
				bConsoleValue = true;
			}
			break;
		default:
			return false;
		}
		if (bConsoleValue)
		{
			if (USaveSubsystem_AF* Save = USaveSubsystem_AF::Get(Owner))
			{
				Save->SaveSettings();
			}
		}
		else if (Screen && Setting != EMenuCommand_AF::Language && !GIsEditor)
		{
			Screen->SaveSettings();
		}
		return true;
	}

	FText Describe(EMenuCommand_AF Setting)
	{
		const UGameUserSettings* Screen = GEngine ? GEngine->GetGameUserSettings() : nullptr;
		switch (Setting)
		{
		case EMenuCommand_AF::Language:
			return Language_AF::GetLanguageName(Language_AF::GetLanguage());
		case EMenuCommand_AF::WindowMode:
			switch (Screen ? Screen->GetFullscreenMode() : EWindowMode::Windowed)
			{
			case EWindowMode::Fullscreen:
				return LOCTEXT("Fullscreen", "Full screen");
			case EWindowMode::WindowedFullscreen:
				return LOCTEXT("Borderless", "Borderless window");
			default:
				return LOCTEXT("Windowed", "Window");
			}
		case EMenuCommand_AF::Resolution:
		{
			const FIntPoint Size = Screen ? Screen->GetScreenResolution() : FIntPoint::ZeroValue;
			return FText::Format(LOCTEXT("ResolutionValue", "{0} x {1}"), MenuText_AF::Num(Size.X), MenuText_AF::Num(Size.Y));
		}
		case EMenuCommand_AF::VSync:
			return MenuText_AF::OnOff(Screen && Screen->IsVSyncEnabled());
		case EMenuCommand_AF::HudScale:
		{
			const IConsoleVariable* Value = FindValue(TEXT("Afterform.HUDScale"));
			const int32 Scale = Value ? Value->GetInt() : 0;
			return Scale <= 0 ? LOCTEXT("ScaleAuto", "By screen") : FText::Format(LOCTEXT("ScaleFixed", "x{0}"), MenuText_AF::Num(Scale));
		}
		case EMenuCommand_AF::CameraShake:
		{
			const IConsoleVariable* Value = FindValue(TEXT("Afterform.CameraShake"));
			const int32 Index = NearestStep(ShakeSteps, Value ? Value->GetFloat() : 1.0f);
			return Index == 0 ? LOCTEXT("ShakeOff", "Off") : Index == 1 ? LOCTEXT("ShakeHalf", "Half") : LOCTEXT("ShakeFull", "Full");
		}
		case EMenuCommand_AF::DamageNumbers:
		{
			const IConsoleVariable* Value = FindValue(TEXT("Afterform.DamageNumbers"));
			return MenuText_AF::OnOff(!Value || Value->GetInt() != 0);
		}
		case EMenuCommand_AF::Prompts:
		{
			const IConsoleVariable* Value = FindValue(TEXT("Afterform.Prompts"));
			const int32 Mode = Value ? Value->GetInt() : 0;
			return Mode == 1 ? LOCTEXT("PromptsKeyboard", "Keyboard and mouse") : Mode == 2 ? LOCTEXT("PromptsXbox", "Xbox gamepad") : LOCTEXT("PromptsAuto", "Device used last");
		}
		case EMenuCommand_AF::PadDeadZone:
		{
			const IConsoleVariable* Value = FindValue(TEXT("Afterform.Pad.DeadZone"));
			return FText::Format(LOCTEXT("PercentValue", "{0}%"), MenuText_AF::Num(FMath::RoundToInt((Value ? Value->GetFloat() : 0.2f) * 100.0f)));
		}
		case EMenuCommand_AF::PadLookSpeed:
		{
			const IConsoleVariable* Value = FindValue(TEXT("Afterform.Pad.LookSpeed"));
			return FText::Format(LOCTEXT("SpeedValue", "x{0}"), FText::AsNumber(Value ? Value->GetFloat() : 1.0f));
		}
		case EMenuCommand_AF::PadInvertY:
		{
			const IConsoleVariable* Value = FindValue(TEXT("Afterform.Pad.InvertY"));
			return MenuText_AF::OnOff(Value && Value->GetInt() != 0);
		}
		default:
			return FText::GetEmpty();
		}
	}
}

#undef LOCTEXT_NAMESPACE
