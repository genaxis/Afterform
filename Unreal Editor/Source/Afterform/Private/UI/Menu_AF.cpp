#include "UI/Menu_AF.h"

#include "Afterform.h"
#include "Misc/App.h"
#include "Characters/CharacterData_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Core/Achievements_AF.h"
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

	/** Hours and minutes played. */
	static FText PlayTime(float Seconds)
	{
		const int32 Minutes = FMath::FloorToInt(Seconds / 60.0f);
		return FText::Format(LOCTEXT("PlayTimeValue", "{0} h {1} min"), Num(Minutes / 60), Num(Minutes % 60));
	}

	/** One line about a profile: when, which hero, how much it has done. */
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
		return FText::Format(LOCTEXT("ProfileDetail", "{0}   {1}   attempts {2}   enemies {3}   depth {4}"),
			FText::FromString(When), Hero, Num(Entry.AttemptsTotal), Num(Entry.EnemiesDefeated), Num(Entry.BestDepth));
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

	/** A line that only shows a value on its right (statistics). */
	static FMenuItem_AF Info(const FText& Label, const FText& Value)
	{
		FMenuItem_AF Item = Line(Label, EMenuCommand_AF::None);
		Item.Value = Value;
		return Item;
	}

	/** A setting line: its value comes from MenuSettings_AF; a slider gets its bar. */
	static FMenuItem_AF Setting(const FText& Label, EMenuCommand_AF Command)
	{
		FMenuItem_AF Item = Line(Label, Command);
		Item.Value = MenuSettings_AF::Describe(Command);
		Item.bAdjustable = true;
		Item.bSlider = MenuSettings_AF::IsSlider(Command);
		Item.SliderFraction = Item.bSlider ? MenuSettings_AF::GetFraction(Command) : 0.0f;
		Item.Help = MenuSettings_AF::GetHelp(Command);
		if (Command == EMenuCommand_AF::Language)
		{
			// A flag beside the language (owner, 2026-11-09): which language it is, at a glance.
			Item.Flag = Language_AF::GetLanguage();
		}
		return Item;
	}

	/** Names of the settings tabs, in their order (owner, 2026-11-09). */
	static FText SettingsTabName(int32 Tab)
	{
		switch (Tab)
		{
		case 0:
			return LOCTEXT("TabGraphics", "Graphics");
		case 1:
			return LOCTEXT("TabControls", "Controls");
		case 2:
			return LOCTEXT("TabInterface", "Interface");
		case 3:
			return LOCTEXT("TabGameplay", "Gameplay");
		default:
			return LOCTEXT("TabAccessibility", "Accessibility");
		}
	}

	/** Number of settings tabs. */
	static constexpr int32 SettingsTabs = 5;
}

void FMenu_AF::Open(EMenuPage_AF NewPage, const APlayerController* Owner)
{
	Page = NewPage;
	Selected = 0;
	FirstVisible = 0;
	ItemBoxes.Reset();
	SliderBoxes.Reset();
	TabBoxes.Reset();
	Build(Owner);
	Select(0);
}

void FMenu_AF::Refresh(const APlayerController* Owner)
{
	const int32 Keep = Selected;
	Build(Owner);
	Selected = FMath::Clamp(Keep, 0, FMath::Max(Items.Num() - 1, 0));
}

void FMenu_AF::BuildSettings()
{
	using namespace MenuText_AF;
	switch (SettingsTab)
	{
	case 0:
		Items.Add(Setting(LOCTEXT("WindowMode", "Screen"), EMenuCommand_AF::WindowMode));
		Items.Add(Setting(LOCTEXT("Resolution", "Resolution"), EMenuCommand_AF::Resolution));
		Items.Add(Setting(LOCTEXT("VSync", "Vertical sync"), EMenuCommand_AF::VSync));
		Items.Add(Setting(LOCTEXT("GraphicsQuality", "Quality"), EMenuCommand_AF::GraphicsQuality));
		// The heaviest parts one by one (2026-11-15): a weak computer turns down what costs most and keeps the rest.
		Items.Add(Setting(LOCTEXT("ShadowQuality", "Shadows"), EMenuCommand_AF::ShadowQuality));
		Items.Add(Setting(LOCTEXT("EffectsQuality", "Effects"), EMenuCommand_AF::EffectsQuality));
		Items.Add(Setting(LOCTEXT("ViewDistance", "View distance"), EMenuCommand_AF::ViewDistance));
		Items.Add(Setting(LOCTEXT("Mist", "Mist under the world"), EMenuCommand_AF::Mist));
		Items.Add(Setting(LOCTEXT("FieldOfView", "Field of view"), EMenuCommand_AF::FieldOfView));
		Items.Add(Setting(LOCTEXT("Outline", "Outline of objects"), EMenuCommand_AF::Outline));
		break;
	case 1:
	{
		// The keys live here (owner, 2026-11-15: no Controls line in the main menu; later the keys are changed on this page).
		FMenuItem_AF Keys = Line(LOCTEXT("KeysAndButtons", "Keys and buttons"), EMenuCommand_AF::OpenControls);
		Keys.Detail = LOCTEXT("KeysAndButtonsDetail", "What every key and gamepad button does");
		Items.Add(Keys);
		Items.Add(Setting(LOCTEXT("Prompts", "Button prompts"), EMenuCommand_AF::Prompts));
		Items.Add(Setting(LOCTEXT("PadDeadZone", "Stick dead zone"), EMenuCommand_AF::PadDeadZone));
		Items.Add(Setting(LOCTEXT("PadLookSpeed", "Stick camera speed"), EMenuCommand_AF::PadLookSpeed));
		Items.Add(Setting(LOCTEXT("PadInvertY", "Invert stick up / down"), EMenuCommand_AF::PadInvertY));
		break;
	}
	case 2:
		Items.Add(Setting(LOCTEXT("Language", "Language"), EMenuCommand_AF::Language));
		Items.Add(Setting(LOCTEXT("HudScale", "Interface size"), EMenuCommand_AF::HudScale));
		Items.Add(Setting(LOCTEXT("DamageNumbers", "Damage numbers"), EMenuCommand_AF::DamageNumbers));
		break;
	case 3:
		Items.Add(Setting(LOCTEXT("SeeThrough", "See through walls"), EMenuCommand_AF::SeeThrough));
		Items.Add(Setting(LOCTEXT("HitStop", "Freeze on hit"), EMenuCommand_AF::HitStop));
		break;
	default:
		Items.Add(Setting(LOCTEXT("CameraShake", "Camera shake"), EMenuCommand_AF::CameraShake));
		break;
	}
	Items.Add(Line(LOCTEXT("Back", "Back"), EMenuCommand_AF::Back));
}

void FMenu_AF::BuildProfile(const APlayerController* Owner)
{
	using namespace MenuText_AF;
	const USaveSubsystem_AF* Save = USaveSubsystem_AF::Get(Owner);
	const UProfileSave_AF* Profile = Save ? USaveSubsystem_AF::Get(Owner)->PeekProfile(PendingSlot) : nullptr;
	// Choosing makes it the profile Continue plays; the chosen one says so instead.
	const bool bChosen = Save && Save->IsProfileSaved() && Save->GetActiveSlot() == PendingSlot;
	FMenuItem_AF Choose = Line(bChosen ? LOCTEXT("ProfileIsChosen", "This profile is chosen") : LOCTEXT("ChooseProfile", "Choose this profile"), EMenuCommand_AF::ChooseProfile, !bChosen);
	Choose.Slot = PendingSlot;
	Items.Add(Choose);
	if (Profile)
	{
		// Statistics of everything (owner, 2026-11-09).
		const FProfileStats_AF& Stats = Profile->Stats;
		Items.Add(Info(LOCTEXT("StatEnemies", "Enemies defeated"), Num(Stats.EnemiesDefeated)));
		Items.Add(Info(LOCTEXT("StatElites", "Elites defeated"), Num(Stats.ElitesDefeated)));
		Items.Add(Info(LOCTEXT("StatBosses", "Bosses defeated"), Num(Stats.BossesDefeated)));
		Items.Add(Info(LOCTEXT("StatGuardians", "Guardians defeated"), Num(Profile->GuardiansDefeated.Num())));
		Items.Add(Info(LOCTEXT("StatDeaths", "Deaths"), Num(Stats.Deaths)));
		Items.Add(Info(LOCTEXT("StatAttempts", "Attempts"), Num(Profile->AttemptsTotal)));
		Items.Add(Info(LOCTEXT("StatReturns", "Safe returns"), Num(Profile->Returns + Profile->Victories)));
		Items.Add(Info(LOCTEXT("StatDimensions", "Dimensions cleared"), Num(Stats.DimensionsCleared)));
		Items.Add(Info(LOCTEXT("StatPortals", "Portals passed"), Num(Stats.PortalsEntered)));
		Items.Add(Info(LOCTEXT("StatDepth", "Deepest route"), Num(Profile->BestDepth)));
		Items.Add(Info(LOCTEXT("StatArtifacts", "Artifacts taken"), Num(Stats.ArtifactsTaken)));
		Items.Add(Info(LOCTEXT("StatEchoes", "Echoes earned"), Num(Stats.EchoesEarned)));
		Items.Add(Info(LOCTEXT("StatTime", "Time played"), PlayTime(Stats.SecondsPlayed)));
		FMenuItem_AF Earned = Line(LOCTEXT("OpenAchievements", "Achievements"), EMenuCommand_AF::OpenAchievements);
		Earned.Value = FText::Format(LOCTEXT("AchievementCount", "{0} / {1}"), Num(Profile->Achievements.Num()), Num(Achievements_AF::GetAll().Num()));
		Items.Add(Earned);
	}
	Items.Add(Line(LOCTEXT("OpenLeaderboard", "Leaderboard"), EMenuCommand_AF::OpenLeaderboard));
	Items.Add(Line(LOCTEXT("RenameProfile", "Change the nickname"), EMenuCommand_AF::Rename));
	FMenuItem_AF Remove = Line(LOCTEXT("RemoveProfile", "Remove the profile"), EMenuCommand_AF::DeleteSave);
	Remove.Slot = PendingSlot;
	Items.Add(Remove);
	Items.Add(Line(LOCTEXT("Back", "Back"), EMenuCommand_AF::Back));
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
		FMenuItem_AF Continue = Line(LOCTEXT("Continue", "Play"), EMenuCommand_AF::Continue, bHasSaves);
		if (bHasSaves)
		{
			// The profile Continue opens: the one played last.
			const TArray<FProfileEntry_AF> Profiles = Save->GetProfiles();
			const FProfileEntry_AF* Last = Profiles.FindByPredicate([Save](const FProfileEntry_AF& Entry) { return Entry.Slot == Save->GetActiveSlot(); });
			Last = Last ? Last : &Profiles[0];
			// Only who plays (owner, 2026-11-09: the long line ran out of the window); the Profiles page tells the rest.
			Continue.Detail = FText::Format(LOCTEXT("ContinueProfile", "Profile: {0}"), FText::FromString(USaveSubsystem_AF::GetEntryName(*Last)));
		}
		Items.Add(Continue);
		// Profiles are chosen, made and removed on their own page (owner, 2026-11-09), open even before the first one exists.
		Items.Add(Line(LOCTEXT("Profiles", "Profiles"), EMenuCommand_AF::OpenSaves));
		Items.Add(Line(LOCTEXT("Coop", "Co-op"), EMenuCommand_AF::OpenCoop));
		Items.Add(Line(LOCTEXT("Settings", "Settings"), EMenuCommand_AF::OpenSettings));
		Items.Add(Line(LOCTEXT("Quit", "Quit"), EMenuCommand_AF::Quit));
		break;
	}
	case EMenuPage_AF::Pause:
	{
		Items.Add(Line(LOCTEXT("Resume", "Resume"), EMenuCommand_AF::Resume));
		// A host sees how friends reach it (the game is announced nearby and, with the store's service, in its lobbies).
		const bool bHosting = Owner && Owner->GetWorld() && Owner->GetWorld()->GetNetMode() == NM_ListenServer;
		if (bHosting)
		{
			const TArray<FString> Addresses = USessionSubsystem_AF::GetLocalAddresses();
			FMenuItem_AF Hosting = Line(LOCTEXT("Hosting", "You host this game"), EMenuCommand_AF::None, false);
			Hosting.Detail = Addresses.Num() > 0 ? FText::Format(LOCTEXT("HostingDetail", "Friends: Co-op - Games nearby, or the address {0}"), FText::FromString(FString::Join(Addresses, TEXT(", "))))
				: LOCTEXT("HostingDetailNoNet", "Friends: Co-op - Games nearby");
			Items.Add(Hosting);
		}
		const USessionSubsystem_AF* Sessions = USessionSubsystem_AF::Get(Owner);
		if (bHosting && Sessions && Sessions->HasStoreService())
		{
			Items.Add(Line(LOCTEXT("InviteFriends", "Invite friends (Steam)"), EMenuCommand_AF::InviteFriends));
		}
		Items.Add(Line(LOCTEXT("Settings", "Settings"), EMenuCommand_AF::OpenSettings));
		Items.Add(Line(LOCTEXT("MainMenu", "Main menu"), EMenuCommand_AF::LeaveToTitle));
		Items.Add(Line(LOCTEXT("Quit", "Quit"), EMenuCommand_AF::Quit));
		break;
	}
	case EMenuPage_AF::Saves:
		// Profiles, each named by its nickname (owner, 2026-11-09): a line opens the profile's page (choose, statistics, remove);
		// the chosen one (the one Continue plays) says so; a new one is made here and only made, never played at once.
		for (const FProfileEntry_AF& Entry : Save ? Save->GetProfiles() : TArray<FProfileEntry_AF>())
		{
			FMenuItem_AF Item = Line(FText::FromString(USaveSubsystem_AF::GetEntryName(Entry)), EMenuCommand_AF::OpenProfile);
			Item.Detail = SaveDetail(Entry);
			Item.Slot = Entry.Slot;
			Item.Value = Save->IsProfileSaved() && Entry.Slot == Save->GetActiveSlot() ? LOCTEXT("ProfileChosen", "chosen") : FText::GetEmpty();
			Items.Add(Item);
		}
		Items.Add(Line(LOCTEXT("CreateProfileLine", "Create a profile"), EMenuCommand_AF::NewGame));
		Items.Add(Line(LOCTEXT("Back", "Back"), EMenuCommand_AF::Back));
		break;
	case EMenuPage_AF::Profile:
		BuildProfile(Owner);
		break;
	case EMenuPage_AF::Achievements:
	{
		const UProfileSave_AF* Profile = Save ? USaveSubsystem_AF::Get(Owner)->PeekProfile(PendingSlot) : nullptr;
		for (const FAchievement_AF& Each : Achievements_AF::GetAll())
		{
			const bool bEarned = Profile && Profile->Achievements.Contains(Each.Id);
			FMenuItem_AF Item = Info(Each.Name, bEarned ? LOCTEXT("AchievementDone", "earned")
				: FText::Format(LOCTEXT("AchievementProgress", "{0} / {1}"), Num(FMath::Min(Achievements_AF::GetProgress(Profile, Each.Id), Each.Goal)), Num(Each.Goal)));
			Item.Detail = Each.Description;
			Items.Add(Item);
		}
		Items.Add(Line(LOCTEXT("Back", "Back"), EMenuCommand_AF::Back));
		break;
	}
	case EMenuPage_AF::Leaderboard:
	{
		// Steam's leaderboard of the deepest route among friends (USessionSubsystem_AF reads it).
		const USessionSubsystem_AF* Sessions = USessionSubsystem_AF::Get(Owner);
		if (Sessions && !Sessions->GetLeaderboardState().IsEmpty())
		{
			Items.Add(Line(Sessions->GetLeaderboardState(), EMenuCommand_AF::None, false));
		}
		for (const FString& Row : Sessions ? Sessions->GetLeaderboardRows() : TArray<FString>())
		{
			FString Name;
			FString Score;
			if (!Row.Split(TEXT("\t"), &Name, &Score))
			{
				Name = Row;
			}
			Items.Add(Info(FText::FromString(Name), FText::FromString(Score)));
		}
		Items.Add(Line(LOCTEXT("Back", "Back"), EMenuCommand_AF::Back));
		break;
	}
	case EMenuPage_AF::NewProfile:
	{
		// The nickname is typed with the keyboard (any language); a gamepad keeps the offered one.
		FMenuItem_AF NameLine = Line(LOCTEXT("Nickname", "Nickname"), EMenuCommand_AF::CreateProfile);
		NameLine.Value = FText::FromString(TypedName + TEXT("_"));
		NameLine.Detail = LOCTEXT("NicknameDetail", "Other players see this name");
		NameLine.bTextEntry = true;
		Items.Add(NameLine);
		// Only made, not played (owner, 2026-11-09): the new profile waits in the list.
		Items.Add(Line(bRenaming ? LOCTEXT("ApplyNickname", "Save the nickname") : LOCTEXT("CreateProfileOnly", "Create the profile"), EMenuCommand_AF::CreateProfile,
			!USaveSubsystem_AF::CleanNickname(TypedName).TrimEnd().IsEmpty()));
		Items.Add(Line(LOCTEXT("Back", "Back"), EMenuCommand_AF::Back));
		break;
	}
	case EMenuPage_AF::Coop:
	{
		// Playing together without the console (owner, 2026-11-07): host, find a game, or type an address. With the store's
		// online service running (Steam, 2026-11-09) the game is also a lobby friends can be invited to; nearby always works.
		const USessionSubsystem_AF* Sessions = USessionSubsystem_AF::Get(Owner);
		const bool bStore = Sessions && Sessions->HasStoreService();
		FMenuItem_AF HostLine = Line(LOCTEXT("Host", "Host a game"), EMenuCommand_AF::Host);
		const TArray<FString> Addresses = USessionSubsystem_AF::GetLocalAddresses();
		HostLine.Detail = bStore ? LOCTEXT("HostDetailStore", "A Steam lobby: invite friends from the pause menu; nearby players see it too")
			: Addresses.Num() > 0 ? FText::Format(LOCTEXT("HostDetail", "Friends see it under Games nearby; by address: {0}"), FText::FromString(FString::Join(Addresses, TEXT(", "))))
			: LOCTEXT("HostDetailNoNet", "Friends see it under Games nearby");
		Items.Add(HostLine);
		if (bStore)
		{
			// LAN stays (owner, 2026-11-09): a game of this network only, joined from "Find a game" or by address.
			FMenuItem_AF LocalLine = Line(LOCTEXT("HostLocal", "Host on this network"), EMenuCommand_AF::HostLocal);
			LocalLine.Detail = Addresses.Num() > 0 ? FText::Format(LOCTEXT("HostDetail", "Friends see it under Games nearby; by address: {0}"), FText::FromString(FString::Join(Addresses, TEXT(", "))))
				: LOCTEXT("HostDetailNoNet", "Friends see it under Games nearby");
			Items.Add(LocalLine);
		}
		FMenuItem_AF BrowseLine = Line(bStore ? LOCTEXT("BrowseStore", "Find a game") : LOCTEXT("Browse", "Games nearby"), EMenuCommand_AF::OpenBrowse);
		BrowseLine.Detail = bStore ? LOCTEXT("BrowseDetailStore", "Steam lobbies of your friends and games on this network")
			: LOCTEXT("BrowseDetail", "The same network, or a virtual one (Radmin VPN, ZeroTier) over the internet");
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
				Game.Detail = FText::Format(Games[Index].bLobby ? LOCTEXT("FoundDetailLobby", "Steam lobby   players: {0} of {1}") : LOCTEXT("FoundDetail", "Players: {0} of {1}   ping {2} ms"),
					MenuText_AF::Num(Games[Index].Players), MenuText_AF::Num(Games[Index].MaxPlayers), MenuText_AF::Num(Games[Index].Ping));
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
		BuildSettings();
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
		ControlsTabLines.Reset();
		for (const FControlsPage_AF& Each : Pages)
		{
			ControlsTabNames.Add(Each.Title);
			ControlsTabLines.Add(Each.Rows.Num() + 1);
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

	// The names a title or a question needs (the profile of the page).
	if (Save && (Page == EMenuPage_AF::Profile || Page == EMenuPage_AF::ConfirmDelete || Page == EMenuPage_AF::Achievements))
	{
		PendingName.Reset();
		for (const FProfileEntry_AF& Entry : Save->GetProfiles())
		{
			PendingName = Entry.Slot == PendingSlot ? USaveSubsystem_AF::GetEntryName(Entry) : PendingName;
		}
		PendingName = PendingName.IsEmpty() && PendingSlot == Save->GetActiveSlot() ? Save->GetNickname() : PendingName;
	}
}

FText FMenu_AF::GetTitle() const
{
	switch (Page)
	{
	case EMenuPage_AF::Pause:
		return LOCTEXT("PauseTitle", "Pause");
	case EMenuPage_AF::Saves:
		return LOCTEXT("ProfilesTitle", "Profiles");
	case EMenuPage_AF::Profile:
		return FText::FromString(PendingName);
	case EMenuPage_AF::Achievements:
		return FText::Format(LOCTEXT("AchievementsTitle", "Achievements: {0}"), FText::FromString(PendingName));
	case EMenuPage_AF::Leaderboard:
		return LOCTEXT("LeaderboardTitle", "Leaderboard: deepest route");
	case EMenuPage_AF::NewProfile:
		return bRenaming ? LOCTEXT("RenameTitle", "New nickname") : LOCTEXT("NewProfileTitle", "New profile");
	case EMenuPage_AF::Coop:
		return LOCTEXT("CoopTitle", "Co-op");
	case EMenuPage_AF::Join:
		return LOCTEXT("JoinTitle", "Join by address");
	case EMenuPage_AF::Browse:
		return LOCTEXT("BrowseTitle", "Games nearby");
	case EMenuPage_AF::Settings:
		return LOCTEXT("SettingsTitle", "Settings");
	case EMenuPage_AF::ConfirmDelete:
		return FText::Format(LOCTEXT("DeleteProfileTitle", "Remove the profile {0} for good?"), FText::FromString(PendingName));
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
			return LOCTEXT("PadHintProfiles", "A: open   Y: remove   B: back");
		case EMenuPage_AF::Join:
			return LOCTEXT("PadHintJoin", "A: join   B: back");
		case EMenuPage_AF::Settings:
			return LOCTEXT("PadHintSettingsHelp", "LB RB: tab   up / down: choose   left / right: change   hold LT: what it does   B: back");
		case EMenuPage_AF::NewProfile:
			return LOCTEXT("PadHintNewProfile", "A: confirm   B: back");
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
		return LOCTEXT("HintProfiles", "Enter: open   Delete or RMB: remove   Esc: back");
	case EMenuPage_AF::Join:
		return LOCTEXT("HintJoinPaste", "Digits and dots: address   Ctrl + V: paste   Enter: join   Esc: back");
	case EMenuPage_AF::Browse:
		return LOCTEXT("HintBrowse", "W S: choose   Enter: join   Esc: back");
	case EMenuPage_AF::Settings:
		return LOCTEXT("HintSettingsHelp", "Q E: tab   W S: choose   A D: change   hold Alt: what it does   Esc: back");
	case EMenuPage_AF::NewProfile:
		return LOCTEXT("HintNewProfile", "Type the nickname   Enter: confirm   Esc: back");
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
	case EMenuPage_AF::NewProfile:
		return bRenaming ? EMenuPage_AF::Profile : EMenuPage_AF::Saves;
	case EMenuPage_AF::Profile:
	case EMenuPage_AF::ConfirmDelete:
		return EMenuPage_AF::Saves;
	case EMenuPage_AF::Achievements:
	case EMenuPage_AF::Leaderboard:
		return EMenuPage_AF::Profile;
	case EMenuPage_AF::Join:
	case EMenuPage_AF::Browse:
		return EMenuPage_AF::Coop;
	case EMenuPage_AF::Controls:
		// The key reference is a part of the settings (owner, 2026-11-15).
		return EMenuPage_AF::Settings;
	case EMenuPage_AF::Settings:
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

void FMenu_AF::Scroll(int32 Lines)
{
	if (Items.Num() <= VisibleLines)
	{
		return;
	}
	FirstVisible = FMath::Clamp(FirstVisible + Lines, 0, Items.Num() - VisibleLines);
	// The pick stays inside the window, on the nearest line that can be picked.
	if (Selected < FirstVisible || Selected >= FirstVisible + VisibleLines)
	{
		const int32 Edge = Selected < FirstVisible ? FirstVisible : FirstVisible + VisibleLines - 1;
		const int32 Keep = FirstVisible;
		Select(Edge, Selected < FirstVisible ? 1 : -1);
		FirstVisible = Keep;
	}
}

int32 FMenu_AF::GetTabCount() const
{
	return Page == EMenuPage_AF::Settings ? MenuText_AF::SettingsTabs : Page == EMenuPage_AF::Controls ? ControlsTabNames.Num() : 0;
}

FString FMenu_AF::GetTabName(int32 Tab) const
{
	if (Page == EMenuPage_AF::Settings)
	{
		return MenuText_AF::SettingsTabName(Tab).ToString();
	}
	return ControlsTabNames.IsValidIndex(Tab) ? ControlsTabNames[Tab] : FString();
}

int32 FMenu_AF::GetSettingsTabCount()
{
	return MenuText_AF::SettingsTabs;
}

FString FMenu_AF::GetSettingsTabName(int32 Tab)
{
	return MenuText_AF::SettingsTabName(Tab).ToString();
}

int32 FMenu_AF::GetMostTabLines() const
{
	int32 Most = 0;
	if (Page == EMenuPage_AF::Settings)
	{
		// Each tab's lines, Back included (see BuildSettings).
		static const int32 SettingsLines[MenuText_AF::SettingsTabs] = { 11, 6, 4, 3, 2 };
		for (const int32 Lines : SettingsLines)
		{
			Most = FMath::Max(Most, Lines);
		}
	}
	else if (Page == EMenuPage_AF::Controls)
	{
		for (const int32 Lines : ControlsTabLines)
		{
			Most = FMath::Max(Most, Lines);
		}
	}
	return FMath::Min(Most, VisibleLines);
}

void FMenu_AF::TurnTab(int32 Step, const APlayerController* Owner)
{
	const int32 Count = FMath::Max(GetTabCount(), 1);
	SetTab(((GetTab() + Step) % Count + Count) % Count, Owner);
}

void FMenu_AF::SetTab(int32 Tab, const APlayerController* Owner)
{
	(Page == EMenuPage_AF::Settings ? SettingsTab : ControlsTab) = FMath::Clamp(Tab, 0, FMath::Max(GetTabCount() - 1, 0));
	FirstVisible = 0;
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

void FMenu_AF::TypeName(TCHAR Character)
{
	TypedName = USaveSubsystem_AF::CleanNickname(TypedName + Character);
}

void FMenu_AF::EraseName()
{
	TypedName.LeftChopInline(1);
}

void FMenu_AF::StartName(const FString& Initial, bool bRename)
{
	TypedName = USaveSubsystem_AF::CleanNickname(Initial);
	bRenaming = bRename;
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

	/** A slider: its console value, the values of its ends, one arrow step, and how its number reads. */
	struct FSlider
	{
		/** The setting of the slider. */
		EMenuCommand_AF Setting;
		/** Its console value. */
		const TCHAR* Name;
		/** Value at the left end. */
		float Min;
		/** Value at the right end. */
		float Max;
		/** One press of an arrow. */
		float Step;
		/** Value when nothing was saved. */
		float Default;
		/** The menu shows Value x Shown (100 = percent); the mouse moves it by one shown unit (1%, 1 degree). */
		float Shown;
	};

	/** The sliders (owner, 2026-11-09: dead zone 0-100%, stick camera speed 0-200%; the field of view in degrees). */
	static const FSlider Sliders[] = {
		{ EMenuCommand_AF::PadDeadZone, TEXT("Afterform.Pad.DeadZone"), 0.0f, 1.0f, 0.05f, 0.2f, 100.0f },
		{ EMenuCommand_AF::PadLookSpeed, TEXT("Afterform.Pad.LookSpeed"), 0.0f, 2.0f, 0.1f, 1.0f, 100.0f },
		{ EMenuCommand_AF::FieldOfView, TEXT("Afterform.Camera.FOV"), 70.0f, 110.0f, 5.0f, 90.0f, 1.0f },
	};

	/** The next value of a slider one arrow step away: from a value between steps the first press lands on the nearest step that way. */
	static float StepSlider(const FSlider& Slider, float Value, int32 Step)
	{
		const float Steps = (Value - Slider.Min) / Slider.Step;
		const float Landed = Step > 0 ? FMath::FloorToFloat(Steps + 0.001f) + 1.0f : FMath::CeilToFloat(Steps - 0.001f) - 1.0f;
		return FMath::Clamp(Slider.Min + Landed * Slider.Step, Slider.Min, Slider.Max);
	}

	/** The slider of a setting, or null. */
	static const FSlider* FindSlider(EMenuCommand_AF Setting)
	{
		for (const FSlider& Each : Sliders)
		{
			if (Each.Setting == Setting)
			{
				return &Each;
			}
		}
		return nullptr;
	}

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

	/**
	 * The quality level 0..3. Not the engine's "overall" level: that one also lowers the resolution of the picture (to 50-87%),
	 * which made the game look washed and blurry (owner, 2026-11-12); the picture always keeps 100% here, so the groups differ.
	 */
	static int32 GetQualityLevel(const UGameUserSettings* Settings)
	{
		// The groups the menu also sets one by one: when they differ, the level is "Custom" (-1).
		const int32 Shadows = FMath::Clamp(Settings->GetShadowQuality(), 0, 3);
		const bool bSame = Shadows == FMath::Clamp(Settings->GetVisualEffectQuality(), 0, 3) && Shadows == FMath::Clamp(Settings->GetViewDistanceQuality(), 0, 3);
		return bSame ? Shadows : -1;
	}

	/** The lowest of the groups the menu sets one by one: where the overall level steps from when they differ. */
	static int32 GetLowestLevel(const UGameUserSettings* Settings)
	{
		return FMath::Clamp(FMath::Min3(Settings->GetShadowQuality(), Settings->GetVisualEffectQuality(), Settings->GetViewDistanceQuality()), 0, 3);
	}

	/** Name of a quality level 0..3; anything else is "Custom". */
	static FText LevelName(int32 Level)
	{
		return Level == 0 ? LOCTEXT("QualityLow", "Low") : Level == 1 ? LOCTEXT("QualityMedium", "Medium") : Level == 2 ? LOCTEXT("QualityHigh", "High")
			: Level == 3 ? LOCTEXT("QualityEpic", "Epic") : LOCTEXT("QualityCustom", "Custom");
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

	/** Turns a console value on or off. */
	static bool Toggle(const TCHAR* Name, int32 Default)
	{
		if (IConsoleVariable* Value = FindValue(Name))
		{
			Value->Set(Value->GetInt() != 0 ? 0 : 1, ECVF_SetByConsole);
			return true;
		}
		return false;
	}

	/** True when a console value is on. */
	static bool IsOn(const TCHAR* Name, bool bDefault)
	{
		const IConsoleVariable* Value = FindValue(Name);
		return Value ? Value->GetInt() != 0 : bDefault;
	}

	/** Writes the settings of this machine. */
	static void SaveConsoleSettings(const APlayerController* Owner)
	{
		if (USaveSubsystem_AF* Save = USaveSubsystem_AF::Get(Owner))
		{
			Save->SaveSettings();
		}
	}

	void KeepPictureSharp()
	{
		UGameUserSettings* Screen = GEngine ? GEngine->GetGameUserSettings() : nullptr;
		if (Screen && !GIsEditor && Screen->GetResolutionScaleNormalized() < 0.999f)
		{
			// A settings file of an older build: its quality level had lowered the resolution of the picture too.
			Screen->SetResolutionScaleValueEx(100.0f);
			Screen->ApplySettings(false);
		}
	}

	void FitQualityOnce()
	{
		UGameUserSettings* Screen = GEngine ? GEngine->GetGameUserSettings() : nullptr;
		// The engine keeps the last measurement in the settings file: below zero means this computer was never measured.
		// Never in the editor, in tests or in an unattended run (they must not depend on the machine).
		if (!Screen || GIsEditor || GIsAutomationTesting || FApp::IsUnattended() || Screen->GetLastCPUBenchmarkResult() >= 0.0f)
		{
			return;
		}
		Screen->RunHardwareBenchmark();
		Screen->ApplyHardwareBenchmarkResults();
		// One level for all groups, as the menu sets it: the lowest the measurement gave, so no group is too heavy.
		const int32 Level = FMath::Clamp(FMath::Min(FMath::Min3(Screen->GetShadowQuality(), Screen->GetVisualEffectQuality(), Screen->GetPostProcessingQuality()),
			FMath::Min(Screen->GetGlobalIlluminationQuality(), Screen->GetViewDistanceQuality())), 0, 3);
		Screen->SetOverallScalabilityLevel(Level);
		Screen->SetResolutionScaleValueEx(100.0f);
		Screen->ApplySettings(false);
		Screen->SaveSettings();
		UE_LOG(LogAfterform, Display, TEXT("First start: quality level %d (processor %.0f, graphics card %.0f)"), Level,
			Screen->GetLastCPUBenchmarkResult(), Screen->GetLastGPUBenchmarkResult());
	}

	FText GetHelp(EMenuCommand_AF Setting)
	{
		switch (Setting)
		{
		case EMenuCommand_AF::WindowMode:
			return LOCTEXT("HelpWindowMode", "How the game takes the screen: the whole screen, a borderless window the size of the screen, or an ordinary window.");
		case EMenuCommand_AF::Resolution:
			return LOCTEXT("HelpResolution", "How many pixels the picture has. More is sharper and heavier for the computer.");
		case EMenuCommand_AF::VSync:
			return LOCTEXT("HelpVSync", "Ties the frames to the monitor: the picture never tears, the controls answer a little later.");
		case EMenuCommand_AF::GraphicsQuality:
			return LOCTEXT("HelpGraphicsQuality", "Shadows, effects and view distance, all at once. Lower it when the game runs slowly. The picture keeps its full sharpness at every level.");
		case EMenuCommand_AF::ShadowQuality:
			return LOCTEXT("HelpShadowQuality", "How sharp and how far shadows are drawn. The heaviest part of the picture: lower it first when the game runs slowly.");
		case EMenuCommand_AF::EffectsQuality:
			return LOCTEXT("HelpEffectsQuality", "How detailed sparks, flashes and other effects are. Lower it when big fights run slowly.");
		case EMenuCommand_AF::ViewDistance:
			return LOCTEXT("HelpViewDistance", "How far small things of the world are drawn. Lower it when wide open places run slowly.");
		case EMenuCommand_AF::Mist:
			return LOCTEXT("HelpMist", "The layers of mist under the islands and the Abyss. Off: the void under the world is plain and the game runs a little faster.");
		case EMenuCommand_AF::FieldOfView:
			return LOCTEXT("HelpFieldOfView", "How wide the camera sees, in degrees. Wider shows more around the hero and makes everything smaller.");
		case EMenuCommand_AF::Outline:
			return LOCTEXT("HelpOutline", "A dark line around heroes, enemies and objects: they stand out from the background.");
		case EMenuCommand_AF::Prompts:
			return LOCTEXT("HelpPrompts", "Which buttons the hints show: keyboard and mouse, or a gamepad. Auto follows the device used last.");
		case EMenuCommand_AF::PadDeadZone:
			return LOCTEXT("HelpPadDeadZone", "How far a stick must lean before it counts. Raise it when the hero or the camera drifts on its own.");
		case EMenuCommand_AF::PadLookSpeed:
			return LOCTEXT("HelpPadLookSpeed", "How fast the right stick turns the camera.");
		case EMenuCommand_AF::PadInvertY:
			return LOCTEXT("HelpPadInvertY", "On: the stick pushed up looks down, pulled down looks up.");
		case EMenuCommand_AF::Language:
			return LOCTEXT("HelpLanguage", "The language of every text in the game.");
		case EMenuCommand_AF::HudScale:
			return LOCTEXT("HelpHudScale", "The size of the interface and its text. Auto picks it by the height of the screen.");
		case EMenuCommand_AF::DamageNumbers:
			return LOCTEXT("HelpDamageNumbers", "Numbers over enemies that show how much damage your blows deal.");
		case EMenuCommand_AF::SeeThrough:
			return LOCTEXT("HelpSeeThrough", "What stands between the camera and the hero thins into a pattern of dots, so the hero stays in sight.");
		case EMenuCommand_AF::HitStop:
			return LOCTEXT("HelpHitStop", "A blow that lands freezes for a moment and feels heavier. Off: the motion never stops.");
		case EMenuCommand_AF::CameraShake:
			return LOCTEXT("HelpCameraShake", "How strongly the camera shakes from hits and heavy blows.");
		default:
			return FText::GetEmpty();
		}
	}

	bool IsSlider(EMenuCommand_AF Setting)
	{
		return FindSlider(Setting) != nullptr;
	}

	float GetFraction(EMenuCommand_AF Setting)
	{
		const FSlider* Slider = FindSlider(Setting);
		const IConsoleVariable* Value = Slider ? FindValue(Slider->Name) : nullptr;
		if (!Slider)
		{
			return 0.0f;
		}
		return FMath::Clamp(((Value ? Value->GetFloat() : Slider->Default) - Slider->Min) / (Slider->Max - Slider->Min), 0.0f, 1.0f);
	}

	void SetFraction(EMenuCommand_AF Setting, float Fraction, const APlayerController* Owner)
	{
		const FSlider* Slider = FindSlider(Setting);
		IConsoleVariable* Value = Slider ? FindValue(Slider->Name) : nullptr;
		if (!Value)
		{
			return;
		}
		// The mouse moves the value by one shown unit (owner, 2026-11-09: 0, 1, 2, 3... %), so the number is always a whole one.
		const float Raw = FMath::Lerp(Slider->Min, Slider->Max, FMath::Clamp(Fraction, 0.0f, 1.0f));
		const float Unit = 1.0f / Slider->Shown;
		const float Snapped = FMath::Clamp(FMath::GridSnap(Raw - Slider->Min, Unit) + Slider->Min, Slider->Min, Slider->Max);
		if (!FMath::IsNearlyEqual(Value->GetFloat(), Snapped))
		{
			Value->Set(Snapped, ECVF_SetByConsole);
			SaveConsoleSettings(Owner);
		}
	}

	bool Change(EMenuCommand_AF Setting, int32 Step, const APlayerController* Owner)
	{
		UGameUserSettings* Screen = GEngine ? GEngine->GetGameUserSettings() : nullptr;
		bool bConsoleValue = false;
		if (const FSlider* Slider = FindSlider(Setting))
		{
			if (IConsoleVariable* Value = FindValue(Slider->Name))
			{
				Value->Set(StepSlider(*Slider, Value->GetFloat(), Step), ECVF_SetByConsole);
				SaveConsoleSettings(Owner);
				return true;
			}
			return false;
		}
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
		case EMenuCommand_AF::GraphicsQuality:
			if (!Screen)
			{
				return false;
			}
			// Low, Medium, High, Epic: the engine's scalability groups all at once, except the resolution of the picture.
			Screen->SetOverallScalabilityLevel(FMath::Clamp((GetQualityLevel(Screen) < 0 ? GetLowestLevel(Screen) : GetQualityLevel(Screen)) + Step, 0, 3));
			Screen->SetResolutionScaleValueEx(100.0f);
			ApplyScreen(Screen);
			break;
		case EMenuCommand_AF::ShadowQuality:
			if (!Screen)
			{
				return false;
			}
			Screen->SetShadowQuality(FMath::Clamp(Screen->GetShadowQuality() + Step, 0, 3));
			ApplyScreen(Screen);
			break;
		case EMenuCommand_AF::EffectsQuality:
			if (!Screen)
			{
				return false;
			}
			Screen->SetVisualEffectQuality(FMath::Clamp(Screen->GetVisualEffectQuality() + Step, 0, 3));
			ApplyScreen(Screen);
			break;
		case EMenuCommand_AF::ViewDistance:
			if (!Screen)
			{
				return false;
			}
			Screen->SetViewDistanceQuality(FMath::Clamp(Screen->GetViewDistanceQuality() + Step, 0, 3));
			ApplyScreen(Screen);
			break;
		case EMenuCommand_AF::Mist:
			bConsoleValue = Toggle(TEXT("Afterform.Mist"), 1);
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
			bConsoleValue = Toggle(TEXT("Afterform.DamageNumbers"), 1);
			break;
		case EMenuCommand_AF::Outline:
			bConsoleValue = Toggle(TEXT("Afterform.Outline"), 1);
			break;
		case EMenuCommand_AF::SeeThrough:
			bConsoleValue = Toggle(TEXT("Afterform.Camera.Dither"), 1);
			break;
		case EMenuCommand_AF::HitStop:
			bConsoleValue = Toggle(TEXT("Afterform.HitStop"), 1);
			break;
		case EMenuCommand_AF::Prompts:
			if (IConsoleVariable* Value = FindValue(TEXT("Afterform.Prompts")))
			{
				Value->Set(((Value->GetInt() + Step) % 3 + 3) % 3, ECVF_SetByConsole);
				bConsoleValue = true;
			}
			break;
		case EMenuCommand_AF::PadInvertY:
			bConsoleValue = Toggle(TEXT("Afterform.Pad.InvertY"), 0);
			break;
		default:
			return false;
		}
		if (bConsoleValue)
		{
			SaveConsoleSettings(Owner);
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
		if (const FSlider* Slider = FindSlider(Setting))
		{
			const IConsoleVariable* Value = FindValue(Slider->Name);
			const int32 Number = FMath::RoundToInt((Value ? Value->GetFloat() : Slider->Default) * Slider->Shown);
			return Slider->Shown == 100.0f ? FText::Format(LOCTEXT("PercentValue", "{0}%"), MenuText_AF::Num(Number)) : MenuText_AF::Num(Number);
		}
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
		case EMenuCommand_AF::GraphicsQuality:
		{
			return LevelName(Screen ? GetQualityLevel(Screen) : 3);
		}
		case EMenuCommand_AF::ShadowQuality:
			return LevelName(Screen ? FMath::Clamp(Screen->GetShadowQuality(), 0, 3) : 3);
		case EMenuCommand_AF::EffectsQuality:
			return LevelName(Screen ? FMath::Clamp(Screen->GetVisualEffectQuality(), 0, 3) : 3);
		case EMenuCommand_AF::ViewDistance:
			return LevelName(Screen ? FMath::Clamp(Screen->GetViewDistanceQuality(), 0, 3) : 3);
		case EMenuCommand_AF::Mist:
			return MenuText_AF::OnOff(IsOn(TEXT("Afterform.Mist"), true));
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
			return MenuText_AF::OnOff(IsOn(TEXT("Afterform.DamageNumbers"), true));
		case EMenuCommand_AF::Outline:
			return MenuText_AF::OnOff(IsOn(TEXT("Afterform.Outline"), true));
		case EMenuCommand_AF::SeeThrough:
			return MenuText_AF::OnOff(IsOn(TEXT("Afterform.Camera.Dither"), true));
		case EMenuCommand_AF::HitStop:
			return MenuText_AF::OnOff(IsOn(TEXT("Afterform.HitStop"), true));
		case EMenuCommand_AF::Prompts:
		{
			const IConsoleVariable* Value = FindValue(TEXT("Afterform.Prompts"));
			const int32 Mode = Value ? Value->GetInt() : 0;
			return Mode == 1 ? LOCTEXT("PromptsKeyboard", "Keyboard and mouse") : Mode == 2 ? LOCTEXT("PromptsXbox", "Xbox gamepad") : LOCTEXT("PromptsAuto", "Device used last");
		}
		case EMenuCommand_AF::PadInvertY:
			return MenuText_AF::OnOff(IsOn(TEXT("Afterform.Pad.InvertY"), false));
		default:
			return FText::GetEmpty();
		}
	}
}

#undef LOCTEXT_NAMESPACE
