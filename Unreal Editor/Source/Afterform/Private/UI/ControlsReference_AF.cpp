#include "UI/ControlsReference_AF.h"

#include "Characters/HeroCharacter_AF.h"
#include "Core/GameplayTags_AF.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "Input/InputConfig_AF.h"

#define LOCTEXT_NAMESPACE "AfterformControls"

namespace ControlsReference_AF
{
	FString ShortKeyName(const FKey& Key)
	{
		struct FShortName { FKey Key; const TCHAR* Name; };
		static const FShortName Names[] = {
			{ EKeys::LeftMouseButton, TEXT("LMB") }, { EKeys::RightMouseButton, TEXT("RMB") }, { EKeys::MiddleMouseButton, TEXT("MMB") },
			{ EKeys::Mouse2D, TEXT("Mouse") }, { EKeys::LeftShift, TEXT("Shift") }, { EKeys::SpaceBar, TEXT("Space") },
			{ EKeys::Gamepad_FaceButton_Bottom, TEXT("A") }, { EKeys::Gamepad_FaceButton_Right, TEXT("B") },
			{ EKeys::Gamepad_FaceButton_Left, TEXT("X") }, { EKeys::Gamepad_FaceButton_Top, TEXT("Y") },
			{ EKeys::Gamepad_RightTrigger, TEXT("RT") }, { EKeys::Gamepad_LeftTrigger, TEXT("LT") },
			{ EKeys::Gamepad_RightShoulder, TEXT("RB") }, { EKeys::Gamepad_LeftShoulder, TEXT("LB") },
			{ EKeys::Gamepad_Left2D, TEXT("LS") }, { EKeys::Gamepad_Right2D, TEXT("RS") },
			{ EKeys::Gamepad_LeftThumbstick, TEXT("L3") }, { EKeys::Gamepad_RightThumbstick, TEXT("R3") },
			{ EKeys::Gamepad_DPad_Up, TEXT("D-up") }, { EKeys::Gamepad_DPad_Down, TEXT("D-down") },
			{ EKeys::Gamepad_DPad_Left, TEXT("D-left") }, { EKeys::Gamepad_DPad_Right, TEXT("D-right") },
			{ EKeys::Gamepad_Special_Right, TEXT("Menu") }, { EKeys::Gamepad_Special_Left, TEXT("View") },
		};
		for (const FShortName& Entry : Names)
		{
			if (Entry.Key == Key)
			{
				return Entry.Name;
			}
		}
		return Key.GetDisplayName(false).ToString();
	}

	/** Keys mapped to an action in the hero's layout: keyboard and mouse, or gamepad, joined for one key cap. */
	static FString KeysOf(const UInputConfig_AF* Config, const UInputAction* Action, bool bGamepad)
	{
		if (!Config || !Config->MappingContext || !Action)
		{
			return FString();
		}
		TArray<FString> Keys;
		for (const FEnhancedActionKeyMapping& Mapping : Config->MappingContext->GetMappings())
		{
			if (Mapping.Action == Action && Mapping.Key.IsGamepadKey() == bGamepad)
			{
				Keys.AddUnique(ShortKeyName(Mapping.Key));
			}
		}
		// Movement keys in the order players know them (the layout maps them W, S, D, A).
		static const TArray<FString> MoveOrder = { TEXT("W"), TEXT("A"), TEXT("S"), TEXT("D") };
		Keys.StableSort([](const FString& A, const FString& B)
		{
			const int32 IndexA = MoveOrder.IndexOfByKey(A);
			const int32 IndexB = MoveOrder.IndexOfByKey(B);
			return IndexA != INDEX_NONE && IndexB != INDEX_NONE && IndexA < IndexB;
		});
		return FString::Join(Keys, bGamepad ? TEXT(" / ") : TEXT(" "));
	}

	/** The binding of an ability input tag in the layout, or null. */
	static const FAbilityInputBinding_AF* FindBinding(const UInputConfig_AF* Config, const FGameplayTag& InputTag)
	{
		return Config ? Config->AbilityBindings.FindByPredicate([&InputTag](const FAbilityInputBinding_AF& Binding) { return Binding.InputTag == InputTag; }) : nullptr;
	}

	/** A row for an ability key: its keys and what the key is for, in general words (the same for every hero). */
	static FControlsRow_AF KeyRow(const UInputConfig_AF* Config, const FGameplayTag& InputTag, const FText& Role, bool bGamepad)
	{
		FControlsRow_AF Row;
		const FAbilityInputBinding_AF* Binding = FindBinding(Config, InputTag);
		Row.Keys = Binding ? KeysOf(Config, Binding->Action, bGamepad) : FString();
		// A hold action (heavy attack): the same button, held.
		if (Binding && Binding->bPressOnTriggered && !Row.Keys.IsEmpty())
		{
			Row.Keys = TEXT("Hold ") + Row.Keys;
		}
		Row.Action = Role.ToString();
		return Row;
	}

	/** Adds a row when it has keys on this device. */
	static void AddRow(FControlsPage_AF& Page, const FControlsRow_AF& Row)
	{
		if (!Row.Keys.IsEmpty())
		{
			Page.Rows.Add(Row);
		}
	}

	TArray<FControlsPage_AF> BuildPages(const AHeroCharacter_AF* Hero)
	{
		// The reference speaks of keys in general words: the names of a hero's skills are in its tooltips (Left Alt over a
		// slot), not here (owner, 2026-11-07). Nothing that the game does not have is listed.
		const UInputConfig_AF* Config = Hero ? Hero->GetInputConfig() : nullptr;
		using namespace GameplayTags_AF;
		TArray<FControlsPage_AF> Pages;

		// 1. Movement and camera.
		{
			FControlsPage_AF Page{ LOCTEXT("PageMovement", "MOVEMENT").ToString() };
			Page.Rows.Add({ Config ? KeysOf(Config, Config->MoveAction, false) : TEXT("W A S D"), LOCTEXT("ActionMoveTheNormalPaceIsAJog", "Move (the normal pace is a jog)").ToString() });
			Page.Rows.Add({ Config ? KeysOf(Config, Config->LookAction, false) : TEXT("Mouse"), LOCTEXT("ActionCamera", "Camera").ToString() });
			const FAbilityInputBinding_AF* DashBinding = FindBinding(Config, InputTagDash);
			Page.Rows.Add({ DashBinding ? KeysOf(Config, DashBinding->Action, false) : FString(TEXT("Shift")), LOCTEXT("ActionDash", "Dash (1 stamina); a run builds up speed by itself").ToString() });
			Page.Rows.Add({ Config ? KeysOf(Config, Config->WalkAction, false) : TEXT("N"), LOCTEXT("ActionWalkModeOnOff", "Walk mode on / off").ToString() });
			AddRow(Page, KeyRow(Config, InputTagJump, LOCTEXT("ActionJumpDoubleClimb", "Jump; in the air - a second jump; at a ledge - climb"), false));
			AddRow(Page, KeyRow(Config, InputTagSlide, LOCTEXT("ActionSlide", "Slide out of a run; a jump from a slide keeps its speed"), false));
			AddRow(Page, KeyRow(Config, InputTagAbilityOne, LOCTEXT("RoleDodgeGeneral", "Dodge: blows miss while it lasts (heroes who have one)"), false));
			Pages.Add(Page);
		}

		// 2. Combat: what every key is for.
		{
			FControlsPage_AF Page{ LOCTEXT("PageCombat", "COMBAT").ToString() };
			AddRow(Page, KeyRow(Config, InputTagAttackPrimary, LOCTEXT("RolePrimaryAttack", "Primary attack"), false));
			AddRow(Page, KeyRow(Config, InputTagAttackHeavy, LOCTEXT("RoleHeavyAttack", "Heavy attack"), false));
			AddRow(Page, KeyRow(Config, InputTagAttackSecondary, LOCTEXT("RoleStanceAimOrBlock", "Stance, aim or block"), false));
			AddRow(Page, KeyRow(Config, InputTagAttackMelee, LOCTEXT("RoleMeleeGeneral", "Close strike (heroes who have one)"), false));
			AddRow(Page, KeyRow(Config, InputTagAbilityTwo, LOCTEXT("RoleSkillOne", "First skill"), false));
			AddRow(Page, KeyRow(Config, InputTagAbilityThree, LOCTEXT("RoleSkillTwo", "Second skill"), false));
			AddRow(Page, KeyRow(Config, InputTagSpecial, LOCTEXT("RoleSpecialGeneral", "Special action (heroes who have one)"), false));
			AddRow(Page, KeyRow(Config, InputTagUltimate, LOCTEXT("RoleAwakeningUltimate", "Awakening (ultimate)"), false));
			Pages.Add(Page);
		}

		// 3. Team and world.
		{
			FControlsPage_AF Page{ LOCTEXT("PageTeamAndWorld", "TEAM AND WORLD").ToString() };
			const FAbilityInputBinding_AF* Interact = FindBinding(Config, InputTagInteract);
			const FString InteractKeys = Interact ? KeysOf(Config, Interact->Action, false) : FString(TEXT("F"));
			Page.Rows.Add({ InteractKeys, LOCTEXT("ActionInteractGeneral", "Interact: hero shells, portals, rewards, the Obelisk").ToString() });
			Page.Rows.Add({ TEXT("Hold ") + InteractKeys, LOCTEXT("ActionRestoreAFallenAllyFromItsSoulShell", "Restore a fallen ally from its soul shell").ToString() });
			Page.Rows.Add({ Config ? KeysOf(Config, Config->PingAction, false) : TEXT("MMB"), LOCTEXT("ActionPingAPlaceOrAnEnemyTheTeamSeesIt", "Ping a place or an enemy (the team sees it)").ToString() });
			Page.Rows.Add({ TEXT("Enter"), LOCTEXT("ActionWriteToTheTeam", "Write to the team (co-op)").ToString() });
			Pages.Add(Page);
		}

		// 4. Menus.
		{
			FControlsPage_AF Page{ LOCTEXT("PageMenus", "MENUS").ToString() };
			Page.Rows.Add({ TEXT("F2"), LOCTEXT("ActionThisControlsReferenceTheGamePausesInSing", "This controls reference (the game pauses in single player)").ToString() });
			Page.Rows.Add({ TEXT("Left Alt"), LOCTEXT("ActionCursorHoldOrTapToKeepItPointAtAnEffectOr", "Cursor: hold, or tap to keep it; point at an effect or ability to read it").ToString() });
			Page.Rows.Add({ TEXT("Esc"), LOCTEXT("ActionPauseMenuPlain", "Pause menu: settings, controls, main menu").ToString() });
			Page.Rows.Add({ TEXT("Left Right / A D"), LOCTEXT("ActionTurnThePagesHereOr15OrTheMouseWheel", "Turn the pages here (or 1-5, or the mouse wheel)").ToString() });
#if !UE_BUILD_SHIPPING
			Page.Rows.Add({ TEXT("F1"), LOCTEXT("ActionDebugPanelDevelopmentBuildsOnly", "Debug panel (development builds only)").ToString() });
#endif
			Pages.Add(Page);
		}

		// 5. Xbox gamepad (GDD 21.16): every action of the same layout on its button.
		{
			FControlsPage_AF Page{ LOCTEXT("PageGamepad", "GAMEPAD").ToString() };
			if (Config)
			{
				AddRow(Page, { KeysOf(Config, Config->MoveAction, true), LOCTEXT("ActionMove", "Move").ToString() });
				AddRow(Page, { KeysOf(Config, Config->LookPadAction, true), LOCTEXT("ActionCamera", "Camera").ToString() });
				AddRow(Page, KeyRow(Config, InputTagJump, LOCTEXT("RoleJumpClimb", "Jump / climb"), true));
				AddRow(Page, KeyRow(Config, InputTagDash, LOCTEXT("ActionDashPad", "Dash"), true));
				AddRow(Page, KeyRow(Config, InputTagSlide, LOCTEXT("ActionSlidePad", "Slide"), true));
				AddRow(Page, KeyRow(Config, InputTagAbilityOne, LOCTEXT("RoleDodge", "Dodge"), true));
				AddRow(Page, KeyRow(Config, InputTagAttackPrimary, LOCTEXT("RolePrimaryAttack", "Primary attack"), true));
				AddRow(Page, KeyRow(Config, InputTagAttackHeavy, LOCTEXT("RoleHeavyAttack", "Heavy attack"), true));
				AddRow(Page, KeyRow(Config, InputTagAttackSecondary, LOCTEXT("RoleStanceAimOrBlock", "Stance, aim or block"), true));
				AddRow(Page, KeyRow(Config, InputTagAbilityTwo, LOCTEXT("RoleSkillOne", "First skill"), true));
				AddRow(Page, KeyRow(Config, InputTagAbilityThree, LOCTEXT("RoleSkillTwo", "Second skill"), true));
				AddRow(Page, KeyRow(Config, InputTagUltimate, LOCTEXT("RoleAwakeningUltimate", "Awakening (ultimate)"), true));
				AddRow(Page, KeyRow(Config, InputTagSpecial, LOCTEXT("RoleSpecialGeneral", "Special action (heroes who have one)"), true));
				AddRow(Page, KeyRow(Config, InputTagAttackMelee, LOCTEXT("RoleMeleeGeneral", "Close strike (heroes who have one)"), true));
				AddRow(Page, KeyRow(Config, InputTagInteract, LOCTEXT("RoleInteract", "Interact"), true));
				AddRow(Page, { KeysOf(Config, Config->PingAction, true), LOCTEXT("ActionPing", "Ping").ToString() });
				AddRow(Page, { KeysOf(Config, Config->WalkAction, true), LOCTEXT("ActionWalkPad", "Walk mode on / off").ToString() });
			}
			Page.Rows.Add({ TEXT("Menu"), LOCTEXT("ActionPausePad", "Pause menu").ToString() });
			Page.Rows.Add({ TEXT("View"), LOCTEXT("ActionReferencePad", "This controls reference").ToString() });
			Pages.Add(Page);
		}
		return Pages;
	}

	FString GamepadKeys(const UInputConfig_AF* Config, const FString& KeyboardKeys)
	{
		// Keys of the menus and the camera have no input action of their own.
		static const TMap<FString, FString> Fixed = {
			{ TEXT("F2"), TEXT("View") }, { TEXT("Esc"), TEXT("Menu") }, { TEXT("Mouse"), TEXT("RS") }, { TEXT("W A S D"), TEXT("LS") },
			{ TEXT("Alt"), FString() }, { TEXT("Left Alt"), FString() }, { TEXT("F1"), FString() } };
		if (const FString* Found = Fixed.Find(KeyboardKeys))
		{
			return *Found;
		}
		if (!Config || !Config->MappingContext)
		{
			return KeyboardKeys;
		}
		// "Hold LMB" -> "Hold RT": every word that is a keyboard key of an action becomes that action's first gamepad key.
		TArray<FString> Words;
		KeyboardKeys.ParseIntoArray(Words, TEXT(" "));
		for (FString& Word : Words)
		{
			for (const FEnhancedActionKeyMapping& Mapping : Config->MappingContext->GetMappings())
			{
				if (Mapping.Key.IsGamepadKey() || ShortKeyName(Mapping.Key) != Word)
				{
					continue;
				}
				const FString Pad = KeysOf(Config, Mapping.Action, true);
				if (!Pad.IsEmpty())
				{
					FString First;
					Word = Pad.Split(TEXT(" / "), &First, nullptr) ? First : Pad;
				}
				break;
			}
		}
		return FString::Join(Words, TEXT(" "));
	}

	FString KeyFor(const AHeroCharacter_AF* Hero, const FGameplayTag& InputTag, bool bGamepad)
	{
		const UInputConfig_AF* Config = Hero ? Hero->GetInputConfig() : nullptr;
		const FAbilityInputBinding_AF* Binding = FindBinding(Config, InputTag);
		const FString Keys = Binding ? KeysOf(Config, Binding->Action, bGamepad) : FString();
		FString First;
		return Keys.Split(bGamepad ? TEXT(" / ") : TEXT(" "), &First, nullptr) ? First : Keys;
	}
}

#undef LOCTEXT_NAMESPACE
