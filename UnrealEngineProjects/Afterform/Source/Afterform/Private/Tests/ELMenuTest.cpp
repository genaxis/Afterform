// The game's menu (task PRG-11) and saves without a limit (decision of 2026-11-02), in Play In Editor on the Interworld.
// Everything is written to the test files (Afterform.Save.TestSlots), never to a real save.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Core/ELPlayerController.h"
#include "Core/ELRunSubsystem.h"
#include "Core/ELSaveData.h"
#include "Core/ELSaveSubsystem.h"
#include "Engine/Engine.h"
#include "HAL/IConsoleManager.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"

namespace ELMenuTestUtils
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
	static AELPlayerController* GetController()
	{
		UWorld* World = GetPlayWorld();
		return World ? Cast<AELPlayerController>(World->GetFirstPlayerController()) : nullptr;
	}

	/** Removes every test save of the slots a test may touch. */
	static void ClearTestSaves()
	{
		for (int32 Slot = 1; Slot <= 20; ++Slot)
		{
			ELSaveFiles::DeleteAll(ELSaveFiles::GetProfileName(Slot));
			ELSaveFiles::DeleteAll(ELSaveFiles::GetRunName(Slot));
		}
		ELSaveFiles::DeleteAll(ELSaveFiles::GetIndexName());
		ELSaveFiles::DeleteAll(ELSaveFiles::GetSettingsName());
	}
}

using namespace ELMenuTestUtils;

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FELMenuStep, TFunction<void()>, Step);
bool FELMenuStep::Update()
{
	Step();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FELSaveUnlimitedTest, "Afterform.Save.Unlimited",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FELSaveUnlimitedTest::RunTest(const FString& Parameters)
{
	// The files are the truth: any slot number is found, the backups and temporary copies are not saves.
	IConsoleVariable* TestSlots = IConsoleManager::Get().FindConsoleVariable(TEXT("Afterform.Save.TestSlots"));
	TestSlots->Set(1);
	ClearTestSaves();
	for (const int32 Slot : { 1, 2, 7, 12 })
	{
		UELProfileSave* Profile = NewObject<UELProfileSave>();
		Profile->ProfileId = FString::Printf(TEXT("Slot%d"), Slot);
		FELSaveHeader Header = ELSaveFiles::MakeHeader(TEXT("ProfileSave"), Profile->ProfileId);
		ELSaveFiles::WriteAtomic(ELSaveFiles::GetProfileName(Slot), Profile, Header);
		// A second write leaves a backup copy next to the main file.
		ELSaveFiles::WriteAtomic(ELSaveFiles::GetProfileName(Slot), Profile, Header);
	}
	const TArray<int32> Found = ELSaveFiles::FindProfileSlots();
	TestEqual(TEXT("Four saves are found"), Found.Num(), 4);
	TestTrue(TEXT("Slots 1, 2, 7 and 12, in order"), Found == TArray<int32>({ 1, 2, 7, 12 }));
	ClearTestSaves();
	TestSlots->Set(0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FELMenuTest, "Afterform.Map.Menu",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FELMenuTest::RunTest(const FString& Parameters)
{
	IConsoleVariable* TestSlots = IConsoleManager::Get().FindConsoleVariable(TEXT("Afterform.Save.TestSlots"));
	TestSlots->Set(1);
	ClearTestSaves();

	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_ELInterworld")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));

	ADD_LATENT_AUTOMATION_COMMAND(FELMenuStep([this]()
	{
		AELPlayerController* Controller = GetController();
		UELSaveSubsystem* Save = UELSaveSubsystem::Get(Controller);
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
		TestFalse(TEXT("Its file is gone"), ELSaveFiles::FindProfileSlots().Contains(3));
		TestEqual(TEXT("The next new save takes slot 6"), Save->CreateProfile(), 6);
		Save->DeleteProfile(6);
		TestEqual(TEXT("Removing the open save opens the newest other one"), Save->GetActiveSlot(), 5);

		// The main menu: its lines, the pause it brings, the pages behind it.
		Controller->OpenMenu(EELMenuPage::Title);
		TestEqual(TEXT("The main menu has seven lines"), Controller->GetMenu().GetItems().Num(), 7);
		TestTrue(TEXT("Continue is open when saves exist"), Controller->GetMenu().GetItems()[0].bEnabled);
		TestTrue(TEXT("The menu pauses single player"), Controller->IsPaused());
		Controller->RunMenuLine(2);
		TestTrue(TEXT("Load game opens the list of saves"), Controller->GetMenu().GetPage() == EELMenuPage::Saves);
		TestEqual(TEXT("The list shows four saves and Back"), Controller->GetMenu().GetItems().Num(), 5);
		Controller->OpenMenu(Controller->GetMenu().GetParentPage());
		TestTrue(TEXT("Back returns to the main menu"), Controller->GetMenu().GetPage() == EELMenuPage::Title);
		Controller->RunMenuLine(4);
		TestTrue(TEXT("Settings open"), Controller->GetMenu().GetPage() == EELMenuPage::Settings);
		IConsoleVariable* Numbers = IConsoleManager::Get().FindConsoleVariable(TEXT("Afterform.DamageNumbers"));
		const int32 Before = Numbers->GetInt();
		Controller->RunMenuLine(6, 1);
		TestNotEqual(TEXT("A setting changes with the arrows"), Numbers->GetInt(), Before);
		Controller->RunMenuLine(6, 1);
		TestEqual(TEXT("And back"), Numbers->GetInt(), Before);

		// Playing the save already open only closes the menu.
		Controller->OpenMenu(EELMenuPage::Title);
		Controller->RunMenuLine(0);
		TestFalse(TEXT("Continue with the open save closes the menu"), Controller->GetMenu().IsOpen());
		TestFalse(TEXT("And the game goes on"), Controller->IsPaused());
		TestTrue(TEXT("The main menu counts as passed"), Save->IsTitleDone());

		// Esc in the game: the pause menu, and Esc again closes it.
		Controller->OpenMenu(EELMenuPage::Pause);
		TestTrue(TEXT("Pause menu open"), Controller->GetMenu().GetPage() == EELMenuPage::Pause);
		Controller->OpenMenu(Controller->GetMenu().GetParentPage());
		TestFalse(TEXT("Esc closes the pause menu"), Controller->GetMenu().IsOpen());
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FELMenuStep([TestSlots]()
	{
		ClearTestSaves();
		TestSlots->Set(0);
	}));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
