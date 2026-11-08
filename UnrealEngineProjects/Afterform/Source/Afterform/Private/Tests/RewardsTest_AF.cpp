// Rewards of an attempt (GDD 16, 19, task PRG-05): currencies, the choice of one artifact of three, the shop as a place, banking at
// the return, a quarter after a defeat, the hero's state between dimensions, and the artifacts' own rules.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AbilitySystem/Attributes/HealthSet_AF.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Characters/CharacterData_AF.h"
#include "Characters/EnemyCharacter_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Core/Artifacts_AF.h"
#include "Core/DebugSubsystem_AF.h"
#include "Core/GameMode_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Core/PlayerState_AF.h"
#include "Core/RunSubsystem_AF.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "World/AbyssPortal_AF.h"
#include "World/DimensionGoal_AF.h"
#include "World/RewardShard_AF.h"

namespace RewardsTestUtils_AF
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

	/** Returns the hero of the first player. */
	static AHeroCharacter_AF* GetHero()
	{
		UWorld* World = GetPlayWorld();
		APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
		return PlayerController ? Cast<AHeroCharacter_AF>(PlayerController->GetPawn()) : nullptr;
	}

	/** Returns the player state of the first player. */
	static APlayerState_AF* GetPlayer()
	{
		AHeroCharacter_AF* Hero = GetHero();
		return Hero ? Hero->GetPlayerState<APlayerState_AF>() : nullptr;
	}

	/** Returns the goal of the map. */
	static ADimensionGoal_AF* GetGoal()
	{
		UWorld* World = GetPlayWorld();
		for (TActorIterator<ADimensionGoal_AF> It(World); World && It; ++It)
		{
			return *It;
		}
		return nullptr;
	}

	/** Finds an open portal by what it does. */
	static AAbyssPortal_AF* FindPortal(EPortalAction_AF Action)
	{
		UWorld* World = GetPlayWorld();
		for (TActorIterator<AAbyssPortal_AF> It(World); World && It; ++It)
		{
			if (It->GetSpec().Action == Action && It->GetState() == EPortalState_AF::Active)
			{
				return *It;
			}
		}
		return nullptr;
	}

	/** Finds the shards of the map that pass a test. */
	static TArray<ARewardShard_AF*> FindShards(TFunction<bool(const FOffer_AF&)> Test)
	{
		TArray<ARewardShard_AF*> Found;
		UWorld* World = GetPlayWorld();
		for (TActorIterator<ARewardShard_AF> It(World); World && It; ++It)
		{
			if (Test(It->GetOffer()))
			{
				Found.Add(*It);
			}
		}
		return Found;
	}

	/** Stands the hero at a spot and holds F there. */
	static void StandAt(const FVector& Spot)
	{
		if (AHeroCharacter_AF* Hero = GetHero())
		{
			Hero->SetActorLocation(Spot + FVector(0.0f, 0.0f, Hero->GetSimpleCollisionHalfHeight() + 30.0f), false, nullptr, ETeleportType::TeleportPhysics);
		}
	}

	/** Uses a portal. */
	static void Use(AAbyssPortal_AF* Portal)
	{
		if (Portal)
		{
			Portal->bHeldByTest = true;
			StandAt(Portal->GetActorLocation() + Portal->GetActorForwardVector() * 500.0f);
		}
	}

	/** Takes a shard. */
	static void Take(ARewardShard_AF* Shard)
	{
		if (Shard)
		{
			Shard->bHeldByTest = true;
			StandAt(Shard->GetActorLocation());
		}
	}
}

using namespace RewardsTestUtils_AF;

/** Runs a lambda once as a latent step. */
DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FRewardStep_AF, TFunction<void()>, Step);
bool FRewardStep_AF::Update()
{
	Step();
	return true;
}

/** Waits until a condition holds. */
DEFINE_LATENT_AUTOMATION_COMMAND_FOUR_PARAMETER(FRewardWait_AF, FAutomationTestBase*, Test, FString, What, TFunction<bool()>, Done, double, StartTime);
bool FRewardWait_AF::Update()
{
	if (StartTime <= 0.0)
	{
		StartTime = FPlatformTime::Seconds();
	}
	if (Done())
	{
		return true;
	}
	if (FPlatformTime::Seconds() - StartTime > 40.0)
	{
		Test->AddError(FString::Printf(TEXT("Waited too long: %s"), *What));
		return true;
	}
	return false;
}

static bool InDimension()
{
	const ADimensionGoal_AF* Goal = GetGoal();
	return GetHero() && Goal && Goal->GetPhase() == EGoalPhase_AF::Hunting;
}

static bool IsChoice(const FOffer_AF& Offer)
{
	return Offer.bFreeChoice;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRewardsTest_AF, "Afterform.Map.Rewards",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRewardsTest_AF::RunTest(const FString& Parameters)
{
	IConsoleVariable* SeedVariable = IConsoleManager::Get().FindConsoleVariable(TEXT("Afterform.Run.Seed"));
	if (!TestNotNull(TEXT("Seed setting"), SeedVariable))
	{
		return false;
	}
	SeedVariable->Set(77);
	TSharedRef<FWallet_AF> Before = MakeShared<FWallet_AF>();

	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_Abyss")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FRewardWait_AF(this, TEXT("the portals"), []() { return FindPortal(EPortalAction_AF::Enter) != nullptr; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FRewardStep_AF([]() { Use(FindPortal(EPortalAction_AF::Enter)); }));
	ADD_LATENT_AUTOMATION_COMMAND(FRewardWait_AF(this, TEXT("a dimension"), []() { return InDimension(); }, 0.0));

	// The goal pays and offers one of three.
	ADD_LATENT_AUTOMATION_COMMAND(FRewardStep_AF([this]()
	{
		APlayerState_AF* Player = GetPlayer();
		TestEqual(TEXT("The attempt starts with an empty wallet"), Player ? Player->GetWallet().Echoes : -1, 0);
		GetGoal()->ExitGatherTime = 0.5f;
		if (UDebugSubsystem_AF* Debug = UDebugSubsystem_AF::Get(GetPlayWorld()))
		{
			Debug->KillAllEnemies();
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FRewardWait_AF(this, TEXT("the exits and the shop"), []() { return FindPortal(EPortalAction_AF::ToAbyss) != nullptr; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FRewardStep_AF([this, Before]()
	{
		APlayerState_AF* Player = GetPlayer();
		const FWallet_AF Wallet = Player ? Player->GetWallet() : FWallet_AF();
		AddInfo(FString::Printf(TEXT("After the goal: %d Echoes, %d Memories, %d Sparks"), Wallet.Echoes, Wallet.Memories, Wallet.Sparks));
		TestTrue(TEXT("Elite and goal pay Echoes (ECONOMY 19.5, 19.9.4)"), Wallet.Echoes >= 145);
		TestTrue(TEXT("The goal pays Memories"), Wallet.Memories >= 1);
		TestEqual(TEXT("One artifact of three, of four at a strong Tempo"), FindShards(IsChoice).Num(), URunSubsystem_AF::Get(GetHero())->GetRun().Tempo >= 60 ? 4 : 3);
		TestEqual(TEXT("Six offers in the shop (GDD 19.6)"), FindShards([](const FOffer_AF& Offer) { return !Offer.bFreeChoice; }).Num(), 6);

		// Hurt, so the healing can be seen; a Broken Halo cannot be tested through a full-health hero either.
		AHeroCharacter_AF* Hero = GetHero();
		Hero->GetELAbilitySystem()->SetNumericAttributeBase(UHealthSet_AF::GetHealthAttribute(), Hero->GetMaxHealth() * 0.5f);
		*Before = Wallet;
		Take(FindShards(IsChoice)[0]);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FRewardWait_AF(this, TEXT("the chosen artifact"), []() { return GetPlayer() && GetPlayer()->GetArtifacts().Num() == 1; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FRewardStep_AF([this, Before]()
	{
		APlayerState_AF* Player = GetPlayer();
		TestEqual(TEXT("The choice is free"), Player->GetWallet().Echoes, Before->Echoes);
		TArray<ARewardShard_AF*> Left = FindShards(IsChoice);
		int32 Open = 0;
		for (ARewardShard_AF* Shard : Left)
		{
			Open += GetGoal()->HasTakenChoice(Player) ? 0 : 1;
		}
		TestEqual(TEXT("Only one of three"), Open, 0);
		if (Left.Num() > 0)
		{
			Take(Left[0]);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FRewardStep_AF([this, Before]()
	{
		TestEqual(TEXT("A second free artifact is refused"), GetPlayer()->GetArtifacts().Num(), 1);
		TArray<ARewardShard_AF*> Heals = FindShards([](const FOffer_AF& Offer) { return Offer.Kind == EOfferKind_AF::SmallHeal; });
		if (TestEqual(TEXT("A healing offer"), Heals.Num(), 1))
		{
			Take(Heals[0]);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FRewardWait_AF(this, TEXT("the purchase"), [Before]() { return GetPlayer() && GetPlayer()->GetWallet().Echoes < Before->Echoes; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FRewardStep_AF([this, Before]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		TestEqual(TEXT("The shop takes its price (ECONOMY 19.11.1)"), GetPlayer()->GetWallet().Echoes, Before->Echoes - 45);
		TestEqual(TEXT("Healing restores 25%"), Hero->GetHealth(), Hero->GetMaxHealth() * 0.75f);

		// A price that cannot be met changes nothing.
		*Before = GetPlayer()->GetWallet();
		URunSubsystem_AF* Run = URunSubsystem_AF::Get(Hero);
		TestFalse(TEXT("An offer above the wallet is refused"), Run->Pay(GetPlayer(), Before->Echoes + 1, 0));
		TestEqual(TEXT("A refused price costs nothing"), GetPlayer()->GetWallet().Echoes, Before->Echoes);
		Use(FindPortal(EPortalAction_AF::ToAbyss));
	}));
	// Every dimension leads back to the Abyss (2026-11-09); the next portal is taken there.
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(4.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FRewardWait_AF(this, TEXT("back in the Abyss"), []() { return FindPortal(EPortalAction_AF::Return) != nullptr && FindPortal(EPortalAction_AF::Enter) != nullptr; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FRewardStep_AF([]() { Use(FindPortal(EPortalAction_AF::Enter)); }));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(4.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FRewardWait_AF(this, TEXT("the second dimension"), []() { return InDimension(); }, 0.0));

	// The hero, the wallet and the artifact crossed the portal.
	ADD_LATENT_AUTOMATION_COMMAND(FRewardStep_AF([this, Before]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		APlayerState_AF* Player = GetPlayer();
		TestEqual(TEXT("Health crosses the portal"), Hero->GetHealth(), Hero->GetMaxHealth() * 0.75f);
		TestEqual(TEXT("The wallet crosses the portal"), Player->GetWallet().Echoes, Before->Echoes);
		TestEqual(TEXT("The artifact crosses the portal"), Player->GetArtifacts().Num(), 1);
		GetGoal()->ExitGatherTime = 0.5f;
		if (UDebugSubsystem_AF* Debug = UDebugSubsystem_AF::Get(GetPlayWorld()))
		{
			Debug->KillAllEnemies();
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FRewardWait_AF(this, TEXT("the way back to the Abyss"), []() { return FindPortal(EPortalAction_AF::ToAbyss) != nullptr; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FRewardStep_AF([]() { Use(FindPortal(EPortalAction_AF::ToAbyss)); }));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(4.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FRewardWait_AF(this, TEXT("the way home"), []() { return FindPortal(EPortalAction_AF::Return) != nullptr; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FRewardStep_AF([Before]()
	{
		*Before = GetPlayer()->GetWallet();
		Use(FindPortal(EPortalAction_AF::Return));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(4.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FRewardWait_AF(this, TEXT("the Interworld"), []()
	{
		UWorld* World = GetPlayWorld();
		return World && GetHero() && World->GetMapName().Contains(TEXT("L_Interworld"));
	}, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FRewardStep_AF([this, Before, SeedVariable]()
	{
		const URunSubsystem_AF* Run = URunSubsystem_AF::Get(GetHero());
		const APlayerState_AF* Player = GetPlayer();
		if (TestNotNull(TEXT("Run after the return"), Run) && TestNotNull(TEXT("Player in the hub"), Player))
		{
			TestEqual(TEXT("A safe return banks all Echoes (GDD 19.2)"), Run->GetBanked(Player).Echoes, Before->Echoes);
			TestEqual(TEXT("A safe return banks all Memories"), Run->GetBanked(Player).Memories, Before->Memories);
			TestEqual(TEXT("Artifacts stay in the attempt (GDD 9.5)"), Player->GetArtifacts().Num(), 0);
			TestEqual(TEXT("The run's wallet is empty again"), Player->GetWallet().Echoes, 0);
		}
		SeedVariable->Set(0);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArtifactRulesTest_AF, "Afterform.Map.ArtifactRules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FArtifactRulesTest_AF::RunTest(const FString& Parameters)
{
	TSharedRef<FWallet_AF> Before = MakeShared<FWallet_AF>();

	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_Abyss")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FRewardWait_AF(this, TEXT("the portals"), []() { return FindPortal(EPortalAction_AF::Enter) != nullptr; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FRewardStep_AF([]() { Use(FindPortal(EPortalAction_AF::Enter)); }));
	ADD_LATENT_AUTOMATION_COMMAND(FRewardWait_AF(this, TEXT("a dimension"), []() { return InDimension(); }, 0.0));

	// The Broken Halo stops one lethal hit; the Ash answers the second chance; the third fall ends the attempt with a quarter.
	ADD_LATENT_AUTOMATION_COMMAND(FRewardStep_AF([this]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		APlayerState_AF* Player = GetPlayer();
		URunSubsystem_AF* Run = URunSubsystem_AF::Get(Hero);
		AGameMode_AF* GameMode = Hero->GetWorld()->GetAuthGameMode<AGameMode_AF>();
		Run->AddArtifact(Player, EArtifact_AF::BrokenHalo);
		Run->AddArtifact(Player, EArtifact_AF::AshOfFirstReturn);
		FWallet_AF Gift;
		Gift.Echoes = 400;
		Gift.Memories = 4;
		Run->Earn(Player, Gift);
		GameMode->HandleHeroOutOfHealth(Hero);
		TestFalse(TEXT("The Halo spends no second chance"), Player->IsSecondChanceUsed());
		TestTrue(TEXT("The Halo leaves the hero alive"), Hero->IsAlive());
		TestTrue(TEXT("The Halo protects for a moment"), Hero->HasGameplayTag(GameplayTags_AF::StateReturnProtection));
		GameMode->HandleHeroOutOfHealth(Hero);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FRewardStep_AF([this]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		APlayerState_AF* Player = GetPlayer();
		TestTrue(TEXT("The second fall spends the second chance"), Player->IsSecondChanceUsed());
		TestTrue(TEXT("The Ash stops stun after the second chance"), Hero->HasGameplayTag(GameplayTags_AF::StateStandFirst));
		Hero->GetWorld()->GetAuthGameMode<AGameMode_AF>()->HandleHeroOutOfHealth(Hero);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FRewardWait_AF(this, TEXT("the Interworld after the defeat"), []()
	{
		UWorld* World = GetPlayWorld();
		return World && GetHero() && World->GetMapName().Contains(TEXT("L_Interworld"));
	}, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FRewardStep_AF([this]()
	{
		const URunSubsystem_AF* Run = URunSubsystem_AF::Get(GetHero());
		const APlayerState_AF* Player = GetPlayer();
		if (TestNotNull(TEXT("Run after the defeat"), Run) && TestNotNull(TEXT("Player in the hub"), Player))
		{
			TestEqual(TEXT("A defeat keeps a quarter of the Echoes (GDD 19.2)"), Run->GetBanked(Player).Echoes, 100);
			TestEqual(TEXT("A defeat keeps a quarter of the Memories"), Run->GetBanked(Player).Memories, 1);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif
