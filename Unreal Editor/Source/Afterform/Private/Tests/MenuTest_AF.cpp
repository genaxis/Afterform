// The game's menu (task PRG-11) and saves without a limit (decision of 2026-11-02), in Play In Editor on the Interworld.
// Everything is written to the test files (Afterform.Save.TestSlots), never to a real save.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Core/Language_AF.h"
#include "Core/PlayerController_AF.h"
#include "Core/RunSubsystem_AF.h"
#include "Core/SaveData_AF.h"
#include "Core/SaveSubsystem_AF.h"
#include "Engine/Engine.h"
#include "HAL/IConsoleManager.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"

namespace MenuTestUtils_AF
{
	/** Returns the running PIE world, if any. */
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

	/** The controller of the first player. */
	static APlayerController_AF* GetController()
	{
		UWorld* World = GetPlayWorld();
		return World ? Cast<APlayerController_AF>(World->GetFirstPlayerController()) : nullptr;
	}

	/** Removes every test save of the slots a test may touch. */
	static void ClearTestSaves()
	{
		for (int32 Slot = 1; Slot <= 20; ++Slot)
		{
			SaveFiles_AF::DeleteAll(SaveFiles_AF::GetProfileName(Slot));
			SaveFiles_AF::DeleteAll(SaveFiles_AF::GetRunName(Slot));
		}
		SaveFiles_AF::DeleteAll(SaveFiles_AF::GetIndexName());
		SaveFiles_AF::DeleteAll(SaveFiles_AF::GetSettingsName());
	}
}

using namespace MenuTestUtils_AF;

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FMenuStep_AF, TFunction<void()>, Step);
bool FMenuStep_AF::Update()
{
	Step();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSaveUnlimitedTest_AF, "Deep.Save.Unlimited",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSaveUnlimitedTest_AF::RunTest(const FString& Parameters)
{
	// The files are the truth: any slot number is found, the backups and temporary copies are not saves.
	IConsoleVariable* TestSlots = IConsoleManager::Get().FindConsoleVariable(TEXT("Afterform.Save.TestSlots"));
	TestSlots->Set(1);
	ClearTestSaves();
	for (const int32 Slot : { 1, 2, 7, 12 })
	{
		UProfileSave_AF* Profile = NewObject<UProfileSave_AF>();
		Profile->ProfileId = FString::Printf(TEXT("Slot%d"), Slot);
		FSaveHeader_AF Header = SaveFiles_AF::MakeHeader(TEXT("ProfileSave"), Profile->ProfileId);
		SaveFiles_AF::WriteAtomic(SaveFiles_AF::GetProfileName(Slot), Profile, Header);
		// A second write leaves a backup copy next to the main file.
		SaveFiles_AF::WriteAtomic(SaveFiles_AF::GetProfileName(Slot), Profile, Header);
	}
	const TArray<int32> Found = SaveFiles_AF::FindProfileSlots();
	TestEqual(TEXT("Four saves are found"), Found.Num(), 4);
	TestTrue(TEXT("Slots 1, 2, 7 and 12, in order"), Found == TArray<int32>({ 1, 2, 7, 12 }));
	ClearTestSaves();
	TestSlots->Set(0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMenuTest_AF, "Afterform.Map.Menu",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMenuTest_AF::RunTest(const FString& Parameters)
{
	IConsoleVariable* TestSlots = IConsoleManager::Get().FindConsoleVariable(TEXT("Afterform.Save.TestSlots"));
	TestSlots->Set(1);
	ClearTestSaves();

	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_Interworld")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));

	ADD_LATENT_AUTOMATION_COMMAND(FMenuStep_AF([this]()
	{
		APlayerController_AF* Controller = GetController();
		USaveSubsystem_AF* Save = USaveSubsystem_AF::Get(Controller);
		if (!TestNotNull(TEXT("Controller"), Controller) || !TestNotNull(TEXT("Save subsystem"), Save))
		{
			return;
		}
		TestFalse(TEXT("Tests start without the main menu"), Controller->GetMenu().IsOpen());

		// More saves than the old three slots; a removed number is not given out again at once.
		TArray<int32> Slots;
		for (int32 Index = 0; Index < 5; ++Index)
		{
			Slots.Add(Save->CreateProfile());
		}
		TestTrue(TEXT("Five new saves take slots 1 to 5"), Slots == TArray<int32>({ 1, 2, 3, 4, 5 }));
		TestEqual(TEXT("The list holds five saves"), Save->GetProfiles().Num(), 5);
		TestEqual(TEXT("The newest save opens"), Save->GetActiveSlot(), 5);
		Save->DeleteProfile(3);
		TestEqual(TEXT("A removed save leaves the list"), Save->GetProfiles().Num(), 4);
		TestFalse(TEXT("Its file is gone"), SaveFiles_AF::FindProfileSlots().Contains(3));
		TestEqual(TEXT("The next new save takes slot 6"), Save->CreateProfile(), 6);
		Save->DeleteProfile(6);
		TestEqual(TEXT("Removing the open save opens the newest other one"), Save->GetActiveSlot(), 5);

		// The main menu: its lines, the pause it brings, the pages behind it.
		Controller->OpenMenu(EMenuPage_AF::Title);
		TestEqual(TEXT("The main menu has five lines (profiles and keys live on their own pages)"), Controller->GetMenu().GetItems().Num(), 5);
		TestTrue(TEXT("Continue is open when saves exist"), Controller->GetMenu().GetItems()[0].bEnabled);
		TestTrue(TEXT("The menu pauses single player"), Controller->IsPaused());
		Controller->RunMenuLine(1);
		TestTrue(TEXT("Profiles opens the list of profiles"), Controller->GetMenu().GetPage() == EMenuPage_AF::Saves);
		TestEqual(TEXT("The list shows four profiles, Create a profile and Back"), Controller->GetMenu().GetItems().Num(), 6);
		// A profile's page: choose, statistics, achievements, rename, remove (owner, 2026-11-09).
		Controller->RunMenuLine(0);
		TestTrue(TEXT("A profile line opens its page"), Controller->GetMenu().GetPage() == EMenuPage_AF::Profile);
		TestTrue(TEXT("The page chooses the profile first"), Controller->GetMenu().GetItems()[0].Command == EMenuCommand_AF::ChooseProfile);
		TestTrue(TEXT("The page lists statistics"), Controller->GetMenu().GetItems().Num() > 10);
		Controller->OpenMenu(Controller->GetMenu().GetParentPage());
		Controller->OpenMenu(Controller->GetMenu().GetParentPage());
		TestTrue(TEXT("Back returns to the main menu"), Controller->GetMenu().GetPage() == EMenuPage_AF::Title);
		Controller->RunMenuLine(3);
		TestTrue(TEXT("Settings open"), Controller->GetMenu().GetPage() == EMenuPage_AF::Settings);
		TestEqual(TEXT("Settings have five tabs"), Controller->GetMenu().GetTabCount(), 5);
		Controller->GetMenu().SetTab(2, Controller);
		IConsoleVariable* Numbers = IConsoleManager::Get().FindConsoleVariable(TEXT("Afterform.DamageNumbers"));
		const int32 Before = Numbers->GetInt();
		Controller->RunMenuLine(2);
		TestEqual(TEXT("Choosing a setting's line only picks it (the arrows change it)"), Numbers->GetInt(), Before);
		Controller->RunMenuLine(2, 1);
		TestNotEqual(TEXT("A setting of the Interface tab changes with the arrows"), Numbers->GetInt(), Before);
		Controller->RunMenuLine(2, 1);
		TestEqual(TEXT("And back"), Numbers->GetInt(), Before);
		TestFalse(TEXT("The language line carries a flag"), Controller->GetMenu().GetItems()[0].Flag.IsEmpty());

		// The keys live in the settings (owner, 2026-11-15): the first line of the Controls tab opens them, Back returns to the settings.
		Controller->GetMenu().SetTab(1, Controller);
		Controller->RunMenuLine(0);
		TestTrue(TEXT("The Controls tab opens the key reference"), Controller->GetMenu().GetPage() == EMenuPage_AF::Controls);
		TestTrue(TEXT("...and the reference goes back to the settings"), Controller->GetMenu().GetParentPage() == EMenuPage_AF::Settings);
		Controller->OpenMenu(EMenuPage_AF::Settings);

		// Sliders: the dead zone runs 0-100%, the stick camera speed 0-200% (owner, 2026-11-09).
		Controller->GetMenu().SetTab(1, Controller);
		IConsoleVariable* DeadZone = IConsoleManager::Get().FindConsoleVariable(TEXT("Afterform.Pad.DeadZone"));
		IConsoleVariable* LookSpeed = IConsoleManager::Get().FindConsoleVariable(TEXT("Afterform.Pad.LookSpeed"));
		const float DeadZoneBefore = DeadZone->GetFloat();
		const float LookBefore = LookSpeed->GetFloat();
		TestTrue(TEXT("The dead zone is a slider"), Controller->GetMenu().GetItems()[2].bSlider && Controller->GetMenu().GetItems()[3].bSlider);
		MenuSettings_AF::SetFraction(EMenuCommand_AF::PadDeadZone, 1.0f, Controller);
		TestEqual(TEXT("The dead zone reaches 100%"), DeadZone->GetFloat(), 1.0f);
		MenuSettings_AF::SetFraction(EMenuCommand_AF::PadDeadZone, 0.0f, Controller);
		TestEqual(TEXT("...and 0%"), DeadZone->GetFloat(), 0.0f);
		MenuSettings_AF::SetFraction(EMenuCommand_AF::PadLookSpeed, 1.0f, Controller);
		TestEqual(TEXT("The stick camera speed reaches 200%"), LookSpeed->GetFloat(), 2.0f);
		// The mouse moves a slider by 1% (owner, 2026-11-09); an arrow then lands on the next whole step that way.
		MenuSettings_AF::SetFraction(EMenuCommand_AF::PadDeadZone, 0.373f, Controller);
		TestTrue(TEXT("The mouse sets the dead zone to 37%"), FMath::IsNearlyEqual(DeadZone->GetFloat(), 0.37f, 0.001f));
		MenuSettings_AF::Change(EMenuCommand_AF::PadDeadZone, 1, Controller);
		TestTrue(TEXT("The right arrow goes on to 40%"), FMath::IsNearlyEqual(DeadZone->GetFloat(), 0.40f, 0.001f));
		MenuSettings_AF::SetFraction(EMenuCommand_AF::PadDeadZone, 0.373f, Controller);
		MenuSettings_AF::Change(EMenuCommand_AF::PadDeadZone, -1, Controller);
		TestTrue(TEXT("The left arrow goes back to 35%"), FMath::IsNearlyEqual(DeadZone->GetFloat(), 0.35f, 0.001f));
		// A slider is its whole line, and the mouse drags it while the button is held (owner, 2026-11-12): the drag used to end
		// with the press, because the menu eats the press and the game never saw the button down.
		const FBox2D Bar(FVector2D(100.0f, 0.0f), FVector2D(300.0f, 20.0f));
		TestTrue(TEXT("A slider follows a held mouse button"), Controller->TestDragSlider(2, Bar, 150.0f, 250.0f));
		TestTrue(TEXT("...to where the mouse stopped (75%)"), FMath::IsNearlyEqual(DeadZone->GetFloat(), 0.75f, 0.011f));
		DeadZone->Set(DeadZoneBefore, ECVF_SetByConsole);
		LookSpeed->Set(LookBefore, ECVF_SetByConsole);

		// Every setting says what it does (Left Alt over its line).
		for (int32 Tab = 0; Tab < Controller->GetMenu().GetTabCount(); ++Tab)
		{
			Controller->GetMenu().SetTab(Tab, Controller);
			for (const FMenuItem_AF& Item : Controller->GetMenu().GetItems())
			{
				TestTrue(FString::Printf(TEXT("The setting '%s' explains itself"), *Item.Label.ToString()), !Item.bAdjustable || !Item.Help.IsEmpty());
			}
		}
		Controller->GetMenu().SetTab(1, Controller);

		// The wheel never changes the pick of a short page (it fought the mouse).
		const int32 Picked = Controller->GetMenu().GetSelected();
		Controller->GetMenu().Scroll(1);
		TestEqual(TEXT("The wheel leaves the pick of a short page"), Controller->GetMenu().GetSelected(), Picked);

		// A new profile is named on the Profiles page and only made, not played (owner, 2026-11-09); the chosen one stays chosen.
		Controller->OpenMenu(EMenuPage_AF::Saves);
		const int32 Chosen = Save->GetActiveSlot();
		Controller->RunMenuLine(Controller->GetMenu().GetItems().Num() - 2);
		TestTrue(TEXT("Create a profile asks for a nickname"), Controller->GetMenu().GetPage() == EMenuPage_AF::NewProfile);
		Controller->GetMenu().StartName(TEXT(""), false);
		for (const TCHAR Letter : FString(TEXT("Mira 02")))
		{
			Controller->HandleMenuChar(Letter);
		}
		Controller->RunMenuLine(1);
		TestTrue(TEXT("Creating returns to the list of profiles"), Controller->GetMenu().GetPage() == EMenuPage_AF::Saves);
		TestEqual(TEXT("The chosen profile stays chosen"), Save->GetActiveSlot(), Chosen);
		TestEqual(TEXT("The list grew by one"), Controller->GetMenu().GetItems().Num(), 7);
		const FMenuItem_AF& Made = Controller->GetMenu().GetItems()[Controller->GetMenu().GetSelected()];
		TestEqual(TEXT("The new profile is picked in the list"), Made.Label.ToString(), FString(TEXT("Mira 02")));
		Save->DeleteProfile(Made.Slot);
		TestEqual(TEXT("Removing it keeps the chosen one"), Save->GetActiveSlot(), Chosen);

		// The nickname is what the others see; statistics and achievements count.
		Controller->GetMenu().StartName(TEXT(""), false);
		Controller->GetMenu().Open(EMenuPage_AF::NewProfile, Controller);
		for (const TCHAR Letter : FString(TEXT("Hans 01")))
		{
			Controller->HandleMenuChar(Letter);
		}
		TestEqual(TEXT("The typed nickname"), Controller->GetMenu().GetTypedName(), FString(TEXT("Hans 01")));
		TestEqual(TEXT("A nickname is cleaned"), USaveSubsystem_AF::CleanNickname(TEXT("  <Ab>  c!")), FString(TEXT("Ab c")));
		const int32 Named = Save->CreateProfile(TEXT("Hans 01"));
		TestEqual(TEXT("The new profile carries its nickname"), Save->GetNickname(), FString(TEXT("Hans 01")));
		const TArray<const FAchievement_AF*> Earned = Save->AddStat(EStat_AF::EnemyDefeated);
		TestEqual(TEXT("The first defeated enemy gives one achievement"), Earned.Num(), 1);
		if (Earned.Num() == 1)
		{
			TestEqual(TEXT("The saved achievement keeps its ID"), Earned[0]->Id, FName(TEXT("FirstStrike")));
		}
		TestEqual(TEXT("Enemy progress comes from the configured counter"),
			Achievements_AF::GetProgress(Save->GetProfile(), FName(TEXT("HundredForms"))), 1);
		Save->AddStat(EStat_AF::BossDefeated);
		TestEqual(TEXT("A boss counts as an enemy too"), Save->GetProfile()->Stats.EnemiesDefeated, 2);
		Save->FlushStats();
		Save->DeleteProfile(Named);

		// Playing the save already open only closes the menu.
		Controller->OpenMenu(EMenuPage_AF::Title);
		Controller->RunMenuLine(0);
		TestFalse(TEXT("Continue with the open save closes the menu"), Controller->GetMenu().IsOpen());
		TestFalse(TEXT("And the game goes on"), Controller->IsPaused());
		TestTrue(TEXT("The main menu counts as passed"), Save->IsTitleDone());

		// Esc in the game: the pause menu, and Esc again closes it.
		Controller->OpenMenu(EMenuPage_AF::Pause);
		TestTrue(TEXT("Pause menu open"), Controller->GetMenu().GetPage() == EMenuPage_AF::Pause);
		Controller->OpenMenu(Controller->GetMenu().GetParentPage());
		TestFalse(TEXT("Esc closes the pause menu"), Controller->GetMenu().IsOpen());

		// The language through the menu's own line (owner, 2026-11-09: the line said Russian, the texts stayed English).
		Controller->OpenMenu(EMenuPage_AF::Title);
		Controller->RunMenuLine(3);
		Controller->GetMenu().SetTab(2, Controller);
		TestTrue(TEXT("The Interface tab starts with the language"), Controller->GetMenu().GetItems()[0].Command == EMenuCommand_AF::Language);
		Controller->RunMenuLine(0, 1);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FMenuStep_AF([this]()
	{
		APlayerController_AF* Controller = GetController();
		if (!TestNotNull(TEXT("Controller"), Controller))
		{
			return;
		}
		TestEqual(TEXT("The language is Russian"), Language_AF::GetLanguage(), FString(TEXT("ru")));
		TestEqual(TEXT("The page's own title turned Russian"), Controller->GetMenu().GetTitle().ToString(), FString(TEXT("\u041d\u0430\u0441\u0442\u0440\u043e\u0439\u043a\u0438")));
		TestEqual(TEXT("The flag follows the language"), Controller->GetMenu().GetItems()[0].Flag, FString(TEXT("ru")));
		Controller->RunMenuLine(0, 1);
		// The line tells the new language at once, while the engine still loads its texts.
		TestEqual(TEXT("The line says English right after the press"), Controller->GetMenu().GetItems()[0].Value.ToString(), FString(TEXT("English")));
		TestEqual(TEXT("The flag is English right after the press"), Controller->GetMenu().GetItems()[0].Flag, FString(TEXT("en")));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FMenuStep_AF([this]()
	{
		APlayerController_AF* Controller = GetController();
		if (!TestNotNull(TEXT("Controller"), Controller))
		{
			return;
		}
		TestEqual(TEXT("Back to English"), Language_AF::GetLanguage(), FString(TEXT("en")));
		TestEqual(TEXT("The title is English again"), Controller->GetMenu().GetTitle().ToString(), FString(TEXT("Settings")));
		Controller->OpenMenu(EMenuPage_AF::None);
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FMenuStep_AF([TestSlots]()
	{
		ClearTestSaves();
		TestSlots->Set(0);
	}));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
