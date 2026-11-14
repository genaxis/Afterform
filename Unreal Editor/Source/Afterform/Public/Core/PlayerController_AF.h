#pragma once

#include "CoreMinimal.h"
#include "Core/Artifacts_AF.h"
#include "GameFramework/PlayerController.h"
#include "UI/Menu_AF.h"
#include "PlayerController_AF.generated.h"

class UAbilitySystemComponent_AF;

/**
 * Afterform player controller.
 * Feeds collected ability input into the ability system once per frame,
 * and receives on-screen messages sent by the server (Return Protocol, Soul Form, attempt over).
 */
UCLASS()
class AFTERFORM_API APlayerController_AF : public APlayerController
{
	GENERATED_BODY()

public:
	/** Shows a message in the middle of the screen for Duration seconds on this player's HUD. */
	UFUNCTION(Client, Reliable, BlueprintCallable, Category = "Afterform|UI")
	void ClientShowMessage(const FText& Message, float Duration);

	/** Tells the server which Return Tree nodes the player at this machine has: they live in this machine's profile. */
	void ShareReturnTree();

	/** Server: the Return Tree nodes of this player's profile. */
	UFUNCTION(Server, Reliable)
	void ServerSetTreeNodes(const TArray<FString>& Nodes);

	/** The host confirmed what an attempt left this guest: it goes to the profile on the guest's own machine (GDD 23.3). */
	UFUNCTION(Client, Reliable)
	void ClientBankAttempt(const FWallet_AF& Kept, const FString& RunId, int32 Depth, uint8 Outcome);

	/** The host: a Guardian fell in this attempt; this machine's profile remembers it (GDD 26.4: three open the Heart of the Rift). */
	UFUNCTION(Client, Reliable)
	void ClientNoteGuardian(FName Code);

	/** The host: the Heart of the Rift is closed; this machine's profile remembers it. */
	UFUNCTION(Client, Reliable)
	void ClientNoteFinale();

	/** The host: something this player did counts in the profile on this machine (EStat_AF as a byte); a new achievement is announced. */
	UFUNCTION(Client, Reliable)
	void ClientNoteStat(uint8 Stat, int32 Amount);

	/** The player's name of this machine's profile reaches the server (the other players see it). */
	void ShareNickname();

	/**
	 * The host moves the team to another map: the view sinks into the dark of the void over Seconds and stays so through
	 * the load; the next map clears it (owner, 2026-11-09: the fall into the Abyss and every portal are one motion, never a cut).
	 */
	UFUNCTION(Client, Reliable)
	void ClientCoverWithMist(float Seconds);

	/** Color of the veil between maps: the dark of the void (2026-11-09: a soft fade into darkness, never a white flash). */
	static FLinearColor GetMistColor() { return FLinearColor(0.008f, 0.009f, 0.014f); }

	/** Server: a leaving player's hero is written down as it is before it goes (GDD 22.13: a rejoin brings it back so, never fresher). */
	virtual void PawnLeavingGame() override;

	/** Guest: the host leads everyone to another map; the session subsystem learns where, so a refused connection is tried again. */
	virtual void PreClientTravel(const FString& PendingURL, ETravelType TravelType, bool bIsSeamlessTravel) override;

	/** A typed character (UGameViewport_AF): the nickname page writes it; true when it was used. */
	bool HandleMenuChar(TCHAR Typed);

	virtual void PlayerTick(float DeltaTime) override;

	/** Shows a message on this machine only (no network): the same place as ClientShowMessage. */
	void ShowLocalMessage(const FText& Message, float Duration);

	/** True when the player at this machine marked a portal only for themselves (nobody else sees it). */
	bool HasPersonalMark(const AActor* Portal) const { return Portal && PersonalMarks.Contains(Portal); }

	/** Puts or takes away a mark only this player sees. */
	void SetPersonalMark(AActor* Portal, bool bMarked);

	/** The portals this player marked for themselves (dead ones are skipped by the HUD). */
	const TSet<TWeakObjectPtr<AActor>>& GetPersonalMarks() const { return PersonalMarks; }

	/** Text of the current center-screen message. */
	const FText& GetCenterMessage() const { return CenterMessage; }

	/** World time (seconds) until which the center message stays visible. */
	float GetCenterMessageEndTime() const { return CenterMessageEndTime; }

	/**
	 * Tells this player that one of their hits dealt damage: a hit marker at the crosshair and a floating damage number at
	 * Location (GDD 21.22). bBrokeGuard = the hit broke the target's posture. Quick hits on the same Target add up into
	 * one number (GDD 21.22: grouped into short accumulated values) instead of piling up on top of each other.
	 */
	UFUNCTION(Client, Unreliable)
	void ClientNotifyHit(bool bWeakPoint, float Damage, FVector_NetQuantize Location, bool bBrokeGuard, AActor* Target);

	/** One floating damage number: where, how much, what kind, and when it appeared. */
	struct FDamageNumber_AF
	{
		/** Where the last hit of this number landed. */
		FVector Location = FVector::ZeroVector;

		/** Damage added up so far. */
		float Damage = 0.0f;

		/** Some hit of it struck a weak point / broke the guard. */
		bool bWeakPoint = false;
		bool bBrokeGuard = false;

		/** World time of the last hit added (the number lives DamageNumberLifetime after it). */
		float Time = 0.0f;

		/** World time of the first hit (the number rises from then on). */
		float StartTime = 0.0f;

		/** How many hits it holds. */
		int32 Hits = 1;

		/** Who was hit (numbers of one target add up). */
		TWeakObjectPtr<AActor> Target;

		/** Small screen shift so numbers of different targets do not cover each other. */
		float Side = 0.0f;
	};

	/** Hits on the same target closer together than this (seconds) add up into one number. */
	static constexpr float DamageNumberMergeTime = 0.6f;

	/** Damage numbers of this player's recent hits (the HUD draws and forgets them). */
	const TArray<FDamageNumber_AF>& GetDamageNumbers() const { return DamageNumbers; }

	/** Seconds a damage number stays on screen. */
	static constexpr float DamageNumberLifetime = 0.9f;

	/** World time (seconds) of the last confirmed hit, or a negative value if there was none. */
	float GetLastHitTime() const { return LastHitTime; }

	/** True if the last confirmed hit struck a weak point. */
	bool WasLastHitWeakPoint() const { return bLastHitWeakPoint; }

	/**
	 * Menu keys before the game sees them: Esc opens the pause menu and goes back in menus, F2 opens the controls reference
	 * (while a menu or the reference is open its keys work there and nothing reaches the hero); Left Alt shows the cursor;
	 * F1 and the digits drive the debug panel (development builds).
	 */
	virtual bool InputKey(const FInputKeyEventArgs& Params) override;

	/** True while the controls reference (GDD 21.15 / 21.16) is open on this player's screen. */
	bool IsControlsOpen() const { return bControlsOpen; }

	/** Opens or closes the controls reference; in single player the game pauses while it is open. */
	void SetControlsOpen(bool bOpen);

	/** Page of the controls reference shown now (0-based). */
	int32 GetControlsPage() const { return ControlsPage; }

	/** Shows a page (wraps around at both ends). */
	void SetControlsPage(int32 Page);

	/**
	 * Shows or hides the mouse cursor over the game (Left Alt): the hero keeps moving and fighting, only the mouse stops
	 * turning the camera, so the cursor can point at HUD icons to read what they are.
	 */
	void SetFreeCursor(bool bShow);

	/** True while the cursor is out (Left Alt held, or tapped to keep it out). */
	bool IsFreeCursor() const { return bFreeCursor; }

	/**
	 * Every frame of an open menu (the HUD calls it, so it works in a paused game too): the slider under a held mouse button
	 * follows the mouse. The press itself is eaten by the menu, so the button is read from the system, not from the game's keys.
	 */
	void UpdateSliderDrag();

	/** The line of the slider the mouse drags now, or INDEX_NONE. */
	int32 GetDraggedSlider() const { return DraggedSlider; }

	/** True while the player asks what a setting does: Left Alt held, or LT on a gamepad. */
	bool IsDescribeHeld() const;

#if WITH_DEV_AUTOMATION_TESTS
	/** A test presses the mouse on a slider's bar at FromX and drags it to ToX (screen pixels); false if the drag died on the way. */
	bool TestDragSlider(int32 Line, const FBox2D& Bar, float FromX, float ToX);
#endif

	/** True when this player touched a gamepad last (the interface then shows its buttons, unless the setting says otherwise). */
	bool IsUsingGamepad() const { return bUsingGamepad; }

	/** A Left Alt press shorter than this (seconds) keeps the cursor out until the next press; a longer one only while held. */
	static constexpr float FreeCursorTapTime = 0.25f;

	/** The menu of this player (main menu, pause, saves, settings); the HUD draws it. */
	FMenu_AF& GetMenu() { return Menu; }
	const FMenu_AF& GetMenu() const { return Menu; }

	/** Opens a menu page (None closes it); in single player the game pauses while a menu is open. */
	void OpenMenu(EMenuPage_AF Page);

	/** Runs a menu line as if it were chosen; Step is -1 / +1 for a setting changed with its arrows (0 only picks a setting). */
	void RunMenuLine(int32 Index, int32 Step = 0);

	/** How far the camera may look down and up (degrees): it never dives under the floor or straight down on the hero. */
	static constexpr float CameraPitchMin = -70.0f;
	static constexpr float CameraPitchMax = 40.0f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void PostProcessInput(const float DeltaTime, const bool bGamePaused) override;

	/** Returns the ability system of the controlled hero (stored on the player state). */
	UAbilitySystemComponent_AF* GetELAbilitySystem() const;

private:
	/** Current center-screen message. */
	FText CenterMessage;

	/** World time until which CenterMessage is shown. */
	float CenterMessageEndTime = 0.0f;

	/** World time of the last confirmed hit. */
	float LastHitTime = -100.0f;

	/** True if the last confirmed hit struck a weak point. */
	bool bLastHitWeakPoint = false;

	/** Recent damage numbers. */
	TArray<FDamageNumber_AF> DamageNumbers;

	/** Controls reference: open or not, the page shown, and whether opening it paused the game. */
	bool bControlsOpen = false;
	int32 ControlsPage = 0;
	bool bPausedByControls = false;

	/** Keys of the open controls reference: pages, closing; true if the key was used by it. */
	bool HandleControlsKey(const FKey& Key);

	/** The cursor is out over the game (Left Alt). */
	bool bFreeCursor = false;

	/** The device this player touched last: a gamepad (true) or the keyboard and mouse (false). */
	bool bUsingGamepad = false;

	/** The games nearby changed (a search ended): the open list shows them. */
	void OnSessionsChanged();

	/** Handle of the session subsystem's change event. */
	FDelegateHandle SessionsHandle;

	/** Notes which device a key event came from (a firm stick tilt or a button; a real mouse move or a key). */
	void NoteInputDevice(const FInputKeyEventArgs& Params);

	/** The cursor was tapped out and stays until the next Left Alt press. */
	bool bFreeCursorPinned = false;

	/** Real time Left Alt went down (negative = not held). */
	double FreeCursorPressTime = -1.0;

	/** The menu of this player. */
	FMenu_AF Menu;

	/** True when opening the menu paused the game. */
	bool bPausedByMenu = false;

	/** True when the main menu should greet the player on this map: the first hub of a launch, not a test, not the smoke run. */
	bool ShouldShowTitle() const;

	/** Keys of the open menu; true if the key was used by it. */
	bool HandleMenuKey(const FKey& Key);

	/** The line of the slider the mouse drags (INDEX_NONE = none), and its bar on the screen as it was at the press. */
	int32 DraggedSlider = INDEX_NONE;
	FBox2D DraggedBar = FBox2D(ForceInit);

	/** Puts the dragged slider where the mouse is. */
	void DragSlider();

	/** Puts the dragged slider where a mouse at MouseX (screen pixels) points. */
	void DragSliderTo(float MouseX);

	/** True while LT is held in a menu: the gamepad's "what does this setting do" (Left Alt on a keyboard). */
	bool bPadDescribe = false;

	/** Plays a save: opens it and starts the Interworld (or just closes the menu when that save is already in play). */
	void StartGame(int32 Slot);

	/** Leaves a running game for the main menu: the attempt waits at its last checkpoint. */
	void LeaveToTitle();

	/** The map of the Interworld, where every game starts. */
	static const TCHAR* HubMap;

	/** Portals the player at this machine marked only for themselves (local, never sent). */
	TSet<TWeakObjectPtr<AActor>> PersonalMarks;
};
