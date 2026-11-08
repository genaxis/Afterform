#pragma once

#include "CoreMinimal.h"

class APlayerController;

/** Pages of the game's menu (GDD 20.3, task PRG-11). */
enum class EMenuPage_AF : uint8
{
	/** Closed: the game is played. */
	None,

	/** The main menu at the start of the game: over the Interworld, before a save is chosen. */
	Title,

	/** The menu of a running game (Esc). */
	Pause,

	/** The list of saves: load or remove one. */
	Saves,

	/** Playing together: host or join. */
	Coop,

	/** Typing the host's address. */
	Join,

	/** Games found on the local network. */
	Browse,

	/** Settings of this machine. */
	Settings,

	/** Asks before a save is removed for good. */
	ConfirmDelete,

	/** Asks before a running game goes back to the main menu. */
	ConfirmLeave,

	/** The keys of the game, in the menu's own look, a tab per group (movement, combat...). */
	Controls
};

/** What a menu line does. */
enum class EMenuCommand_AF : uint8
{
	/** Nothing: a line that only tells something. */
	None,

	/** Plays the save played last. */
	Continue,

	/** Starts a new save. */
	NewGame,

	/** Opens the list of saves. */
	OpenSaves,

	/** Plays the save of the line. */
	LoadSave,

	/** Asks to remove the save of the line. */
	DeleteSave,

	/** Opens the co-op page. */
	OpenCoop,

	/** Hosts a game others can join. */
	Host,

	/** Opens the address page. */
	OpenJoin,

	/** Opens the list of games nearby and starts a search. */
	OpenBrowse,

	/** Looks for games nearby again. */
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

	/** Setting: dead zone of the gamepad sticks. */
	PadDeadZone,

	/** Setting: camera speed of the right stick. */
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
	Back
};

/** One line of a menu page. */
struct FMenuItem_AF
{
	/** The words of the line. */
	FText Label;

	/** The value of a setting, drawn on the right between arrows; empty for a plain line. */
	FText Value;

	/** A second, smaller line under the label (a save's details). */
	FText Detail;

	/** What choosing the line does. */
	EMenuCommand_AF Command = EMenuCommand_AF::None;

	/** The save slot of a save line. */
	int32 Slot = 0;

	/** False draws the line dim and ignores it. */
	bool bEnabled = true;

	/** True when Left / Right change it (a setting). */
	bool bAdjustable = false;

	/** True when Value is a key (drawn as the player's key names). */
	bool bKeyValue = false;
};

/**
 * The menu of one player: which page is open, the lines on it, the line picked, and what each line does.
 * The player controller feeds it keys and clicks; the HUD draws it and tells it where each line is on screen.
 * Every text here is localized (namespace AfterformMenu): add the Russian line to Tools/Localization/GameText_ru.json.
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

	/** First line shown in a long list (the saves): the pick always stays in view. */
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

	/** The tab of the Controls page (a group of keys). */
	int32 GetControlsTab() const { return ControlsTab; }

	/** Number of tabs of the Controls page. */
	int32 GetControlsTabCount() const { return ControlsTabNames.Num(); }

	/** Name of a tab of the Controls page. */
	FString GetControlsTabName(int32 Tab) const { return ControlsTabNames.IsValidIndex(Tab) ? ControlsTabNames[Tab] : FString(); }

	/** Turns the Controls page to another tab (wraps around). */
	void TurnControlsTab(int32 Step, const APlayerController* Owner);

	/** True on pages with many small lines (Controls): smaller text, the label left and the value right. */
	bool IsCompact() const { return Page == EMenuPage_AF::Controls; }

	/** The save a confirmation is about. */
	int32 GetPendingSlot() const { return PendingSlot; }

	/** Remembers the save a confirmation is about. */
	void SetPendingSlot(int32 Slot) { PendingSlot = Slot; }

	/** The page Back returns to from the open one. */
	EMenuPage_AF GetParentPage() const;

	/** True when the menu was opened over a running game (Esc), not at the start. */
	bool IsInGame() const { return bInGame; }

	/** Marks whether the pages lead back to the pause menu or to the main menu. */
	void SetInGame(bool bValue) { bInGame = bValue; }

	/** Screen boxes of the lines as the HUD drew them last (for the mouse). */
	TArray<FBox2D> ItemBoxes;

	/** Rebuilds the lines of the open page (after a setting changed). */
	void Refresh(const APlayerController* Owner);

private:
	/** Fills Items for the open page. */
	void Build(const APlayerController* Owner);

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

	/** Save slot a confirmation is about. */
	int32 PendingSlot = 0;

	/** Tab shown on the Controls page. */
	int32 ControlsTab = 0;

	/** Names of the Controls tabs, filled when the page is built. */
	TArray<FString> ControlsTabNames;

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
}
