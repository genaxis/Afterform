// Co-op of two players (GDD 9, 17.3, 19.9, 22, task PRG-08): a listen server and a client in one process, over the real network code.
// Afterform.Map.CoopAttempt plays a whole attempt: the hub, the hero of the guest, the jump, the Abyss, two dimensions, personal rewards,
// a shared shop with personal purchases, Soul Form and rescue, the way home, the bank on both machines. Afterform.Map.CoopDefeat
// lets the team fall: a quarter is banked for both.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Afterform.h"
#include "AbilitySystem/Attributes/ELHealthSet.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "Characters/ELHeroCharacter.h"
#include "Core/ELDebugSubsystem.h"
#include "Core/ELGameMode.h"
#include "Core/ELGameplayTags.h"
#include "Core/ELPlayerState.h"
#include "Core/ELRunSubsystem.h"
#include "Editor/UnrealEdEngine.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "ImageUtils.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Settings/LevelEditorPlaySettings.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "UnrealEdGlobals.h"
#include "World/ELAbyssPortal.h"
#include "World/ELDimensionGoal.h"
#include "World/ELHeroSwitchPoint.h"
#include "World/ELImmersionEdge.h"
#include "World/ELRewardShard.h"
#include "World/ELSoulShell.h"
#include "Core/ELSessionSubsystem.h"

namespace ELCoopTestUtils
{
	/** True once a wait was lost: the session is gone, the remaining steps pass by. */
	static bool bAborted = false;

	/** What the test remembers between steps. */
	struct FRemembered
	{
		/** The class the guest chose. */
		UClass* GuestClass = nullptr;

		/** Wallets before the last step. */
		FELWallet Host;
		FELWallet Guest;

		/** Guest's health before the portal, 0..1. */
		float GuestHealth = 0.0f;

		/** Where the guest's hero stood on the host. */
		FVector GuestSpot = FVector::ZeroVector;

		/** Where the host's hero stood then. */
		FVector HostSpot = FVector::ZeroVector;
	};

	/** The world of the host or of the guest. */
	static UWorld* FindWorld(bool bHost)
	{
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			UWorld* World = Context.WorldType == EWorldType::PIE ? Context.World() : nullptr;
			if (World && World->GetNetMode() == (bHost ? NM_ListenServer : NM_Client))
			{
				return World;
			}
		}
		return nullptr;
	}

	/** The player state of the person playing on a machine, seen by that machine. */
	static AELPlayerState* GetLocalPlayer(bool bHost)
	{
		UWorld* World = FindWorld(bHost);
		if (!World)
		{
			return nullptr;
		}
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			if (It->Get() && It->Get()->IsLocalController())
			{
				return It->Get()->GetPlayerState<AELPlayerState>();
			}
		}
		return nullptr;
	}

	/** The guest's player state, seen by the host. */
	static AELPlayerState* GetGuestOnHost()
	{
		UWorld* World = FindWorld(true);
		const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
		const AELPlayerState* Host = GetLocalPlayer(true);
		for (APlayerState* Player : GameState ? GameState->PlayerArray : TArray<TObjectPtr<APlayerState>>())
		{
			if (Player != Host)
			{
				return Cast<AELPlayerState>(Player);
			}
		}
		return nullptr;
	}

	/** Hero of a player state. */
	static AELHeroCharacter* GetHero(const AELPlayerState* Player)
	{
		return Player ? Player->GetPawn<AELHeroCharacter>() : nullptr;
	}

	/** The host's hero, seen by the host. */
	static AELHeroCharacter* GetHostHero()
	{
		return GetHero(GetLocalPlayer(true));
	}

	/** The guest's hero, seen by the host. */
	static AELHeroCharacter* GetGuestHero()
	{
		return GetHero(GetGuestOnHost());
	}

	/** The attempt on the host. */
	static UELRunSubsystem* GetRun()
	{
		return UELRunSubsystem::Get(FindWorld(true));
	}

	/** The game mode on the host. */
	static AELGameMode* GetGameMode()
	{
		UWorld* World = FindWorld(true);
		return World ? World->GetAuthGameMode<AELGameMode>() : nullptr;
	}

	/** The goal of a map on a machine. */
	static AELDimensionGoal* GetGoal(bool bHost)
	{
		UWorld* World = FindWorld(bHost);
		for (TActorIterator<AELDimensionGoal> It(World); World && It; ++It)
		{
			return *It;
		}
		return nullptr;
	}

	/** True when both machines stand on a map and both heroes stand there too. */
	static bool BothOnMap(const TCHAR* Map)
	{
		const UWorld* Host = FindWorld(true);
		const UWorld* Guest = FindWorld(false);
		const AELPlayerState* GuestState = GetLocalPlayer(false);
		return Host && Guest && Host->GetMapName().Contains(Map) && Guest->GetMapName().Contains(Map) && GetHostHero() && GetGuestHero()
			&& GuestState && GetHero(GuestState);
	}

	/** True when both machines are in a dimension of this depth with its goal open. */
	static bool InDimension(int32 Depth)
	{
		const AELDimensionGoal* OnHost = GetGoal(true);
		const AELDimensionGoal* OnGuest = GetGoal(false);
		return OnHost && OnGuest && OnGuest->GetDepth() == Depth && OnHost->GetDepth() == Depth && OnHost->GetPhase() == EELGoalPhase::Hunting
			&& GetHostHero() && GetGuestHero() && GetHero(GetLocalPlayer(false));
	}

	/** Finds an open portal by what it does, on the host. */
	static AELAbyssPortal* FindPortal(EELPortalAction Action)
	{
		UWorld* World = FindWorld(true);
		for (TActorIterator<AELAbyssPortal> It(World); World && It; ++It)
		{
			if (It->GetSpec().Action == Action && It->GetState() == EELPortalState::Active)
			{
				return *It;
			}
		}
		return nullptr;
	}

	/** Finds shards on the host that pass a test. */
	static TArray<AELRewardShard*> FindShards(TFunction<bool(AELRewardShard*)> Test)
	{
		TArray<AELRewardShard*> Found;
		UWorld* World = FindWorld(true);
		for (TActorIterator<AELRewardShard> It(World); World && It; ++It)
		{
			if (Test(*It))
			{
				Found.Add(*It);
			}
		}
		return Found;
	}

	/** The free options a player can see and take. */
	static TArray<AELRewardShard*> FindChoice(const AELPlayerState* Player)
	{
		return FindShards([Player](AELRewardShard* Shard) { return Shard->GetOffer().bFreeChoice && !Shard->IsTakenBy(Player); });
	}

	/** Stands a hero at a spot. */
	static void StandAt(AELHeroCharacter* Hero, const FVector& Spot)
	{
		if (Hero)
		{
			Hero->SetActorLocation(Spot + FVector(0.0f, 0.0f, Hero->GetSimpleCollisionHalfHeight() + 30.0f), false, nullptr, ETeleportType::TeleportPhysics);
		}
	}

	/** Both heroes use a portal. */
	static void UseTogether(AELAbyssPortal* Portal)
	{
		if (Portal)
		{
			Portal->bHeldByTest = true;
			StandAt(GetHostHero(), Portal->GetActorLocation() + Portal->GetActorForwardVector() * 500.0f + Portal->GetActorRightVector() * 300.0f);
			StandAt(GetGuestHero(), Portal->GetActorLocation() + Portal->GetActorForwardVector() * 500.0f - Portal->GetActorRightVector() * 300.0f);
		}
	}

	/** A hero takes a shard. */
	static void Take(AELRewardShard* Shard, AELHeroCharacter* Hero)
	{
		if (Shard)
		{
			Shard->bHeldByTest = true;
			StandAt(Hero, Shard->GetActorLocation());
		}
	}

	/** Lets go of every shard. */
	static void LetGo()
	{
		for (AELRewardShard* Shard : FindShards([](AELRewardShard*) { return true; }))
		{
			Shard->bHeldByTest = false;
		}
	}

	/** Ends the fights of the map. */
	static void ClearMap()
	{
		GetGoal(true)->ExitGatherTime = 0.5f;
		if (UELDebugSubsystem* Debug = UELDebugSubsystem::Get(FindWorld(true)))
		{
			Debug->KillAllEnemies();
		}
	}

	/** God mode for both heroes while the test only stands around. */
	static void Protect()
	{
		if (UELDebugSubsystem* Debug = UELDebugSubsystem::Get(FindWorld(true)))
		{
			Debug->SetGodMode(true);
		}
	}
}

using namespace ELCoopTestUtils;

/** Starts a play session of a listen server and one client in this process. */
DEFINE_LATENT_AUTOMATION_COMMAND(FELStartCoopSession);
bool FELStartCoopSession::Update()
{
	bAborted = false;
	ULevelEditorPlaySettings* Settings = NewObject<ULevelEditorPlaySettings>();
	Settings->SetPlayNetMode(EPlayNetMode::PIE_ListenServer);
	Settings->SetPlayNumberOfClients(2);
	Settings->SetRunUnderOneProcess(true);
	Settings->bLaunchSeparateServer = false;

	FRequestPlaySessionParams Params;
	Params.EditorPlaySettings = Settings;
	GUnrealEd->RequestPlaySession(Params);
	return true;
}

/** Saves what one machine's window shows; nothing without rendering. */
DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FELCoopShot, bool, bHost, FString, Name);
bool FELCoopShot::Update()
{
	const UWorld* World = FindWorld(bHost);
	const UGameViewportClient* Client = World ? World->GetGameViewport() : nullptr;
	FViewport* Viewport = Client ? Client->Viewport : nullptr;
	TArray<FColor> Pixels;
	if (bAborted || !FApp::CanEverRender() || !Viewport || !Viewport->ReadPixels(Pixels))
	{
		return true;
	}
	for (FColor& Pixel : Pixels)
	{
		Pixel.A = 255;
	}
	const FIntPoint Size = Viewport->GetSizeXY();
	TArray64<uint8> Png;
	FImageUtils::PNGCompressImageArray(Size.X, Size.Y, Pixels, Png);
	FFileHelper::SaveArrayToFile(Png, *(FPaths::ProjectSavedDir() / TEXT("Screenshots/Afterform") / Name + TEXT(".png")));
	return true;
}

/** Runs a lambda once as a latent step. */
DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FELCoopStep, TFunction<void()>, Step);
bool FELCoopStep::Update()
{
	if (!bAborted)
	{
		Step();
	}
	return true;
}

/** Waits until a condition holds. */
DEFINE_LATENT_AUTOMATION_COMMAND_FOUR_PARAMETER(FELCoopWait, FAutomationTestBase*, Test, FString, What, TFunction<bool()>, Done, double, StartTime);
bool FELCoopWait::Update()
{
	if (StartTime <= 0.0)
	{
		StartTime = FPlatformTime::Seconds();
	}
	if (bAborted || Done())
	{
		return true;
	}
	if (FPlatformTime::Seconds() - StartTime > 75.0)
	{
		Test->AddError(FString::Printf(TEXT("Waited too long: %s"), *What));
		UE_LOG(LogAfterform, Warning, TEXT("Co-op test lost its wait: %s"), *What);
		bAborted = true;
		GUnrealEd->RequestEndPlayMap();
		return true;
	}
	return false;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FELCoopAttemptTest, "Afterform.Map.CoopAttempt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FELCoopAttemptTest::RunTest(const FString& Parameters)
{
	IConsoleVariable* SeedVariable = IConsoleManager::Get().FindConsoleVariable(TEXT("Afterform.Run.Seed"));
	if (!TestNotNull(TEXT("Seed setting"), SeedVariable))
	{
		return false;
	}
	SeedVariable->Set(81);
	TSharedRef<FRemembered> Memory = MakeShared<FRemembered>();

	// The hub: both are in, the guest takes another hero, the host jumps.
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_ELInterworld")));
	ADD_LATENT_AUTOMATION_COMMAND(FELStartCoopSession());
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopWait(this, TEXT("both in the hub"), []() { return BothOnMap(TEXT("L_ELInterworld")); }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopStep([this, Memory]()
	{
		AELHeroCharacter* Guest = GetGuestHero();
		for (TActorIterator<AELHeroSwitchPoint> It(FindWorld(true)); It; ++It)
		{
			if (It->GetHeroClass() && !Guest->IsA(It->GetHeroClass()))
			{
				Memory->GuestClass = It->GetHeroClass();
				break;
			}
		}
		TestNotNull(TEXT("The guest becomes another hero"), GetGameMode()->SwitchHero(Guest, Memory->GuestClass, true));
		// The host jumps alone first: the team is not ready, so the host is put back on the bridge.
		for (TActorIterator<AELImmersionEdge> It(FindWorld(true)); It; ++It)
		{
			GetHostHero()->SetActorLocation(It->GetActorLocation(), false, nullptr, ETeleportType::TeleportPhysics);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.6f));
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopStep([this]()
	{
		for (TActorIterator<AELImmersionEdge> It(FindWorld(true)); It; ++It)
		{
			TestFalse(TEXT("A jump without the team does not start the attempt"), UELRunSubsystem::Get(*It)->IsAttemptRunning());
			TestTrue(TEXT("The early jumper is back on the bridge"), FVector::Dist(GetHostHero()->GetActorLocation(), It->WaitSpot) < 1500.0f);
			// Now the guest stands at the end of the bridge and the host jumps again: the dive begins.
			AELHeroCharacter* Guest = GetGuestHero();
			Guest->SetActorLocation(It->ReadySpot, false, nullptr, ETeleportType::TeleportPhysics);
			GetHostHero()->SetActorLocation(It->GetActorLocation(), false, nullptr, ETeleportType::TeleportPhysics);
		}
	}));

	// The Abyss: the portal waits for the majority.
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopWait(this, TEXT("both in the Abyss"), []() { return BothOnMap(TEXT("L_ELAbyss")) && FindPortal(EELPortalAction::Enter) != nullptr; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopStep([this, Memory]()
	{
		Protect();
		TestTrue(TEXT("The hero of the guest crosses the map"), GetGuestHero()->IsA(Memory->GuestClass));
		UseTogether(FindPortal(EELPortalAction::Enter));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopWait(this, TEXT("the first dimension"), []() { return InDimension(1); }, 0.0));

	// Playing as the guest: what starts on the guest's machine reaches the host.
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopStep([this, Memory]()
	{
		Protect();
		TestTrue(TEXT("The hero of the guest crosses the portal"), GetGuestHero()->IsA(Memory->GuestClass));
		TestEqual(TEXT("The Instability reaches the guest"), GetGoal(false)->GetInstability(), GetGoal(true)->GetInstability(), 1.0f);
		Memory->GuestSpot = GetGuestHero()->GetActorLocation();
		Memory->HostSpot = GetHostHero()->GetActorLocation();
		AELHeroCharacter* OwnHero = GetHero(GetLocalPlayer(false));
		OwnHero->GetELAbilitySystem()->AbilityInputTagPressed(ELGameplayTags::InputTagAbilityOne);
		OwnHero->GetELAbilitySystem()->AbilityInputTagReleased(ELGameplayTags::InputTagAbilityOne);

		// The key of Interact: the same call the input binding makes on the guest's machine.
		bool bHeld = true;
		OwnHero->ProcessEvent(OwnHero->FindFunctionChecked(TEXT("ServerSetInteractHeld")), &bHeld);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopWait(this, TEXT("the guest's dodge on the host"), []() { return GetGuestHero() && GetGuestHero()->HasGameplayTag(ELGameplayTags::CooldownDodge); }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopWait(this, TEXT("the guest's Interact on the host"), []() { return GetGuestHero() && GetGuestHero()->IsInteractHeld(); }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopWait(this, TEXT("the guest's steps on the host"), [Memory]()
	{
		if (AELHeroCharacter* OwnHero = GetHero(GetLocalPlayer(false)))
		{
			// Away from the host, who started right next to the guest.
			OwnHero->AddMovementInput((Memory->GuestSpot - Memory->HostSpot).GetSafeNormal2D(), 1.0f);
		}
		return GetGuestHero() && FVector::Dist2D(GetGuestHero()->GetActorLocation(), Memory->GuestSpot) > 400.0f;
	}, 0.0));

	// The goal pays both; the guest sees it all on its own machine.
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopStep([]()
	{
		AELHeroCharacter* OwnHero = GetHero(GetLocalPlayer(false));
		bool bHeld = false;
		OwnHero->ProcessEvent(OwnHero->FindFunctionChecked(TEXT("ServerSetInteractHeld")), &bHeld);
		ClearMap();
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopWait(this, TEXT("the exits"), []() { return FindPortal(EELPortalAction::Return) != nullptr && GetGoal(false) && GetGoal(false)->GetPhase() == EELGoalPhase::Open; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));

	// Each looks at the same spots from their own window: the crystals there are not the same.
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopStep([]()
	{
		TArray<AELRewardShard*> Choice = FindChoice(GetGuestOnHost());
		if (Choice.Num() > 0)
		{
			StandAt(GetGuestHero(), Choice[0]->GetActorLocation());
			StandAt(GetHostHero(), Choice[0]->GetActorLocation() + FVector(0.0f, 700.0f, 0.0f));
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopShot(false, TEXT("C01_GuestWindow")));
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopShot(true, TEXT("C02_HostWindow")));
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopStep([this, Memory]()
	{
		const AELPlayerState* Host = GetLocalPlayer(true);
		AELPlayerState* Guest = GetGuestOnHost();
		TestTrue(TEXT("The goal pays the host"), Host->GetWallet().Echoes >= 100);
		TestTrue(TEXT("The goal pays the guest"), Guest->GetWallet().Echoes >= 100);
		TestEqual(TEXT("The guest sees its own wallet"), GetLocalPlayer(false)->GetWallet().Echoes, Guest->GetWallet().Echoes);

		// GDD 19.9: each has a choice of their own.
		TArray<AELRewardShard*> HostChoice = FindChoice(Host);
		TArray<AELRewardShard*> GuestChoice = FindChoice(Guest);
		TestTrue(TEXT("The host has a choice"), HostChoice.Num() >= 3);
		TestTrue(TEXT("The guest has a choice"), GuestChoice.Num() >= 3);
		for (AELRewardShard* Shard : HostChoice)
		{
			TestFalse(TEXT("No option is shared"), GuestChoice.Contains(Shard));
		}
		if (GuestChoice.Num() > 0)
		{
			Take(GuestChoice[0], GetGuestHero());
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopWait(this, TEXT("the guest's artifact"), []() { return GetGuestOnHost() && GetGuestOnHost()->GetArtifacts().Num() == 1; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopStep([this]()
	{
		LetGo();
		const AELPlayerState* Host = GetLocalPlayer(true);
		TestEqual(TEXT("The guest's choice gives the host nothing"), Host->GetArtifacts().Num(), 0);
		TestEqual(TEXT("The guest's machine knows its artifact"), GetLocalPlayer(false)->GetArtifacts().Num(), 1);
		TArray<AELRewardShard*> Choice = FindChoice(Host);
		if (TestTrue(TEXT("The host's choice still stands"), Choice.Num() >= 3))
		{
			Take(Choice[0], GetHostHero());
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopWait(this, TEXT("the host's artifact"), []() { return GetLocalPlayer(true) && GetLocalPlayer(true)->GetArtifacts().Num() == 1; }, 0.0));

	// One shop, personal purchases.
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopStep([this, Memory]()
	{
		LetGo();
		Memory->Host = GetLocalPlayer(true)->GetWallet();
		Memory->Guest = GetGuestOnHost()->GetWallet();
		AELHeroCharacter* Guest = GetGuestHero();
		Guest->GetELAbilitySystem()->SetNumericAttributeBase(UELHealthSet::GetHealthAttribute(), Guest->GetMaxHealth() * 0.5f);
		TArray<AELRewardShard*> Heals = FindShards([](AELRewardShard* Shard) { return Shard->GetOffer().Kind == EELOfferKind::SmallHeal; });
		if (TestEqual(TEXT("One healing offer"), Heals.Num(), 1))
		{
			Take(Heals[0], Guest);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopWait(this, TEXT("the guest's purchase"), [Memory]() { return GetGuestOnHost() && GetGuestOnHost()->GetWallet().Echoes < Memory->Guest.Echoes; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopStep([this, Memory]()
	{
		LetGo();
		TestEqual(TEXT("The guest pays for the guest"), GetGuestOnHost()->GetWallet().Echoes, Memory->Guest.Echoes - 45);
		TestEqual(TEXT("The host pays nothing"), GetLocalPlayer(true)->GetWallet().Echoes, Memory->Host.Echoes);
		TArray<AELRewardShard*> Heals = FindShards([](AELRewardShard* Shard) { return Shard->GetOffer().Kind == EELOfferKind::SmallHeal; });
		TestEqual(TEXT("The offer stays for the host"), Heals.Num(), 1);
		if (Heals.Num() == 1)
		{
			TestFalse(TEXT("The host can still buy it"), Heals[0]->IsTakenBy(GetLocalPlayer(true)));
			TestTrue(TEXT("The guest cannot buy it twice"), Heals[0]->IsTakenBy(GetGuestOnHost()));
		}
		AELHeroCharacter* Guest = GetGuestHero();
		Memory->GuestHealth = Guest->GetHealth() / Guest->GetMaxHealth();
		Memory->Guest = GetGuestOnHost()->GetWallet();
		Memory->Host = GetLocalPlayer(true)->GetWallet();
		UseTogether(FindPortal(EELPortalAction::Deeper));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(4.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopWait(this, TEXT("the second dimension"), []() { return InDimension(2); }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));

	// Everything of both crosses; then the guest falls and the host brings it back.
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopStep([this, Memory]()
	{
		const AELPlayerState* Guest = GetGuestOnHost();
		const AELHeroCharacter* GuestHero = GetGuestHero();
		TestEqual(TEXT("The guest's wallet crosses"), Guest->GetWallet().Echoes, Memory->Guest.Echoes);
		TestEqual(TEXT("The host's wallet crosses"), GetLocalPlayer(true)->GetWallet().Echoes, Memory->Host.Echoes);
		TestEqual(TEXT("The guest's artifact crosses"), Guest->GetArtifacts().Num(), 1);
		TestEqual(TEXT("The host's artifact crosses"), GetLocalPlayer(true)->GetArtifacts().Num(), 1);
		TestEqual(TEXT("The guest's health crosses"), GuestHero->GetHealth() / GuestHero->GetMaxHealth(), Memory->GuestHealth, 0.02f);
		TestEqual(TEXT("The guest's machine knows its wallet"), GetLocalPlayer(false)->GetWallet().Echoes, Memory->Guest.Echoes);

		if (UELDebugSubsystem* Debug = UELDebugSubsystem::Get(FindWorld(true)))
		{
			Debug->SetGodMode(false);
			Debug->SetGodMode(true);
		}
		GetGameMode()->HandleHeroOutOfHealth(GetGuestHero());
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopWait(this, TEXT("the guest's soul on its own machine"), []() { return GetHero(GetLocalPlayer(false)) && GetHero(GetLocalPlayer(false))->IsInSoulForm(); }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopShot(false, TEXT("C03_GuestSoul")));
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopStep([this]()
	{
		TestTrue(TEXT("The guest is a soul"), GetGuestHero()->IsInSoulForm());
		TestTrue(TEXT("A soul leaves the attempt running"), GetRun()->IsAttemptRunning());
		UWorld* World = FindWorld(true);
		bool bShell = false;
		for (TActorIterator<AELSoulShell> It(World); It; ++It)
		{
			bShell = true;
			It->bHeldByTest = true;
			StandAt(GetHostHero(), It->GetActorLocation());
		}
		TestTrue(TEXT("The soul leaves a shell"), bShell);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopWait(this, TEXT("the rescue"), []() { return GetGuestHero() && GetGuestHero()->IsAlive() && !GetGuestHero()->IsInSoulForm(); }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopWait(this, TEXT("the rescue on the guest's machine"), []() { return GetHero(GetLocalPlayer(false)) && !GetHero(GetLocalPlayer(false))->IsInSoulForm(); }, 0.0));

	// Home: both banks.
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopStep([]() { ClearMap(); }));
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopWait(this, TEXT("the way home"), []() { return FindPortal(EELPortalAction::Return) != nullptr; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopStep([Memory]()
	{
		Memory->Host = GetLocalPlayer(true)->GetWallet();
		Memory->Guest = GetGuestOnHost()->GetWallet();
		UseTogether(FindPortal(EELPortalAction::Return));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(4.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopWait(this, TEXT("both at home"), []() { return BothOnMap(TEXT("L_ELInterworld")); }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopStep([this, Memory, SeedVariable]()
	{
		TestEqual(TEXT("The host's bank"), GetRun()->GetBanked(GetLocalPlayer(true)).Echoes, Memory->Host.Echoes);
		TestEqual(TEXT("The guest's bank on the host"), GetRun()->GetBanked(GetGuestOnHost()).Echoes, Memory->Guest.Echoes);
		const UELRunSubsystem* GuestRun = UELRunSubsystem::Get(FindWorld(false));
		TestEqual(TEXT("The guest's bank on its own machine (its own profile)"), GuestRun ? GuestRun->GetBanked(GetLocalPlayer(false)).Echoes : -1, Memory->Guest.Echoes);
		TestTrue(TEXT("The hero of the guest comes home"), GetGuestHero()->IsA(Memory->GuestClass));
		SeedVariable->Set(0);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FELCoopDefeatTest, "Afterform.Map.CoopDefeat",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FELCoopDefeatTest::RunTest(const FString& Parameters)
{
	IConsoleVariable* SeedVariable = IConsoleManager::Get().FindConsoleVariable(TEXT("Afterform.Run.Seed"));
	if (!TestNotNull(TEXT("Seed setting"), SeedVariable))
	{
		return false;
	}
	SeedVariable->Set(82);

	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_ELAbyss")));
	ADD_LATENT_AUTOMATION_COMMAND(FELStartCoopSession());
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopWait(this, TEXT("both in the Abyss"), []() { return BothOnMap(TEXT("L_ELAbyss")) && FindPortal(EELPortalAction::Enter) != nullptr; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopStep([]()
	{
		Protect();
		UseTogether(FindPortal(EELPortalAction::Enter));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopWait(this, TEXT("a dimension"), []() { return InDimension(1); }, 0.0));

	// While one lives the attempt goes on; when the last falls it is over (GDD 17.3).
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopStep([this]()
	{
		FELWallet Gift;
		Gift.Echoes = 400;
		GetRun()->EarnForEveryone(FindWorld(true), Gift);
		GetGameMode()->HandleHeroOutOfHealth(GetGuestHero());
		TestTrue(TEXT("One soul: the attempt goes on"), GetRun()->IsAttemptRunning());
		GetGameMode()->HandleHeroOutOfHealth(GetHostHero());
		TestFalse(TEXT("Both fallen: the attempt ends"), GetRun()->IsAttemptRunning());
		TestEqual(TEXT("It ends as a defeat"), GetRun()->GetLastOutcome(), EELAttemptOutcome::Defeat);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopWait(this, TEXT("both at home"), []() { return BothOnMap(TEXT("L_ELInterworld")); }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopStep([this, SeedVariable]()
	{
		TestEqual(TEXT("A quarter for the host"), GetRun()->GetBanked(GetLocalPlayer(true)).Echoes, 100);
		TestEqual(TEXT("A quarter for the guest"), GetRun()->GetBanked(GetGuestOnHost()).Echoes, 100);
		const UELRunSubsystem* GuestRun = UELRunSubsystem::Get(FindWorld(false));
		TestEqual(TEXT("A quarter in the guest's own profile"), GuestRun ? GuestRun->GetBanked(GetLocalPlayer(false)).Echoes : -1, 100);
		SeedVariable->Set(0);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	return true;
}


/**
 * Co-op from the menu (owner, 2026-11-07): the host announces its game on the local network, the guest finds it under
 * Games nearby. Both machines run in one process here, as on two computers of one network.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FELCoopFindGameTest, "Afterform.Map.CoopFindGame",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FELCoopFindGameTest::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_ELInterworld")));
	ADD_LATENT_AUTOMATION_COMMAND(FELStartCoopSession());
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopWait(this, TEXT("both in the hub"), []() { return BothOnMap(TEXT("L_ELInterworld")); }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopStep([this]()
	{
		UELSessionSubsystem* Host = UELSessionSubsystem::Get(FindWorld(true));
		if (TestNotNull(TEXT("The host has the session subsystem"), Host))
		{
			Host->AnnounceGame();
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopWait(this, TEXT("the game is announced"), []()
	{
		const UELSessionSubsystem* Host = UELSessionSubsystem::Get(FindWorld(true));
		return Host && Host->IsAnnounced();
	}, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopStep([]()
	{
		if (UELSessionSubsystem* Guest = UELSessionSubsystem::Get(FindWorld(false)))
		{
			Guest->FindGames();
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopWait(this, TEXT("the search ends"), []()
	{
		const UELSessionSubsystem* Guest = UELSessionSubsystem::Get(FindWorld(false));
		return Guest && Guest->HasSearched() && !Guest->IsSearching();
	}, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FELCoopStep([this]()
	{
		const UELSessionSubsystem* Guest = UELSessionSubsystem::Get(FindWorld(false));
		TestTrue(TEXT("The guest finds the host's game nearby"), Guest && Guest->GetFoundGames().Num() >= 1);
		if (Guest && Guest->GetFoundGames().Num() > 0)
		{
			TestEqual(TEXT("It names the host's computer"), Guest->GetFoundGames()[0].HostName, FString(FPlatformProcess::ComputerName()));
		}
		if (UELSessionSubsystem* Host = UELSessionSubsystem::Get(FindWorld(true)))
		{
			Host->EndSession();
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif
