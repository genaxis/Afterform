// Build 167 (owner's order of 2026-11-08) in Play In Editor:
// - the River of Captured Faces: the roster on L_River; the Collector of Faces takes the face of a fallen enemy; the
//   Duelist takes its first striker as its opponent and answers chaotic blows with Bleeding; the Masked Toll Collector's
//   masks empower it without sealing it and become its faces when the phase changes; the Borrowed Executioner copies a
//   guard; the River That Accuses is sealed while it judges; the new states show on the status row;
// - the Heart of the Rift: four phases on L_Heart (roots, echoes, rules, the shards of the Obelisk);
// - portals with meaning: a Cursed dimension puts Blood Debt on the heroes, an Elite one empowers its enemies, an
//   Unstable one holds a rule everywhere, the fallen obelisk of an Event wakes and gives a gift.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AbilitySystem/Attributes/HealthSet_AF.h"
#include "AbilitySystem/Effects/GameplayEffects_AF.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Characters/CharacterData_AF.h"
#include "Characters/EnemyCharacter_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Characters/StatusEffectsComponent_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Core/RunSubsystem_AF.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "UI/StatusCatalog_AF.h"
#include "World/AbyssGenerator_AF.h"
#include "World/DimensionGoal_AF.h"
#include "World/RewardShard_AF.h"
#include "World/RiftEvent_AF.h"

namespace RiverHeartTestUtils_AF
{
	/** Values shared between the latent steps. */
	struct FRiverTestState
	{
		TWeakObjectPtr<AEnemyCharacter_AF> Boss;
		TWeakObjectPtr<AEnemyCharacter_AF> Other;
		TWeakObjectPtr<ADimensionGoal_AF> Goal;
		TWeakObjectPtr<ARiftEvent_AF> Event;
		int32 Count = 0;
	};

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

	static AHeroCharacter_AF* GetHero()
	{
		UWorld* World = GetPlayWorld();
		APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
		return PlayerController ? Cast<AHeroCharacter_AF>(PlayerController->GetPawn()) : nullptr;
	}

	/** All living enemies with this code (projections and copies included when asked). */
	static TArray<AEnemyCharacter_AF*> FindAllByCode(const TCHAR* Code, bool bWithDecoys = false)
	{
		TArray<AEnemyCharacter_AF*> Result;
		for (TActorIterator<AEnemyCharacter_AF> It(GetPlayWorld()); It; ++It)
		{
			if (It->IsAlive() && !It->IsActorBeingDestroyed() && (bWithDecoys || (!It->IsDecoy() && !It->IsMirrorCopy()))
				&& It->GetEnemyData() && It->GetEnemyData()->EnemyCode == Code)
			{
				Result.Add(*It);
			}
		}
		return Result;
	}

	static AEnemyCharacter_AF* FindByCode(const TCHAR* Code)
	{
		const TArray<AEnemyCharacter_AF*> All = FindAllByCode(Code);
		return All.Num() > 0 ? All[0] : nullptr;
	}

	static void StopAllAI()
	{
		for (TActorIterator<AEnemyCharacter_AF> It(GetPlayWorld()); It; ++It)
		{
			if (AController* AIController = It->GetController())
			{
				AIController->UnPossess();
			}
		}
	}

	/** A plain blow from the hero. */
	static void HeroHits(ACharacterBase_AF* Target, float Damage)
	{
		AHeroCharacter_AF* Hero = GetHero();
		UAbilitySystemComponent* Source = Hero ? Hero->GetAbilitySystemComponent() : nullptr;
		if (!Source || !Target)
		{
			return;
		}
		FGameplayEffectContextHandle Context = Source->MakeEffectContext();
		Context.AddInstigator(Hero, Hero);
		FGameplayEffectSpecHandle Spec = Source->MakeOutgoingSpec(UDamageEffect_AF::StaticClass(), 1.0f, Context);
		Spec.Data->SetSetByCallerMagnitude(GameplayTags_AF::DataDamage, Damage);
		Spec.Data->SetSetByCallerMagnitude(GameplayTags_AF::DataPosture, 0.0f);
		Source->ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), Target->GetAbilitySystemComponent());
	}

	static FVector FeetOf(const AActor* Actor)
	{
		return Actor->GetActorLocation() - FVector(0.0f, 0.0f, Actor->GetSimpleCollisionHalfHeight());
	}

	static void PutHero(const FVector& Feet)
	{
		if (AHeroCharacter_AF* Hero = GetHero())
		{
			Hero->SetActorLocation(Feet + FVector(0.0f, 0.0f, Hero->GetSimpleCollisionHalfHeight() + 20.0f), false, nullptr, ETeleportType::TeleportPhysics);
			Hero->GetCharacterMovement()->StopMovementImmediately();
		}
	}

	/** Puts the hero Distance cm south of an enemy, on its ground. */
	static void PutHeroNear(const AActor* Enemy, float Distance)
	{
		PutHero(FeetOf(Enemy) - FVector(0.0f, Distance, 0.0f));
	}

	static void ResetHero()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		Hero->GetAbilitySystemComponent()->SetNumericAttributeBase(UHealthSet_AF::GetHealthAttribute(), Hero->GetMaxHealth());
		for (const EStatusEffect_AF Effect : UStatusEffectsComponent_AF::GetHandledEffects())
		{
			Hero->GetStatusEffects()->ClearEffect(Effect);
		}
	}

	static void SetHealthShare(AEnemyCharacter_AF* Enemy, float Share)
	{
		Enemy->GetAbilitySystemComponent()->SetNumericAttributeBase(UHealthSet_AF::GetHealthAttribute(), Enemy->GetMaxHealth() * Share);
	}

	static bool ShowsIcon(const AHeroCharacter_AF* Hero, const TCHAR* Icon)
	{
		return StatusCatalog_AF::Gather(Hero).ContainsByPredicate([Icon](const FActiveStatus_AF& Status) { return Status.Icon == Icon; });
	}

	/** The run enters a dimension through a portal of this type (the attempt runs from the first one). */
	static void EnterThrough(EPortalType_AF Type)
	{
		URunSubsystem_AF* Run = URunSubsystem_AF::Get(GetPlayWorld());
		if (!Run)
		{
			return;
		}
		if (!Run->IsAttemptRunning())
		{
			Run->BeginAttempt();
		}
		FPortalSpec_AF Spec;
		Spec.Type = Type;
		Spec.bActive = true;
		Spec.Dimension = 0;
		Run->EnterPortal(Spec);
	}

	/** A new goal for this dimension (it reads the portal at BeginPlay), with the elite of the map's own goal. */
	static ADimensionGoal_AF* SpawnGoal(const FVector& Where)
	{
		UWorld* World = GetPlayWorld();
		UEnemyData_AF* Elite = nullptr;
		for (TActorIterator<ADimensionGoal_AF> It(World); It; ++It)
		{
			Elite = Elite ? Elite : It->EliteEnemy.Get();
		}
		const FTransform Place(Where);
		ADimensionGoal_AF* Goal = World->SpawnActorDeferred<ADimensionGoal_AF>(ADimensionGoal_AF::StaticClass(), Place);
		if (Goal)
		{
			Goal->EliteEnemy = Elite;
			Goal->FinishSpawning(Place);
		}
		return Goal;
	}
}

using namespace RiverHeartTestUtils_AF;

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FRiverStep_AF, TFunction<void()>, Step);
bool FRiverStep_AF::Update()
{
	Step();
	return true;
}

// ---------------------------------------------------------------------------------------------
// The River of Captured Faces.
// ---------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRiverOfCapturedFacesTest_AF, "Afterform.Map.RiverOfCapturedFaces",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRiverOfCapturedFacesTest_AF::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_River")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));
	TSharedPtr<FRiverTestState> State = MakeShared<FRiverTestState>();

	// The roster; the Collector takes a face.
	ADD_LATENT_AUTOMATION_COMMAND(FRiverStep_AF([this, State]()
	{
		StopAllAI();
		const TCHAR* Walkers[] = { TEXT("COMMONENEMY_50030"), TEXT("COMMONENEMY_50031"), TEXT("COMMONENEMY_50032"), TEXT("COMMONENEMY_50033"),
			TEXT("ELITEENEMY_60015"), TEXT("ELITEENEMY_60016"), TEXT("MINIBOSSENEMY_70008"), TEXT("BOSSENEMY_80008") };
		for (const TCHAR* Code : Walkers)
		{
			AEnemyCharacter_AF* Enemy = FindByCode(Code);
			if (TestNotNull(FString::Printf(TEXT("%s stands by the River"), Code), Enemy))
			{
				TestTrue(FString::Printf(TEXT("%s shows its voxel model"), Code), Enemy->HasVoxelModel());
			}
		}
		AEnemyCharacter_AF* River = FindByCode(TEXT("GUARDIANENEMY_90008"));
		if (TestNotNull(TEXT("The River That Accuses stands at the end"), River))
		{
			TestTrue(TEXT("It judges sealed: only a clean interval opens it"), River->HasGameplayTag(GameplayTags_AF::StateInvulnerable));
		}

		AEnemyCharacter_AF* Collector = FindByCode(TEXT("ELITEENEMY_60015"));
		AEnemyCharacter_AF* Thief = FindByCode(TEXT("COMMONENEMY_50030"));
		if (!Collector || !Thief)
		{
			return;
		}
		State->Boss = Collector;
		ResetHero();
		PutHeroNear(Collector, 2500.0f);
		Thief->SetActorLocation(Collector->GetActorLocation() + FVector(900.0f, 0.0f, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
		HeroHits(Thief, 999.0f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FRiverStep_AF([this, State]()
	{
		AEnemyCharacter_AF* Collector = State->Boss.Get();
		AHeroCharacter_AF* Hero = GetHero();
		if (!Collector || !Hero)
		{
			return;
		}
		TestEqual(TEXT("The Collector of Faces takes the face of the fallen"), Collector->GetCollectedFaces(), 1);

		// The Duelist: its first striker is its opponent; six blows in a moment are chaos and bleed.
		AEnemyCharacter_AF* Duelist = FindByCode(TEXT("ELITEENEMY_60016"));
		if (!TestNotNull(TEXT("The Duelist"), Duelist))
		{
			return;
		}
		ResetHero();
		TestEqual(TEXT("The first blow is a fair one"), Duelist->JudgeDuelHit(Hero), 1.0f);
		TestTrue(TEXT("...and its striker is its opponent"), Duelist->GetDuelOpponent() == Hero);
		for (int32 Blow = 0; Blow < 6; ++Blow)
		{
			Duelist->JudgeDuelHit(Hero);
		}
		TestTrue(TEXT("Chaotic blows bleed"), Hero->GetStatusEffects()->GetBuildup(EStatusEffect_AF::Bleeding) > 0.0f);

		// The Masked Toll Collector: four masks empower it and do not seal it.
		AEnemyCharacter_AF* Toll = FindByCode(TEXT("MINIBOSSENEMY_70008"));
		if (!TestNotNull(TEXT("The Masked Toll Collector"), Toll))
		{
			return;
		}
		State->Boss = Toll;
		ResetHero();
		PutHeroNear(Toll, 3000.0f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.4f));
	ADD_LATENT_AUTOMATION_COMMAND(FRiverStep_AF([this, State]()
	{
		AEnemyCharacter_AF* Toll = State->Boss.Get();
		if (!Toll)
		{
			return;
		}
		TestEqual(TEXT("Four toll masks stand"), FindAllByCode(TEXT("MINIBOSSENEMY_70008_MASK")).Num(), 4);
		TestEqual(TEXT("...each one empowers it"), Toll->GetAnchorEmpowerment(), 4);
		TestFalse(TEXT("...but none seals it"), Toll->HasGameplayTag(GameplayTags_AF::StateInvulnerable));
		const TArray<AEnemyCharacter_AF*> Masks = FindAllByCode(TEXT("MINIBOSSENEMY_70008_MASK"));
		if (Masks.Num() > 0)
		{
			HeroHits(Masks[0], 999.0f);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FRiverStep_AF([this, State]()
	{
		AEnemyCharacter_AF* Toll = State->Boss.Get();
		if (!Toll)
		{
			return;
		}
		TestEqual(TEXT("A broken mask: one toll less"), Toll->GetAnchorEmpowerment(), 3);
		SetHealthShare(Toll, 0.55f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.4f));
	ADD_LATENT_AUTOMATION_COMMAND(FRiverStep_AF([this, State]()
	{
		AEnemyCharacter_AF* Toll = State->Boss.Get();
		if (!Toll)
		{
			return;
		}
		TestEqual(TEXT("Below 60%: Foreign Faces"), Toll->GetCurrentPhase(), 1);
		TestEqual(TEXT("The masks left standing became its faces"), Toll->GetCollectedFaces(), 3);
		TestEqual(TEXT("...and no mask stands any more"), FindAllByCode(TEXT("MINIBOSSENEMY_70008_MASK")).Num(), 0);

		// The Borrowed Executioner copies a guard: it takes 60% less for a while.
		AEnemyCharacter_AF* Executioner = FindByCode(TEXT("BOSSENEMY_80008"));
		AHeroCharacter_AF* Hero = GetHero();
		if (!TestNotNull(TEXT("The Borrowed Executioner"), Executioner) || !Hero)
		{
			return;
		}
		Executioner->CopyKind(ECopyKind_AF::Guard, Hero);
		TestTrue(TEXT("It copies the guard"), Executioner->GetCopiedKind() == ECopyKind_AF::Guard);
		TestTrue(TEXT("...and stands behind it"), Executioner->HasGameplayTag(GameplayTags_AF::StateCopiedGuard));

		// The states of the River on the status row.
		if (UAbilitySystemComponent_AF* HeroSystem = Cast<UAbilitySystemComponent_AF>(Hero->GetAbilitySystemComponent()))
		{
			HeroSystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateRobbed), 3.0f, true);
			HeroSystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateMasked), 3.0f, true);
			HeroSystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateBloodDebt), 3.0f, true);
		}
		TestTrue(TEXT("Robbed shows on the status row"), ShowsIcon(Hero, TEXT("Gift")));
		TestTrue(TEXT("Masked shows on the status row"), ShowsIcon(Hero, TEXT("Curse")));
		TestTrue(TEXT("Blood Debt shows on the status row"), ShowsIcon(Hero, TEXT("Blood")));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

// ---------------------------------------------------------------------------------------------
// The Heart of the Rift.
// ---------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeartOfTheRiftTest_AF, "Afterform.Map.HeartOfTheRift",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeartOfTheRiftTest_AF::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("The Heart's map"), AbyssGenerator_AF::GetDimensionMap(AbyssGenerator_AF::HeartDimension), FString(TEXT("/Game/Afterform/Maps/L_Heart")));
	TestTrue(TEXT("No draw of an attempt reaches the Heart"), AbyssGenerator_AF::HeartDimension >= AbyssGenerator_AF::DimensionCount);

	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_Heart")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));
	TSharedPtr<FRiverTestState> State = MakeShared<FRiverTestState>();

	// Eydora: roots that seal it.
	ADD_LATENT_AUTOMATION_COMMAND(FRiverStep_AF([this, State]()
	{
		StopAllAI();
		AEnemyCharacter_AF* Heart = FindByCode(TEXT("FINALE_HEART_OF_THE_RIFT"));
		if (!TestNotNull(TEXT("The Heart of the Rift stands in the middle"), Heart))
		{
			return;
		}
		State->Boss = Heart;
		TestEqual(TEXT("Four phases, one for each world"), Heart->GetPhaseCount(), 4);
		TestEqual(TEXT("Eydora: four roots"), FindAllByCode(TEXT("FINALE_HEART_ROOT")).Num(), 4);
		TestTrue(TEXT("...and the roots seal it"), Heart->HasGameplayTag(GameplayTags_AF::StateInvulnerable));
		ResetHero();
		PutHeroNear(Heart, 3000.0f);
		SetHealthShare(Heart, 0.7f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FRiverStep_AF([this, State]()
	{
		AEnemyCharacter_AF* Heart = State->Boss.Get();
		if (!Heart)
		{
			return;
		}
		TestEqual(TEXT("Below 75%: Mnemora"), Heart->GetCurrentPhase(), 1);
		const int32 Echoes = FindAllByCode(TEXT("FINALE_HEART_OF_THE_RIFT"), true).Num();
		TestTrue(FString::Printf(TEXT("Echoes of the Heart stand around it (%d hearts)"), Echoes), Echoes >= 4);
		TestEqual(TEXT("A memory seal among false ones"), FindAllByCode(TEXT("FINALE_HEART_MEMORY")).Num(), 1);
		SetHealthShare(Heart, 0.45f);
	}));
	// The rules of a phase come 2.5 s after its name.
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.2f));
	ADD_LATENT_AUTOMATION_COMMAND(FRiverStep_AF([this, State]()
	{
		AEnemyCharacter_AF* Heart = State->Boss.Get();
		if (!Heart)
		{
			return;
		}
		TestEqual(TEXT("Below 50%: Nar-Kael"), Heart->GetCurrentPhase(), 2);
		TestTrue(TEXT("Its rules hold the place"), Heart->GetActiveRules() != 0);
		SetHealthShare(Heart, 0.2f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FRiverStep_AF([this, State]()
	{
		AEnemyCharacter_AF* Heart = State->Boss.Get();
		if (!Heart)
		{
			return;
		}
		TestEqual(TEXT("Below 25%: the Interworld"), Heart->GetCurrentPhase(), 3);
		TestEqual(TEXT("Three shards of the Obelisk rise"), Heart->GetShardCount(), 3);
		TestTrue(TEXT("...and the Heart is sealed until they are held"), Heart->HasGameplayTag(GameplayTags_AF::StateInvulnerable));
		Heart->ChargeAllShards();
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FRiverStep_AF([this, State]()
	{
		AEnemyCharacter_AF* Heart = State->Boss.Get();
		if (!Heart)
		{
			return;
		}
		TestFalse(TEXT("Every shard held: the Heart opens"), Heart->HasGameplayTag(GameplayTags_AF::StateInvulnerable));
		TestTrue(TEXT("...exposed"), Heart->HasGameplayTag(GameplayTags_AF::StateOpen));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

// ---------------------------------------------------------------------------------------------
// Portals with meaning.
// ---------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPortalMeaningTest_AF, "Afterform.Map.PortalMeaning",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FPortalMeaningTest_AF::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_Forge")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));
	TSharedPtr<FRiverTestState> State = MakeShared<FRiverTestState>();

	// Cursed: Blood Debt on the heroes for the whole dimension.
	ADD_LATENT_AUTOMATION_COMMAND(FRiverStep_AF([this, State]()
	{
		StopAllAI();
		ResetHero();
		EnterThrough(EPortalType_AF::Cursed);
		AHeroCharacter_AF* Hero = GetHero();
		if (Hero)
		{
			State->Goal = SpawnGoal(Hero->GetActorLocation() + FVector(0.0f, 3000.0f, 0.0f));
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.6f));
	ADD_LATENT_AUTOMATION_COMMAND(FRiverStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		ADimensionGoal_AF* Goal = State->Goal.Get();
		if (!Hero || !TestNotNull(TEXT("A goal of a Cursed dimension"), Goal))
		{
			return;
		}
		TestTrue(TEXT("The goal knows its portal"), Goal->GetPortalType() == EPortalType_AF::Cursed);
		TestTrue(TEXT("Blood Debt holds the hero"), Hero->HasGameplayTag(GameplayTags_AF::StateBloodDebt));
		Goal->Destroy();

		// Elite: an enemy of the dimension is empowered.
		EnterThrough(EPortalType_AF::Elite);
		AEnemyCharacter_AF* Model = FindByCode(TEXT("ENEMY_001"));
		if (!TestNotNull(TEXT("A Chain Worker of the Forge"), Model))
		{
			return;
		}
		const FTransform Place(Hero->GetActorLocation() + FVector(0.0f, 4000.0f, 300.0f));
		AEnemyCharacter_AF* Enemy = Hero->GetWorld()->SpawnActorDeferred<AEnemyCharacter_AF>(AEnemyCharacter_AF::StaticClass(), Place, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (Enemy)
		{
			Enemy->SetEnemyData(const_cast<UEnemyData_AF*>(Model->GetEnemyData()));
			Enemy->FinishSpawning(Place);
			State->Boss = Enemy;
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FRiverStep_AF([this, State]()
	{
		AEnemyCharacter_AF* Enemy = State->Boss.Get();
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero || !TestNotNull(TEXT("An enemy of an Elite dimension"), Enemy))
		{
			return;
		}
		TestTrue(TEXT("...is empowered"), Enemy->HasGameplayTag(GameplayTags_AF::StateEmpowered));
		TestEqual(TEXT("...with half again its health"), Enemy->GetMaxHealth(), Enemy->GetEnemyData()->Attributes.MaxHealth * 1.5f, 0.5f);
		Enemy->Destroy();

		// Unstable: one rule holds the whole dimension.
		EnterThrough(EPortalType_AF::Unstable);
		State->Goal = SpawnGoal(Hero->GetActorLocation() + FVector(0.0f, 3000.0f, 0.0f));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FRiverStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		ADimensionGoal_AF* Goal = State->Goal.Get();
		if (!Hero || !TestNotNull(TEXT("A goal of an Unstable dimension"), Goal))
		{
			return;
		}
		TestTrue(TEXT("It holds one rule"), Goal->GetDimensionRules() != 0);
		TestTrue(TEXT("...everywhere"), (AEnemyCharacter_AF::GetRulesAt(Hero->GetWorld(), Hero->GetActorLocation() + FVector(50000.0f, 0.0f, 0.0f)) & Goal->GetDimensionRules()) != 0);

		// Event: the fallen obelisk wakes, the hero in its circle raises it, and its gift is offered.
		for (TActorIterator<ARiftEvent_AF> It(Hero->GetWorld()); It; ++It)
		{
			State->Event = *It;
		}
		ARiftEvent_AF* Event = State->Event.Get();
		if (!TestNotNull(TEXT("A fallen obelisk lies in the Forge"), Event))
		{
			return;
		}
		TestFalse(TEXT("...dormant without an Event portal"), Event->IsActive());
		Event->Activate();
		TestTrue(TEXT("It wakes"), Event->IsActive());
		PutHero(Event->GetActorLocation());
		for (TActorIterator<ARewardShard_AF> It(Hero->GetWorld()); It; ++It)
		{
			++State->Count;
		}
		Goal->OfferEventReward(Event->GetActorLocation());
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FRiverStep_AF([this, State]()
	{
		ARiftEvent_AF* Event = State->Event.Get();
		AHeroCharacter_AF* Hero = GetHero();
		if (!Event || !Hero)
		{
			return;
		}
		TestTrue(FString::Printf(TEXT("A hero in its circle raises it (%.3f)"), Event->GetCharge()), Event->GetCharge() > 0.0f);
		int32 Shards = 0;
		for (TActorIterator<ARewardShard_AF> It(Hero->GetWorld()); It; ++It)
		{
			Shards += It->GetOffer().Echoes == 0 && It->GetOffer().Kind == EOfferKind_AF::Artifact && !It->GetOffer().bFreeChoice ? 1 : 0;
		}
		TestTrue(TEXT("Its gift waits beside it: a free artifact"), Shards >= 1);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif
