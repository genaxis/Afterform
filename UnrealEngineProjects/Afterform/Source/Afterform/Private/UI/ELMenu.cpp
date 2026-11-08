#include "UI/ELMenu.h"

#include "Characters/ELCharacterData.h"
#include "Characters/ELHeroCharacter.h"
#include "Core/ELLanguage.h"
#include "Core/ELSaveSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerController.h"
#include "Core/ELSessionSubsystem.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/KismetSystemLibrary.h"
#include "UI/ELControlsReference.h"
#include "UObject/SoftObjectPath.h"

#define LOCTEXT_NAMESPACE "AfterformMenu"

namespace ELMenuText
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
	static FText SaveDetail(const FELProfileEntry& Entry)
	{
		FString When;
		FDateTime Utc;
		if (FDateTime::ParseIso8601(*Entry.LastSavedUtc, Utc))
		{
			// The file keeps UTC; the player reads the clock of this machine.
			When = (Utc + (FDateTime::Now() - FDateTime::UtcNow())).ToString(TEXT("%Y-%m-%d %H:%M"));
		}
		FText Hero = LOCTEXT("NoHero", "no hero yet");
		if (const UClass* HeroClass = Entry.HeroPath.IsEmpty() ? nullptr : FSoftClassPath(Entry.HeroPath).TryLoadClass<AELHeroCharacter>())
		{
			const UELHeroData* Data = GetDefault<AELHeroCharacter>(const_cast<UClass*>(HeroClass))->GetHeroData();
			Hero = Data ? Data->DisplayName : Hero;
		}
		return FText::Format(LOCTEXT("SaveDetail", "{0}   {1}   attempts {2}   depth {3}   Echoes {4}"),
			FText::FromString(When), Hero, Num(Entry.AttemptsTotal), Num(Entry.BestDepth), Num(Entry.Echoes));
	}

	/** A plain line. */
	static FELMenuItem Line(const FText& Label, EELMenuCommand Command, bool bEnabled = true)
	{
		FELMenuItem Item;
		Item.Label = Label;
		Item.Command = Command;
		Item.bEnabled = bEnabled;
		return Item;
	}

	/** A setting line: its value comes from ELMenuSettings. */
	static FELMenuItem Setting(const FText& Label, EELMenuCommand Command)
	{
		FELMenuItem Item = Line(Label, Command);
		Item.Value = ELMenuSettings::Describe(Command);
		Item.bAdjustable = true;
		return Item;
	}
}

void FELMenu::Open(EELMenuPage NewPage, const APlayerController* Owner)
{
	Page = NewPage;
	Selected = 0;
	FirstVisible = 0;
	ItemBoxes.Reset();
	Build(Owner);
	Select(0);
}

void FELMenu::Refresh(const APlayerController* Owner)
{
	const int32 Keep = Selected;
	Build(Owner);
	Selected = FMath::Clamp(Keep, 0, FMath::Max(Items.Num() - 1, 0));
}

void FELMenu::Build(const APlayerController* Owner)
{
	using namespace ELMenuText;
	Items.Reset();
	const UELSaveSubsystem* Save = UELSaveSubsystem::Get(Owner);
	const bool bHasSaves = Save && Save->HasProfiles();

	switch (Page)
	{
	case EELMenuPage::Title:
	{
		FELMenuItem Continue = Line(LOCTEXT("Continue", "Continue"), EELMenuCommand::Continue, bHasSaves);
		if (bHasSaves)
		{
			// The save Continue opens: the one played last.
			const TArray<FELProfileEntry> Profiles = Save->GetProfiles();
			const FELProfileEntry* Last = Profiles.FindByPredicate([Save](const FELProfileEntry& Entry) { return Entry.Slot == Save->GetActiveSlot(); });
			Last = Last ? Last : &Profiles[0];
			Continue.Detail = FText::Format(LOCTEXT("ContinueDetail", "{0}   {1}"), SaveName(Last->Slot), SaveDetail(*Last));
		}
		Items.Add(Continue);
		Items.Add(Line(LOCTEXT("NewGame", "New game"), EELMenuCommand::NewGame));
		Items.Add(Line(LOCTEXT("LoadGame", "Load game"), EELMenuCommand::OpenSaves, bHasSaves));
		Items.Add(Line(LOCTEXT("Coop", "Co-op"), EELMenuCommand::OpenCoop));
		Items.Add(Line(LOCTEXT("Settings", "Settings"), EELMenuCommand::OpenSettings));
		Items.Add(Line(LOCTEXT("Controls", "Controls"), EELMenuCommand::OpenControls));
		Items.Add(Line(LOCTEXT("Quit", "Quit"), EELMenuCommand::Quit));
		break;
	}
	case EELMenuPage::Pause:
		Items.Add(Line(LOCTEXT("Resume", "Resume"), EELMenuCommand::Resume));
		// A host sees how friends reach it (the game is announced as a game nearby; the address is for the internet).
		if (Owner && Owner->GetWorld() && Owner->GetWorld()->GetNetMode() == NM_ListenServer)
		{
			const TArray<FString> Addresses = UELSessionSubsystem::GetLocalAddresses();
			FELMenuItem Hosting = Line(LOCTEXT("Hosting", "You host this game"), EELMenuCommand::None, false);
			Hosting.Detail = Addresses.Num() > 0 ? FText::Format(LOCTEXT("HostingDetail", "Friends: Co-op - Games nearby, or the address {0}"), FText::FromString(FString::Join(Addresses, TEXT(", "))))
				: LOCTEXT("HostingDetailNoNet", "Friends: Co-op - Games nearby");
			Items.Add(Hosting);
		}
		Items.Add(Line(LOCTEXT("Controls", "Controls"), EELMenuCommand::OpenControls));
		Items.Add(Line(LOCTEXT("Settings", "Settings"), EELMenuCommand::OpenSettings));
		Items.Add(Line(LOCTEXT("MainMenu", "Main menu"), EELMenuCommand::LeaveToTitle));
		Items.Add(Line(LOCTEXT("Quit", "Quit"), EELMenuCommand::Quit));
		break;
	case EELMenuPage::Saves:
		for (const FELProfileEntry& Entry : Save ? Save->GetProfiles() : TArray<FELProfileEntry>())
		{
			FELMenuItem Item = Line(SaveName(Entry.Slot), EELMenuCommand::LoadSave);
			Item.Detail = SaveDetail(Entry);
			Item.Slot = Entry.Slot;
			Items.Add(Item);
		}
		Items.Add(Line(LOCTEXT("Back", "Back"), EELMenuCommand::Back));
		break;
	case EELMenuPage::Coop:
	{
		// Playing together without the console (owner, 2026-11-07): host, find a game nearby, or type an address.
		FELMenuItem HostLine = Line(LOCTEXT("Host", "Host a game"), EELMenuCommand::Host);
		const TArray<FString> Addresses = UELSessionSubsystem::GetLocalAddresses();
		HostLine.Detail = Addresses.Num() > 0 ? FText::Format(LOCTEXT("HostDetail", "Friends see it under Games nearby; by address: {0}"), FText::FromString(FString::Join(Addresses, TEXT(", "))))
			: LOCTEXT("HostDetailNoNet", "Friends see it under Games nearby");
		Items.Add(HostLine);
		FELMenuItem BrowseLine = Line(LOCTEXT("Browse", "Games nearby"), EELMenuCommand::OpenBrowse);
		BrowseLine.Detail = LOCTEXT("BrowseDetail", "The same network, or a virtual one (Radmin VPN, ZeroTier) over the internet");
		Items.Add(BrowseLine);
		Items.Add(Line(LOCTEXT("JoinGame", "Join by address"), EELMenuCommand::OpenJoin));
		// GDD 22.13: back into the game whose thread was severed.
		const UELSaveSubsystem* LastGame = UELSaveSubsystem::Get(Owner);
		if (LastGame && !LastGame->GetLastHost().IsEmpty())
		{
			FELMenuItem RejoinLine = Line(LOCTEXT("Rejoin", "Rejoin the last game"), EELMenuCommand::Rejoin);
			RejoinLine.Detail = FText::Format(LOCTEXT("RejoinDetail", "{0}: your hero comes back as it left"), FText::FromString(LastGame->GetLastHost()));
			Items.Add(RejoinLine);
		}
		Items.Add(Line(LOCTEXT("Back", "Back"), EELMenuCommand::Back));
		break;
	}
	case EELMenuPage::Browse:
	{
		const UELSessionSubsystem* Sessions = UELSessionSubsystem::Get(Owner);
		if (Sessions && Sessions->IsSearching())
		{
			Items.Add(Line(LOCTEXT("Searching", "Looking for games..."), EELMenuCommand::None, false));
		}
		else if (Sessions)
		{
			const TArray<FELFoundGame>& Games = Sessions->GetFoundGames();
			for (int32 Index = 0; Index < Games.Num(); ++Index)
			{
				FELMenuItem Game = Line(FText::FromString(Games[Index].HostName), EELMenuCommand::JoinFound, Games[Index].Players < Games[Index].MaxPlayers);
				Game.Detail = FText::Format(LOCTEXT("FoundDetail", "Players: {0} of {1}   ping {2} ms"), ELMenuText::Num(Games[Index].Players), ELMenuText::Num(Games[Index].MaxPlayers), ELMenuText::Num(Games[Index].Ping));
				Game.Slot = Index;
				Items.Add(Game);
			}
			if (Games.Num() == 0 && Sessions->HasSearched())
			{
				FELMenuItem None = Line(LOCTEXT("NoGames", "No games found"), EELMenuCommand::None, false);
				None.Detail = LOCTEXT("NoGamesDetail", "The host picks Host a game first; a firewall may ask to let the game through");
				Items.Add(None);
			}
		}
		if (Sessions && !Sessions->GetLastError().IsEmpty())
		{
			Items.Add(Line(Sessions->GetLastError(), EELMenuCommand::None, false));
		}
		Items.Add(Line(LOCTEXT("SearchAgain", "Search again"), EELMenuCommand::SearchAgain, !Sessions || !Sessions->IsSearching()));
		Items.Add(Line(LOCTEXT("Back", "Back"), EELMenuCommand::Back));
		break;
	}
	case EELMenuPage::Join:
	{
		// The typed address with a cursor mark after it.
		FELMenuItem AddressLine = Line(LOCTEXT("Address", "Host address"), EELMenuCommand::Join);
		AddressLine.Value = FText::FromString(Address + TEXT("_"));
		AddressLine.Detail = LOCTEXT("AddressDetailPlain", "The host sees the address on its Co-op page (Host a game); the port is 7777");
		Items.Add(AddressLine);
		Items.Add(Line(LOCTEXT("PasteAddress", "Paste the address (Ctrl + V)"), EELMenuCommand::PasteAddress));
		Items.Add(Line(LOCTEXT("Back", "Back"), EELMenuCommand::Back));
		break;
	}
	case EELMenuPage::Settings:
		Items.Add(Setting(LOCTEXT("Language", "Language"), EELMenuCommand::Language));
		Items.Add(Setting(LOCTEXT("WindowMode", "Screen"), EELMenuCommand::WindowMode));
		Items.Add(Setting(LOCTEXT("Resolution", "Resolution"), EELMenuCommand::Resolution));
		Items.Add(Setting(LOCTEXT("VSync", "Vertical sync"), EELMenuCommand::VSync));
		Items.Add(Setting(LOCTEXT("HudScale", "Interface size"), EELMenuCommand::HudScale));
		Items.Add(Setting(LOCTEXT("CameraShake", "Camera shake"), EELMenuCommand::CameraShake));
		Items.Add(Setting(LOCTEXT("DamageNumbers", "Damage numbers"), EELMenuCommand::DamageNumbers));
		Items.Add(Setting(LOCTEXT("Prompts", "Button prompts"), EELMenuCommand::Prompts));
		Items.Add(Setting(LOCTEXT("PadDeadZone", "Stick dead zone"), EELMenuCommand::PadDeadZone));
		Items.Add(Setting(LOCTEXT("PadLookSpeed", "Stick camera speed"), EELMenuCommand::PadLookSpeed));
		Items.Add(Setting(LOCTEXT("PadInvertY", "Invert stick up / down"), EELMenuCommand::PadInvertY));
		Items.Add(Line(LOCTEXT("Back", "Back"), EELMenuCommand::Back));
		break;
	case EELMenuPage::ConfirmDelete:
		Items.Add(Line(LOCTEXT("DeleteYes", "Remove"), EELMenuCommand::Yes));
		Items.Add(Line(LOCTEXT("DeleteNo", "Keep"), EELMenuCommand::Back));
		break;
	case EELMenuPage::ConfirmLeave:
		Items.Add(Line(LOCTEXT("LeaveYes", "Leave"), EELMenuCommand::Yes));
		Items.Add(Line(LOCTEXT("LeaveNo", "Stay"), EELMenuCommand::Back));
		break;
	case EELMenuPage::Controls:
	{
		// The same pages as the F2 reference, built from the real layout and the hero's abilities.
		const TArray<FELControlsPage> Pages = ELControlsReference::BuildPages(Owner ? Cast<AELHeroCharacter>(Owner->GetPawn()) : nullptr);
		ControlsTabNames.Reset();
		for (const FELControlsPage& Each : Pages)
		{
			ControlsTabNames.Add(Each.Title);
		}
		ControlsTab = Pages.Num() > 0 ? FMath::Clamp(ControlsTab, 0, Pages.Num() - 1) : 0;
		if (Pages.IsValidIndex(ControlsTab))
		{
			for (const FELControlsRow& Row : Pages[ControlsTab].Rows)
			{
				FELMenuItem Item = Line(FText::FromString(Row.Action), EELMenuCommand::None, !Row.bPlanned);
				Item.Value = FText::FromString(Row.Keys);
				Item.bKeyValue = true;
				Items.Add(Item);
			}
		}
		Items.Add(Line(LOCTEXT("Back", "Back"), EELMenuCommand::Back));
		break;
	}
	default:
		break;
	}
}

FText FELMenu::GetTitle() const
{
	switch (Page)
	{
	case EELMenuPage::Pause:
		return LOCTEXT("PauseTitle", "Pause");
	case EELMenuPage::Saves:
		return LOCTEXT("SavesTitle", "Saves");
	case EELMenuPage::Coop:
		return LOCTEXT("CoopTitle", "Co-op");
	case EELMenuPage::Join:
		return LOCTEXT("JoinTitle", "Join by address");
	case EELMenuPage::Browse:
		return LOCTEXT("BrowseTitle", "Games nearby");
	case EELMenuPage::Settings:
		return LOCTEXT("SettingsTitle", "Settings");
	case EELMenuPage::ConfirmDelete:
		return FText::Format(LOCTEXT("DeleteTitle", "Remove {0} for good?"), ELMenuText::SaveName(PendingSlot));
	case EELMenuPage::ConfirmLeave:
		return LOCTEXT("LeaveTitle", "Leave for the main menu?");
	case EELMenuPage::Controls:
		return LOCTEXT("ControlsTitle", "Controls");
	default:
		return FText::GetEmpty();
	}
}

FText FELMenu::GetHint(bool bGamepad) const
{
	if (bGamepad)
	{
		switch (Page)
		{
		case EELMenuPage::Saves:
			return LOCTEXT("PadHintSaves", "A: load   Y: remove   B: back");
		case EELMenuPage::Join:
			return LOCTEXT("PadHintJoin", "A: join   B: back");
		case EELMenuPage::Settings:
			return LOCTEXT("PadHintSettings", "D-pad up / down: choose   left / right: change   B: back");
		case EELMenuPage::ConfirmLeave:
			return LOCTEXT("HintLeave", "The attempt waits at its last checkpoint: continue it from the Interworld");
		case EELMenuPage::Title:
			return LOCTEXT("PadHintTitle", "D-pad: choose   A: confirm");
		case EELMenuPage::Controls:
			return LOCTEXT("PadHintControls", "D-pad left / right: another group   B: back");
		default:
			return LOCTEXT("PadHintDefault", "A: choose   B: back");
		}
	}
	switch (Page)
	{
	case EELMenuPage::Saves:
		return LOCTEXT("HintSaves", "Enter: load   Delete or RMB: remove   Esc: back");
	case EELMenuPage::Join:
		return LOCTEXT("HintJoinPaste", "Digits and dots: address   Ctrl + V: paste   Enter: join   Esc: back");
	case EELMenuPage::Browse:
		return LOCTEXT("HintBrowse", "W S: choose   Enter: join   Esc: back");
	case EELMenuPage::Settings:
		return LOCTEXT("HintSettings", "W S: choose   A D: change   Esc: back");
	case EELMenuPage::ConfirmLeave:
		return LOCTEXT("HintLeave", "The attempt waits at its last checkpoint: continue it from the Interworld");
	case EELMenuPage::Title:
		return LOCTEXT("HintTitle", "W S: choose   Enter: confirm");
	case EELMenuPage::Controls:
		return LOCTEXT("HintControls", "A D: another group   Esc: back");
	default:
		return LOCTEXT("HintMenu", "W S: choose   Enter: confirm   Esc: back");
	}
}

EELMenuPage FELMenu::GetParentPage() const
{
	switch (Page)
	{
	case EELMenuPage::Saves:
	case EELMenuPage::Coop:
		return EELMenuPage::Title;
	case EELMenuPage::Join:
	case EELMenuPage::Browse:
		return EELMenuPage::Coop;
	case EELMenuPage::ConfirmDelete:
		return EELMenuPage::Saves;
	case EELMenuPage::Settings:
	case EELMenuPage::Controls:
		return bInGame ? EELMenuPage::Pause : EELMenuPage::Title;
	case EELMenuPage::ConfirmLeave:
		return EELMenuPage::Pause;
	case EELMenuPage::Pause:
		return EELMenuPage::None;
	default:
		// The main menu has nothing behind it: the game starts from one of its lines.
		return Page;
	}
}

void FELMenu::Select(int32 Index, int32 Direction)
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

void FELMenu::Move(int32 Direction)
{
	if (Items.Num() > 0)
	{
		Select(((Selected + Direction) % Items.Num() + Items.Num()) % Items.Num(), Direction);
	}
}

void FELMenu::TurnControlsTab(int32 Step, const APlayerController* Owner)
{
	const int32 Count = FMath::Max(ControlsTabNames.Num(), 1);
	ControlsTab = ((ControlsTab + Step) % Count + Count) % Count;
	Build(Owner);
	Select(0);
}

void FELMenu::TypeAddress(TCHAR Character)
{
	if (Address.Len() < 40 && (FChar::IsDigit(Character) || Character == TEXT('.') || Character == TEXT(':')))
	{
		Address.AppendChar(Character);
	}
}

void FELMenu::SetAddress(const FString& Text)
{
	Address.Reset();
	for (const TCHAR Character : Text.TrimStartAndEnd())
	{
		TypeAddress(Character);
	}
}

void FELMenu::EraseAddress()
{
	Address.LeftChopInline(1);
}

// ---------------------------------------------------------------------------------------------------------------------
// Settings
// ---------------------------------------------------------------------------------------------------------------------

namespace ELMenuSettings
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

	bool Change(EELMenuCommand Setting, int32 Step, const APlayerController* Owner)
	{
		UGameUserSettings* Screen = GEngine ? GEngine->GetGameUserSettings() : nullptr;
		bool bConsoleValue = false;
		switch (Setting)
		{
		case EELMenuCommand::Language:
			ELLanguage::SetLanguage(ELLanguage::GetNextLanguage(Step));
			break;
		case EELMenuCommand::WindowMode:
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
		case EELMenuCommand::Resolution:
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
		case EELMenuCommand::VSync:
			if (!Screen)
			{
				return false;
			}
			Screen->SetVSyncEnabled(!Screen->IsVSyncEnabled());
			ApplyScreen(Screen);
			break;
		case EELMenuCommand::HudScale:
			if (IConsoleVariable* Value = FindValue(TEXT("Afterform.HUDScale")))
			{
				// 0 = by screen height, then fixed sizes 1..4.
				Value->Set((Value->GetInt() + Step + 5) % 5, ECVF_SetByConsole);
				bConsoleValue = true;
			}
			break;
		case EELMenuCommand::CameraShake:
			if (IConsoleVariable* Value = FindValue(TEXT("Afterform.CameraShake")))
			{
				const int32 Count = UE_ARRAY_COUNT(ShakeSteps);
				const int32 Index = NearestStep(ShakeSteps, Value->GetFloat());
				Value->Set(ShakeSteps[((Index + Step) % Count + Count) % Count], ECVF_SetByConsole);
				bConsoleValue = true;
			}
			break;
		case EELMenuCommand::DamageNumbers:
			if (IConsoleVariable* Value = FindValue(TEXT("Afterform.DamageNumbers")))
			{
				Value->Set(Value->GetInt() != 0 ? 0 : 1, ECVF_SetByConsole);
				bConsoleValue = true;
			}
			break;
		case EELMenuCommand::Prompts:
			if (IConsoleVariable* Value = FindValue(TEXT("Afterform.Prompts")))
			{
				Value->Set(((Value->GetInt() + Step) % 3 + 3) % 3, ECVF_SetByConsole);
				bConsoleValue = true;
			}
			break;
		case EELMenuCommand::PadDeadZone:
			bConsoleValue = StepValue(TEXT("Afterform.Pad.DeadZone"), DeadZoneSteps, Step);
			break;
		case EELMenuCommand::PadLookSpeed:
			bConsoleValue = StepValue(TEXT("Afterform.Pad.LookSpeed"), LookSpeedSteps, Step);
			break;
		case EELMenuCommand::PadInvertY:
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
			if (UELSaveSubsystem* Save = UELSaveSubsystem::Get(Owner))
			{
				Save->SaveSettings();
			}
		}
		else if (Screen && Setting != EELMenuCommand::Language && !GIsEditor)
		{
			Screen->SaveSettings();
		}
		return true;
	}

	FText Describe(EELMenuCommand Setting)
	{
		const UGameUserSettings* Screen = GEngine ? GEngine->GetGameUserSettings() : nullptr;
		switch (Setting)
		{
		case EELMenuCommand::Language:
			return ELLanguage::GetLanguageName(ELLanguage::GetLanguage());
		case EELMenuCommand::WindowMode:
			switch (Screen ? Screen->GetFullscreenMode() : EWindowMode::Windowed)
			{
			case EWindowMode::Fullscreen:
				return LOCTEXT("Fullscreen", "Full screen");
			case EWindowMode::WindowedFullscreen:
				return LOCTEXT("Borderless", "Borderless window");
			default:
				return LOCTEXT("Windowed", "Window");
			}
		case EELMenuCommand::Resolution:
		{
			const FIntPoint Size = Screen ? Screen->GetScreenResolution() : FIntPoint::ZeroValue;
			return FText::Format(LOCTEXT("ResolutionValue", "{0} x {1}"), ELMenuText::Num(Size.X), ELMenuText::Num(Size.Y));
		}
		case EELMenuCommand::VSync:
			return ELMenuText::OnOff(Screen && Screen->IsVSyncEnabled());
		case EELMenuCommand::HudScale:
		{
			const IConsoleVariable* Value = FindValue(TEXT("Afterform.HUDScale"));
			const int32 Scale = Value ? Value->GetInt() : 0;
			return Scale <= 0 ? LOCTEXT("ScaleAuto", "By screen") : FText::Format(LOCTEXT("ScaleFixed", "x{0}"), ELMenuText::Num(Scale));
		}
		case EELMenuCommand::CameraShake:
		{
			const IConsoleVariable* Value = FindValue(TEXT("Afterform.CameraShake"));
			const int32 Index = NearestStep(ShakeSteps, Value ? Value->GetFloat() : 1.0f);
			return Index == 0 ? LOCTEXT("ShakeOff", "Off") : Index == 1 ? LOCTEXT("ShakeHalf", "Half") : LOCTEXT("ShakeFull", "Full");
		}
		case EELMenuCommand::DamageNumbers:
		{
			const IConsoleVariable* Value = FindValue(TEXT("Afterform.DamageNumbers"));
			return ELMenuText::OnOff(!Value || Value->GetInt() != 0);
		}
		case EELMenuCommand::Prompts:
		{
			const IConsoleVariable* Value = FindValue(TEXT("Afterform.Prompts"));
			const int32 Mode = Value ? Value->GetInt() : 0;
			return Mode == 1 ? LOCTEXT("PromptsKeyboard", "Keyboard and mouse") : Mode == 2 ? LOCTEXT("PromptsXbox", "Xbox gamepad") : LOCTEXT("PromptsAuto", "Device used last");
		}
		case EELMenuCommand::PadDeadZone:
		{
			const IConsoleVariable* Value = FindValue(TEXT("Afterform.Pad.DeadZone"));
			return FText::Format(LOCTEXT("PercentValue", "{0}%"), ELMenuText::Num(FMath::RoundToInt((Value ? Value->GetFloat() : 0.2f) * 100.0f)));
		}
		case EELMenuCommand::PadLookSpeed:
		{
			const IConsoleVariable* Value = FindValue(TEXT("Afterform.Pad.LookSpeed"));
			return FText::Format(LOCTEXT("SpeedValue", "x{0}"), FText::AsNumber(Value ? Value->GetFloat() : 1.0f));
		}
		case EELMenuCommand::PadInvertY:
		{
			const IConsoleVariable* Value = FindValue(TEXT("Afterform.Pad.InvertY"));
			return ELMenuText::OnOff(Value && Value->GetInt() != 0);
		}
		default:
			return FText::GetEmpty();
		}
	}
}

#undef LOCTEXT_NAMESPACE
