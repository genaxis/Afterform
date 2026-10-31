#include "UI/ELControlsReference.h"

#include "AbilitySystem/Abilities/ELGameplayAbility.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "Characters/ELHeroCharacter.h"
#include "Core/ELGameplayTags.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "Input/ELInputConfig.h"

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
	static FELControlsRow AbilityRow(const AELHeroCharacter* Hero, const UELInputConfig* Config, const FGameplayTag& InputTag, const TCHAR* Role, bool bGamepad)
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
		Row.Action = Name.IsEmpty() ? FString::Printf(TEXT("%s (not used by this hero)"), Role) : FString::Printf(TEXT("%s - %s"), Role, *Name);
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
			FELControlsPage Page{ TEXT("MOVEMENT") };
			Page.Rows.Add({ Config ? KeysOf(Config, Config->MoveAction, false) : TEXT("W A S D"), TEXT("Move (the normal pace is a jog)") });
			Page.Rows.Add({ Config ? KeysOf(Config, Config->LookAction, false) : TEXT("Mouse"), TEXT("Camera") });
			Page.Rows.Add({ TEXT("Hold ") + (Config ? KeysOf(Config, Config->SprintAction, false) : FString(TEXT("Shift"))), TEXT("Run") });
			Page.Rows.Add({ Config ? KeysOf(Config, Config->WalkAction, false) : TEXT("N"), TEXT("Walk mode on / off") });
			FELControlsRow Jump = AbilityRow(Hero, Config, InputTagJump, TEXT("Jump"), false);
			Jump.Action = TEXT("Jump; in front of a crate, fence or ledge - climb or vault over it");
			Jump.bPlanned = false;
			Page.Rows.Add(Jump);
			Page.Rows.Add(AbilityRow(Hero, Config, InputTagAbilityOne, TEXT("Ability 1, the hero's movement"), false));
			Pages.Add(Page);
		}

		// 2. Combat: the hero's attacks and abilities by name.
		{
			FELControlsPage Page{ TEXT("COMBAT") };
			Page.Rows.Add(AbilityRow(Hero, Config, InputTagAttackPrimary, TEXT("Primary attack"), false));
			Page.Rows.Add(AbilityRow(Hero, Config, InputTagAttackHeavy, TEXT("Heavy attack"), false));
			Page.Rows.Add(AbilityRow(Hero, Config, InputTagAttackSecondary, TEXT("Stance, aim or block"), false));
			Page.Rows.Add(AbilityRow(Hero, Config, InputTagAttackMelee, TEXT("Melee"), false));
			Page.Rows.Add(AbilityRow(Hero, Config, InputTagAbilityTwo, TEXT("Ability 2"), false));
			Page.Rows.Add(AbilityRow(Hero, Config, InputTagAbilityThree, TEXT("Ability 3"), false));
			Page.Rows.Add(AbilityRow(Hero, Config, InputTagSpecial, TEXT("Special action"), false));
			Page.Rows.Add(AbilityRow(Hero, Config, InputTagUltimate, TEXT("Awakening (ultimate)"), false));
			Pages.Add(Page);
		}

		// 3. Team and world.
		{
			FELControlsPage Page{ TEXT("TEAM AND WORLD") };
			const FELAbilityInputBinding* Interact = FindBinding(Config, InputTagInteract);
			const FString InteractKeys = Interact ? KeysOf(Config, Interact->Action, false) : FString(TEXT("F"));
			Page.Rows.Add({ InteractKeys, TEXT("Interact: switch hero at a pedestal") });
			Page.Rows.Add({ TEXT("Hold ") + InteractKeys, TEXT("Restore a fallen ally from its soul shell") });
			Page.Rows.Add({ Config ? KeysOf(Config, Config->PingAction, false) : TEXT("MMB"), TEXT("Ping a place or an enemy (the team sees it)") });
			Page.Rows.Add({ TEXT("Tab"), TEXT("Inventory, artifacts and curses (not in the prototype yet)"), NAME_None, true });
			Page.Rows.Add({ TEXT("R"), TEXT("Reload or the hero's reset action (not in the prototype yet)"), NAME_None, true });
			Pages.Add(Page);
		}

		// 4. Menus and development keys.
		{
			FELControlsPage Page{ TEXT("MENUS") };
			Page.Rows.Add({ TEXT("F2"), TEXT("This controls reference (the game pauses in single player)") });
			Page.Rows.Add({ TEXT("Left Alt"), TEXT("Cursor: hold, or tap to keep it; point at an effect or ability to read it") });
			Page.Rows.Add({ TEXT("Esc"), TEXT("Pause / system menu: for now opens this reference (in the editor Esc stops Play)") });
			Page.Rows.Add({ TEXT("Left Right / A D"), TEXT("Turn the pages here (or 1-5, or the mouse wheel)") });
			Page.Rows.Add({ TEXT("F1"), TEXT("Debug panel (development builds only)") });
			Page.Rows.Add({ TEXT("~"), TEXT("Console: Afterform.Debug.* commands (development builds only)") });
			Pages.Add(Page);
		}

		// 5. Gamepad (GDD 21.16): the gamepad keys of the same layout.
		{
			FELControlsPage Page{ TEXT("GAMEPAD") };
			if (Config)
			{
				Page.Rows.Add({ KeysOf(Config, Config->MoveAction, true), TEXT("Move") });
				Page.Rows.Add({ KeysOf(Config, Config->LookAction, true), TEXT("Camera") });
				Page.Rows.Add({ TEXT("Hold ") + KeysOf(Config, Config->SprintAction, true), TEXT("Run") });
				Page.Rows.Add({ KeysOf(Config, Config->PingAction, true), TEXT("Ping") });
			}
			for (const TPair<FGameplayTag, const TCHAR*>& Entry : TArray<TPair<FGameplayTag, const TCHAR*>>{
				{ InputTagJump, TEXT("Jump / climb") }, { InputTagAttackPrimary, TEXT("Primary attack") }, { InputTagAttackHeavy, TEXT("Heavy attack") },
				{ InputTagAttackSecondary, TEXT("Stance, aim or block") }, { InputTagAbilityOne, TEXT("Ability 1, movement") },
				{ InputTagAbilityTwo, TEXT("Ability 2") }, { InputTagSpecial, TEXT("Special action") }, { InputTagInteract, TEXT("Interact") } })
			{
				FELControlsRow Row = AbilityRow(Hero, Config, Entry.Key, Entry.Value, true);
				if (Entry.Key == InputTagJump || Entry.Key == InputTagInteract)
				{
					Row.Action = Entry.Value;
					Row.bPlanned = false;
				}
				if (!Row.Keys.IsEmpty())
				{
					Page.Rows.Add(Row);
				}
			}
			Page.Rows.Add({ TEXT("RB + LB"), TEXT("Ability 3 (not in the prototype yet)"), NAME_None, true });
			Page.Rows.Add({ TEXT("Hold Y"), TEXT("Awakening (not in the prototype yet)"), NAME_None, true });
			Page.Rows.Add({ TEXT("Menu / View"), TEXT("Pause / inventory (not in the prototype yet)"), NAME_None, true });
			Pages.Add(Page);
		}
		return Pages;
	}
}
