// Tempo and Instability (GDD 9.7-9.10, task PRG-06). Afterform.Route.Rules checks the numbers without a world: levels, bonuses, rarity
// rolls. Afterform.Map.RoutePressure plays them: portals and time raise Instability, it pays and it brings invasions, the goal pays
// the Tempo, the Tempo shapes the free reward, falls cost, the shop stabilizes.

#include "Misc/AutomationTest.h"
#include "Data/GameData_AF.h"
#include "Data/RouteData_AF.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Characters/CharacterData_AF.h"
#include "Characters/EnemyCharacter_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Core/Artifacts_AF.h"
#include "Core/DebugSubsystem_AF.h"
#include "Core/GameMode_AF.h"
#include "Core/PlayerState_AF.h"
#include "Core/RouteRules_AF.h"
#include "Core/RunSubsystem_AF.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Math/RandomStream.h"
#include "Misc/DataValidation.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "World/AbyssPortal_AF.h"
#include "World/AbyssTypes_AF.h"
#include "World/DimensionGoal_AF.h"
#include "World/RewardShard_AF.h"

namespace RouteTestUtils_AF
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

	/** Returns the attempt of the running game. */
	static URunSubsystem_AF* GetRun()
	{
		return URunSubsystem_AF::Get(GetPlayWorld());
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

	/** Living enemies an invasion brought. */
	static int32 CountInvaders()
	{
		int32 Count = 0;
		UWorld* World = GetPlayWorld();
		for (TActorIterator<AEnemyCharacter_AF> It(World); World && It; ++It)
		{
			Count += It->IsAlive() && It->ActorHasTag(Route_AF::InvaderTag) ? 1 : 0;
		}
		return Count;
	}

	/** Stands the hero at a spot. */
	static void StandAt(const FVector& Spot)
	{
		if (AHeroCharacter_AF* Hero = GetHero())
		{
			Hero->SetActorLocation(Spot + FVector(0.0f, 0.0f, Hero->GetSimpleCollisionHalfHeight() + 30.0f), false, nullptr, ETeleportType::TeleportPhysics);
		}
	}

	/** True in a dimension whose goal is still open. */
	static bool InDimension()
	{
		const ADimensionGoal_AF* Goal = GetGoal();
		return GetHero() && Goal && Goal->GetPhase() == EGoalPhase_AF::Hunting;
	}
}

using namespace RouteTestUtils_AF;

/** Runs a lambda once as a latent step. */
DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FRouteStep_AF, TFunction<void()>, Step);
bool FRouteStep_AF::Update()
{
	Step();
	return true;
}

/** Waits until a condition holds. */
DEFINE_LATENT_AUTOMATION_COMMAND_FOUR_PARAMETER(FRouteWait_AF, FAutomationTestBase*, Test, FString, What, TFunction<bool()>, Done, double, StartTime);
bool FRouteWait_AF::Update()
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRouteRulesTest_AF, "Afterform.Route.Rules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRouteRulesTest_AF::RunTest(const FString& Parameters)
{
	FDataValidationContext ValidContext;
	TestTrue(TEXT("The route asset passes editor validation"),
		GameData_AF::GetRoute()->IsDataValid(ValidContext) == EDataValidationResult::Valid);

	URouteData_AF* Draft = NewObject<URouteData_AF>();
	Draft->CleanTempo = Draft->StableTempo;
	Draft->StartTempo = -1;
	Draft->FormCollapseThreshold = Draft->MaxInstability + 1.0f;
	Draft->InvasionMinRadius = Draft->InvasionMaxRadius + 1.0f;

	FDataValidationContext InvalidContext;
	TestTrue(TEXT("An invalid route asset fails editor validation"),
		Draft->IsDataValid(InvalidContext) == EDataValidationResult::Invalid);
	TestEqual(TEXT("Validation reports all four configuration errors"), InvalidContext.GetNumErrors(), 4u);

	// The levels of GDD 9.7 and ECONOMY 19.8, on both sides of each border.
	TestTrue(TEXT("Tempo 19 is Broken"), Route_AF::GetTempoLevel(19) == ETempoLevel_AF::Broken);
	TestTrue(TEXT("A new attempt is Stable"), Route_AF::GetTempoLevel(GameData_AF::GetRoute()->StartTempo) == ETempoLevel_AF::Stable);
	TestTrue(TEXT("Tempo 40 is Clean"), Route_AF::GetTempoLevel(40) == ETempoLevel_AF::Clean);
	TestTrue(TEXT("Tempo 79 is Strong"), Route_AF::GetTempoLevel(79) == ETempoLevel_AF::Strong);
	TestTrue(TEXT("Tempo 80 is Perfect"), Route_AF::GetTempoLevel(80) == ETempoLevel_AF::Perfect);
	TestTrue(TEXT("Instability 25 is Stable"), Route_AF::GetInstabilityLevel(25.0f) == EInstabilityLevel_AF::Stable);
	TestTrue(TEXT("Instability 26 is Cracks"), Route_AF::GetInstabilityLevel(26.0f) == EInstabilityLevel_AF::Cracks);
	TestTrue(TEXT("Instability 51 is Rift"), Route_AF::GetInstabilityLevel(51.0f) == EInstabilityLevel_AF::Rift);
	TestTrue(TEXT("Instability 76 is Chaos"), Route_AF::GetInstabilityLevel(76.0f) == EInstabilityLevel_AF::Chaos);
	TestTrue(TEXT("Instability 91 is Collapse"), Route_AF::GetInstabilityLevel(91.0f) == EInstabilityLevel_AF::FormCollapse);

	TestTrue(TEXT("Fractional Instability below 26 is Stable"), Route_AF::GetInstabilityLevel(25.99f) == EInstabilityLevel_AF::Stable);
	TestTrue(TEXT("Fractional Instability below 51 is Cracks"), Route_AF::GetInstabilityLevel(50.99f) == EInstabilityLevel_AF::Cracks);
	TestTrue(TEXT("Fractional Instability below 76 is Rift"), Route_AF::GetInstabilityLevel(75.99f) == EInstabilityLevel_AF::Rift);
	TestTrue(TEXT("Fractional Instability below 91 is Chaos"), Route_AF::GetInstabilityLevel(90.99f) == EInstabilityLevel_AF::Chaos);

	// What they pay.
	TestEqual(TEXT("Cracks pay +10% Echoes"), Route_AF::GetEchoBonus(EInstabilityLevel_AF::Cracks), 1.1f, 0.001f);
	TestEqual(TEXT("Collapse pays +40% Echoes"), Route_AF::GetEchoBonus(EInstabilityLevel_AF::FormCollapse), 1.4f, 0.001f);
	TestEqual(TEXT("A low level brings no invasion"), Route_AF::GetInvasion(EInstabilityLevel_AF::Stable).Commons, 0);
	TestEqual(TEXT("A fight of one has the hard limit of GDD 15.6"), Route_AF::GetEnemyLimit(1), 14);
	TestEqual(TEXT("A fight of four has the hard limit of GDD 15.6"), Route_AF::GetEnemyLimit(4), 26);

	// The odds of a goal, over many rolls.
	const FRarityOdds_AF GoalOdds = Artifacts_AF::GetGoalOdds(EPortalType_AF::Normal, false, false);
	const int32 Rolls = 20000;
	FRandomStream Random(11);
	TMap<ERarity_AF, int32> Counts;
	for (int32 Index = 0; Index < Rolls; ++Index)
	{
		Counts.FindOrAdd(Artifacts_AF::RollRarity(GoalOdds, 0, 0, Random))++;
	}
	const auto Share = [&Counts, Rolls](ERarity_AF Rarity) { return 100.0f * Counts.FindRef(Rarity) / Rolls; };
	TestEqual(TEXT("A goal gives Uncommon 45% of the rest (ECONOMY 19.6)"), Share(ERarity_AF::Uncommon), 45.0f * 0.95f, 1.5f);
	TestEqual(TEXT("A goal has a cursed slot of 5%"), Share(ERarity_AF::Cursed), 5.0f, 1.0f);
	TestEqual(TEXT("A goal never gives Legendary"), Share(ERarity_AF::Legendary), 0.0f, 0.001f);

	// Instability moves the odds up.
	Counts.Reset();
	for (int32 Index = 0; Index < Rolls; ++Index)
	{
		Counts.FindOrAdd(Artifacts_AF::RollRarity(GoalOdds, 8, 10, Random))++;
	}
	TestEqual(TEXT("Chaos adds 10 to the cursed slot"), Share(ERarity_AF::Cursed), 15.0f, 1.5f);
	TestEqual(TEXT("Chaos moves 8 points up to Rare"), Share(ERarity_AF::Rare), 33.0f * 0.85f, 1.5f);

	// A perfect Tempo and a boss leave Common out.
	Counts.Reset();
	for (int32 Index = 0; Index < Rolls; ++Index)
	{
		Counts.FindOrAdd(Artifacts_AF::RollRarity(Artifacts_AF::GetGoalOdds(EPortalType_AF::Normal, false, true), 0, 0, Random))++;
	}
	TestEqual(TEXT("A perfect Tempo gives no Common"), Share(ERarity_AF::Common), 0.0f, 0.001f);
	TestTrue(TEXT("Every row can be rolled, the cursed portal's too"), Artifacts_AF::RollRarity(Artifacts_AF::GetGoalOdds(EPortalType_AF::Cursed, false, false), 0, 0, Random) != ERarity_AF::Common);

	// Rarities the registry lacks fall to the nearest below.
	TArray<EArtifact_AF> Pool = { EArtifact_AF::VesselOfEchoes, EArtifact_AF::BrokenHalo, EArtifact_AF::TornCrown };
	TestTrue(TEXT("A Legendary roll takes the best below it"), Artifacts_AF::TakeByRarity(Pool, ERarity_AF::Legendary, Random) == EArtifact_AF::BrokenHalo);
	TestTrue(TEXT("A cursed roll takes the cursed one"), Artifacts_AF::TakeByRarity(Pool, ERarity_AF::Cursed, Random) == EArtifact_AF::TornCrown);
	TestEqual(TEXT("A taken artifact leaves the pool"), Pool.Num(), 1);
	TestTrue(TEXT("A cursed roll without one takes what is left"), Artifacts_AF::TakeByRarity(Pool, ERarity_AF::Cursed, Random) == EArtifact_AF::VesselOfEchoes);
	TestTrue(TEXT("An empty pool gives nothing"), Artifacts_AF::TakeByRarity(Pool, ERarity_AF::Rare, Random) == EArtifact_AF::None);
	TestTrue(TEXT("Clean raises a rarity"), Artifacts_AF::RaiseRarity(ERarity_AF::Uncommon) == ERarity_AF::Rare);
	TestTrue(TEXT("A cursed option stays cursed"), Artifacts_AF::RaiseRarity(ERarity_AF::Cursed) == ERarity_AF::Cursed);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoutePressureTest_AF, "Deep.Map.RoutePressure",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRoutePressureTest_AF::RunTest(const FString& Parameters)
{
	IConsoleVariable* SeedVariable = IConsoleManager::Get().FindConsoleVariable(TEXT("Afterform.Run.Seed"));
	if (!TestNotNull(TEXT("Seed setting"), SeedVariable))
	{
		return false;
	}
	SeedVariable->Set(80);
	TSharedRef<int32> Before = MakeShared<int32>(0);

	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_Abyss")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FRouteWait_AF(this, TEXT("the portals"), []() { return FindPortal(EPortalAction_AF::Enter) != nullptr; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FRouteStep_AF([this, Before]()
	{
		const URunSubsystem_AF* Run = GetRun();
		TestEqual(TEXT("An attempt starts Stable"), Run->GetRun().Tempo, GameData_AF::GetRoute()->StartTempo);
		TestEqual(TEXT("An attempt starts calm"), Run->GetRun().Instability, 0.0f);
		AAbyssPortal_AF* Portal = FindPortal(EPortalAction_AF::Enter);
		*Before = Portal->GetSpec().InstabilityDelta;
		Portal->bHeldByTest = true;
		StandAt(Portal->GetActorLocation() + Portal->GetActorForwardVector() * 500.0f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FRouteWait_AF(this, TEXT("a dimension"), []() { return InDimension(); }, 0.0));

	// The portal's promise is kept; Instability pays and presses. The hero only stands here: without help a fall would end the test.
	ADD_LATENT_AUTOMATION_COMMAND(FRouteStep_AF([this, Before]()
	{
		if (UDebugSubsystem_AF* Debug = UDebugSubsystem_AF::Get(GetPlayWorld()))
		{
			Debug->SetGodMode(true);
		}
		URunSubsystem_AF* Run = GetRun();
		const float Instability = Run->GetRun().Instability;
		TestTrue(TEXT("A portal adds what its card says"), Instability >= *Before && Instability < *Before + 1.0f);

		FWallet_AF Sample;
		Sample.Echoes = 100;
		Sample.Memories = 2;
		Run->AddInstability(30.0f - Instability);
		TestEqual(TEXT("Cracks: +10% Echoes"), Run->ScaleReward(Sample).Echoes, 110);
		TestEqual(TEXT("Instability pays only in Echoes"), Run->ScaleReward(Sample).Memories, 2);
		GetGoal()->InvasionPace = 0.01f;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FRouteWait_AF(this, TEXT("an invasion"), []() { return CountInvaders() >= 1; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FRouteStep_AF([this]()
	{
		ADimensionGoal_AF* Goal = GetGoal();
		if (!TestNotNull(TEXT("Still in the dimension"), Goal))
		{
			return;
		}
		Goal->InvasionPace = 1000.0f;
		const AHeroCharacter_AF* Hero = GetHero();
		UWorld* World = GetPlayWorld();
		bool bOnGround = true;
		for (TActorIterator<AEnemyCharacter_AF> It(World); It; ++It)
		{
			if (It->ActorHasTag(Route_AF::InvaderTag))
			{
				TestFalse(TEXT("Cracks bring no elite"), Artifacts_AF::IsElite(*It));
				bOnGround &= FMath::Abs(It->GetActorLocation().Z - Hero->GetActorLocation().Z) < 2000.0f;
			}
		}
		TestTrue(TEXT("An invasion stands on the hero's ground"), bOnGround);
		TestTrue(TEXT("The HUD gets the value"), Goal->GetInstability() >= 30.0f);
	}));

	// Crossing the dangerous threshold costs Tempo, once.
	ADD_LATENT_AUTOMATION_COMMAND(FRouteStep_AF([this]()
	{
		URunSubsystem_AF* Run = GetRun();
		if (!TestNotNull(TEXT("Still in the dimension"), GetGoal()))
		{
			return;
		}
		const int32 Tempo = Run->GetRun().Tempo;
		Run->AddInstability(GameData_AF::GetRoute()->DangerThreshold + 1.0f - Run->GetRun().Instability);
		TestEqual(TEXT("The dangerous threshold costs Tempo (GDD 9.7)"), Run->GetRun().Tempo, Tempo + GameData_AF::GetRoute()->TempoDangerCrossed);
		Run->AddInstability(5.0f);
		TestEqual(TEXT("Only crossing it costs"), Run->GetRun().Tempo, Tempo + GameData_AF::GetRoute()->TempoDangerCrossed);
		Run->AddInstability(-50.0f);
		Run->AddTempo(1000);
		TestEqual(TEXT("The Tempo keeps to its scale"), Run->GetRun().Tempo, GameData_AF::GetRoute()->MaxTempo);
		Run->AddTempo(-1000);
		TestEqual(TEXT("The Tempo never goes below zero (GDD 9.10)"), Run->GetRun().Tempo, 0);
		Run->AddTempo(GameData_AF::GetRoute()->StartTempo);

		// A clean, fast goal: more than the sum of the parts would break the level test below.
		FWallet_AF Gift;
		Gift.Echoes = 500;
		Run->Earn(GetPlayer(), Gift);
		GetGoal()->ExitGatherTime = 0.5f;
		if (UDebugSubsystem_AF* Debug = UDebugSubsystem_AF::Get(GetPlayWorld()))
		{
			Debug->KillAllEnemies();
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FRouteWait_AF(this, TEXT("the exits"), []() { return FindPortal(EPortalAction_AF::ToAbyss) != nullptr; }, 0.0));

	// The goal paid the Tempo, the Tempo shaped the choice, Instability put the service in the shop.
	ADD_LATENT_AUTOMATION_COMMAND(FRouteStep_AF([this, Before]()
	{
		URunSubsystem_AF* Run = GetRun();
		if (!TestNotNull(TEXT("Still in the dimension"), GetGoal()))
		{
			return;
		}
		const FPortalSpec_AF& Portal = Run->GetRun().EnteredPortal;
		const int32 Expected = GameData_AF::GetRoute()->StartTempo + GameData_AF::GetRoute()->TempoFastGoal + GameData_AF::GetRoute()->TempoNoFall + GameData_AF::GetRoute()->TempoNoSecondChance
			+ (Portal.RiskTier >= GameData_AF::GetRoute()->RiskyPortalTier ? GameData_AF::GetRoute()->TempoRiskyPortal : 0);
		TestEqual(TEXT("A fast, clean goal pays the Tempo of GDD 9.7"), Run->GetRun().Tempo, Expected);
		TestEqual(TEXT("The HUD gets the Tempo"), GetGoal()->GetTempo(), Expected);
		const int32 Options = FindShards([](const FOffer_AF& Offer) { return Offer.bFreeChoice; }).Num();
		TestEqual(TEXT("A strong Tempo adds an option, a lower one does not"), Options, Expected >= 60 ? 4 : 3);

		TArray<ARewardShard_AF*> Service = FindShards([](const FOffer_AF& Offer) { return Offer.Kind == EOfferKind_AF::Stabilize; });
		if (TestEqual(TEXT("The shop sells stability"), Service.Num(), 1))
		{
			TestEqual(TEXT("It costs what ECONOMY 19.11.3 says"), Service[0]->GetOffer().Echoes, 130);
			*Before = GetPlayer()->GetWallet().Echoes;
			Service[0]->bHeldByTest = true;
			StandAt(Service[0]->GetActorLocation());
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FRouteWait_AF(this, TEXT("the service"), [Before]() { return GetPlayer() && GetPlayer()->GetWallet().Echoes < *Before; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FRouteStep_AF([this, Before]()
	{
		URunSubsystem_AF* Run = GetRun();
		TestEqual(TEXT("Stability costs Echoes"), GetPlayer()->GetWallet().Echoes, *Before - 130);
		TestTrue(TEXT("Stability lowers Instability"), Run->GetRun().Instability < 32.0f - 10.0f + 1.0f);

		// Falls: the first costs Instability, a repeated one costs Tempo too.
		const float Instability = Run->GetRun().Instability;
		const int32 Tempo = Run->GetRun().Tempo;
		Run->NoteFall(GetPlayer(), EFall_AF::Halo);
		TestEqual(TEXT("A fall raises Instability (GDD 9.8)"), Run->GetRun().Instability, Instability + GameData_AF::GetRoute()->FallInstability, 0.2f);
		TestEqual(TEXT("A first fall leaves the Tempo"), Run->GetRun().Tempo, Tempo);
		Run->NoteFall(GetPlayer(), EFall_AF::Soul);
		TestEqual(TEXT("A repeated fall costs Tempo (GDD 9.7)"), Run->GetRun().Tempo, Tempo + GameData_AF::GetRoute()->TempoRepeatedFall);
		TestEqual(TEXT("A repeated fall raises Instability more"), Run->GetRun().Instability, Instability + GameData_AF::GetRoute()->FallInstability + GameData_AF::GetRoute()->RepeatedFallInstability, 0.2f);
	}));

	// Time alone moves the scale, faster in the final phase.
	ADD_LATENT_AUTOMATION_COMMAND(FRouteStep_AF([Before]()
	{
		*Before = FMath::RoundToInt(GetRun()->GetRun().Instability * 1000.0f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FRouteStep_AF([this, Before, SeedVariable]()
	{
		TestTrue(TEXT("Time raises Instability"), GetRun()->GetRun().Instability * 1000.0f > *Before);
		SeedVariable->Set(0);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif
