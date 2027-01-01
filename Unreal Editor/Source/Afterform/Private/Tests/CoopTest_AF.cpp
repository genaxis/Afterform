// Co-op of two players (GDD 9, 17.3, 19.9, 22, task PRG-08): a listen server and a client in one process, over the real network code.
// Afterform.Map.CoopAttempt plays a whole attempt: the hub, the hero of the guest, the jump, the Abyss, two dimensions, personal rewards,
// a shared shop with personal purchases, Soul Form and rescue, the way home, the bank on both machines. Afterform.Map.CoopDefeat
// lets the team fall: a quarter is banked for both.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Afterform.h"
#include "AbilitySystem/Attributes/HealthSet_AF.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Core/DebugSubsystem_AF.h"
#include "Core/GameMode_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Core/PlayerController_AF.h"
#include "Core/PlayerState_AF.h"
#include "Core/RunSubsystem_AF.h"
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
#include "World/AbyssPortal_AF.h"
#include "World/DimensionGoal_AF.h"
#include "World/HeroSwitchPoint_AF.h"
#include "World/ImmersionEdge_AF.h"
#include "World/RewardShard_AF.h"
#include "World/SoulShell_AF.h"
#include "Core/SessionSubsystem_AF.h"

namespace CoopTestUtils_AF
{
	/** True once a wait was lost: the session is gone, the remaining steps pass by. */
	static bool bAborted = false;

	/** What the test remembers between steps. */
	struct FRemembered
	{
		/** The class the guest chose. */
		UClass* GuestClass = nullptr;

		/** Wallets before the last step. */
		FWallet_AF Host;
		FWallet_AF Guest;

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
	static APlayerState_AF* GetLocalPlayer(bool bHost)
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
				return It->Get()->GetPlayerState<APlayerState_AF>();
			}
		}
		return nullptr;
	}

	/** The guest's player state, seen by the host. */
	static APlayerState_AF* GetGuestOnHost()
	{
		UWorld* World = FindWorld(true);
		const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
		const APlayerState_AF* Host = GetLocalPlayer(true);
		for (APlayerState* Player : GameState ? GameState->PlayerArray : TArray<TObjectPtr<APlayerState>>())
		{
			if (Player != Host)
			{
				return Cast<APlayerState_AF>(Player);
			}
		}
		return nullptr;
	}

	/** Hero of a player state. */
	static AHeroCharacter_AF* GetHero(const APlayerState_AF* Player)
	{
		return Player ? Player->GetPawn<AHeroCharacter_AF>() : nullptr;
	}

	/** The host's hero, seen by the host. */
	static AHeroCharacter_AF* GetHostHero()
	{
		return GetHero(GetLocalPlayer(true));
	}

	/** The guest's hero, seen by the host. */
	static AHeroCharacter_AF* GetGuestHero()
	{
		return GetHero(GetGuestOnHost());
	}

	/** The attempt on the host. */
	static URunSubsystem_AF* GetRun()
	{
		return URunSubsystem_AF::Get(FindWorld(true));
	}

	/** The game mode on the host. */
	static AGameMode_AF* GetGameMode()
	{
		UWorld* World = FindWorld(true);
		return World ? World->GetAuthGameMode<AGameMode_AF>() : nullptr;
	}

	/** The goal of a map on a machine. */
	static ADimensionGoal_AF* GetGoal(bool bHost)
	{
		UWorld* World = FindWorld(bHost);
		if (!World)
		{
			// A guest between two connections has no client world for a moment.
			return nullptr;
		}
		for (TActorIterator<ADimensionGoal_AF> It(World); It; ++It)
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
		const APlayerState_AF* GuestState = GetLocalPlayer(false);
		return Host && Guest && Host->GetMapName().Contains(Map) && Guest->GetMapName().Contains(Map) && GetHostHero() && GetGuestHero()
			&& GuestState && GetHero(GuestState);
	}

	/** True when both machines are in a dimension of this depth with its goal open. */
	static bool InDimension(int32 Depth)
	{
		const ADimensionGoal_AF* OnHost = GetGoal(true);
		const ADimensionGoal_AF* OnGuest = GetGoal(false);
		return OnHost && OnGuest && OnGuest->GetDepth() == Depth && OnHost->GetDepth() == Depth && OnHost->GetPhase() == EGoalPhase_AF::Hunting
			&& GetHostHero() && GetGuestHero() && GetHero(GetLocalPlayer(false));
	}

	/** Finds an open portal by what it does, on the host. */
	static AAbyssPortal_AF* FindPortal(EPortalAction_AF Action)
	{
		UWorld* World = FindWorld(true);
		for (TActorIterator<AAbyssPortal_AF> It(World ? World : GWorld.GetReference()); World && It; ++It)
		{
			if (It->GetSpec().Action == Action && It->GetState() == EPortalState_AF::Active)
			{
				return *It;
			}
		}
		return nullptr;
	}

	/** Finds shards on the host that pass a test. */
	static TArray<ARewardShard_AF*> FindShards(TFunction<bool(ARewardShard_AF*)> Test)
	{
		TArray<ARewardShard_AF*> Found;
		UWorld* World = FindWorld(true);
		for (TActorIterator<ARewardShard_AF> It(World ? World : GWorld.GetReference()); World && It; ++It)
		{
			if (Test(*It))
			{
				Found.Add(*It);
			}
		}
		return Found;
	}

	/** The free options a player can see and take. */
	static TArray<ARewardShard_AF*> FindChoice(const APlayerState_AF* Player)
	{
		return FindShards([Player](ARewardShard_AF* Shard) { return Shard->GetOffer().bFreeChoice && !Shard->IsTakenBy(Player); });
	}

	/** Stands a hero at a spot. */
	static void StandAt(AHeroCharacter_AF* Hero, const FVector& Spot)
	{
		if (Hero)
		{
			Hero->SetActorLocation(Spot + FVector(0.0f, 0.0f, Hero->GetSimpleCollisionHalfHeight() + 30.0f), false, nullptr, ETeleportType::TeleportPhysics);
		}
	}

	/** Both heroes use a portal. */
	static void UseTogether(AAbyssPortal_AF* Portal)
	{
		if (Portal)
		{
			Portal->bHeldByTest = true;
			StandAt(GetHostHero(), Portal->GetActorLocation() + Portal->GetActorForwardVector() * 500.0f + Portal->GetActorRightVector() * 300.0f);
			StandAt(GetGuestHero(), Portal->GetActorLocation() + Portal->GetActorForwardVector() * 500.0f - Portal->GetActorRightVector() * 300.0f);
		}
	}

	/** A hero takes a shard. */
	static void Take(ARewardShard_AF* Shard, AHeroCharacter_AF* Hero)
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
		for (ARewardShard_AF* Shard : FindShards([](ARewardShard_AF*) { return true; }))
		{
			Shard->bHeldByTest = false;
		}
	}

	/** Ends the fights of the map. */
	static void ClearMap()
	{
		GetGoal(true)->ExitGatherTime = 0.5f;
		if (UDebugSubsystem_AF* Debug = UDebugSubsystem_AF::Get(FindWorld(true)))
		{
			Debug->KillAllEnemies();
		}
	}

	/** God mode for both heroes while the test only stands around. */
	static void Protect()
	{
		if (UDebugSubsystem_AF* Debug = UDebugSubsystem_AF::Get(FindWorld(true)))
		{
			Debug->SetGodMode(true);
		}
	}
}

using namespace CoopTestUtils_AF;

/** Starts a play session of a listen server and one client in this process. */
DEFINE_LATENT_AUTOMATION_COMMAND(FStartCoopSession_AF);
bool FStartCoopSession_AF::Update()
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
DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FCoopShot_AF, bool, bHost, FString, Name);
bool FCoopShot_AF::Update()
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
DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FCoopStep_AF, TFunction<void()>, Step);
bool FCoopStep_AF::Update()
{
	if (!bAborted)
	{
		Step();
	}
	return true;
}

/** Waits until a condition holds. */
DEFINE_LATENT_AUTOMATION_COMMAND_FOUR_PARAMETER(FCoopWait_AF, FAutomationTestBase*, Test, FString, What, TFunction<bool()>, Done, double, StartTime);
bool FCoopWait_AF::Update()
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCoopAttemptTest_AF, "Afterform.Map.CoopAttempt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCoopAttemptTest_AF::RunTest(const FString& Parameters)
{
	IConsoleVariable* SeedVariable = IConsoleManager::Get().FindConsoleVariable(TEXT("Afterform.Run.Seed"));
	if (!TestNotNull(TEXT("Seed setting"), SeedVariable))
	{
		return false;
	}
	SeedVariable->Set(81);
	TSharedRef<FRemembered> Memory = MakeShared<FRemembered>();

	// The hub: both are in, the guest takes another hero, the host jumps.
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_Interworld")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartCoopSession_AF());
	ADD_LATENT_AUTOMATION_COMMAND(FCoopWait_AF(this, TEXT("both in the hub"), []() { return BothOnMap(TEXT("L_Interworld")); }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopStep_AF([this, Memory]()
	{
		AHeroCharacter_AF* Guest = GetGuestHero();
		for (TActorIterator<AHeroSwitchPoint_AF> It(FindWorld(true)); It; ++It)
		{
			if (It->GetHeroClass() && !Guest->IsA(It->GetHeroClass()))
			{
				Memory->GuestClass = It->GetHeroClass();
				break;
			}
		}
		TestNotNull(TEXT("The guest becomes another hero"), GetGameMode()->SwitchHero(Guest, Memory->GuestClass, true));
		// The host jumps alone first: the team is not ready, so the host is put back on the bridge.
		for (TActorIterator<AImmersionEdge_AF> It(FindWorld(true)); It; ++It)
		{
			GetHostHero()->SetActorLocation(It->GetActorLocation(), false, nullptr, ETeleportType::TeleportPhysics);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.6f));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopStep_AF([this]()
	{
		for (TActorIterator<AImmersionEdge_AF> It(FindWorld(true)); It; ++It)
		{
			TestFalse(TEXT("A jump without the team does not start the attempt"), URunSubsystem_AF::Get(*It)->IsAttemptRunning());
			TestTrue(TEXT("The early jumper is back on the bridge"), FVector::Dist(GetHostHero()->GetActorLocation(), It->WaitSpot) < 1500.0f);
			// Now the guest stands at the end of the bridge and the host jumps again: the dive begins.
			AHeroCharacter_AF* Guest = GetGuestHero();
			Guest->SetActorLocation(It->ReadySpot, false, nullptr, ETeleportType::TeleportPhysics);
			GetHostHero()->SetActorLocation(It->GetActorLocation(), false, nullptr, ETeleportType::TeleportPhysics);
		}
	}));

	// The Abyss: the portal waits for the majority.
	ADD_LATENT_AUTOMATION_COMMAND(FCoopWait_AF(this, TEXT("both in the Abyss"), []() { return BothOnMap(TEXT("L_Abyss")) && FindPortal(EPortalAction_AF::Enter) != nullptr; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopStep_AF([this, Memory]()
	{
		Protect();
		TestTrue(TEXT("The hero of the guest crosses the map"), GetGuestHero()->IsA(Memory->GuestClass));
		UseTogether(FindPortal(EPortalAction_AF::Enter));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopWait_AF(this, TEXT("the first dimension"), []() { return InDimension(1); }, 0.0));

	// Playing as the guest: what starts on the guest's machine reaches the host.
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopStep_AF([this, Memory]()
	{
		Protect();
		TestTrue(TEXT("The hero of the guest crosses the portal"), GetGuestHero()->IsA(Memory->GuestClass));
		TestEqual(TEXT("The Instability reaches the guest"), GetGoal(false)->GetInstability(), GetGoal(true)->GetInstability(), 1.0f);
		Memory->GuestSpot = GetGuestHero()->GetActorLocation();
		Memory->HostSpot = GetHostHero()->GetActorLocation();
		AHeroCharacter_AF* OwnHero = GetHero(GetLocalPlayer(false));
		OwnHero->GetELAbilitySystem()->AbilityInputTagPressed(GameplayTags_AF::InputTagAbilityOne);
		OwnHero->GetELAbilitySystem()->AbilityInputTagReleased(GameplayTags_AF::InputTagAbilityOne);

		// The key of Interact: the same call the input binding makes on the guest's machine.
		bool bHeld = true;
		OwnHero->ProcessEvent(OwnHero->FindFunctionChecked(TEXT("ServerSetInteractHeld")), &bHeld);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopWait_AF(this, TEXT("the guest's dodge on the host"), []() { return GetGuestHero() && GetGuestHero()->HasGameplayTag(GameplayTags_AF::CooldownDodge); }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopWait_AF(this, TEXT("the guest's Interact on the host"), []() { return GetGuestHero() && GetGuestHero()->IsInteractHeld(); }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopWait_AF(this, TEXT("the guest's steps on the host"), [Memory]()
	{
		if (AHeroCharacter_AF* OwnHero = GetHero(GetLocalPlayer(false)))
		{
			// Away from the host, who started right next to the guest.
			OwnHero->AddMovementInput((Memory->GuestSpot - Memory->HostSpot).GetSafeNormal2D(), 1.0f);
		}
		return GetGuestHero() && FVector::Dist2D(GetGuestHero()->GetActorLocation(), Memory->GuestSpot) > 400.0f;
	}, 0.0));

	// The goal pays both; the guest sees it all on its own machine.
	ADD_LATENT_AUTOMATION_COMMAND(FCoopStep_AF([]()
	{
		AHeroCharacter_AF* OwnHero = GetHero(GetLocalPlayer(false));
		bool bHeld = false;
		OwnHero->ProcessEvent(OwnHero->FindFunctionChecked(TEXT("ServerSetInteractHeld")), &bHeld);
		ClearMap();
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopWait_AF(this, TEXT("the exits"), []() { return FindPortal(EPortalAction_AF::ToAbyss) != nullptr && GetGoal(false) && GetGoal(false)->GetPhase() == EGoalPhase_AF::Open; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));

	// Each looks at the same spots from their own window: the crystals there are not the same.
	ADD_LATENT_AUTOMATION_COMMAND(FCoopStep_AF([]()
	{
		TArray<ARewardShard_AF*> Choice = FindChoice(GetGuestOnHost());
		if (Choice.Num() > 0)
		{
			StandAt(GetGuestHero(), Choice[0]->GetActorLocation());
			StandAt(GetHostHero(), Choice[0]->GetActorLocation() + FVector(0.0f, 700.0f, 0.0f));
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopShot_AF(false, TEXT("C01_GuestWindow")));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopShot_AF(true, TEXT("C02_HostWindow")));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopStep_AF([this, Memory]()
	{
		const APlayerState_AF* Host = GetLocalPlayer(true);
		APlayerState_AF* Guest = GetGuestOnHost();
		TestTrue(TEXT("The goal pays the host"), Host->GetWallet().Echoes >= 100);
		TestTrue(TEXT("The goal pays the guest"), Guest->GetWallet().Echoes >= 100);
		TestEqual(TEXT("The guest sees its own wallet"), GetLocalPlayer(false)->GetWallet().Echoes, Guest->GetWallet().Echoes);

		// GDD 19.9: each has a choice of their own.
		TArray<ARewardShard_AF*> HostChoice = FindChoice(Host);
		TArray<ARewardShard_AF*> GuestChoice = FindChoice(Guest);
		TestTrue(TEXT("The host has a choice"), HostChoice.Num() >= 3);
		TestTrue(TEXT("The guest has a choice"), GuestChoice.Num() >= 3);
		for (ARewardShard_AF* Shard : HostChoice)
		{
			TestFalse(TEXT("No option is shared"), GuestChoice.Contains(Shard));
		}
		if (GuestChoice.Num() > 0)
		{
			Take(GuestChoice[0], GetGuestHero());
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopWait_AF(this, TEXT("the guest's artifact"), []() { return GetGuestOnHost() && GetGuestOnHost()->GetArtifacts().Num() == 1; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopStep_AF([this]()
	{
		LetGo();
		const APlayerState_AF* Host = GetLocalPlayer(true);
		TestEqual(TEXT("The guest's choice gives the host nothing"), Host->GetArtifacts().Num(), 0);
		TestEqual(TEXT("The guest's machine knows its artifact"), GetLocalPlayer(false)->GetArtifacts().Num(), 1);
		TArray<ARewardShard_AF*> Choice = FindChoice(Host);
		if (TestTrue(TEXT("The host's choice still stands"), Choice.Num() >= 3))
		{
			Take(Choice[0], GetHostHero());
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopWait_AF(this, TEXT("the host's artifact"), []() { return GetLocalPlayer(true) && GetLocalPlayer(true)->GetArtifacts().Num() == 1; }, 0.0));

	// One shop, personal purchases.
	ADD_LATENT_AUTOMATION_COMMAND(FCoopStep_AF([this, Memory]()
	{
		LetGo();
		Memory->Host = GetLocalPlayer(true)->GetWallet();
		Memory->Guest = GetGuestOnHost()->GetWallet();
		AHeroCharacter_AF* Guest = GetGuestHero();
		Guest->GetELAbilitySystem()->SetNumericAttributeBase(UHealthSet_AF::GetHealthAttribute(), Guest->GetMaxHealth() * 0.5f);
		TArray<ARewardShard_AF*> Heals = FindShards([](ARewardShard_AF* Shard) { return Shard->GetOffer().Kind == EOfferKind_AF::SmallHeal; });
		if (TestEqual(TEXT("One healing offer"), Heals.Num(), 1))
		{
			Take(Heals[0], Guest);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopWait_AF(this, TEXT("the guest's purchase"), [Memory]() { return GetGuestOnHost() && GetGuestOnHost()->GetWallet().Echoes < Memory->Guest.Echoes; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopStep_AF([this, Memory]()
	{
		LetGo();
		TestEqual(TEXT("The guest pays for the guest"), GetGuestOnHost()->GetWallet().Echoes, Memory->Guest.Echoes - 45);
		TestEqual(TEXT("The host pays nothing"), GetLocalPlayer(true)->GetWallet().Echoes, Memory->Host.Echoes);
		TArray<ARewardShard_AF*> Heals = FindShards([](ARewardShard_AF* Shard) { return Shard->GetOffer().Kind == EOfferKind_AF::SmallHeal; });
		TestEqual(TEXT("The offer stays for the host"), Heals.Num(), 1);
		if (Heals.Num() == 1)
		{
			TestFalse(TEXT("The host can still buy it"), Heals[0]->IsTakenBy(GetLocalPlayer(true)));
			TestTrue(TEXT("The guest cannot buy it twice"), Heals[0]->IsTakenBy(GetGuestOnHost()));
		}
		AHeroCharacter_AF* Guest = GetGuestHero();
		Memory->GuestHealth = Guest->GetHealth() / Guest->GetMaxHealth();
		Memory->Guest = GetGuestOnHost()->GetWallet();
		Memory->Host = GetLocalPlayer(true)->GetWallet();
		UseTogether(FindPortal(EPortalAction_AF::ToAbyss));
	}));
	// Every dimension leads back to the Abyss (2026-11-09); both take the next portal there.
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(4.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopWait_AF(this, TEXT("both back in the Abyss"), []() { return BothOnMap(TEXT("L_Abyss")) && FindPortal(EPortalAction_AF::Return) != nullptr && FindPortal(EPortalAction_AF::Enter) != nullptr; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopStep_AF([]() { UseTogether(FindPortal(EPortalAction_AF::Enter)); }));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(4.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopWait_AF(this, TEXT("the second dimension"), []() { return InDimension(2); }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));

	// Everything of both crosses; then the guest falls and the host brings it back.
	ADD_LATENT_AUTOMATION_COMMAND(FCoopStep_AF([this, Memory]()
	{
		const APlayerState_AF* Guest = GetGuestOnHost();
		const AHeroCharacter_AF* GuestHero = GetGuestHero();
		TestEqual(TEXT("The guest's wallet crosses"), Guest->GetWallet().Echoes, Memory->Guest.Echoes);
		TestEqual(TEXT("The host's wallet crosses"), GetLocalPlayer(true)->GetWallet().Echoes, Memory->Host.Echoes);
		TestEqual(TEXT("The guest's artifact crosses"), Guest->GetArtifacts().Num(), 1);
		TestEqual(TEXT("The host's artifact crosses"), GetLocalPlayer(true)->GetArtifacts().Num(), 1);
		TestEqual(TEXT("The guest's health crosses"), GuestHero->GetHealth() / GuestHero->GetMaxHealth(), Memory->GuestHealth, 0.02f);
		TestEqual(TEXT("The guest's machine knows its wallet"), GetLocalPlayer(false)->GetWallet().Echoes, Memory->Guest.Echoes);

		if (UDebugSubsystem_AF* Debug = UDebugSubsystem_AF::Get(FindWorld(true)))
		{
			Debug->SetGodMode(false);
			Debug->SetGodMode(true);
		}
		GetGameMode()->HandleHeroOutOfHealth(GetGuestHero());
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopWait_AF(this, TEXT("the guest's soul on its own machine"), []() { return GetHero(GetLocalPlayer(false)) && GetHero(GetLocalPlayer(false))->IsInSoulForm(); }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopShot_AF(false, TEXT("C03_GuestSoul")));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopStep_AF([this]()
	{
		TestTrue(TEXT("The guest is a soul"), GetGuestHero()->IsInSoulForm());
		TestTrue(TEXT("A soul leaves the attempt running"), GetRun()->IsAttemptRunning());
		UWorld* World = FindWorld(true);
		bool bShell = false;
		for (TActorIterator<ASoulShell_AF> It(World); It; ++It)
		{
			bShell = true;
			It->bHeldByTest = true;
			StandAt(GetHostHero(), It->GetActorLocation());
		}
		TestTrue(TEXT("The soul leaves a shell"), bShell);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopWait_AF(this, TEXT("the rescue"), []() { return GetGuestHero() && GetGuestHero()->IsAlive() && !GetGuestHero()->IsInSoulForm(); }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopWait_AF(this, TEXT("the rescue on the guest's machine"), []() { return GetHero(GetLocalPlayer(false)) && !GetHero(GetLocalPlayer(false))->IsInSoulForm(); }, 0.0));

	// Home: both banks.
	ADD_LATENT_AUTOMATION_COMMAND(FCoopStep_AF([]() { ClearMap(); }));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopWait_AF(this, TEXT("the way back to the Abyss"), []() { return FindPortal(EPortalAction_AF::ToAbyss) != nullptr; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopStep_AF([]() { UseTogether(FindPortal(EPortalAction_AF::ToAbyss)); }));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(4.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopWait_AF(this, TEXT("the way home in the Abyss"), []() { return BothOnMap(TEXT("L_Abyss")) && FindPortal(EPortalAction_AF::Return) != nullptr; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopStep_AF([Memory]()
	{
		Memory->Host = GetLocalPlayer(true)->GetWallet();
		Memory->Guest = GetGuestOnHost()->GetWallet();
		UseTogether(FindPortal(EPortalAction_AF::Return));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(4.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopWait_AF(this, TEXT("both at home"), []() { return BothOnMap(TEXT("L_Interworld")); }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopStep_AF([this, Memory, SeedVariable]()
	{
		TestEqual(TEXT("The host's bank"), GetRun()->GetBanked(GetLocalPlayer(true)).Echoes, Memory->Host.Echoes);
		TestEqual(TEXT("The guest's bank on the host"), GetRun()->GetBanked(GetGuestOnHost()).Echoes, Memory->Guest.Echoes);
		const URunSubsystem_AF* GuestRun = URunSubsystem_AF::Get(FindWorld(false));
		TestEqual(TEXT("The guest's bank on its own machine (its own profile)"), GuestRun ? GuestRun->GetBanked(GetLocalPlayer(false)).Echoes : -1, Memory->Guest.Echoes);
		TestTrue(TEXT("The hero of the guest comes home"), GetGuestHero()->IsA(Memory->GuestClass));
		SeedVariable->Set(0);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCoopDefeatTest_AF, "Deep.Map.CoopDefeat",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCoopDefeatTest_AF::RunTest(const FString& Parameters)
{
	IConsoleVariable* SeedVariable = IConsoleManager::Get().FindConsoleVariable(TEXT("Afterform.Run.Seed"));
	if (!TestNotNull(TEXT("Seed setting"), SeedVariable))
	{
		return false;
	}
	SeedVariable->Set(82);

	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_Abyss")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartCoopSession_AF());
	ADD_LATENT_AUTOMATION_COMMAND(FCoopWait_AF(this, TEXT("both in the Abyss"), []() { return BothOnMap(TEXT("L_Abyss")) && FindPortal(EPortalAction_AF::Enter) != nullptr; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopStep_AF([]()
	{
		Protect();
		UseTogether(FindPortal(EPortalAction_AF::Enter));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopWait_AF(this, TEXT("a dimension"), []() { return InDimension(1); }, 0.0));

	// While one lives the attempt goes on; when the last falls it is over (GDD 17.3).
	ADD_LATENT_AUTOMATION_COMMAND(FCoopStep_AF([this]()
	{
		FWallet_AF Gift;
		Gift.Echoes = 400;
		GetRun()->EarnForEveryone(FindWorld(true), Gift);
		GetGameMode()->HandleHeroOutOfHealth(GetGuestHero());
		TestTrue(TEXT("One soul: the attempt goes on"), GetRun()->IsAttemptRunning());
		GetGameMode()->HandleHeroOutOfHealth(GetHostHero());
		TestFalse(TEXT("Both fallen: the attempt ends"), GetRun()->IsAttemptRunning());
		TestEqual(TEXT("It ends as a defeat"), GetRun()->GetLastOutcome(), EAttemptOutcome_AF::Defeat);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopWait_AF(this, TEXT("both at home"), []() { return BothOnMap(TEXT("L_Interworld")); }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopStep_AF([this, SeedVariable]()
	{
		TestEqual(TEXT("A quarter for the host"), GetRun()->GetBanked(GetLocalPlayer(true)).Echoes, 100);
		TestEqual(TEXT("A quarter for the guest"), GetRun()->GetBanked(GetGuestOnHost()).Echoes, 100);
		const URunSubsystem_AF* GuestRun = URunSubsystem_AF::Get(FindWorld(false));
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
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCoopFindGameTest_AF, "Deep.Map.CoopFindGame",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCoopFindGameTest_AF::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_Interworld")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartCoopSession_AF());
	ADD_LATENT_AUTOMATION_COMMAND(FCoopWait_AF(this, TEXT("both in the hub"), []() { return BothOnMap(TEXT("L_Interworld")); }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopStep_AF([this]()
	{
		USessionSubsystem_AF* Host = USessionSubsystem_AF::Get(FindWorld(true));
		if (TestNotNull(TEXT("The host has the session subsystem"), Host))
		{
			Host->AnnounceGame();
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopWait_AF(this, TEXT("the game is announced"), []()
	{
		const USessionSubsystem_AF* Host = USessionSubsystem_AF::Get(FindWorld(true));
		return Host && Host->IsAnnounced();
	}, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopStep_AF([]()
	{
		if (USessionSubsystem_AF* Guest = USessionSubsystem_AF::Get(FindWorld(false)))
		{
			Guest->FindGames();
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopWait_AF(this, TEXT("the search ends"), []()
	{
		const USessionSubsystem_AF* Guest = USessionSubsystem_AF::Get(FindWorld(false));
		return Guest && Guest->HasSearched() && !Guest->IsSearching();
	}, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopStep_AF([this]()
	{
		const USessionSubsystem_AF* Guest = USessionSubsystem_AF::Get(FindWorld(false));
		TestTrue(TEXT("The guest finds the host's game nearby"), Guest && Guest->GetFoundGames().Num() >= 1);
		if (Guest && Guest->GetFoundGames().Num() > 0)
		{
			TestEqual(TEXT("It names the host's computer"), Guest->GetFoundGames()[0].HostName, FString(FPlatformProcess::ComputerName()));
		}
		if (USessionSubsystem_AF* Host = USessionSubsystem_AF::Get(FindWorld(true)))
		{
			Host->EndSession();
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

/**
 * A guest follows its host through refusals (owner's co-op test of 2026-11-14 over Steam: the host was still loading the next
 * map, Steam's relay turned the guest away, and the guest stayed behind in its own hub). A plain socket waits instead, so the
 * tests of this network never saw it: here the host turns the guest away twice on purpose (Afterform.Net.RejectLogins).
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCoopFollowHostTest_AF, "Deep.Map.CoopFollowHost",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCoopFollowHostTest_AF::RunTest(const FString& Parameters)
{
	IConsoleVariable* SeedVariable = IConsoleManager::Get().FindConsoleVariable(TEXT("Afterform.Run.Seed"));
	IConsoleVariable* Reject = IConsoleManager::Get().FindConsoleVariable(TEXT("Afterform.Net.RejectLogins"));
	if (!TestNotNull(TEXT("Seed setting"), SeedVariable) || !TestNotNull(TEXT("The refusal tool"), Reject))
	{
		return false;
	}
	SeedVariable->Set(83);
	// The engine reports each refusal as an error of the network: here they are the point of the test.
	AddExpectedError(TEXT("BroadcastNetworkFailure"), EAutomationExpectedErrorFlags::Contains, 0);
	TSharedRef<int32> RefusalsBefore = MakeShared<int32>(0);

	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_Abyss")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartCoopSession_AF());
	ADD_LATENT_AUTOMATION_COMMAND(FCoopWait_AF(this, TEXT("both in the Abyss"), []() { return BothOnMap(TEXT("L_Abyss")) && FindPortal(EPortalAction_AF::Enter) != nullptr; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopStep_AF([Reject, RefusalsBefore]()
	{
		Protect();
		const USessionSubsystem_AF* Guest = USessionSubsystem_AF::Get(FindWorld(false));
		*RefusalsBefore = Guest ? Guest->GetRefusals() : 0;
		// The next two guests at the door are turned away: the host "is still loading".
		Reject->Set(2);
		UseTogether(FindPortal(EPortalAction_AF::Enter));
	}));
	// The guest is thrown back into its own hub twice and comes again each time; then it stands in the dimension with the host.
	ADD_LATENT_AUTOMATION_COMMAND(FCoopWait_AF(this, TEXT("the guest reaches the host's dimension after two refusals"), [Reject]()
	{
		return Reject->GetInt() == 0 && InDimension(1);
	}, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopStep_AF([this, SeedVariable, Reject, RefusalsBefore]()
	{
		TestEqual(TEXT("Both refusals were spent"), Reject->GetInt(), 0);
		const USessionSubsystem_AF* Guest = USessionSubsystem_AF::Get(FindWorld(false));
		TestTrue(TEXT("The guest met the refusals and tried again"), Guest && Guest->GetRefusals() >= *RefusalsBefore + 2);
		TestFalse(TEXT("The guest is not following any more: it arrived"), Guest && Guest->IsFollowingHost() && FindWorld(false) == nullptr);
		TestNotNull(TEXT("The guest's hero stands on the host"), GetGuestHero());
		SeedVariable->Set(0);
		Reject->Set(0);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	return true;
}

// The team chat (GDD 21.12): the guest types a line and sends it, both machines hear it once, with the writer's name;
// a line that is dropped (Esc) reaches nobody. With rendering the windows are saved (C5*).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCoopChatTest_AF, "Deep.Map.CoopChat",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCoopChatTest_AF::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_Interworld")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartCoopSession_AF());
	ADD_LATENT_AUTOMATION_COMMAND(FCoopWait_AF(this, TEXT("both in the hub"), []() { return BothOnMap(TEXT("L_Interworld")); }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopStep_AF([this]()
	{
		APlayerController_AF* Guest = FindWorld(false) ? Cast<APlayerController_AF>(FindWorld(false)->GetFirstPlayerController()) : nullptr;
		if (!TestNotNull(TEXT("The guest's own controller"), Guest))
		{
			return;
		}
		TestTrue(TEXT("In a game with a host there is somebody to write to"), Guest->CanChat());
		// A line that is dropped: typed, then closed without sending.
		Guest->SetChatOpen(true);
		for (const TCHAR Letter : FString(TEXT("never sent")))
		{
			Guest->HandleMenuChar(Letter);
		}
		Guest->SetChatOpen(false, false);
		// The line that is sent: every typed letter is taken by the chat, not by the game.
		Guest->SetChatOpen(true);
		TestTrue(TEXT("The line is being typed"), Guest->IsChatOpen());
		for (const TCHAR Letter : FString(TEXT("To the Well!")))
		{
			TestTrue(TEXT("A typed letter goes into the line"), Guest->HandleMenuChar(Letter));
		}
		TestEqual(TEXT("The line as typed"), Guest->GetChatDraft(), FString(TEXT("To the Well!")));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopShot_AF(false, TEXT("C50_ChatTyping")));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopStep_AF([]()
	{
		if (APlayerController_AF* Guest = FindWorld(false) ? Cast<APlayerController_AF>(FindWorld(false)->GetFirstPlayerController()) : nullptr)
		{
			Guest->SetChatOpen(false, true);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopShot_AF(true, TEXT("C51_ChatHeard")));
	ADD_LATENT_AUTOMATION_COMMAND(FCoopStep_AF([this]()
	{
		for (const bool bHost : { true, false })
		{
			const APlayerController_AF* Player = FindWorld(bHost) ? Cast<APlayerController_AF>(FindWorld(bHost)->GetFirstPlayerController()) : nullptr;
			if (!TestNotNull(TEXT("A controller of this machine"), Player))
			{
				continue;
			}
			// Lines that a player wrote; the others are events of the team (the guest joining).
			TArray<APlayerController_AF::FChatLine_AF> Written;
			int32 Joins = 0;
			for (const APlayerController_AF::FChatLine_AF& Line : Player->GetChatLines())
			{
				if (Line.bEvent)
				{
					Joins += Line.Text.Contains(Line.Author) ? 1 : 0;
				}
				else
				{
					Written.Add(Line);
				}
			}
			TestEqual(FString::Printf(TEXT("One line heard (%s)"), bHost ? TEXT("host") : TEXT("guest")), Written.Num(), 1);
			if (Written.Num() == 1)
			{
				TestEqual(TEXT("The line as it was sent"), Written[0].Text, FString(TEXT("To the Well!")));
				TestFalse(TEXT("The line carries the writer's name"), Written[0].Author.IsEmpty());
			}
			if (bHost)
			{
				// The team's events come through the same panel: the host was told that the guest joined.
				TestEqual(TEXT("The host's chat tells that the guest joined"), Joins, 1);
			}
			TestFalse(TEXT("Nobody is typing any more"), Player->IsChatOpen());
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	return true;
}

#endif
