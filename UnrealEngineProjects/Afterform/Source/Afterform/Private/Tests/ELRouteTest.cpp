// Tempo and Instability (GDD 9.7-9.10, task PRG-06). Afterform.Route.Rules checks the numbers without a world: levels, bonuses, rarity
// rolls. Afterform.Map.RoutePressure plays them: portals and time raise Instability, it pays and it brings invasions, the goal pays
// the Tempo, the Tempo shapes the free reward, falls cost, the shop stabilizes.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Characters/ELCharacterData.h"
#include "Characters/ELEnemyCharacter.h"
#include "Characters/ELHeroCharacter.h"
#include "Core/ELArtifacts.h"
#include "Core/ELDebugSubsystem.h"
#include "Core/ELGameMode.h"
#include "Core/ELPlayerState.h"
#include "Core/ELRouteRules.h"
#include "Core/ELRunSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Math/RandomStream.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "World/ELAbyssPortal.h"
#include "World/ELAbyssTypes.h"
#include "World/ELDimensionGoal.h"
#include "World/ELRewardShard.h"

namespace ELRouteTestUtils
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

	/** Living enemies an invasion brought. */
	static int32 CountInvaders()
	{
		int32 Count = 0;
		UWorld* World = GetPlayWorld();
		for (TActorIterator<AELEnemyCharacter> It(World); World && It; ++It)
		{
			Count += It->IsAlive() && It->ActorHasTag(ELRoute::InvaderTag) ? 1 : 0;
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

	/** True in a dimension whose goal is still open. */
	static bool InDimension()
	{
		const AELDimensionGoal* Goal = GetGoal();
		return GetHero() && Goal && Goal->GetPhase() == EELGoalPhase::Hunting;
	}
}

using namespace ELRouteTestUtils;

/** Runs a lambda once as a latent step. */
DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FELRouteStep, TFunction<void()>, Step);
bool FELRouteStep::Update()
{
	Step();
	return true;
}

/** Waits until a condition holds. */
DEFINE_LATENT_AUTOMATION_COMMAND_FOUR_PARAMETER(FELRouteWait, FAutomationTestBase*, Test, FString, What, TFunction<bool()>, Done, double, StartTime);
bool FELRouteWait::Update()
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FELRouteRulesTest, "Afterform.Route.Rules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FELRouteRulesTest::RunTest(const FString& Parameters)
{
	// The levels of GDD 9.7 and ECONOMY 19.8, on both sides of each border.
	TestTrue(TEXT("Tempo 19 is Broken"), ELRoute::GetTempoLevel(19) == EELTempoLevel::Broken);
	TestTrue(TEXT("A new attempt is Stable"), ELRoute::GetTempoLevel(ELRoute::StartTempo) == EELTempoLevel::Stable);
	TestTrue(TEXT("Tempo 40 is Clean"), ELRoute::GetTempoLevel(40) == EELTempoLevel::Clean);
	TestTrue(TEXT("Tempo 79 is Strong"), ELRoute::GetTempoLevel(79) == EELTempoLevel::Strong);
	TestTrue(TEXT("Tempo 80 is Perfect"), ELRoute::GetTempoLevel(80) == EELTempoLevel::Perfect);
	TestTrue(TEXT("Instability 25 is Stable"), ELRoute::GetInstabilityLevel(25.0f) == EELInstabilityLevel::Stable);
	TestTrue(TEXT("Instability 26 is Cracks"), ELRoute::GetInstabilityLevel(26.0f) == EELInstabilityLevel::Cracks);
	TestTrue(TEXT("Instability 51 is Rift"), ELRoute::GetInstabilityLevel(51.0f) == EELInstabilityLevel::Rift);
	TestTrue(TEXT("Instability 76 is Chaos"), ELRoute::GetInstabilityLevel(76.0f) == EELInstabilityLevel::Chaos);
	TestTrue(TEXT("Instability 91 is Collapse"), ELRoute::GetInstabilityLevel(91.0f) == EELInstabilityLevel::FormCollapse);

	// What they pay.
	TestEqual(TEXT("Cracks pay +10% Echoes"), ELRoute::GetEchoBonus(EELInstabilityLevel::Cracks), 1.1f, 0.001f);
	TestEqual(TEXT("Collapse pays +40% Echoes"), ELRoute::GetEchoBonus(EELInstabilityLevel::FormCollapse), 1.4f, 0.001f);
	TestEqual(TEXT("A low level brings no invasion"), ELRoute::GetInvasion(EELInstabilityLevel::Stable).Commons, 0);
	TestEqual(TEXT("A fight of one has the hard limit of GDD 15.6"), ELRoute::GetEnemyLimit(1), 14);
	TestEqual(TEXT("A fight of four has the hard limit of GDD 15.6"), ELRoute::GetEnemyLimit(4), 26);

	// The odds of a goal, over many rolls.
	const FELRarityOdds GoalOdds = ELArtifacts::GetGoalOdds(EELPortalType::Normal, false, false);
	const int32 Rolls = 20000;
	FRandomStream Random(11);
	TMap<EELRarity, int32> Counts;
	for (int32 Index = 0; Index < Rolls; ++Index)
	{
		Counts.FindOrAdd(ELArtifacts::RollRarity(GoalOdds, 0, 0, Random))++;
	}
	const auto Share = [&Counts, Rolls](EELRarity Rarity) { return 100.0f * Counts.FindRef(Rarity) / Rolls; };
	TestEqual(TEXT("A goal gives Uncommon 45% of the rest (ECONOMY 19.6)"), Share(EELRarity::Uncommon), 45.0f * 0.95f, 1.5f);
	TestEqual(TEXT("A goal has a cursed slot of 5%"), Share(EELRarity::Cursed), 5.0f, 1.0f);
	TestEqual(TEXT("A goal never gives Legendary"), Share(EELRarity::Legendary), 0.0f, 0.001f);

	// Instability moves the odds up.
	Counts.Reset();
	for (int32 Index = 0; Index < Rolls; ++Index)
	{
		Counts.FindOrAdd(ELArtifacts::RollRarity(GoalOdds, 8, 10, Random))++;
	}
	TestEqual(TEXT("Chaos adds 10 to the cursed slot"), Share(EELRarity::Cursed), 15.0f, 1.5f);
	TestEqual(TEXT("Chaos moves 8 points up to Rare"), Share(EELRarity::Rare), 33.0f * 0.85f, 1.5f);

	// A perfect Tempo and a boss leave Common out.
	Counts.Reset();
	for (int32 Index = 0; Index < Rolls; ++Index)
	{
		Counts.FindOrAdd(ELArtifacts::RollRarity(ELArtifacts::GetGoalOdds(EELPortalType::Normal, false, true), 0, 0, Random))++;
	}
	TestEqual(TEXT("A perfect Tempo gives no Common"), Share(EELRarity::Common), 0.0f, 0.001f);
	TestTrue(TEXT("Every row can be rolled, the cursed portal's too"), ELArtifacts::RollRarity(ELArtifacts::GetGoalOdds(EELPortalType::Cursed, false, false), 0, 0, Random) != EELRarity::Common);

	// Rarities the registry lacks fall to the nearest below.
	TArray<EELArtifact> Pool = { EELArtifact::InterworldBoots, EELArtifact::BrokenHalo, EELArtifact::TornCrown };
	TestTrue(TEXT("A Legendary roll takes the best below it"), ELArtifacts::TakeByRarity(Pool, EELRarity::Legendary, Random) == EELArtifact::BrokenHalo);
	TestTrue(TEXT("A cursed roll takes the cursed one"), ELArtifacts::TakeByRarity(Pool, EELRarity::Cursed, Random) == EELArtifact::TornCrown);
	TestEqual(TEXT("A taken artifact leaves the pool"), Pool.Num(), 1);
	TestTrue(TEXT("A cursed roll without one takes what is left"), ELArtifacts::TakeByRarity(Pool, EELRarity::Cursed, Random) == EELArtifact::InterworldBoots);
	TestTrue(TEXT("An empty pool gives nothing"), ELArtifacts::TakeByRarity(Pool, EELRarity::Rare, Random) == EELArtifact::None);
	TestTrue(TEXT("Clean raises a rarity"), ELArtifacts::RaiseRarity(EELRarity::Uncommon) == EELRarity::Rare);
	TestTrue(TEXT("A cursed option stays cursed"), ELArtifacts::RaiseRarity(EELRarity::Cursed) == EELRarity::Cursed);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FELRoutePressureTest, "Afterform.Map.RoutePressure",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FELRoutePressureTest::RunTest(const FString& Parameters)
{
	IConsoleVariable* SeedVariable = IConsoleManager::Get().FindConsoleVariable(TEXT("Afterform.Run.Seed"));
	if (!TestNotNull(TEXT("Seed setting"), SeedVariable))
	{
		return false;
	}
	SeedVariable->Set(80);
	TSharedRef<int32> Before = MakeShared<int32>(0);

	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_ELAbyss")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FELRouteWait(this, TEXT("the portals"), []() { return FindPortal(EELPortalAction::Enter) != nullptr; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FELRouteStep([this, Before]()
	{
		const UELRunSubsystem* Run = GetRun();
		TestEqual(TEXT("An attempt starts Stable"), Run->GetRun().Tempo, ELRoute::StartTempo);
		TestEqual(TEXT("An attempt starts calm"), Run->GetRun().Instability, 0.0f);
		AELAbyssPortal* Portal = FindPortal(EELPortalAction::Enter);
		*Before = Portal->GetSpec().InstabilityDelta;
		Portal->bHeldByTest = true;
		StandAt(Portal->GetActorLocation() + Portal->GetActorForwardVector() * 500.0f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FELRouteWait(this, TEXT("a dimension"), []() { return InDimension(); }, 0.0));

	// The portal's promise is kept; Instability pays and presses. The hero only stands here: without help a fall would end the test.
	ADD_LATENT_AUTOMATION_COMMAND(FELRouteStep([this, Before]()
	{
		if (UELDebugSubsystem* Debug = UELDebugSubsystem::Get(GetPlayWorld()))
		{
			Debug->SetGodMode(true);
		}
		UELRunSubsystem* Run = GetRun();
		const float Instability = Run->GetRun().Instability;
		TestTrue(TEXT("A portal adds what its card says"), Instability >= *Before && Instability < *Before + 1.0f);

		FELWallet Sample;
		Sample.Echoes = 100;
		Sample.Memories = 2;
		Run->AddInstability(30.0f - Instability);
		TestEqual(TEXT("Cracks: +10% Echoes"), Run->ScaleReward(Sample).Echoes, 110);
		TestEqual(TEXT("Instability pays only in Echoes"), Run->ScaleReward(Sample).Memories, 2);
		GetGoal()->InvasionPace = 0.01f;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FELRouteWait(this, TEXT("an invasion"), []() { return CountInvaders() >= 1; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FELRouteStep([this]()
	{
		AELDimensionGoal* Goal = GetGoal();
		if (!TestNotNull(TEXT("Still in the dimension"), Goal))
		{
			return;
		}
		Goal->InvasionPace = 1000.0f;
		const AELHeroCharacter* Hero = GetHero();
		UWorld* World = GetPlayWorld();
		bool bOnGround = true;
		for (TActorIterator<AELEnemyCharacter> It(World); It; ++It)
		{
			if (It->ActorHasTag(ELRoute::InvaderTag))
			{
				TestFalse(TEXT("Cracks bring no elite"), ELArtifacts::IsElite(*It));
				bOnGround &= FMath::Abs(It->GetActorLocation().Z - Hero->GetActorLocation().Z) < 2000.0f;
			}
		}
		TestTrue(TEXT("An invasion stands on the hero's ground"), bOnGround);
		TestTrue(TEXT("The HUD gets the value"), Goal->GetInstability() >= 30.0f);
	}));

	// Crossing the dangerous threshold costs Tempo, once.
	ADD_LATENT_AUTOMATION_COMMAND(FELRouteStep([this]()
	{
		UELRunSubsystem* Run = GetRun();
		if (!TestNotNull(TEXT("Still in the dimension"), GetGoal()))
		{
			return;
		}
		const int32 Tempo = Run->GetRun().Tempo;
		Run->AddInstability(ELRoute::DangerThreshold + 1.0f - Run->GetRun().Instability);
		TestEqual(TEXT("The dangerous threshold costs Tempo (GDD 9.7)"), Run->GetRun().Tempo, Tempo + ELRoute::TempoDangerCrossed);
		Run->AddInstability(5.0f);
		TestEqual(TEXT("Only crossing it costs"), Run->GetRun().Tempo, Tempo + ELRoute::TempoDangerCrossed);
		Run->AddInstability(-50.0f);
		Run->AddTempo(1000);
		TestEqual(TEXT("The Tempo keeps to its scale"), Run->GetRun().Tempo, ELRoute::MaxTempo);
		Run->AddTempo(-1000);
		TestEqual(TEXT("The Tempo never goes below zero (GDD 9.10)"), Run->GetRun().Tempo, 0);
		Run->AddTempo(ELRoute::StartTempo);

		// A clean, fast goal: more than the sum of the parts would break the level test below.
		FELWallet Gift;
		Gift.Echoes = 500;
		Run->Earn(GetPlayer(), Gift);
		GetGoal()->ExitGatherTime = 0.5f;
		if (UELDebugSubsystem* Debug = UELDebugSubsystem::Get(GetPlayWorld()))
		{
			Debug->KillAllEnemies();
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FELRouteWait(this, TEXT("the exits"), []() { return FindPortal(EELPortalAction::Return) != nullptr; }, 0.0));

	// The goal paid the Tempo, the Tempo shaped the choice, Instability put the service in the shop.
	ADD_LATENT_AUTOMATION_COMMAND(FELRouteStep([this, Before]()
	{
		UELRunSubsystem* Run = GetRun();
		if (!TestNotNull(TEXT("Still in the dimension"), GetGoal()))
		{
			return;
		}
		const FELPortalSpec& Portal = Run->GetRun().EnteredPortal;
		const int32 Expected = ELRoute::StartTempo + ELRoute::TempoFastGoal + ELRoute::TempoNoFall + ELRoute::TempoNoSecondChance
			+ (Portal.RiskTier >= ELRoute::RiskyPortalTier ? ELRoute::TempoRiskyPortal : 0);
		TestEqual(TEXT("A fast, clean goal pays the Tempo of GDD 9.7"), Run->GetRun().Tempo, Expected);
		TestEqual(TEXT("The HUD gets the Tempo"), GetGoal()->GetTempo(), Expected);
		const int32 Options = FindShards([](const FELOffer& Offer) { return Offer.bFreeChoice; }).Num();
		TestEqual(TEXT("A strong Tempo adds an option, a lower one does not"), Options, Expected >= 60 ? 4 : 3);

		TArray<AELRewardShard*> Service = FindShards([](const FELOffer& Offer) { return Offer.Kind == EELOfferKind::Stabilize; });
		if (TestEqual(TEXT("The shop sells stability"), Service.Num(), 1))
		{
			TestEqual(TEXT("It costs what ECONOMY 19.11.3 says"), Service[0]->GetOffer().Echoes, 130);
			*Before = GetPlayer()->GetWallet().Echoes;
			Service[0]->bHeldByTest = true;
			StandAt(Service[0]->GetActorLocation());
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FELRouteWait(this, TEXT("the service"), [Before]() { return GetPlayer() && GetPlayer()->GetWallet().Echoes < *Before; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FELRouteStep([this, Before]()
	{
		UELRunSubsystem* Run = GetRun();
		TestEqual(TEXT("Stability costs Echoes"), GetPlayer()->GetWallet().Echoes, *Before - 130);
		TestTrue(TEXT("Stability lowers Instability"), Run->GetRun().Instability < 32.0f - 10.0f + 1.0f);

		// Falls: the first costs Instability, a repeated one costs Tempo too.
		const float Instability = Run->GetRun().Instability;
		const int32 Tempo = Run->GetRun().Tempo;
		Run->NoteFall(GetPlayer(), EELFall::Halo);
		TestEqual(TEXT("A fall raises Instability (GDD 9.8)"), Run->GetRun().Instability, Instability + ELRoute::FallInstability, 0.2f);
		TestEqual(TEXT("A first fall leaves the Tempo"), Run->GetRun().Tempo, Tempo);
		Run->NoteFall(GetPlayer(), EELFall::Soul);
		TestEqual(TEXT("A repeated fall costs Tempo (GDD 9.7)"), Run->GetRun().Tempo, Tempo + ELRoute::TempoRepeatedFall);
		TestEqual(TEXT("A repeated fall raises Instability more"), Run->GetRun().Instability, Instability + ELRoute::FallInstability + ELRoute::RepeatedFallInstability, 0.2f);
	}));

	// Time alone moves the scale, faster in the final phase.
	ADD_LATENT_AUTOMATION_COMMAND(FELRouteStep([Before]()
	{
		*Before = FMath::RoundToInt(GetRun()->GetRun().Instability * 1000.0f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FELRouteStep([this, Before, SeedVariable]()
	{
		TestTrue(TEXT("Time raises Instability"), GetRun()->GetRun().Instability * 1000.0f > *Before);
		SeedVariable->Set(0);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif
