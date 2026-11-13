// LOC-02/03: the Russian texts of the game reach every kind of source (code, the Return Tree table, data assets) and come back
// to English when the preview ends. Needs Content/Localization/Game/ru/Game.locres (Utilities/Localize.ps1).

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Characters/CharacterData_AF.h"
#include "Core/Artifacts_AF.h"
#include "Core/ReturnTree_AF.h"
#include "Internationalization/TextLocalizationManager.h"
#include "Tests/AutomationCommon.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLocalizationTest_AF, "Afterform.Loc.Russian",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace LocalizationTestUtils_AF
{
	/** True when the text has at least one Russian letter. */
	static bool HasCyrillic(const FString& Text)
	{
		for (const TCHAR Letter : Text)
		{
			if ((Letter >= 0x0410 && Letter <= 0x044F) || Letter == 0x0401 || Letter == 0x0451)
			{
				return true;
			}
		}
		return false;
	}

	/** Seconds a language switch may take: the editor loads the texts in the background. */
	static constexpr double SwitchTime = 10.0;
}

bool FLocalizationTest_AF::RunTest(const FString& Parameters)
{
	using namespace LocalizationTestUtils_AF;
	const UEnemyData_AF* Worker = LoadObject<UEnemyData_AF>(nullptr, TEXT("/Game/Afterform/Data/Enemies/DA_EnemyChainWorker.DA_EnemyChainWorker"));
	const UHeroData_AF* Lancer = LoadObject<UHeroData_AF>(nullptr, TEXT("/Game/Afterform/Data/Heroes/DA_HeroLancer.DA_HeroLancer"));
	const FTreeNode_AF* Node = ReturnTree_AF::Find(TEXT("RT_HANS_A02"));
	if (!TestNotNull(TEXT("Chain Worker data"), Worker) || !TestNotNull(TEXT("Lancer data"), Lancer) || !TestNotNull(TEXT("Return Tree node"), Node))
	{
		return false;
	}
	const FText Message = NSLOCTEXT("Afterform", "SwitchDone", "You are now {0}.");
	TestEqual(TEXT("English before the preview"), Message.ToString(), FString(TEXT("You are now {0}.")));

	// The switch lands a few frames later: wait until a text of the code reads Russian.
	FTextLocalizationManager::Get().EnableGameLocalizationPreview(TEXT("ru"));
	const double Start = FPlatformTime::Seconds();
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Message, Start]()
	{
		return HasCyrillic(Message.ToString()) || FPlatformTime::Seconds() - Start > SwitchTime;
	}));
	// When the preview ended: the wait for English counts from then.
	const TSharedRef<double> BackStart = MakeShared<double>(0.0);
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Message, Worker, Lancer, Node, BackStart]()
	{
		// Code, the generated tree table, a data asset written by Python, a hero card and the artifact table.
		TestEqual(TEXT("A message of the code"), Message.ToString(), FString(TEXT("Теперь вы: {0}.")));
		TestEqual(TEXT("A node of the Return Tree"), Node->Name.ToString(), FString(TEXT("Вес Павшего Клинка")));
		TestEqual(TEXT("An enemy name from its data asset"), Worker->DisplayName.ToString(), FString(TEXT("Цепной Рабочий")));
		TestTrue(TEXT("A hero card from its data asset: ") + Lancer->Style.ToString(), HasCyrillic(Lancer->Style.ToString()));
		TestTrue(TEXT("An artifact name"), HasCyrillic(Artifacts_AF::GetInfo(EArtifact_AF::BrokenHalo).Name.ToString()));
		// Arguments survive the translation.
		const FString Formatted = FText::Format(NSLOCTEXT("AfterformHUD", "OfferPrice", "Price: {0} Echoes"), 120).ToString();
		TestEqual(TEXT("A formatted price"), Formatted, FString(TEXT("Цена: 120 Отголосков")));
		FTextLocalizationManager::Get().DisableGameLocalizationPreview();
		*BackStart = FPlatformTime::Seconds();
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Worker, BackStart]()
	{
		return !HasCyrillic(Worker->DisplayName.ToString()) || FPlatformTime::Seconds() - *BackStart > SwitchTime;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Message, Worker]()
	{
		TestEqual(TEXT("English after the preview"), Worker->DisplayName.ToString(), FString(TEXT("Chain Worker")));
		TestEqual(TEXT("A message of the code after the preview"), Message.ToString(), FString(TEXT("You are now {0}.")));
		return true;
	}));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
