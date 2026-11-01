// Saves (GDD 23, task PRG-07). Afterform.Save.Files checks the files themselves: copies, damage, an unfinished write, a later version,
// the migration. Afterform.Map.SaveResume plays what a crash does: the end of a play session stands for the end of the process, and
// the next session starts with a new game instance that knows only the files.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AbilitySystem/Attributes/ELHealthSet.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "Characters/ELEnemyCharacter.h"
#include "Characters/ELHeroCharacter.h"
#include "Core/ELDebugSubsystem.h"
#include "Core/ELGameMode.h"
#include "Core/ELPlayerState.h"
#include "Core/ELRunSubsystem.h"
#include "Core/ELSaveData.h"
#include "Core/ELSaveSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "World/ELAbyssPortal.h"
#include "World/ELDimensionGoal.h"
#include "World/ELRewardShard.h"

namespace ELSaveTestUtils
{
	/** The hub and the map of the dive. */
	static const TCHAR* HubMap = TEXT("/Game/Afterform/Maps/L_ELInterworld");
	static const TCHAR* AbyssMap = TEXT("/Game/Afterform/Maps/L_ELAbyss");

	/** What the test remembers across play sessions. */
	struct FRemembered
	{
		/** The confirmed wallet. */
		FELWallet Wallet;

		/** The confirmed artifacts. */
		TArray<EELArtifact> Artifacts;

		/** The confirmed health, 0..1. */
		float Health = 0.0f;

		/** The shop as text. */
		FString Shelves;

		/** The hero's class. */
		UClass* HeroClass = nullptr;

		/** The run file of the first attempt. */
		TArray<uint8> RunFile;
	};

	/** Turns the test files on or off. */
	static void UseTestSlots(bool bOn)
	{
		IConsoleManager::Get().FindConsoleVariable(TEXT("Afterform.Save.TestSlots"))->Set(bOn ? 1 : 0);
	}

	/** Removes every test file. */
	static void ClearTestFiles()
	{
		for (int32 Slot = 1; Slot <= ELSaveFiles::ProfileSlots; ++Slot)
		{
			ELSaveFiles::DeleteAll(ELSaveFiles::GetProfileName(Slot));
			ELSaveFiles::DeleteAll(ELSaveFiles::GetRunName(Slot));
		}
		ELSaveFiles::DeleteAll(ELSaveFiles::GetIndexName());
		ELSaveFiles::DeleteAll(ELSaveFiles::GetSettingsName());
	}

	/** Spoils one byte of a file. */
	static void Damage(const FString& Path, int32 Offset)
	{
		TArray<uint8> Bytes;
		FFileHelper::LoadFileToArray(Bytes, *Path);
		Bytes[Offset] ^= 0xFF;
		FFileHelper::SaveArrayToFile(Bytes, *Path);
	}

	/** Banked Echoes in a profile as a read gives them; -1 without data. */
	static int32 ReadEchoes(const FString& Name)
	{
		const UELProfileSave* Profile = Cast<UELProfileSave>(ELSaveFiles::ReadBest(Name, TEXT("ProfileSave")).Data);
		return Profile ? Profile->Banked.Echoes : -1;
	}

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

	/** Returns the hero of the first player. */
	static AELHeroCharacter* GetHero()
	{
		UWorld* World = GetPlayWorld();
		APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
		return PlayerController ? Cast<AELHeroCharacter>(PlayerController->GetPawn()) : nullptr;
	}

	/** Returns the player state of the first player. */
	static AELPlayerState* GetPlayer()
	{
		AELHeroCharacter* Hero = GetHero();
		return Hero ? Hero->GetPlayerState<AELPlayerState>() : nullptr;
	}

	/** Returns the attempt of the running game. */
	static UELRunSubsystem* GetRun()
	{
		return UELRunSubsystem::Get(GetPlayWorld());
	}

	/** Returns the goal of the map. */
	static AELDimensionGoal* GetGoal()
	{
		UWorld* World = GetPlayWorld();
		for (TActorIterator<AELDimensionGoal> It(World); World && It; ++It)
		{
			return *It;
		}
		return nullptr;
	}

	/** Finds an open portal by what it does. */
	static AELAbyssPortal* FindPortal(EELPortalAction Action)
	{
		UWorld* World = GetPlayWorld();
		for (TActorIterator<AELAbyssPortal> It(World); World && It; ++It)
		{
			if (It->GetSpec().Action == Action && It->GetState() == EELPortalState::Active)
			{
				return *It;
			}
		}
		return nullptr;
	}

	/** Finds the shards of the map that pass a test. */
	static TArray<AELRewardShard*> FindShards(TFunction<bool(const FELOffer&)> Test)
	{
		TArray<AELRewardShard*> Found;
		UWorld* World = GetPlayWorld();
		for (TActorIterator<AELRewardShard> It(World); World && It; ++It)
		{
			if (Test(It->GetOffer()))
			{
				Found.Add(*It);
			}
		}
		return Found;
	}

	/** True for the free choice. */
	static bool IsChoice(const FELOffer& Offer)
	{
		return Offer.bFreeChoice;
	}

	/** True for goods of the shop. */
	static bool IsGoods(const FELOffer& Offer)
	{
		return !Offer.bFreeChoice;
	}

	/** The shop as text: what stands there and for how much. */
	static FString DescribeShop()
	{
		TArray<FString> Lines;
		for (const AELRewardShard* Shard : FindShards(IsGoods))
		{
			Lines.Add(FString::Printf(TEXT("%d/%d/%d"), (int32)Shard->GetOffer().Kind, (int32)Shard->GetOffer().Artifact, Shard->GetOffer().Echoes));
		}
		Lines.Sort();
		return FString::Join(Lines, TEXT(" "));
	}

	/** Living enemies on the map. */
	static int32 CountEnemies()
	{
		int32 Count = 0;
		UWorld* World = GetPlayWorld();
		for (TActorIterator<AELEnemyCharacter> It(World); World && It; ++It)
		{
			Count += It->IsAlive() ? 1 : 0;
		}
		return Count;
	}

	/** Stands the hero at a spot. */
	static void StandAt(const FVector& Spot)
	{
		if (AELHeroCharacter* Hero = GetHero())
		{
			Hero->SetActorLocation(Spot + FVector(0.0f, 0.0f, Hero->GetSimpleCollisionHalfHeight() + 30.0f), false, nullptr, ETeleportType::TeleportPhysics);
		}
	}

	/** Uses a portal. */
	static void Use(AELAbyssPortal* Portal)
	{
		if (Portal)
		{
			Portal->bHeldByTest = true;
			StandAt(Portal->GetActorLocation() + Portal->GetActorForwardVector() * 500.0f);
		}
	}

	/** Takes a shard. */
	static void Take(AELRewardShard* Shard)
	{
		if (Shard)
		{
			Shard->bHeldByTest = true;
			StandAt(Shard->GetActorLocation());
		}
	}

	/** Lets go of every shard: a held one would sell again. */
	static void LetGo()
	{
		for (AELRewardShard* Shard : FindShards([](const FELOffer&) { return true; }))
		{
			Shard->bHeldByTest = false;
		}
	}

	/** True in a dimension whose goal is still open. */
	static bool InDimension()
	{
		const AELDimensionGoal* Goal = GetGoal();
		return GetHero() && Goal && Goal->GetPhase() == EELGoalPhase::Hunting;
	}

	/** True on the hub with the hero standing. */
	static bool InHub()
	{
		const UWorld* World = GetPlayWorld();
		return World && GetHero() && GetPlayer() && World->GetMapName().Contains(TEXT("L_ELInterworld"));
	}
}

using namespace ELSaveTestUtils;

/** Runs a lambda once as a latent step. */
DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FELSaveStep, TFunction<void()>, Step);
bool FELSaveStep::Update()
{
	Step();
	return true;
}

/** Waits until a condition holds. */
DEFINE_LATENT_AUTOMATION_COMMAND_FOUR_PARAMETER(FELSaveWait, FAutomationTestBase*, Test, FString, What, TFunction<bool()>, Done, double, StartTime);
bool FELSaveWait::Update()
{
	if (StartTime <= 0.0)
	{
		StartTime = FPlatformTime::Seconds();
	}
	if (Done())
	{
		return true;
	}
	if (FPlatformTime::Seconds() - StartTime > 45.0)
	{
		Test->AddError(FString::Printf(TEXT("Waited too long: %s"), *What));
		return true;
	}
	return false;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FELSaveFilesTest, "Afterform.Save.Files",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FELSaveFilesTest::RunTest(const FString& Parameters)
{
	UseTestSlots(true);
	const FString Name = TEXT("FileCheck");
	ELSaveFiles::DeleteAll(Name);
	const FString MainPath = ELSaveFiles::GetPath(Name);
	const FString BackupPath = ELSaveFiles::GetPath(Name, TEXT("Backup"));
	const FString TempPath = ELSaveFiles::GetPath(Name, TEXT("Temp"));
	IFileManager& Files = IFileManager::Get();

	// Two writes: the newest in the main file, the one before it in the copy, no temp file left.
	UELProfileSave* Profile = NewObject<UELProfileSave>();
	FELSaveHeader Header = ELSaveFiles::MakeHeader(TEXT("ProfileSave"), TEXT("Owner"));
	Profile->Banked.Echoes = 100;
	TestTrue(TEXT("The first write"), ELSaveFiles::WriteAtomic(Name, Profile, Header));
	Profile->Banked.Echoes = 200;
	TestTrue(TEXT("The second write"), ELSaveFiles::WriteAtomic(Name, Profile, Header));
	TestFalse(TEXT("No temp file stays"), Files.FileExists(*TempPath));
	TestEqual(TEXT("The main file is the newest"), ReadEchoes(Name), 200);
	FELSaveRead Read = ELSaveFiles::ReadBest(Name, TEXT("ProfileSave"));
	TestTrue(TEXT("The read is plain"), Read.Result == EELSaveLoad::Loaded);
	TestEqual(TEXT("The header counts writes"), (int32)Read.Header.SaveCounter, 2);
	TestEqual(TEXT("The header keeps the owner"), Read.Header.ProfileId, FString(TEXT("Owner")));
	TestEqual(TEXT("The header keeps the schema"), Read.Header.SaveSchemaVersion, ELSaveFiles::SchemaVersion);
	TestFalse(TEXT("The header holds its hashes"), Read.Header.DataHash.IsEmpty() || Read.Header.HeaderHash.IsEmpty());
	TestTrue(TEXT("A file of another kind is not taken"), ELSaveFiles::ReadBest(Name, TEXT("RunSave")).Result == EELSaveLoad::Damaged);

	// One byte of the data, then one of the header: the copy steps in.
	const int64 Size = Files.FileSize(*MainPath);
	Damage(MainPath, (int32)Size - 8);
	Read = ELSaveFiles::ReadBest(Name, TEXT("ProfileSave"));
	TestTrue(TEXT("Damaged data: the copy is used"), Read.Result == EELSaveLoad::Restored);
	TestEqual(TEXT("Damaged data: the copy's value"), ReadEchoes(Name), 100);
	Damage(MainPath, (int32)Size - 8);
	Damage(MainPath, 40);
	TestEqual(TEXT("A damaged header: the copy's value"), ReadEchoes(Name), 100);

	// A write over a damaged main file keeps the good copy.
	Profile->Banked.Echoes = 300;
	TestTrue(TEXT("A write over a damaged file"), ELSaveFiles::WriteAtomic(Name, Profile, Header));
	FELSaveHeader CopyHeader;
	TArray<uint8> CopyBody;
	TestTrue(TEXT("The good copy stays"), ELSaveFiles::ValidateSaveData(BackupPath, CopyHeader, CopyBody) && CopyHeader.SaveCounter == 1);

	// A crash in the middle of a write leaves half a temp file: nobody reads it.
	TArray<uint8> Bytes;
	FFileHelper::LoadFileToArray(Bytes, *MainPath);
	Bytes.SetNum(Bytes.Num() / 2);
	FFileHelper::SaveArrayToFile(Bytes, *TempPath);
	TestEqual(TEXT("Half a write is ignored"), ReadEchoes(Name), 300);

	// A crash just before the last rename leaves a whole temp file and no main file: it is the newest confirmed state.
	Files.Move(*TempPath, *MainPath, true, true);
	TestEqual(TEXT("A finished temp file is used"), ReadEchoes(Name), 300);

	// With nothing good left, the files go aside; a profile never disappears silently.
	Damage(TempPath, 40);
	Damage(BackupPath, 40);
	TestTrue(TEXT("All copies damaged"), ELSaveFiles::ReadBest(Name, TEXT("ProfileSave")).Result == EELSaveLoad::Damaged);
	Files.Move(*MainPath, *TempPath, true, true);
	ELSaveFiles::SetAside(Name);
	TestTrue(TEXT("The damaged file is kept aside"), Files.FileExists(*ELSaveFiles::GetPath(Name, TEXT("Damaged"))));
	TestTrue(TEXT("After that, a clean start"), ELSaveFiles::ReadBest(Name, TEXT("ProfileSave")).Result == EELSaveLoad::Missing);

	// A later version of the game: refused, untouched.
	ELSaveFiles::DeleteAll(Name);
	FELSaveHeader LaterHeader = ELSaveFiles::MakeHeader(TEXT("ProfileSave"), TEXT("Owner"));
	LaterHeader.SaveSchemaVersion = ELSaveFiles::SchemaVersion + 1;
	ELSaveFiles::WriteAtomic(Name, Profile, LaterHeader);
	Read = ELSaveFiles::ReadBest(Name, TEXT("ProfileSave"));
	TestTrue(TEXT("A later schema is refused"), Read.Result == EELSaveLoad::TooNew && Read.Data == nullptr);
	TestTrue(TEXT("A later file stays"), Files.FileExists(*MainPath));

	// Version 1 to 2 through its one step, after a copy of the old file.
	ELSaveFiles::DeleteAll(Name);
	FELSaveHeader OldHeader = ELSaveFiles::MakeHeader(TEXT("ProfileSave"), TEXT("Owner"));
	OldHeader.SaveSchemaVersion = 1;
	Profile->Victories = 2;
	Profile->Returns = 1;
	Profile->Defeats = 4;
	Profile->AttemptsTotal = 0;
	ELSaveFiles::WriteAtomic(Name, Profile, OldHeader);
	Read = ELSaveFiles::ReadBest(Name, TEXT("ProfileSave"));
	TestTrue(TEXT("The migration runs"), ELSaveFiles::MigrateProfile(Name, Read));
	FELSaveHeader BackupHeader;
	TArray<uint8> BackupBody;
	TestTrue(TEXT("A copy of the old file comes first"), ELSaveFiles::ValidateSaveData(ELSaveFiles::GetPath(Name, TEXT("MigrationBackup")), BackupHeader, BackupBody) && BackupHeader.SaveSchemaVersion == 1);
	Read = ELSaveFiles::ReadBest(Name, TEXT("ProfileSave"));
	const UELProfileSave* Migrated = Cast<UELProfileSave>(Read.Data);
	TestEqual(TEXT("The new field is filled"), Migrated ? Migrated->AttemptsTotal : -1, 7);
	TestEqual(TEXT("The schema is current"), Read.Header.SaveSchemaVersion, ELSaveFiles::SchemaVersion);
	TestEqual(TEXT("The header names the old schema"), Read.Header.PreviousSchemaVersion, 1);
	TestTrue(TEXT("The header says it was migrated"), Read.Header.bWasMigrated);

	// A whole attempt survives the bytes: maps, enums, offers.
	UELRunSave* RunData = NewObject<UELRunSave>();
	RunData->Run.RunId = TEXT("Id");
	RunData->Run.Seed = 5;
	RunData->Run.RouteDepth = 2;
	RunData->Run.EnteredPortal.Dimension = 1;
	RunData->Run.Dimension.bGoalDone = true;
	RunData->Run.Tempo = 44;
	RunData->Run.Instability = 33.5f;
	FELOffer& Shelf = RunData->Run.Dimension.Shop.AddDefaulted_GetRef();
	Shelf.Kind = EELOfferKind::Artifact;
	Shelf.Artifact = EELArtifact::BrokenHalo;
	Shelf.bSold = true;
	FELPlayerRun& Record = RunData->Run.Players.Add(TEXT("Local"));
	Record.Wallet.Echoes = 77;
	Record.Artifacts.Add(EELArtifact::AshOfFirstReturn);
	FELSaveHeader RunHeader = ELSaveFiles::MakeHeader(TEXT("RunSave"), TEXT("Owner"));
	const FString RunName = TEXT("RunCheck");
	ELSaveFiles::WriteAtomic(RunName, RunData, RunHeader);
	const UELRunSave* RunBack = Cast<UELRunSave>(ELSaveFiles::ReadBest(RunName, TEXT("RunSave")).Data);
	if (TestNotNull(TEXT("The attempt reads back"), RunBack))
	{
		const FELPlayerRun* RecordBack = RunBack->Run.Players.Find(TEXT("Local"));
		TestEqual(TEXT("The route reads back"), RunBack->Run.EnteredPortal.Dimension, 1);
		TestEqual(TEXT("The Tempo reads back"), RunBack->Run.Tempo, 44);
		TestEqual(TEXT("Instability reads back"), RunBack->Run.Instability, 33.5f);
		TestTrue(TEXT("The shelf reads back"), RunBack->Run.Dimension.Shop.Num() == 1 && RunBack->Run.Dimension.Shop[0].bSold && RunBack->Run.Dimension.Shop[0].Artifact == EELArtifact::BrokenHalo);
		TestTrue(TEXT("The player's part reads back"), RecordBack && RecordBack->Wallet.Echoes == 77 && RecordBack->Artifacts.Contains(EELArtifact::AshOfFirstReturn));
	}

	ELSaveFiles::DeleteAll(Name);
	ELSaveFiles::DeleteAll(RunName);
	UseTestSlots(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FELSaveResumeTest, "Afterform.Map.SaveResume",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FELSaveResumeTest::RunTest(const FString& Parameters)
{
	IConsoleVariable* SeedVariable = IConsoleManager::Get().FindConsoleVariable(TEXT("Afterform.Run.Seed"));
	if (!TestNotNull(TEXT("Seed setting"), SeedVariable))
	{
		return false;
	}
	SeedVariable->Set(79);
	UseTestSlots(true);
	ClearTestFiles();
	TSharedRef<FRemembered> Memory = MakeShared<FRemembered>();

	// First launch: the dive, the goal, a free reward, a purchase, a reroll.
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(AbyssMap));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FELSaveWait(this, TEXT("the portals"), []() { return FindPortal(EELPortalAction::Enter) != nullptr; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FELSaveStep([Memory]()
	{
		Memory->HeroClass = GetHero()->GetClass();
		GetRun()->RememberHero(GetPlayer(), Memory->HeroClass);
		Use(FindPortal(EELPortalAction::Enter));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FELSaveWait(this, TEXT("a dimension"), []() { return InDimension(); }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FELSaveStep([this]()
	{
		TestTrue(TEXT("Entering a portal writes the attempt"), IFileManager::Get().FileExists(*ELSaveFiles::GetPath(ELSaveFiles::GetRunName(1))));
		GetGoal()->ExitGatherTime = 0.5f;
		if (UELDebugSubsystem* Debug = UELDebugSubsystem::Get(GetPlayWorld()))
		{
			Debug->KillAllEnemies();
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FELSaveWait(this, TEXT("the exits and the shop"), []() { return FindPortal(EELPortalAction::Return) != nullptr; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FELSaveStep([this, Memory]()
	{
		AELHeroCharacter* Hero = GetHero();
		Hero->GetELAbilitySystem()->SetNumericAttributeBase(UELHealthSet::GetHealthAttribute(), Hero->GetMaxHealth() * 0.5f);
		TArray<AELRewardShard*> Choice = FindShards(IsChoice);
		if (TestTrue(TEXT("Free offers stand"), Choice.Num() >= 3))
		{
			Take(Choice[0]);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FELSaveWait(this, TEXT("the chosen artifact"), []() { return GetPlayer() && GetPlayer()->GetArtifacts().Num() == 1; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FELSaveStep([this, Memory]()
	{
		LetGo();
		Memory->Wallet = GetPlayer()->GetWallet();
		TArray<AELRewardShard*> Heals = FindShards([](const FELOffer& Offer) { return Offer.Kind == EELOfferKind::SmallHeal; });
		if (TestEqual(TEXT("A healing offer"), Heals.Num(), 1))
		{
			Take(Heals[0]);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FELSaveWait(this, TEXT("the purchase"), [Memory]() { return GetPlayer() && GetPlayer()->GetWallet().Echoes < Memory->Wallet.Echoes; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.2f));
	ADD_LATENT_AUTOMATION_COMMAND(FELSaveStep([this, Memory]()
	{
		LetGo();
		Memory->Wallet = GetPlayer()->GetWallet();
		TArray<AELRewardShard*> Rerolls = FindShards([](const FELOffer& Offer) { return Offer.Kind == EELOfferKind::Reroll; });
		if (TestEqual(TEXT("A reroll offer"), Rerolls.Num(), 1))
		{
			Take(Rerolls[0]);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FELSaveWait(this, TEXT("the reroll"), [Memory]() { return GetPlayer() && GetPlayer()->GetWallet().Echoes < Memory->Wallet.Echoes; }, 0.0));

	// All of this is confirmed; a gain after the last confirmed moment is not. Then the crash.
	ADD_LATENT_AUTOMATION_COMMAND(FELSaveStep([this, Memory]()
	{
		LetGo();
		AELHeroCharacter* Hero = GetHero();
		AELPlayerState* Player = GetPlayer();
		Memory->Wallet = Player->GetWallet();
		Memory->Artifacts = Player->GetArtifacts();
		Memory->Health = Hero->GetHealth() / Hero->GetMaxHealth();
		Memory->Shelves = DescribeShop();
		TestEqual(TEXT("Five goods stay in the shop"), FindShards(IsGoods).Num(), 5);
		FELWallet Unconfirmed;
		Unconfirmed.Echoes = 1000;
		GetRun()->Earn(Player, Unconfirmed);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));

	// Next launch: the hub knows the attempt only from the file, and the portal of the unfinished attempt stands.
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(HubMap));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FELSaveWait(this, TEXT("the hub after the crash"), []() { return InHub() && FindPortal(EELPortalAction::Resume) != nullptr; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FELSaveStep([this, Memory]()
	{
		UELRunSubsystem* Run = GetRun();
		TestTrue(TEXT("An attempt waits"), Run->HasSavedAttempt());
		TestFalse(TEXT("It does not run by itself"), Run->IsAttemptRunning());
		TestTrue(TEXT("The chosen hero is remembered"), Run->FindHero(GetPlayer()) == Memory->HeroClass);
		FFileHelper::LoadFileToArray(Memory->RunFile, *ELSaveFiles::GetPath(ELSaveFiles::GetRunName(1)));
		Use(FindPortal(EELPortalAction::Resume));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FELSaveWait(this, TEXT("the dimension again"), []() { return GetHero() && GetGoal() && FindPortal(EELPortalAction::Return) != nullptr; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FELSaveStep([this, Memory]()
	{
		AELHeroCharacter* Hero = GetHero();
		AELPlayerState* Player = GetPlayer();
		TestEqual(TEXT("The confirmed Echoes come back, the unconfirmed ones do not"), Player->GetWallet().Echoes, Memory->Wallet.Echoes);
		TestEqual(TEXT("The Memories come back"), Player->GetWallet().Memories, Memory->Wallet.Memories);
		TestTrue(TEXT("The artifacts come back"), Player->GetArtifacts() == Memory->Artifacts);
		TestTrue(TEXT("The health comes back"), FMath::IsNearlyEqual(Hero->GetHealth() / Hero->GetMaxHealth(), Memory->Health, 0.02f));
		TestEqual(TEXT("The goal stays done"), GetGoal()->GetPhase(), EELGoalPhase::Open);
		TestEqual(TEXT("The taken free choice does not come back"), FindShards(IsChoice).Num(), 0);
		TestEqual(TEXT("The shop stands as it stood: what was sold, the reroll, its price"), DescribeShop(), Memory->Shelves);
		TestEqual(TEXT("The enemies that paid do not come back"), CountEnemies(), 0);
		TestNotNull(TEXT("The way deeper stands"), FindPortal(EELPortalAction::Deeper));
		Use(FindPortal(EELPortalAction::Return));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FELSaveWait(this, TEXT("the Interworld"), []() { return InHub(); }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FELSaveStep([this, Memory]()
	{
		TestEqual(TEXT("The return banks the confirmed wallet"), GetRun()->GetBanked(GetPlayer()).Echoes, Memory->Wallet.Echoes);
		TestFalse(TEXT("The ended attempt leaves no file"), IFileManager::Get().FileExists(*ELSaveFiles::GetPath(ELSaveFiles::GetRunName(1))));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));

	// A crash between the two writes of a return: the profile is paid, the run file is still there. It must not pay again.
	ADD_LATENT_AUTOMATION_COMMAND(FELSaveStep([Memory]()
	{
		FFileHelper::SaveArrayToFile(Memory->RunFile, *ELSaveFiles::GetPath(ELSaveFiles::GetRunName(1)));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(HubMap));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FELSaveWait(this, TEXT("the hub with an old run file"), []() { return InHub(); }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FELSaveStep([this, Memory]()
	{
		UELRunSubsystem* Run = GetRun();
		TestFalse(TEXT("A paid attempt does not wait"), Run->HasSavedAttempt());
		TestNull(TEXT("No portal for it"), FindPortal(EELPortalAction::Resume));
		TestFalse(TEXT("Its file is removed"), IFileManager::Get().FileExists(*ELSaveFiles::GetPath(ELSaveFiles::GetRunName(1))));
		TestEqual(TEXT("The bank survives the launch and is not paid twice"), Run->GetBanked(GetPlayer()).Echoes, Memory->Wallet.Echoes);

		// Profiles are separate.
		TestTrue(TEXT("Another profile opens"), Run->UseProfile(2));
		TestEqual(TEXT("Another profile has its own bank"), Run->GetBanked(GetPlayer()).Echoes, 0);
		TestTrue(TEXT("The first profile opens again"), Run->UseProfile(1));
		TestEqual(TEXT("The first profile keeps its bank"), Run->GetBanked(GetPlayer()).Echoes, Memory->Wallet.Echoes);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));

	// A second attempt: a fall in the dimension, a crash during the Return Protocol. The second chance stays spent.
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(AbyssMap));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FELSaveWait(this, TEXT("the portals again"), []() { return FindPortal(EELPortalAction::Enter) != nullptr; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FELSaveStep([]() { Use(FindPortal(EELPortalAction::Enter)); }));
	ADD_LATENT_AUTOMATION_COMMAND(FELSaveWait(this, TEXT("a dimension again"), []() { return InDimension(); }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FELSaveStep([]()
	{
		AELHeroCharacter* Hero = GetHero();
		AELGameMode* GameMode = Hero->GetWorld()->GetAuthGameMode<AELGameMode>();
		UELRunSubsystem* Run = GetRun();
		FELWallet Gift;
		Gift.Echoes = 400;
		Run->Earn(GetPlayer(), Gift);
		Run->Checkpoint(GameMode->GetAllHeroes());
		Run->Earn(GetPlayer(), Gift);
		GameMode->HandleHeroOutOfHealth(Hero);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(HubMap));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FELSaveWait(this, TEXT("the hub after the fall"), []() { return InHub() && FindPortal(EELPortalAction::Resume) != nullptr; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FELSaveStep([]() { Use(FindPortal(EELPortalAction::Resume)); }));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FELSaveWait(this, TEXT("the dimension of the fall"), []() { return InDimension() && GetPlayer(); }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FELSaveStep([this]()
	{
		TestTrue(TEXT("A crash does not give the second chance back"), GetPlayer()->IsSecondChanceUsed());
		TestEqual(TEXT("A fall confirms nothing but itself"), GetPlayer()->GetWallet().Echoes, 400);
		TestTrue(TEXT("An unfinished dimension starts over with its enemies"), CountEnemies() > 0);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));

	// Next launch the player jumps instead: the old attempt counts as lost.
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(HubMap));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FELSaveWait(this, TEXT("the hub before the jump"), []() { return InHub() && FindPortal(EELPortalAction::Resume) != nullptr; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FELSaveStep([this, Memory, SeedVariable]()
	{
		UELRunSubsystem* Run = GetRun();
		Run->BeginAttempt();
		TestFalse(TEXT("The jump gives the old attempt up"), Run->HasSavedAttempt());
		TestEqual(TEXT("It counts as a defeat"), Run->GetLastOutcome(), EELAttemptOutcome::Defeat);
		TestEqual(TEXT("A quarter goes to the bank (GDD 19.2)"), Run->GetBanked(GetPlayer()).Echoes, Memory->Wallet.Echoes + 100);
		TestFalse(TEXT("Its file is gone"), IFileManager::Get().FileExists(*ELSaveFiles::GetPath(ELSaveFiles::GetRunName(1))));
		const UELProfileSave* Profile = Cast<UELProfileSave>(ELSaveFiles::ReadBest(ELSaveFiles::GetProfileName(1), TEXT("ProfileSave")).Data);
		TestEqual(TEXT("The profile counts both attempts"), Profile ? Profile->AttemptsTotal : -1, 2);
		SeedVariable->Set(0);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FELSaveStep([]()
	{
		ClearTestFiles();
		UseTestSlots(false);
	}));
	return true;
}

#endif
