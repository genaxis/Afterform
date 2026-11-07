// The controls reference (GDD 21.15 / 21.16) in Play In Editor: five pages built from the hero's real input layout and
// abilities, F2 opens it and pauses single player, its keys turn the pages and never reach the hero, F2 closes it.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "Characters/ELHeroCharacter.h"
#include "Core/ELGameplayTags.h"
#include "Core/ELPlayerController.h"
#include "Engine/Engine.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "UI/ELControlsReference.h"

namespace ELControlsTestUtils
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

	static AELPlayerController* GetPlayerController()
	{
		UWorld* World = GetPlayWorld();
		return World ? Cast<AELPlayerController>(World->GetFirstPlayerController()) : nullptr;
	}

	static AELHeroCharacter* GetHero()
	{
		AELPlayerController* PlayerController = GetPlayerController();
		return PlayerController ? Cast<AELHeroCharacter>(PlayerController->GetPawn()) : nullptr;
	}

	/** A real key press through the player controller. */
	static void PressKey(const FKey& Key)
	{
		if (AELPlayerController* PlayerController = GetPlayerController())
		{
			PlayerController->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Pressed, 1.0f));
			PlayerController->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Released, 0.0f));
		}
	}

	/** The row of a page whose action text contains Text, or null. */
	static const FELControlsRow* FindRow(const FELControlsPage& Page, const TCHAR* Text)
	{
		return Page.Rows.FindByPredicate([Text](const FELControlsRow& Row) { return Row.Action.Contains(Text); });
	}
}

using namespace ELControlsTestUtils;

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FELControlsStep, TFunction<void()>, Step);
bool FELControlsStep::Update()
{
	Step();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FELControlsReferenceTest, "Afterform.Map.ControlsReference",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FELControlsReferenceTest::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_ELTestArena")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));

	// The pages read the real layout and Hans's abilities.
	ADD_LATENT_AUTOMATION_COMMAND(FELControlsStep([this]()
	{
		const AELHeroCharacter* Hero = GetHero();
		if (!TestNotNull(TEXT("A hero is playing"), Hero) || !TestNotNull(TEXT("It has its input layout"), Hero->GetInputConfig()))
		{
			return;
		}
		const TArray<FELControlsPage> Pages = ELControlsReference::BuildPages(Hero);
		if (!TestEqual(TEXT("Five pages: movement, combat, team and world, menus, gamepad"), Pages.Num(), ELControlsReference::PageCount))
		{
			return;
		}
		const FELControlsRow* Move = FindRow(Pages[0], TEXT("Move"));
		TestTrue(TEXT("Movement: W A S D"), Move && Move->Keys == TEXT("W A S D"));
		const FELControlsRow* Dash = FindRow(Pages[0], TEXT("Dash"));
		TestTrue(TEXT("Movement: Shift dashes, the run builds up by itself"), Dash && Dash->Keys == TEXT("Shift") && Dash->Action.Contains(TEXT("run")));
		TestNotNull(TEXT("Movement: the slide has its row"), FindRow(Pages[0], TEXT("Slide")));
		const FELControlsRow* Dodge = FindRow(Pages[0], TEXT("Dodge"));
		TestTrue(TEXT("Movement: E is the dodge, in general words"), Dodge && Dodge->Keys == TEXT("E") && !Dodge->Action.Contains(TEXT("Iron Roll")));

		// General words for every hero (owner, 2026-11-07): no names of Hans's skills here.
		const FELControlsRow* Heavy = FindRow(Pages[1], TEXT("Heavy attack"));
		TestTrue(TEXT("Combat: hold LMB = heavy attack"), Heavy && Heavy->Keys == TEXT("Hold LMB") && !Heavy->Action.Contains(TEXT("Heavy Strike")));
		const FELControlsRow* Skill = FindRow(Pages[1], TEXT("First skill"));
		TestTrue(TEXT("Combat: Q = the first skill"), Skill && Skill->Keys == TEXT("Q") && !Skill->Action.Contains(TEXT("Anvil Strike")));
		const FELControlsRow* Ultimate = FindRow(Pages[1], TEXT("Awakening"));
		TestTrue(TEXT("Combat: Z = the Awakening"), Ultimate && Ultimate->Keys == TEXT("Z") && !Ultimate->Action.Contains(TEXT("Grace of the Fall")));

		const FELControlsRow* Ping = FindRow(Pages[2], TEXT("Ping"));
		TestTrue(TEXT("Team: MMB pings"), Ping && Ping->Keys == TEXT("MMB"));
		for (const FELControlsPage& Page : Pages)
		{
			for (const FELControlsRow& Row : Page.Rows)
			{
				TestFalse(FString::Printf(TEXT("Nothing unfinished is listed (%s)"), *Row.Action), Row.bPlanned || Row.Action.Contains(TEXT("not in the prototype")));
			}
		}
		// The Xbox page has every action on a button.
		const FELControlsRow* Jump = FindRow(Pages[4], TEXT("Jump"));
		TestTrue(TEXT("Gamepad: A jumps"), Jump && Jump->Keys == TEXT("A"));
		const FELControlsRow* PadUltimate = FindRow(Pages[4], TEXT("Awakening"));
		TestTrue(TEXT("Gamepad: Y is the Awakening"), PadUltimate && PadUltimate->Keys == TEXT("Y"));
		const FELControlsRow* PadSkill = FindRow(Pages[4], TEXT("Second skill"));
		TestTrue(TEXT("Gamepad: LB is the second skill"), PadSkill && PadSkill->Keys == TEXT("LB"));
		TestEqual(TEXT("Gamepad name of Hold LMB"), ELControlsReference::GamepadKeys(Hero->GetInputConfig(), TEXT("Hold LMB")), FString(TEXT("Hold RT")));
		TestEqual(TEXT("Gamepad name of F2"), ELControlsReference::GamepadKeys(Hero->GetInputConfig(), TEXT("F2")), FString(TEXT("View")));
	}));

	// F2 opens the reference and pauses; its keys turn pages; E does not reach the hero.
	ADD_LATENT_AUTOMATION_COMMAND(FELControlsStep([this]()
	{
		AELPlayerController* PlayerController = GetPlayerController();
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
	ADD_LATENT_AUTOMATION_COMMAND(FELControlsStep([this]()
	{
		AELPlayerController* PlayerController = GetPlayerController();
		AELHeroCharacter* Hero = GetHero();
		if (!PlayerController || !Hero)
		{
			return;
		}
		PressKey(EKeys::F2);
		TestFalse(TEXT("F2 closes it"), PlayerController->IsControlsOpen());
		TestFalse(TEXT("...and the game runs again"), PlayerController->IsPaused());
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FELControlsStep([this]()
	{
		AELHeroCharacter* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		TestFalse(TEXT("E pressed in the reference did not make the hero dodge"), Hero->HasGameplayTag(ELGameplayTags::StateDodging));
		TestEqual(TEXT("...no dodge cooldown either"), Hero->GetELAbilitySystem()->GetCooldownRemaining(ELGameplayTags::CooldownDodge), 0.0f);
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
