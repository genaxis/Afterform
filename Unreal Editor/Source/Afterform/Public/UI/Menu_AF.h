#pragma once

#include "CoreMinimal.h"

class APlayerController;

/** Pages of the game's menu (GDD 20.3, task PRG-11). */
enum class EMenuPage_AF : uint8
{
	/** Closed: the game is played. */
	None,

	/** The main menu at the start of the game: over the Interworld, before a profile is chosen. */
	Title,

	/** The menu of a running game (Esc). */
	Pause,

	/** The list of profiles (owner, 2026-11-09: profiles named by a nickname instead of numbered saves). */
	Saves,

	/** Playing together: host or join. */
	Coop,

	/** Typing the host's address. */
	Join,

	/** Games found on the local network and in the store's lobbies. */
	Browse,

	/** Settings of this machine, in five tabs (Graphics, Controls, Interface, Gameplay, Accessibility). The Controls tab opens the key reference. */
	Settings,

	/** Asks before a profile is removed for good. */
	ConfirmDelete,

	/** Asks before a running game goes back to the main menu. */
	ConfirmLeave,

	/** The keys of the game, in the menu's own look, a tab per group (movement, combat...). */
	Controls,

	/** Typing the nickname of a new profile, or a new nickname for the open one. */
	NewProfile,

	/** One profile: play it, its statistics, achievements, rename, remove. */
	Profile,

	/** The achievements of a profile. */
	Achievements,

	/** The store's leaderboards (only with the store's online service). */
	Leaderboard
};

/** What a menu line does. */
enum class EMenuCommand_AF : uint8
{
	/** Nothing: a line that only tells something. */
	None,

	/** Plays the profile played last. */
	Continue,

	/** Opens the page that names a new profile. */
	NewGame,

	/** Opens the list of profiles. */
	OpenSaves,

	/** Plays the profile of the line. */
	LoadSave,

	/** Asks to remove the profile of the line. */
	DeleteSave,

	/** Opens the co-op page. */
	OpenCoop,

	/** Hosts a game others can join. */
	Host,

	/** Opens the address page. */
	OpenJoin,

	/** Opens the list of games and starts a search. */
	OpenBrowse,

	/** Looks for games again. */
	SearchAgain,

	/** Joins the found game of the line (its place in the list is the line's Slot). */
	JoinFound,

	/** Puts the address from the clipboard into the address line. */
	PasteAddress,

	/** Joins the host at the typed address. */
	Join,

	/** Joins the last game this machine joined again (GDD 22.13: back into the attempt after a severed thread). */
	Rejoin,

	/** Opens the settings. */
	OpenSettings,

	/** Setting: language of the texts. */
	Language,

	/** Setting: full screen, borderless or a window. */
	WindowMode,

	/** Setting: screen resolution. */
	Resolution,

	/** Setting: vertical sync. */
	VSync,

	/** Setting: size of the interface. */
	HudScale,

	/** Setting: strength of the camera shake. */
	CameraShake,

	/** Setting: damage numbers over enemies. */
	DamageNumbers,

	/** Setting: which buttons the interface shows (the device used last, keyboard and mouse, Xbox gamepad). */
	Prompts,

	/** Setting (slider 0-100%): dead zone of the gamepad sticks. */
	PadDeadZone,

	/** Setting (slider 0-200%): camera speed of the right stick. */
	PadLookSpeed,

	/** Setting: inverted up and down of the right stick. */
	PadInvertY,

	/** Opens the controls reference. */
	OpenControls,

	/** Closes the pause menu. */
	Resume,

	/** Asks to leave a running game for the main menu. */
	LeaveToTitle,

	/** Closes the game. */
	Quit,

	/** Confirms the question of the page. */
	Yes,

	/** Goes one page back. */
	Back,

	/** Setting (slider): field of view of the camera. */
	FieldOfView,

	/** Setting: the outline of objects. */
	Outline,

	/** Setting: walls between the camera and the hero are dithered away. */
	SeeThrough,

	/** Setting: the short freeze of a blow (hit stop). */
	HitStop,

	/** Setting: the overall quality of the picture. */
	GraphicsQuality,

	/** The typed nickname: Enter creates the profile (or renames the open one). */
	CreateProfile,

	/** Opens the page of the profile of the line. */
	OpenProfile,

	/** Opens the page that renames the profile of the page. */
	Rename,

	/** Opens the achievements of the profile of the page. */
	OpenAchievements,

	/** Opens the store's leaderboards. */
	OpenLeaderboard,

	/** Opens the store's overlay to invite friends into this game. */
	InviteFriends,

	/** Hosts a game of this network only (no Steam lobby). */
	HostLocal,

	/** Makes the profile of the page the one Continue plays (owner, 2026-11-09: choose, create and remove on the Profiles page). */
	ChooseProfile,

	/** Setting: the quality of shadows alone (the heaviest part of the picture). */
	ShadowQuality,

	/** Setting: the quality of effects alone. */
	EffectsQuality,

	/** Setting: how far the world is drawn. */
	ViewDistance,

	/** Setting: the layers of mist under the maps. */
	Mist
};

/** One line of a menu page. */
struct FMenuItem_AF
{
	/** The words of the line. */
	FText Label;

	/** The value of a setting, drawn on the right between arrows; empty for a plain line. */
	FText Value;

	/** A second, smaller line under the label (a profile's details). */
	FText Detail;

	/** What choosing the line does. */
	EMenuCommand_AF Command = EMenuCommand_AF::None;

	/** The profile slot of a profile line. */
	int32 Slot = 0;

	/** False draws the line dim and ignores it. */
	bool bEnabled = true;

	/** True when Left / Right change it (a setting). */
	bool bAdjustable = false;

	/** True when Value is a key (drawn as the player's key names). */
	bool bKeyValue = false;

	/**
	 * True when the setting is a slider. Since 2026-11-12 (owner) the slider is the line itself: one bar across the line with
	 * the name and the value on it, filled to SliderFraction; the mouse drags it while the button is held.
	 */
	bool bSlider = false;

	/** What the setting does, in plain words: shown in a window while Left Alt (LT on a gamepad) is held over the line. */
	FText Help;

	/** How full the slider is, 0..1. */
	float SliderFraction = 0.0f;

	/** Two-letter code of a language whose flag is drawn before the value ("en", "ru"); empty = none. */
	FString Flag;

	/** True for the line the keyboard types into (the nickname). */
	bool bTextEntry = false;
};

/**
 * The menu of one player: which page is open, the lines on it, the line picked, and what each line does.
 * The player controller feeds it keys and clicks; the HUD draws it and tells it where each line is on screen.
 * Every text here is localized (namespace AfterformMenu): add the Russian line to Utilities/Localization/GameText_ru.json.
 */
class AFTERFORM_API FMenu_AF
{
public:
	/** Opens a page (None closes the menu) and rebuilds its lines. */
	void Open(EMenuPage_AF NewPage, const APlayerController* Owner);

	/** The page open now. */
	EMenuPage_AF GetPage() const { return Page; }

	/** True while any page is open. */
	bool IsOpen() const { return Page != EMenuPage_AF::None; }

	/** The title of the page open now. */
	FText GetTitle() const;

	/** A short line of key hints under the page. */
	FText GetHint(bool bGamepad = false) const;

	/** The lines of the page open now. */
	const TArray<FMenuItem_AF>& GetItems() const { return Items; }

	/** Index of the picked line. */
	int32 GetSelected() const { return Selected; }

	/** Picks a line; disabled lines are skipped in the direction of the move. */
	void Select(int32 Index, int32 Direction = 1);

	/** Moves the pick up (-1) or down (+1). */
	void Move(int32 Direction);

	/**
	 * The mouse wheel (owner, 2026-11-09: the wheel fought the line under the mouse): it scrolls a long list by Lines and never
	 * changes a setting; the pick follows only when it would leave the window. A page that fits shows no scroll.
	 */
	void Scroll(int32 Lines);

	/** First line shown in a long list: the pick always stays in view. */
	int32 GetFirstVisible() const { return FirstVisible; }

	/** Lines a long page shows at once. */
	static constexpr int32 VisibleLines = 8;

	/** The address typed on the Join page. */
	const FString& GetAddress() const { return Address; }

	/** Adds a character to the address (digits, dots, a colon before the port). */
	void TypeAddress(TCHAR Character);

	/** Removes the last character of the address. */
	void EraseAddress();

	/** Replaces the address (a paste from the clipboard: only digits, dots and a colon are kept). */
	void SetAddress(const FString& Text);

	/** True while the open page types a nickname (letter keys write, they do not move the pick). */
	bool IsTypingName() const { return Page == EMenuPage_AF::NewProfile; }

	/** The nickname typed so far. */
	const FString& GetTypedName() const { return TypedName; }

	/** Adds a typed character to the nickname (letters of any alphabet the font has, digits, a space, - _ .). */
	void TypeName(TCHAR Character);

	/** Removes the last character of the nickname. */
	void EraseName();

	/** Starts typing a nickname: for a new profile (bRename false) or for the open one. */
	void StartName(const FString& Initial, bool bRename);

	/** True when the nickname page renames the open profile instead of making a new one. */
	bool IsRenaming() const { return bRenaming; }

	/** True on pages with tabs (Controls, Settings). */
	bool HasTabs() const { return Page == EMenuPage_AF::Controls || Page == EMenuPage_AF::Settings; }

	/** The tab shown on the open page. */
	int32 GetTab() const { return Page == EMenuPage_AF::Settings ? SettingsTab : ControlsTab; }

	/** Number of tabs of the open page. */
	int32 GetTabCount() const;

	/** Name of a tab of the open page. */
	FString GetTabName(int32 Tab) const;

	/** Turns the open page to another tab (wraps around). */
	void TurnTab(int32 Step, const APlayerController* Owner);

	/** Shows one tab of the open page. */
	void SetTab(int32 Tab, const APlayerController* Owner);

	/** Screen boxes of the tabs as the HUD drew them last (for the mouse). */
	TArray<FBox2D> TabBoxes;

	/** The profile a confirmation or the profile page is about. */
	int32 GetPendingSlot() const { return PendingSlot; }

	/** Remembers the profile a confirmation or the profile page is about. */
	void SetPendingSlot(int32 Slot) { PendingSlot = Slot; }

	/** The page Back returns to from the open one. */
	EMenuPage_AF GetParentPage() const;

	/** Number of settings tabs. */
	static int32 GetSettingsTabCount();

	/** Name of a settings tab, whatever page is open (the HUD sizes the menu's text so these always fit one row). */
	static FString GetSettingsTabName(int32 Tab);

	/**
	 * The most lines one tab of the open page shows (Settings, Controls), counting at most VisibleLines: the window keeps that
	 * height for every tab, so it never jumps when the tab changes (owner, 2026-11-09). 0 on pages without tabs.
	 */
	int32 GetMostTabLines() const;

	/** True when the menu was opened over a running game (Esc), not at the start. */
	bool IsInGame() const { return bInGame; }

	/** Marks whether the pages lead back to the pause menu or to the main menu. */
	void SetInGame(bool bValue) { bInGame = bValue; }

	/** Screen boxes of the lines as the HUD drew them last (for the mouse). */
	TArray<FBox2D> ItemBoxes;

	/** Screen boxes of the slider bars as the HUD drew them last (empty boxes for other lines). */
	TArray<FBox2D> SliderBoxes;

	/**
	 * Screen boxes of the left and right arrows of the settings as the HUD drew them last (empty boxes for other lines): a setting
	 * changes only through its arrows (owner, 2026-11-09), a click on the rest of its line only picks it.
	 */
	TArray<FBox2D> LeftArrowBoxes;

	/** See LeftArrowBoxes. */
	TArray<FBox2D> RightArrowBoxes;

	/**
	 * The scroll bar of a long list as the HUD drew it last (owner, 2026-11-16: the scroll is seen): the arrow up, the arrow
	 * down and the track between them. Empty boxes while the page fits its window.
	 */
	FBox2D ScrollUpBox = FBox2D(ForceInit);

	/** See ScrollUpBox. */
	FBox2D ScrollDownBox = FBox2D(ForceInit);

	/** See ScrollUpBox. */
	FBox2D ScrollTrackBox = FBox2D(ForceInit);

	/** Rebuilds the lines of the open page (after a setting changed). */
	void Refresh(const APlayerController* Owner);

private:
	/** Fills Items for the open page. */
	void Build(const APlayerController* Owner);

	/** The lines of the open settings tab. */
	void BuildSettings();

	/** The lines of the profile page. */
	void BuildProfile(const APlayerController* Owner);

	/** Page open now. */
	EMenuPage_AF Page = EMenuPage_AF::None;

	/** Its lines. */
	TArray<FMenuItem_AF> Items;

	/** The picked line. */
	int32 Selected = 0;

	/** First line shown of a long list. */
	int32 FirstVisible = 0;

	/** Address typed on the Join page. */
	FString Address = TEXT("127.0.0.1");

	/** Nickname typed on the NewProfile page. */
	FString TypedName;

	/** True when the NewProfile page renames the open profile. */
	bool bRenaming = false;

	/** Profile slot a confirmation or the profile page is about. */
	int32 PendingSlot = 0;

	/** The name of that profile, for the title of its page. */
	FString PendingName;

	/** Tab shown on the Controls page. */
	int32 ControlsTab = 0;

	/** Tab shown on the Settings page. */
	int32 SettingsTab = 0;

	/** Names of the Controls tabs, filled when the page is built. */
	TArray<FString> ControlsTabNames;

	/** Number of lines of each Controls tab (with Back), filled when the page is built. */
	TArray<int32> ControlsTabLines;

	/** True when the menu belongs to a running game. */
	bool bInGame = false;
};

/** Settings the menu changes: each reads the value now and steps it. */
namespace MenuSettings_AF
{
	/** Steps a setting by Step (-1 or +1) and saves it; true when something changed. */
	AFTERFORM_API bool Change(EMenuCommand_AF Setting, int32 Step, const APlayerController* Owner);

	/** The value of a setting as the menu shows it. */
	AFTERFORM_API FText Describe(EMenuCommand_AF Setting);

	/** Start of the game: the picture is drawn at its full resolution whatever the quality level (owner, 2026-11-12: "soapy picture"). */
	AFTERFORM_API void KeepPictureSharp();

	/**
	 * First start on a computer: the quality level is chosen by a short measurement of its processor and graphics card, so a
	 * weak computer does not begin at Epic (owner's co-op test of 2026-11-14: very few frames there until the level was
	 * lowered by hand). Runs once; the player's own choice in the settings stays afterwards.
	 */
	AFTERFORM_API void FitQualityOnce();

	/** What a setting does, in plain words (owner, 2026-11-12: every setting explains itself under Left Alt). */
	AFTERFORM_API FText GetHelp(EMenuCommand_AF Setting);

	/** True for the settings drawn as sliders. */
	AFTERFORM_API bool IsSlider(EMenuCommand_AF Setting);

	/** How full a slider is, 0..1. */
	AFTERFORM_API float GetFraction(EMenuCommand_AF Setting);

	/** Sets a slider from 0..1 (the mouse on its bar, in steps of 1 shown unit: 1%, 1 degree) and saves it. */
	AFTERFORM_API void SetFraction(EMenuCommand_AF Setting, float Fraction, const APlayerController* Owner);
}
