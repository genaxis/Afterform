// The controls reference (GDD 21.15 / 21.16) in Play In Editor: five pages built from the hero's real input layout and
// abilities, F2 opens it and pauses single player, its keys turn the pages and never reach the hero, F2 closes it.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Core/PlayerController_AF.h"
#include "Engine/Engine.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "UI/ControlsReference_AF.h"

namespace ControlsTestUtils_AF
{
	static UWorld* GetPlayWorld()
	{
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			if (Context.WorldType == EWorldType::PIE && Context.World())
			{
				return Context.World();
			}
		}
		return nullptr;
	}

	static APlayerController_AF* GetPlayerController()
	{
		UWorld* World = GetPlayWorld();
		return World ? Cast<APlayerController_AF>(World->GetFirstPlayerController()) : nullptr;
	}

	static AHeroCharacter_AF* GetHero()
	{
		APlayerController_AF* PlayerController = GetPlayerController();
		return PlayerController ? Cast<AHeroCharacter_AF>(PlayerController->GetPawn()) : nullptr;
	}

	/** A real key press through the player controller. */
	static void PressKey(const FKey& Key)
	{
		if (APlayerController_AF* PlayerController = GetPlayerController())
		{
			PlayerController->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Pressed, 1.0f));
			PlayerController->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Released, 0.0f));
		}
	}

	/** The row of a page whose action text contains Text, or null. */
	static const FControlsRow_AF* FindRow(const FControlsPage_AF& Page, const TCHAR* Text)
	{
		return Page.Rows.FindByPredicate([Text](const FControlsRow_AF& Row) { return Row.Action.Contains(Text); });
	}
}

using namespace ControlsTestUtils_AF;

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FControlsStep_AF, TFunction<void()>, Step);
bool FControlsStep_AF::Update()
{
	Step();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FControlsReferenceTest_AF, "Afterform.Map.ControlsReference",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FControlsReferenceTest_AF::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_TestArena")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));

	// The pages read the real layout and Hans's abilities.
	ADD_LATENT_AUTOMATION_COMMAND(FControlsStep_AF([this]()
	{
		const AHeroCharacter_AF* Hero = GetHero();
		if (!TestNotNull(TEXT("A hero is playing"), Hero) || !TestNotNull(TEXT("It has its input layout"), Hero->GetInputConfig()))
		{
			return;
		}
		const TArray<FControlsPage_AF> Pages = ControlsReference_AF::BuildPages(Hero);
		if (!TestEqual(TEXT("Five pages: movement, combat, team and world, menus, gamepad"), Pages.Num(), ControlsReference_AF::PageCount))
		{
			return;
		}
		const FControlsRow_AF* Move = FindRow(Pages[0], TEXT("Move"));
		TestTrue(TEXT("Movement: W A S D"), Move && Move->Keys == TEXT("W A S D"));
		const FControlsRow_AF* Dash = FindRow(Pages[0], TEXT("Dash"));
		TestTrue(TEXT("Movement: Shift dashes, the run builds up by itself"), Dash && Dash->Keys == TEXT("Shift") && Dash->Action.Contains(TEXT("run")));
		TestNotNull(TEXT("Movement: the slide has its row"), FindRow(Pages[0], TEXT("Slide")));
		const FControlsRow_AF* Dodge = FindRow(Pages[0], TEXT("Dodge"));
		TestTrue(TEXT("Movement: E is the dodge, in general words"), Dodge && Dodge->Keys == TEXT("E") && !Dodge->Action.Contains(TEXT("Iron Roll")));

		// General words for every hero (owner, 2026-11-07): no names of Hans's skills here.
		const FControlsRow_AF* Heavy = FindRow(Pages[1], TEXT("Heavy attack"));
		TestTrue(TEXT("Combat: hold LMB = heavy attack"), Heavy && Heavy->Keys == TEXT("Hold LMB") && !Heavy->Action.Contains(TEXT("Heavy Strike")));
		const FControlsRow_AF* Skill = FindRow(Pages[1], TEXT("First skill"));
		TestTrue(TEXT("Combat: Q = the first skill"), Skill && Skill->Keys == TEXT("Q") && !Skill->Action.Contains(TEXT("Anvil Strike")));
		const FControlsRow_AF* Ultimate = FindRow(Pages[1], TEXT("Awakening"));
		TestTrue(TEXT("Combat: Z = the Awakening"), Ultimate && Ultimate->Keys == TEXT("Z") && !Ultimate->Action.Contains(TEXT("Grace of the Fall")));

		const FControlsRow_AF* Ping = FindRow(Pages[2], TEXT("Ping"));
		TestTrue(TEXT("Team: MMB pings"), Ping && Ping->Keys == TEXT("MMB"));
		for (const FControlsPage_AF& Page : Pages)
		{
			for (const FControlsRow_AF& Row : Page.Rows)
			{
				TestFalse(FString::Printf(TEXT("Nothing unfinished is listed (%s)"), *Row.Action), Row.bPlanned || Row.Action.Contains(TEXT("not in the prototype")));
			}
		}
		// The Xbox page has every action on a button.
		const FControlsRow_AF* Jump = FindRow(Pages[4], TEXT("Jump"));
		TestTrue(TEXT("Gamepad: A jumps"), Jump && Jump->Keys == TEXT("A"));
		const FControlsRow_AF* PadUltimate = FindRow(Pages[4], TEXT("Awakening"));
		TestTrue(TEXT("Gamepad: Y is the Awakening"), PadUltimate && PadUltimate->Keys == TEXT("Y"));
		const FControlsRow_AF* PadSkill = FindRow(Pages[4], TEXT("Second skill"));
		TestTrue(TEXT("Gamepad: LB is the second skill"), PadSkill && PadSkill->Keys == TEXT("LB"));
		TestEqual(TEXT("Gamepad name of Hold LMB"), ControlsReference_AF::GamepadKeys(Hero->GetInputConfig(), TEXT("Hold LMB")), FString(TEXT("Hold RT")));
		TestEqual(TEXT("Gamepad name of F2"), ControlsReference_AF::GamepadKeys(Hero->GetInputConfig(), TEXT("F2")), FString(TEXT("View")));
	}));

	// F2 opens the reference and pauses; its keys turn pages; E does not reach the hero.
	ADD_LATENT_AUTOMATION_COMMAND(FControlsStep_AF([this]()
	{
		APlayerController_AF* PlayerController = GetPlayerController();
		if (!PlayerController)
		{
			return;
		}
		PressKey(EKeys::F2);
		TestTrue(TEXT("F2 opens the controls reference"), PlayerController->IsControlsOpen());
		TestTrue(TEXT("Single player pauses while it is open"), PlayerController->IsPaused());
		TestEqual(TEXT("It starts on the first page"), PlayerController->GetControlsPage(), 0);
		PressKey(EKeys::Right);
		TestEqual(TEXT("Right turns to the next page"), PlayerController->GetControlsPage(), 1);
		PressKey(EKeys::Four);
		TestEqual(TEXT("4 shows page 4"), PlayerController->GetControlsPage(), 3);
		PressKey(EKeys::A);
		TestEqual(TEXT("A turns back"), PlayerController->GetControlsPage(), 2);
		PressKey(EKeys::Left);
		PressKey(EKeys::Left);
		PressKey(EKeys::Left);
		TestEqual(TEXT("Pages wrap around"), PlayerController->GetControlsPage(), 4);
		PressKey(EKeys::E);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.2f));
	ADD_LATENT_AUTOMATION_COMMAND(FControlsStep_AF([this]()
	{
		APlayerController_AF* PlayerController = GetPlayerController();
		AHeroCharacter_AF* Hero = GetHero();
		if (!PlayerController || !Hero)
		{
			return;
		}
		PressKey(EKeys::F2);
		TestFalse(TEXT("F2 closes it"), PlayerController->IsControlsOpen());
		TestFalse(TEXT("...and the game runs again"), PlayerController->IsPaused());
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FControlsStep_AF([this]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		TestFalse(TEXT("E pressed in the reference did not make the hero dodge"), Hero->HasGameplayTag(GameplayTags_AF::StateDodging));
		TestEqual(TEXT("...no dodge cooldown either"), Hero->GetELAbilitySystem()->GetCooldownRemaining(GameplayTags_AF::CooldownDodge), 0.0f);
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
