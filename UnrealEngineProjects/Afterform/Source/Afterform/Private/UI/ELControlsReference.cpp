#include "UI/ELControlsReference.h"

#include "AbilitySystem/Abilities/ELGameplayAbility.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "Characters/ELHeroCharacter.h"
#include "Core/ELGameplayTags.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "Input/ELInputConfig.h"

#define LOCTEXT_NAMESPACE "AfterformControls"

namespace ELControlsReference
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
			{ EKeys::Gamepad_Left2D, TEXT("Left stick") }, { EKeys::Gamepad_Right2D, TEXT("Right stick") },
			{ EKeys::Gamepad_LeftThumbstick, TEXT("L3") }, { EKeys::Gamepad_DPad_Up, TEXT("D-pad up") },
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
	static FString KeysOf(const UELInputConfig* Config, const UInputAction* Action, bool bGamepad)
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
	static const FELAbilityInputBinding* FindBinding(const UELInputConfig* Config, const FGameplayTag& InputTag)
	{
		return Config ? Config->AbilityBindings.FindByPredicate([&InputTag](const FELAbilityInputBinding& Binding) { return Binding.InputTag == InputTag; }) : nullptr;
	}

	/** Name and icon of the hero's ability on an input tag (empty when the hero has none there). */
	static const UELGameplayAbility* AbilityOn(const AELHeroCharacter* Hero, const FGameplayTag& InputTag)
	{
		const UELAbilitySystemComponent* AbilitySystem = Hero ? Hero->GetELAbilitySystem() : nullptr;
		const FGameplayAbilitySpec* Spec = AbilitySystem ? AbilitySystem->FindAbilitySpecByInputTag(InputTag) : nullptr;
		return Spec ? Cast<UELGameplayAbility>(Spec->Ability) : nullptr;
	}

	/** A row for an ability key: its keys, and the hero's ability name (with a note) or "not used by this hero". */
	static FELControlsRow AbilityRow(const AELHeroCharacter* Hero, const UELInputConfig* Config, const FGameplayTag& InputTag, const FText& Role, bool bGamepad)
	{
		FELControlsRow Row;
		const FELAbilityInputBinding* Binding = FindBinding(Config, InputTag);
		Row.Keys = Binding ? KeysOf(Config, Binding->Action, bGamepad) : FString();
		// A hold action (heavy attack): the same button, held.
		if (Binding && Binding->bPressOnTriggered && !Row.Keys.IsEmpty())
		{
			Row.Keys = TEXT("Hold ") + Row.Keys;
		}
		const UELGameplayAbility* Ability = AbilityOn(Hero, InputTag);
		const FString Name = Ability && !Ability->GetDisplayName().IsEmpty() ? Ability->GetDisplayName().ToString() : FString();
		Row.Action = Name.IsEmpty() ? FText::Format(LOCTEXT("NotUsed", "{0} (not used by this hero)"), Role).ToString()
			: FText::Format(LOCTEXT("RoleAndName", "{0} - {1}"), Role, FText::FromString(Name)).ToString();
		Row.Icon = Ability ? Ability->GetHudIcon() : NAME_None;
		Row.bPlanned = Name.IsEmpty();
		return Row;
	}

	TArray<FELControlsPage> BuildPages(const AELHeroCharacter* Hero)
	{
		const UELInputConfig* Config = Hero ? Hero->GetInputConfig() : nullptr;
		using namespace ELGameplayTags;
		TArray<FELControlsPage> Pages;

		// 1. Movement and camera.
		{
			FELControlsPage Page{ LOCTEXT("PageMovement", "MOVEMENT").ToString() };
			Page.Rows.Add({ Config ? KeysOf(Config, Config->MoveAction, false) : TEXT("W A S D"), LOCTEXT("ActionMoveTheNormalPaceIsAJog", "Move (the normal pace is a jog)").ToString() });
			Page.Rows.Add({ Config ? KeysOf(Config, Config->LookAction, false) : TEXT("Mouse"), LOCTEXT("ActionCamera", "Camera").ToString() });
			const FELAbilityInputBinding* DashBinding = FindBinding(Config, InputTagDash);
			Page.Rows.Add({ DashBinding ? KeysOf(Config, DashBinding->Action, false) : FString(TEXT("Shift")), LOCTEXT("ActionDash", "Dash (1 stamina); a run builds up speed by itself").ToString() });
			Page.Rows.Add({ Config ? KeysOf(Config, Config->WalkAction, false) : TEXT("N"), LOCTEXT("ActionWalkModeOnOff", "Walk mode on / off").ToString() });
			FELControlsRow Jump = AbilityRow(Hero, Config, InputTagJump, LOCTEXT("RoleJump", "Jump"), false);
			Jump.Action = LOCTEXT("ActionJumpDoubleClimb", "Jump; in the air - a second jump; at a ledge - climb").ToString();
			Jump.bPlanned = false;
			Page.Rows.Add(Jump);
			const FELAbilityInputBinding* Slide = FindBinding(Config, InputTagSlide);
			Page.Rows.Add({ Slide ? KeysOf(Config, Slide->Action, false) : FString(TEXT("Left Ctrl")), LOCTEXT("ActionSlide", "Slide out of a run; a jump from a slide keeps its speed").ToString() });
			Page.Rows.Add(AbilityRow(Hero, Config, InputTagAbilityOne, LOCTEXT("RoleAbility1TheHeroSDodge", "The hero's own dodge"), false));
			Pages.Add(Page);
		}

		// 2. Combat: the hero's attacks and abilities by name.
		{
			FELControlsPage Page{ LOCTEXT("PageCombat", "COMBAT").ToString() };
			Page.Rows.Add(AbilityRow(Hero, Config, InputTagAttackPrimary, LOCTEXT("RolePrimaryAttack", "Primary attack"), false));
			Page.Rows.Add(AbilityRow(Hero, Config, InputTagAttackHeavy, LOCTEXT("RoleHeavyAttack", "Heavy attack"), false));
			Page.Rows.Add(AbilityRow(Hero, Config, InputTagAttackSecondary, LOCTEXT("RoleStanceAimOrBlock", "Stance, aim or block"), false));
			Page.Rows.Add(AbilityRow(Hero, Config, InputTagAttackMelee, LOCTEXT("RoleMelee", "Melee"), false));
			Page.Rows.Add(AbilityRow(Hero, Config, InputTagAbilityTwo, LOCTEXT("RoleAbility2", "Ability 2"), false));
			Page.Rows.Add(AbilityRow(Hero, Config, InputTagAbilityThree, LOCTEXT("RoleAbility3", "Ability 3"), false));
			Page.Rows.Add(AbilityRow(Hero, Config, InputTagSpecial, LOCTEXT("RoleSpecialAction", "Special action"), false));
			Page.Rows.Add(AbilityRow(Hero, Config, InputTagUltimate, LOCTEXT("RoleAwakeningUltimate", "Awakening (ultimate)"), false));
			Pages.Add(Page);
		}

		// 3. Team and world.
		{
			FELControlsPage Page{ LOCTEXT("PageTeamAndWorld", "TEAM AND WORLD").ToString() };
			const FELAbilityInputBinding* Interact = FindBinding(Config, InputTagInteract);
			const FString InteractKeys = Interact ? KeysOf(Config, Interact->Action, false) : FString(TEXT("F"));
			Page.Rows.Add({ InteractKeys, LOCTEXT("ActionInteractSwitchHeroAtAPedestal", "Interact: switch hero at a pedestal").ToString() });
			Page.Rows.Add({ TEXT("Hold ") + InteractKeys, LOCTEXT("ActionRestoreAFallenAllyFromItsSoulShell", "Restore a fallen ally from its soul shell").ToString() });
			Page.Rows.Add({ Config ? KeysOf(Config, Config->PingAction, false) : TEXT("MMB"), LOCTEXT("ActionPingAPlaceOrAnEnemyTheTeamSeesIt", "Ping a place or an enemy (the team sees it)").ToString() });
			Page.Rows.Add({ TEXT("Tab"), LOCTEXT("ActionInventoryArtifactsAndCursesNotInTheProto", "Inventory, artifacts and curses (not in the prototype yet)").ToString(), NAME_None, true });
			Page.Rows.Add({ TEXT("R"), LOCTEXT("ActionReloadOrTheHeroSResetActionNotInTheProto", "Reload or the hero's reset action (not in the prototype yet)").ToString(), NAME_None, true });
			Pages.Add(Page);
		}

		// 4. Menus and development keys.
		{
			FELControlsPage Page{ LOCTEXT("PageMenus", "MENUS").ToString() };
			Page.Rows.Add({ TEXT("F2"), LOCTEXT("ActionThisControlsReferenceTheGamePausesInSing", "This controls reference (the game pauses in single player)").ToString() });
			Page.Rows.Add({ TEXT("Left Alt"), LOCTEXT("ActionCursorHoldOrTapToKeepItPointAtAnEffectOr", "Cursor: hold, or tap to keep it; point at an effect or ability to read it").ToString() });
			Page.Rows.Add({ TEXT("Esc"), LOCTEXT("ActionPauseMenu", "Pause menu: settings, controls, main menu (in the editor Shift + F1 frees the mouse)").ToString() });
			Page.Rows.Add({ TEXT("Left Right / A D"), LOCTEXT("ActionTurnThePagesHereOr15OrTheMouseWheel", "Turn the pages here (or 1-5, or the mouse wheel)").ToString() });
			Page.Rows.Add({ TEXT("F1"), LOCTEXT("ActionDebugPanelDevelopmentBuildsOnly", "Debug panel (development builds only)").ToString() });
			Page.Rows.Add({ TEXT("~"), LOCTEXT("ActionConsoleAfterformDebugCommandsDevelopment", "Console: Afterform.Debug.* commands (development builds only)").ToString() });
			Pages.Add(Page);
		}

		// 5. Gamepad (GDD 21.16): the gamepad keys of the same layout.
		{
			FELControlsPage Page{ LOCTEXT("PageGamepad", "GAMEPAD").ToString() };
			if (Config)
			{
				Page.Rows.Add({ KeysOf(Config, Config->MoveAction, true), LOCTEXT("ActionMove", "Move").ToString() });
				Page.Rows.Add({ KeysOf(Config, Config->LookAction, true), LOCTEXT("ActionCamera", "Camera").ToString() });
				if (const FELAbilityInputBinding* DashBinding = FindBinding(Config, InputTagDash))
				{
					Page.Rows.Add({ KeysOf(Config, DashBinding->Action, true), LOCTEXT("ActionDashPad", "Dash").ToString() });
				}
				Page.Rows.Add({ KeysOf(Config, Config->PingAction, true), LOCTEXT("ActionPing", "Ping").ToString() });
			}
			for (const TPair<FGameplayTag, FText>& Entry : TArray<TPair<FGameplayTag, FText>>{
				{ InputTagJump, LOCTEXT("RoleJumpClimb", "Jump / climb") }, { InputTagAttackPrimary, LOCTEXT("RolePrimaryAttack", "Primary attack") }, { InputTagAttackHeavy, LOCTEXT("RoleHeavyAttack", "Heavy attack") },
				{ InputTagAttackSecondary, LOCTEXT("RoleStanceAimOrBlock", "Stance, aim or block") }, { InputTagAbilityOne, LOCTEXT("RoleAbility1Movement", "Ability 1, movement") },
				{ InputTagAbilityTwo, LOCTEXT("RoleAbility2", "Ability 2") }, { InputTagSpecial, LOCTEXT("RoleSpecialAction", "Special action") }, { InputTagInteract, LOCTEXT("RoleInteract", "Interact") } })
			{
				FELControlsRow Row = AbilityRow(Hero, Config, Entry.Key, Entry.Value, true);
				if (Entry.Key == InputTagJump || Entry.Key == InputTagInteract)
				{
					Row.Action = Entry.Value.ToString();
					Row.bPlanned = false;
				}
				if (!Row.Keys.IsEmpty())
				{
					Page.Rows.Add(Row);
				}
			}
			Page.Rows.Add({ TEXT("RB + LB"), LOCTEXT("ActionAbility3NotInThePrototypeYet", "Ability 3 (not in the prototype yet)").ToString(), NAME_None, true });
			Page.Rows.Add({ TEXT("Hold Y"), LOCTEXT("ActionAwakeningNotInThePrototypeYet", "Awakening (not in the prototype yet)").ToString(), NAME_None, true });
			Page.Rows.Add({ TEXT("Menu / View"), LOCTEXT("ActionPauseInventoryNotInThePrototypeYet", "Pause / inventory (not in the prototype yet)").ToString(), NAME_None, true });
			Pages.Add(Page);
		}
		return Pages;
	}
}

#undef LOCTEXT_NAMESPACE
