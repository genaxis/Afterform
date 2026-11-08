// The mini-boss and the boss of the Silicon Terraces (GDD 15.9) in Play In Editor:
// - Architect of False Steps: the terrace field; false steps strike, true ones are safe; platforms move a level in Terrace
//   Fracture; in True Path the Architect is sealed until a hero stands at the end of the steady path;
// - Saint Parallax: projections mirror its attacks (pale and harmless, then a quarter of the damage, then looking real),
//   shuffle places with it, come back when broken, and vanish with it.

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
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "World/TelegraphActor_AF.h"
#include "World/TerraceField_AF.h"

namespace TerraceBossTestUtils_AF
{
	/** Values shared between the latent steps. */
	struct FTerraceBossState
	{
		TWeakObjectPtr<AEnemyCharacter_AF> Boss;
		float HeroHealth = 0.0f;
		float BossHealth = 0.0f;
		int32 Cell = INDEX_NONE;
		int32 Level = 0;
		FVector BossLocation = FVector::ZeroVector;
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

	/** The real (not a projection) living enemy with this code. */
	static AEnemyCharacter_AF* FindByCode(const TCHAR* Code)
	{
		for (TActorIterator<AEnemyCharacter_AF> It(GetPlayWorld()); It; ++It)
		{
			if (It->IsAlive() && !It->IsDecoy() && It->GetEnemyData() && It->GetEnemyData()->EnemyCode == Code)
			{
				return *It;
			}
		}
		return nullptr;
	}

	static TArray<ATelegraphActor_AF*> FindTelegraphs(ETelegraphStyle_AF Style)
	{
		TArray<ATelegraphActor_AF*> Result;
		for (TActorIterator<ATelegraphActor_AF> It(GetPlayWorld()); It; ++It)
		{
			if (!It->IsActorBeingDestroyed() && It->GetStyle() == Style)
			{
				Result.Add(*It);
			}
		}
		return Result;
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

	/** A plain hit from the hero on Target. */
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

	/** Puts the hero with its feet on Location, facing Yaw. */
	static void PutHero(const FVector& Feet, float Yaw = 90.0f)
	{
		if (AHeroCharacter_AF* Hero = GetHero())
		{
			Hero->SetActorLocationAndRotation(Feet + FVector(0.0f, 0.0f, Hero->GetSimpleCollisionHalfHeight() + 20.0f), FRotator(0.0f, Yaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
			Hero->GetCharacterMovement()->StopMovementImmediately();
		}
	}

	/** Full health, no effects. */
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

	/** Sets a boss's health to a share of its maximum (its phase follows on the next tick). */
	static void SetHealthShare(AEnemyCharacter_AF* Boss, float Share)
	{
		Boss->GetAbilitySystemComponent()->SetNumericAttributeBase(UHealthSet_AF::GetHealthAttribute(), Boss->GetMaxHealth() * Share);
	}

	/** First platform of the field showing Mark, or INDEX_NONE. */
	static int32 FindMark(const ATerraceField_AF* Field, ETerraceMark_AF Mark)
	{
		for (int32 Cell = 0; Field && Cell < ATerraceField_AF::Columns * ATerraceField_AF::Rows; ++Cell)
		{
			if (Field->GetMark(Cell) == Mark)
			{
				return Cell;
			}
		}
		return INDEX_NONE;
	}
}

using namespace TerraceBossTestUtils_AF;

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FTerraceBossStep_AF, TFunction<void()>, Step);
bool FTerraceBossStep_AF::Update()
{
	Step();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMiniBossArchitectTest_AF, "Afterform.Map.MiniBossArchitect",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMiniBossArchitectTest_AF::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_SiliconTerraces")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));

	TSharedPtr<FTerraceBossState> State = MakeShared<FTerraceBossState>();

	// The Architect on its dais, its terrace field laid in front of it: False Staircase.
	ADD_LATENT_AUTOMATION_COMMAND(FTerraceBossStep_AF([this, State]()
	{
		StopAllAI();
		AEnemyCharacter_AF* Architect = FindByCode(TEXT("MINIBOSSENEMY_3"));
		if (!TestNotNull(TEXT("The Architect of False Steps is in its workshop"), Architect))
		{
			return;
		}
		State->Boss = Architect;
		TestTrue(TEXT("It shows its voxel model"), Architect->HasVoxelModel());
		TestTrue(TEXT("It is a mini-boss"), Architect->IsBoss());
		TestEqual(TEXT("Three phases"), Architect->GetPhaseCount(), 3);
		ATerraceField_AF* Field = Architect->GetTerraceField();
		if (!TestNotNull(TEXT("Its terrace field lies in front of the dais"), Field))
		{
			return;
		}
		TestEqual(TEXT("Phase 1 is the False Staircase"), Field->GetMode(), ETerraceMode_AF::FalseStairs);
		TestTrue(TEXT("The field lies south of the Architect"), Field->GetActorLocation().Y < Architect->GetActorLocation().Y - 3000.0f);

		// A false step strikes whoever stands on it.
		Field->StartCycle();
		State->Cell = FindMark(Field, ETerraceMark_AF::FalseStep);
		TestTrue(TEXT("Some raised steps are false"), State->Cell != INDEX_NONE);
		TestTrue(TEXT("...and the others show they are true"), FindMark(Field, ETerraceMark_AF::TrueStep) != INDEX_NONE);
		TestTrue(TEXT("False steps are raised (ascents)"), Field->GetLevel(State->Cell) > 0);
		ResetHero();
		PutHero(Field->GetCellTop(State->Cell));
		State->HeroHealth = GetHero() ? GetHero()->GetHealth() : 0.0f;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.6f));
	ADD_LATENT_AUTOMATION_COMMAND(FTerraceBossStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Architect = State->Boss.Get();
		ATerraceField_AF* Field = Architect ? Architect->GetTerraceField() : nullptr;
		if (!Hero || !Field)
		{
			return;
		}
		TestTrue(FString::Printf(TEXT("The false step struck (%.1f -> %.1f)"), State->HeroHealth, Hero->GetHealth()), Hero->GetHealth() < State->HeroHealth);
		TestTrue(TEXT("...with Distortion"), Hero->GetStatusEffects()->GetBuildup(EStatusEffect_AF::Distortion) > 0.0f);

		// A true step is safe.
		Field->StartCycle();
		const int32 TrueStep = FindMark(Field, ETerraceMark_AF::TrueStep);
		ResetHero();
		if (TrueStep != INDEX_NONE)
		{
			PutHero(Field->GetCellTop(TrueStep));
		}
		State->HeroHealth = Hero->GetHealth();
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.6f));
	ADD_LATENT_AUTOMATION_COMMAND(FTerraceBossStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Architect = State->Boss.Get();
		if (!Hero || !Architect)
		{
			return;
		}
		TestEqual(TEXT("A true step is safe"), Hero->GetHealth(), State->HeroHealth);
		SetHealthShare(Architect, 0.6f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FTerraceBossStep_AF([this, State]()
	{
		AEnemyCharacter_AF* Architect = State->Boss.Get();
		ATerraceField_AF* Field = Architect ? Architect->GetTerraceField() : nullptr;
		if (!Field)
		{
			return;
		}
		TestEqual(TEXT("Below 66%: Terrace Fracture"), Field->GetMode(), ETerraceMode_AF::Fracture);
		Field->StartCycle();
		State->Cell = FindMark(Field, ETerraceMark_AF::Shifting);
		if (TestTrue(TEXT("Some platforms warn that they will move (amber)"), State->Cell != INDEX_NONE))
		{
			State->Level = Field->GetLevel(State->Cell);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FTerraceBossStep_AF([this, State]()
	{
		AEnemyCharacter_AF* Architect = State->Boss.Get();
		ATerraceField_AF* Field = Architect ? Architect->GetTerraceField() : nullptr;
		if (!Field || State->Cell == INDEX_NONE)
		{
			return;
		}
		TestTrue(FString::Printf(TEXT("The platform moved a level (%d -> %d)"), State->Level, Field->GetLevel(State->Cell)),
			FMath::Abs(Field->GetLevel(State->Cell) - State->Level) == 1);
		SetHealthShare(Architect, 0.3f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FTerraceBossStep_AF([this, State]()
	{
		AEnemyCharacter_AF* Architect = State->Boss.Get();
		ATerraceField_AF* Field = Architect ? Architect->GetTerraceField() : nullptr;
		if (!Field)
		{
			return;
		}
		TestEqual(TEXT("Below 33%: True Path"), Field->GetMode(), ETerraceMode_AF::TruePath);
		TestTrue(TEXT("The Architect is sealed"), Architect->HasGameplayTag(GameplayTags_AF::StateInvulnerable));
		State->BossHealth = Architect->GetHealth();
		HeroHits(Architect, 50.0f);
		TestEqual(TEXT("Sealed: hits do nothing"), Architect->GetHealth(), State->BossHealth);

		// A false path strikes.
		Field->StartCycle();
		TestTrue(TEXT("One true path"), FindMark(Field, ETerraceMark_AF::TruePath) != INDEX_NONE);
		const int32 FalsePath = FindMark(Field, ETerraceMark_AF::FalsePath);
		ResetHero();
		if (TestTrue(TEXT("...and false paths"), FalsePath != INDEX_NONE))
		{
			PutHero(Field->GetCellTop(FalsePath));
		}
		State->HeroHealth = GetHero() ? GetHero()->GetHealth() : 0.0f;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.4f));
	ADD_LATENT_AUTOMATION_COMMAND(FTerraceBossStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Architect = State->Boss.Get();
		ATerraceField_AF* Field = Architect ? Architect->GetTerraceField() : nullptr;
		if (!Hero || !Field)
		{
			return;
		}
		TestTrue(TEXT("A false path strikes"), Hero->GetHealth() < State->HeroHealth);
		TestTrue(TEXT("...and the Architect stays sealed"), Architect->HasGameplayTag(GameplayTags_AF::StateInvulnerable));

		// The end of the true path opens it.
		Field->StartCycle();
		ResetHero();
		if (TestTrue(TEXT("The true path has an end by the dais"), Field->GetTruePathEnd() != INDEX_NONE))
		{
			PutHero(Field->GetCellTop(Field->GetTruePathEnd()));
		}
		State->HeroHealth = Hero->GetHealth();
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.4f));
	ADD_LATENT_AUTOMATION_COMMAND(FTerraceBossStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Architect = State->Boss.Get();
		if (!Hero || !Architect)
		{
			return;
		}
		TestEqual(TEXT("The true path is safe"), Hero->GetHealth(), State->HeroHealth);
		TestTrue(TEXT("Reading the true path exposes the Architect"), Architect->HasGameplayTag(GameplayTags_AF::StateOpen));
		TestFalse(TEXT("...it is no longer sealed"), Architect->HasGameplayTag(GameplayTags_AF::StateInvulnerable));
		State->BossHealth = Architect->GetHealth();
		HeroHits(Architect, 50.0f);
		TestTrue(TEXT("Exposed: hits land"), Architect->GetHealth() < State->BossHealth);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(5.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FTerraceBossStep_AF([this, State]()
	{
		AEnemyCharacter_AF* Architect = State->Boss.Get();
		if (!Architect)
		{
			return;
		}
		TestTrue(TEXT("After the window it is sealed again"), Architect->HasGameplayTag(GameplayTags_AF::StateInvulnerable));
		Architect->GetAbilitySystemComponent()->SetLooseGameplayTagCount(GameplayTags_AF::StateInvulnerable, 0);
		HeroHits(Architect, 100000.0f);
		TestFalse(TEXT("The Architect is defeated"), Architect->IsAlive());
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FTerraceBossStep_AF([this]()
	{
		bool bFieldLeft = false;
		for (TActorIterator<ATerraceField_AF> It(GetPlayWorld()); It; ++It)
		{
			bFieldLeft |= !It->IsActorBeingDestroyed();
		}
		TestFalse(TEXT("Its terrace field is gone"), bFieldLeft);
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBossSaintParallaxTest_AF, "Afterform.Map.BossSaintParallax",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBossSaintParallaxTest_AF::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_SiliconTerraces")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));

	TSharedPtr<FTerraceBossState> State = MakeShared<FTerraceBossState>();

	// The Saint and one projection on the ring; the projection has no mind and casts no shadow, the Saint's lens shines.
	ADD_LATENT_AUTOMATION_COMMAND(FTerraceBossStep_AF([this, State]()
	{
		StopAllAI();
		AEnemyCharacter_AF* Saint = FindByCode(TEXT("BOSSENEMY_3"));
		if (!TestNotNull(TEXT("Saint Parallax is in its hall"), Saint))
		{
			return;
		}
		State->Boss = Saint;
		TestTrue(TEXT("It shows its voxel model"), Saint->HasVoxelModel());
		TestTrue(TEXT("It is a boss"), Saint->IsBoss());
		const TArray<AEnemyCharacter_AF*> Projections = Saint->GetProjections();
		if (TestEqual(TEXT("Phase 1: one false silhouette"), Projections.Num(), 1))
		{
			TestTrue(TEXT("The projection is a decoy of the Saint"), Projections[0]->IsDecoy() && Projections[0]->GetEnemyData() == Saint->GetEnemyData());
			TestNull(TEXT("A projection has no mind of its own (no AI)"), Projections[0]->GetController());
			TestEqual(TEXT("A projection has 1 health"), Projections[0]->GetMaxHealth(), 1.0f);
			const float Ring = FVector::Dist2D(Projections[0]->GetActorLocation(), Saint->GetHomeLocation());
			TestTrue(FString::Printf(TEXT("It stands on the ring (%.0f cm from the middle)"), Ring), FMath::Abs(Ring - 2700.0f) < 300.0f);
		}

		// The Saint strikes: its projection shows the same attack from its own place - pale and harmless.
		ResetHero();
		PutHero(Saint->GetHomeLocation());
		Saint->SetCombatTarget(GetHero());
		State->HeroHealth = GetHero() ? GetHero()->GetHealth() : 0.0f;
		TestTrue(TEXT("The Saint casts its lens beam"), Saint->TryStartAttack(0));
		TestTrue(TEXT("The projection casts it too"), Projections.Num() == 1 && Projections[0]->HasGameplayTag(GameplayTags_AF::StateTelegraphing));
		TestEqual(TEXT("One real warning"), FindTelegraphs(ETelegraphStyle_AF::Danger).Num(), 1);
		TestEqual(TEXT("One pale false warning"), FindTelegraphs(ETelegraphStyle_AF::FalseDanger).Num(), 1);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.8f));
	ADD_LATENT_AUTOMATION_COMMAND(FTerraceBossStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Saint = State->Boss.Get();
		if (!Hero || !Saint)
		{
			return;
		}
		const float Lost = State->HeroHealth - Hero->GetHealth();
		TestTrue(FString::Printf(TEXT("Only the real beam hurt (%.1f lost, the beam deals 18)"), Lost), Lost > 8.0f && Lost <= 18.5f);
		SetHealthShare(Saint, 0.6f);
	}));
	// The phase change pauses the attacks for 2.5 s.
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.8f));
	ADD_LATENT_AUTOMATION_COMMAND(FTerraceBossStep_AF([this, State]()
	{
		AEnemyCharacter_AF* Saint = State->Boss.Get();
		if (!Saint)
		{
			return;
		}
		TestEqual(TEXT("Below 66%: three projections"), Saint->GetProjections().Num(), 3);
		ResetHero();
		PutHero(Saint->GetHomeLocation());
		Saint->SetCombatTarget(GetHero());
		State->HeroHealth = GetHero() ? GetHero()->GetHealth() : 0.0f;
		TestTrue(TEXT("The Saint casts its beam again"), Saint->TryStartAttack(0));
		TestEqual(TEXT("Three pale false warnings"), FindTelegraphs(ETelegraphStyle_AF::FalseDanger).Num(), 3);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.8f));
	ADD_LATENT_AUTOMATION_COMMAND(FTerraceBossStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Saint = State->Boss.Get();
		if (!Hero || !Saint)
		{
			return;
		}
		// 18 from the Saint and a quarter of it from each projection: more than the beam alone, far less than four beams.
		const float Lost = State->HeroHealth - Hero->GetHealth();
		TestTrue(FString::Printf(TEXT("False beams hurt, but only a quarter (%.1f lost)"), Lost), Lost > 20.0f && Lost < 40.0f);
		TestEqual(TEXT("...and they carry no Distortion of their own (only the real beam's 30)"),
			Hero->GetStatusEffects()->GetBuildup(EStatusEffect_AF::Distortion), 30.0f);

		// Break a projection; the next shuffle brings it back and moves the Saint.
		TArray<AEnemyCharacter_AF*> Projections = Saint->GetProjections();
		if (Projections.Num() > 0)
		{
			HeroHits(Projections[0], 1.0f);
			TestFalse(TEXT("Any hit breaks a projection"), Projections[0]->IsAlive());
		}
		State->BossLocation = Saint->GetActorLocation();
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.2f));
	ADD_LATENT_AUTOMATION_COMMAND(FTerraceBossStep_AF([this, State]()
	{
		AEnemyCharacter_AF* Saint = State->Boss.Get();
		if (!Saint)
		{
			return;
		}
		Saint->ShuffleProjections();
		TestEqual(TEXT("The shuffle brings the broken projection back"), Saint->GetProjections().Num(), 3);
		const float Ring = FVector::Dist2D(Saint->GetActorLocation(), Saint->GetHomeLocation());
		TestTrue(FString::Printf(TEXT("The Saint keeps to the ring (%.0f cm)"), Ring), FMath::Abs(Ring - 2700.0f) < 300.0f);
		TestTrue(TEXT("The Saint changed its place"), FVector::Dist2D(Saint->GetActorLocation(), State->BossLocation) > 300.0f);
		SetHealthShare(Saint, 0.3f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.8f));
	ADD_LATENT_AUTOMATION_COMMAND(FTerraceBossStep_AF([this, State]()
	{
		AEnemyCharacter_AF* Saint = State->Boss.Get();
		if (!Saint)
		{
			return;
		}
		const TArray<AEnemyCharacter_AF*> Projections = Saint->GetProjections();
		TestEqual(TEXT("Below 33%: four projections"), Projections.Num(), 4);
		TestTrue(TEXT("Perspective Decomposition: they look real"), Projections.Num() > 0 && Projections[0]->DoesDecoyLookReal());
		ResetHero();
		PutHero(Saint->GetHomeLocation());
		Saint->SetCombatTarget(GetHero());
		TestTrue(TEXT("The Saint casts its beam"), Saint->TryStartAttack(0));
		TestEqual(TEXT("No pale warnings any more"), FindTelegraphs(ETelegraphStyle_AF::FalseDanger).Num(), 0);
		TestEqual(TEXT("Five warnings that all look real"), FindTelegraphs(ETelegraphStyle_AF::Danger).Num(), 5);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.8f));
	ADD_LATENT_AUTOMATION_COMMAND(FTerraceBossStep_AF([this, State]()
	{
		AEnemyCharacter_AF* Saint = State->Boss.Get();
		if (!Saint)
		{
			return;
		}
		HeroHits(Saint, 100000.0f);
		TestFalse(TEXT("Saint Parallax is defeated"), Saint->IsAlive());
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FTerraceBossStep_AF([this]()
	{
		int32 Left = 0;
		for (TActorIterator<AEnemyCharacter_AF> It(GetPlayWorld()); It; ++It)
		{
			Left += It->IsDecoy() && It->IsAlive() && !It->IsActorBeingDestroyed() ? 1 : 0;
		}
		TestEqual(TEXT("Its projections vanish with it"), Left, 0);
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
