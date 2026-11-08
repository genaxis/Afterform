// Build 167 (owner's order of 2026-11-08) in Play In Editor:
// - the River of Captured Faces: the roster on L_ELRiver; the Collector of Faces takes the face of a fallen enemy; the
//   Duelist takes its first striker as its opponent and answers chaotic blows with Bleeding; the Masked Toll Collector's
//   masks empower it without sealing it and become its faces when the phase changes; the Borrowed Executioner copies a
//   guard; the River That Accuses is sealed while it judges; the new states show on the status row;
// - the Heart of the Rift: four phases on L_ELHeart (roots, echoes, rules, the shards of the Obelisk);
// - portals with meaning: a Cursed dimension puts Blood Debt on the heroes, an Elite one empowers its enemies, an
//   Unstable one holds a rule everywhere, the fallen obelisk of an Event wakes and gives a gift.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AbilitySystem/Attributes/ELHealthSet.h"
#include "AbilitySystem/Effects/ELGameplayEffects.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "Characters/ELCharacterData.h"
#include "Characters/ELEnemyCharacter.h"
#include "Characters/ELHeroCharacter.h"
#include "Characters/ELStatusEffectsComponent.h"
#include "Core/ELGameplayTags.h"
#include "Core/ELRunSubsystem.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "UI/ELStatusCatalog.h"
#include "World/ELAbyssGenerator.h"
#include "World/ELDimensionGoal.h"
#include "World/ELRewardShard.h"
#include "World/ELRiftEvent.h"

namespace ELRiverHeartTestUtils
{
	/** Values shared between the latent steps. */
	struct FRiverTestState
	{
		TWeakObjectPtr<AELEnemyCharacter> Boss;
		TWeakObjectPtr<AELEnemyCharacter> Other;
		TWeakObjectPtr<AELDimensionGoal> Goal;
		TWeakObjectPtr<AELRiftEvent> Event;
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

	static AELHeroCharacter* GetHero()
	{
		UWorld* World = GetPlayWorld();
		APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
		return PlayerController ? Cast<AELHeroCharacter>(PlayerController->GetPawn()) : nullptr;
	}

	/** All living enemies with this code (projections and copies included when asked). */
	static TArray<AELEnemyCharacter*> FindAllByCode(const TCHAR* Code, bool bWithDecoys = false)
	{
		TArray<AELEnemyCharacter*> Result;
		for (TActorIterator<AELEnemyCharacter> It(GetPlayWorld()); It; ++It)
		{
			if (It->IsAlive() && !It->IsActorBeingDestroyed() && (bWithDecoys || (!It->IsDecoy() && !It->IsMirrorCopy()))
				&& It->GetEnemyData() && It->GetEnemyData()->EnemyCode == Code)
			{
				Result.Add(*It);
			}
		}
		return Result;
	}

	static AELEnemyCharacter* FindByCode(const TCHAR* Code)
	{
		const TArray<AELEnemyCharacter*> All = FindAllByCode(Code);
		return All.Num() > 0 ? All[0] : nullptr;
	}

	static void StopAllAI()
	{
		for (TActorIterator<AELEnemyCharacter> It(GetPlayWorld()); It; ++It)
		{
			if (AController* AIController = It->GetController())
			{
				AIController->UnPossess();
			}
		}
	}

	/** A plain blow from the hero. */
	static void HeroHits(AELCharacterBase* Target, float Damage)
	{
		AELHeroCharacter* Hero = GetHero();
		UAbilitySystemComponent* Source = Hero ? Hero->GetAbilitySystemComponent() : nullptr;
		if (!Source || !Target)
		{
			return;
		}
		FGameplayEffectContextHandle Context = Source->MakeEffectContext();
		Context.AddInstigator(Hero, Hero);
		FGameplayEffectSpecHandle Spec = Source->MakeOutgoingSpec(UELDamageEffect::StaticClass(), 1.0f, Context);
		Spec.Data->SetSetByCallerMagnitude(ELGameplayTags::DataDamage, Damage);
		Spec.Data->SetSetByCallerMagnitude(ELGameplayTags::DataPosture, 0.0f);
		Source->ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), Target->GetAbilitySystemComponent());
	}

	static FVector FeetOf(const AActor* Actor)
	{
		return Actor->GetActorLocation() - FVector(0.0f, 0.0f, Actor->GetSimpleCollisionHalfHeight());
	}

	static void PutHero(const FVector& Feet)
	{
		if (AELHeroCharacter* Hero = GetHero())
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
		AELHeroCharacter* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		Hero->GetAbilitySystemComponent()->SetNumericAttributeBase(UELHealthSet::GetHealthAttribute(), Hero->GetMaxHealth());
		for (const EELStatusEffect Effect : UELStatusEffectsComponent::GetHandledEffects())
		{
			Hero->GetStatusEffects()->ClearEffect(Effect);
		}
	}

	static void SetHealthShare(AELEnemyCharacter* Enemy, float Share)
	{
		Enemy->GetAbilitySystemComponent()->SetNumericAttributeBase(UELHealthSet::GetHealthAttribute(), Enemy->GetMaxHealth() * Share);
	}

	static bool ShowsIcon(const AELHeroCharacter* Hero, const TCHAR* Icon)
	{
		return ELStatusCatalog::Gather(Hero).ContainsByPredicate([Icon](const FELActiveStatus& Status) { return Status.Icon == Icon; });
	}

	/** The run enters a dimension through a portal of this type (the attempt runs from the first one). */
	static void EnterThrough(EELPortalType Type)
	{
		UELRunSubsystem* Run = UELRunSubsystem::Get(GetPlayWorld());
		if (!Run)
		{
			return;
		}
		if (!Run->IsAttemptRunning())
		{
			Run->BeginAttempt();
		}
		FELPortalSpec Spec;
		Spec.Type = Type;
		Spec.bActive = true;
		Spec.Dimension = 0;
		Run->EnterPortal(Spec);
	}

	/** A new goal for this dimension (it reads the portal at BeginPlay), with the elite of the map's own goal. */
	static AELDimensionGoal* SpawnGoal(const FVector& Where)
	{
		UWorld* World = GetPlayWorld();
		UELEnemyData* Elite = nullptr;
		for (TActorIterator<AELDimensionGoal> It(World); It; ++It)
		{
			Elite = Elite ? Elite : It->EliteEnemy.Get();
		}
		const FTransform Place(Where);
		AELDimensionGoal* Goal = World->SpawnActorDeferred<AELDimensionGoal>(AELDimensionGoal::StaticClass(), Place);
		if (Goal)
		{
			Goal->EliteEnemy = Elite;
			Goal->FinishSpawning(Place);
		}
		return Goal;
	}
}

using namespace ELRiverHeartTestUtils;

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FELRiverStep, TFunction<void()>, Step);
bool FELRiverStep::Update()
{
	Step();
	return true;
}

// ---------------------------------------------------------------------------------------------
// The River of Captured Faces.
// ---------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FELRiverOfCapturedFacesTest, "Afterform.Map.RiverOfCapturedFaces",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FELRiverOfCapturedFacesTest::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_ELRiver")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));
	TSharedPtr<FRiverTestState> State = MakeShared<FRiverTestState>();

	// The roster; the Collector takes a face.
	ADD_LATENT_AUTOMATION_COMMAND(FELRiverStep([this, State]()
	{
		StopAllAI();
		const TCHAR* Walkers[] = { TEXT("COMMONENEMY_50030"), TEXT("COMMONENEMY_50031"), TEXT("COMMONENEMY_50032"), TEXT("COMMONENEMY_50033"),
			TEXT("ELITEENEMY_60015"), TEXT("ELITEENEMY_60016"), TEXT("MINIBOSSENEMY_70008"), TEXT("BOSSENEMY_80008") };
		for (const TCHAR* Code : Walkers)
		{
			AELEnemyCharacter* Enemy = FindByCode(Code);
			if (TestNotNull(FString::Printf(TEXT("%s stands by the River"), Code), Enemy))
			{
				TestTrue(FString::Printf(TEXT("%s shows its voxel model"), Code), Enemy->HasVoxelModel());
			}
		}
		AELEnemyCharacter* River = FindByCode(TEXT("GUARDIANENEMY_90008"));
		if (TestNotNull(TEXT("The River That Accuses stands at the end"), River))
		{
			TestTrue(TEXT("It judges sealed: only a clean interval opens it"), River->HasGameplayTag(ELGameplayTags::StateInvulnerable));
		}

		AELEnemyCharacter* Collector = FindByCode(TEXT("ELITEENEMY_60015"));
		AELEnemyCharacter* Thief = FindByCode(TEXT("COMMONENEMY_50030"));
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
	ADD_LATENT_AUTOMATION_COMMAND(FELRiverStep([this, State]()
	{
		AELEnemyCharacter* Collector = State->Boss.Get();
		AELHeroCharacter* Hero = GetHero();
		if (!Collector || !Hero)
		{
			return;
		}
		TestEqual(TEXT("The Collector of Faces takes the face of the fallen"), Collector->GetCollectedFaces(), 1);

		// The Duelist: its first striker is its opponent; six blows in a moment are chaos and bleed.
		AELEnemyCharacter* Duelist = FindByCode(TEXT("ELITEENEMY_60016"));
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
		TestTrue(TEXT("Chaotic blows bleed"), Hero->GetStatusEffects()->GetBuildup(EELStatusEffect::Bleeding) > 0.0f);

		// The Masked Toll Collector: four masks empower it and do not seal it.
		AELEnemyCharacter* Toll = FindByCode(TEXT("MINIBOSSENEMY_70008"));
		if (!TestNotNull(TEXT("The Masked Toll Collector"), Toll))
		{
			return;
		}
		State->Boss = Toll;
		ResetHero();
		PutHeroNear(Toll, 3000.0f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.4f));
	ADD_LATENT_AUTOMATION_COMMAND(FELRiverStep([this, State]()
	{
		AELEnemyCharacter* Toll = State->Boss.Get();
		if (!Toll)
		{
			return;
		}
		TestEqual(TEXT("Four toll masks stand"), FindAllByCode(TEXT("MINIBOSSENEMY_70008_MASK")).Num(), 4);
		TestEqual(TEXT("...each one empowers it"), Toll->GetAnchorEmpowerment(), 4);
		TestFalse(TEXT("...but none seals it"), Toll->HasGameplayTag(ELGameplayTags::StateInvulnerable));
		const TArray<AELEnemyCharacter*> Masks = FindAllByCode(TEXT("MINIBOSSENEMY_70008_MASK"));
		if (Masks.Num() > 0)
		{
			HeroHits(Masks[0], 999.0f);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FELRiverStep([this, State]()
	{
		AELEnemyCharacter* Toll = State->Boss.Get();
		if (!Toll)
		{
			return;
		}
		TestEqual(TEXT("A broken mask: one toll less"), Toll->GetAnchorEmpowerment(), 3);
		SetHealthShare(Toll, 0.55f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.4f));
	ADD_LATENT_AUTOMATION_COMMAND(FELRiverStep([this, State]()
	{
		AELEnemyCharacter* Toll = State->Boss.Get();
		if (!Toll)
		{
			return;
		}
		TestEqual(TEXT("Below 60%: Foreign Faces"), Toll->GetCurrentPhase(), 1);
		TestEqual(TEXT("The masks left standing became its faces"), Toll->GetCollectedFaces(), 3);
		TestEqual(TEXT("...and no mask stands any more"), FindAllByCode(TEXT("MINIBOSSENEMY_70008_MASK")).Num(), 0);

		// The Borrowed Executioner copies a guard: it takes 60% less for a while.
		AELEnemyCharacter* Executioner = FindByCode(TEXT("BOSSENEMY_80008"));
		AELHeroCharacter* Hero = GetHero();
		if (!TestNotNull(TEXT("The Borrowed Executioner"), Executioner) || !Hero)
		{
			return;
		}
		Executioner->CopyKind(EELCopyKind::Guard, Hero);
		TestTrue(TEXT("It copies the guard"), Executioner->GetCopiedKind() == EELCopyKind::Guard);
		TestTrue(TEXT("...and stands behind it"), Executioner->HasGameplayTag(ELGameplayTags::StateCopiedGuard));

		// The states of the River on the status row.
		if (UELAbilitySystemComponent* HeroSystem = Cast<UELAbilitySystemComponent>(Hero->GetAbilitySystemComponent()))
		{
			HeroSystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateRobbed), 3.0f, true);
			HeroSystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateMasked), 3.0f, true);
			HeroSystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateBloodDebt), 3.0f, true);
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FELHeartOfTheRiftTest, "Afterform.Map.HeartOfTheRift",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FELHeartOfTheRiftTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("The Heart's map"), ELAbyssGenerator::GetDimensionMap(ELAbyssGenerator::HeartDimension), FString(TEXT("/Game/Afterform/Maps/L_ELHeart")));
	TestTrue(TEXT("No draw of an attempt reaches the Heart"), ELAbyssGenerator::HeartDimension >= ELAbyssGenerator::DimensionCount);

	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_ELHeart")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));
	TSharedPtr<FRiverTestState> State = MakeShared<FRiverTestState>();

	// Eydora: roots that seal it.
	ADD_LATENT_AUTOMATION_COMMAND(FELRiverStep([this, State]()
	{
		StopAllAI();
		AELEnemyCharacter* Heart = FindByCode(TEXT("FINALE_HEART_OF_THE_RIFT"));
		if (!TestNotNull(TEXT("The Heart of the Rift stands in the middle"), Heart))
		{
			return;
		}
		State->Boss = Heart;
		TestEqual(TEXT("Four phases, one for each world"), Heart->GetPhaseCount(), 4);
		TestEqual(TEXT("Eydora: four roots"), FindAllByCode(TEXT("FINALE_HEART_ROOT")).Num(), 4);
		TestTrue(TEXT("...and the roots seal it"), Heart->HasGameplayTag(ELGameplayTags::StateInvulnerable));
		ResetHero();
		PutHeroNear(Heart, 3000.0f);
		SetHealthShare(Heart, 0.7f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FELRiverStep([this, State]()
	{
		AELEnemyCharacter* Heart = State->Boss.Get();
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
	ADD_LATENT_AUTOMATION_COMMAND(FELRiverStep([this, State]()
	{
		AELEnemyCharacter* Heart = State->Boss.Get();
		if (!Heart)
		{
			return;
		}
		TestEqual(TEXT("Below 50%: Nar-Kael"), Heart->GetCurrentPhase(), 2);
		TestTrue(TEXT("Its rules hold the place"), Heart->GetActiveRules() != 0);
		SetHealthShare(Heart, 0.2f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FELRiverStep([this, State]()
	{
		AELEnemyCharacter* Heart = State->Boss.Get();
		if (!Heart)
		{
			return;
		}
		TestEqual(TEXT("Below 25%: the Interworld"), Heart->GetCurrentPhase(), 3);
		TestEqual(TEXT("Three shards of the Obelisk rise"), Heart->GetShardCount(), 3);
		TestTrue(TEXT("...and the Heart is sealed until they are held"), Heart->HasGameplayTag(ELGameplayTags::StateInvulnerable));
		Heart->ChargeAllShards();
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FELRiverStep([this, State]()
	{
		AELEnemyCharacter* Heart = State->Boss.Get();
		if (!Heart)
		{
			return;
		}
		TestFalse(TEXT("Every shard held: the Heart opens"), Heart->HasGameplayTag(ELGameplayTags::StateInvulnerable));
		TestTrue(TEXT("...exposed"), Heart->HasGameplayTag(ELGameplayTags::StateOpen));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

// ---------------------------------------------------------------------------------------------
// Portals with meaning.
// ---------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FELPortalMeaningTest, "Afterform.Map.PortalMeaning",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FELPortalMeaningTest::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_ELForge")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));
	TSharedPtr<FRiverTestState> State = MakeShared<FRiverTestState>();

	// Cursed: Blood Debt on the heroes for the whole dimension.
	ADD_LATENT_AUTOMATION_COMMAND(FELRiverStep([this, State]()
	{
		StopAllAI();
		ResetHero();
		EnterThrough(EELPortalType::Cursed);
		AELHeroCharacter* Hero = GetHero();
		if (Hero)
		{
			State->Goal = SpawnGoal(Hero->GetActorLocation() + FVector(0.0f, 3000.0f, 0.0f));
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.6f));
	ADD_LATENT_AUTOMATION_COMMAND(FELRiverStep([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		AELDimensionGoal* Goal = State->Goal.Get();
		if (!Hero || !TestNotNull(TEXT("A goal of a Cursed dimension"), Goal))
		{
			return;
		}
		TestTrue(TEXT("The goal knows its portal"), Goal->GetPortalType() == EELPortalType::Cursed);
		TestTrue(TEXT("Blood Debt holds the hero"), Hero->HasGameplayTag(ELGameplayTags::StateBloodDebt));
		Goal->Destroy();

		// Elite: an enemy of the dimension is empowered.
		EnterThrough(EELPortalType::Elite);
		AELEnemyCharacter* Model = FindByCode(TEXT("ENEMY_001"));
		if (!TestNotNull(TEXT("A Chain Worker of the Forge"), Model))
		{
			return;
		}
		const FTransform Place(Hero->GetActorLocation() + FVector(0.0f, 4000.0f, 300.0f));
		AELEnemyCharacter* Enemy = Hero->GetWorld()->SpawnActorDeferred<AELEnemyCharacter>(AELEnemyCharacter::StaticClass(), Place, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (Enemy)
		{
			Enemy->SetEnemyData(const_cast<UELEnemyData*>(Model->GetEnemyData()));
			Enemy->FinishSpawning(Place);
			State->Boss = Enemy;
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FELRiverStep([this, State]()
	{
		AELEnemyCharacter* Enemy = State->Boss.Get();
		AELHeroCharacter* Hero = GetHero();
		if (!Hero || !TestNotNull(TEXT("An enemy of an Elite dimension"), Enemy))
		{
			return;
		}
		TestTrue(TEXT("...is empowered"), Enemy->HasGameplayTag(ELGameplayTags::StateEmpowered));
		TestEqual(TEXT("...with half again its health"), Enemy->GetMaxHealth(), Enemy->GetEnemyData()->Attributes.MaxHealth * 1.5f, 0.5f);
		Enemy->Destroy();

		// Unstable: one rule holds the whole dimension.
		EnterThrough(EELPortalType::Unstable);
		State->Goal = SpawnGoal(Hero->GetActorLocation() + FVector(0.0f, 3000.0f, 0.0f));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FELRiverStep([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		AELDimensionGoal* Goal = State->Goal.Get();
		if (!Hero || !TestNotNull(TEXT("A goal of an Unstable dimension"), Goal))
		{
			return;
		}
		TestTrue(TEXT("It holds one rule"), Goal->GetDimensionRules() != 0);
		TestTrue(TEXT("...everywhere"), (AELEnemyCharacter::GetRulesAt(Hero->GetWorld(), Hero->GetActorLocation() + FVector(50000.0f, 0.0f, 0.0f)) & Goal->GetDimensionRules()) != 0);

		// Event: the fallen obelisk wakes, the hero in its circle raises it, and its gift is offered.
		for (TActorIterator<AELRiftEvent> It(Hero->GetWorld()); It; ++It)
		{
			State->Event = *It;
		}
		AELRiftEvent* Event = State->Event.Get();
		if (!TestNotNull(TEXT("A fallen obelisk lies in the Forge"), Event))
		{
			return;
		}
		TestFalse(TEXT("...dormant without an Event portal"), Event->IsActive());
		Event->Activate();
		TestTrue(TEXT("It wakes"), Event->IsActive());
		PutHero(Event->GetActorLocation());
		for (TActorIterator<AELRewardShard> It(Hero->GetWorld()); It; ++It)
		{
			++State->Count;
		}
		Goal->OfferEventReward(Event->GetActorLocation());
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FELRiverStep([this, State]()
	{
		AELRiftEvent* Event = State->Event.Get();
		AELHeroCharacter* Hero = GetHero();
		if (!Event || !Hero)
		{
			return;
		}
		TestTrue(FString::Printf(TEXT("A hero in its circle raises it (%.3f)"), Event->GetCharge()), Event->GetCharge() > 0.0f);
		int32 Shards = 0;
		for (TActorIterator<AELRewardShard> It(Hero->GetWorld()); It; ++It)
		{
			Shards += It->GetOffer().Echoes == 0 && It->GetOffer().Kind == EELOfferKind::Artifact && !It->GetOffer().bFreeChoice ? 1 : 0;
		}
		TestTrue(TEXT("Its gift waits beside it: a free artifact"), Shards >= 1);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif
