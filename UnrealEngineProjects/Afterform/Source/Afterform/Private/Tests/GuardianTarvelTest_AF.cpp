// The Dimension Guardian Aspect of Tarvel: Unbreakable Chain (GDD 15) in Play In Editor:
// its landmark pillar, the Weight of the Chain (slow posture recovery on its platform), a rhythm of strikes,
// phase 2 chain links that re-forge after the exposure window, phase 3 without links, and death lifting the weight.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AbilitySystem/Attributes/HealthSet_AF.h"
#include "AbilitySystem/Effects/GameplayEffects_AF.h"
#include "Characters/CharacterData_AF.h"
#include "Characters/EnemyCharacter_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Components/StaticMeshComponent.h"
#include "Core/GameplayTags_AF.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"

namespace GuardianTarvelTestUtils_AF
{
	/** Values shared between the latent steps. */
	struct FTarvelTestState
	{
		TWeakObjectPtr<AEnemyCharacter_AF> Tarvel;
		float StartHealth = 0.0f;
		float FirstLoss = 0.0f;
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

	/** Puts the hero on the floor Distance cm in front of Tarvel (Tarvel faces it) and makes it the target. */
	static void PlaceHero(AEnemyCharacter_AF* Tarvel, float Distance)
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero || !Tarvel)
		{
			return;
		}
		const FVector Feet = Tarvel->GetActorLocation() - FVector(0.0f, 0.0f, Tarvel->GetSimpleCollisionHalfHeight());
		Hero->SetActorLocationAndRotation(Feet + FVector(Distance, 0.0f, Hero->GetSimpleCollisionHalfHeight() + 20.0f), FRotator(0.0f, 180.0f, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
		Hero->GetCharacterMovement()->StopMovementImmediately();
		Tarvel->SetActorRotation(FRotator(0.0f, 0.0f, 0.0f));
		Tarvel->SetCombatTarget(Hero);
	}

	/** A hit from the hero on Target. */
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

	static void SetHealthFraction(AEnemyCharacter_AF* Tarvel, float Fraction)
	{
		Tarvel->GetAbilitySystemComponent()->SetNumericAttributeBase(UHealthSet_AF::GetHealthAttribute(), Tarvel->GetMaxHealth() * Fraction);
	}

	/** Breaks every living chain link of the Guardian. Returns how many were broken. */
	static int32 BreakLinks()
	{
		int32 Broken = 0;
		for (TActorIterator<AEnemyCharacter_AF> It(GetPlayWorld()); It; ++It)
		{
			if (It->IsAlive() && It->GetEnemyData() && It->GetEnemyData()->EnemyCode == TEXT("GUARDIANENEMY_2_LINK"))
			{
				HeroHits(*It, 1000.0f);
				++Broken;
			}
		}
		return Broken;
	}

	/** The landmark pillar component of an enemy (named LandmarkMesh). */
	static UStaticMeshComponent* GetLandmark(const AEnemyCharacter_AF* Enemy)
	{
		TArray<UStaticMeshComponent*> Meshes;
		Enemy->GetComponents(Meshes);
		for (UStaticMeshComponent* Mesh : Meshes)
		{
			if (Mesh->GetFName() == TEXT("LandmarkMesh"))
			{
				return Mesh;
			}
		}
		return nullptr;
	}
}

using namespace GuardianTarvelTestUtils_AF;

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FTarvelStep_AF, TFunction<void()>, Step);
bool FTarvelStep_AF::Update()
{
	Step();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGuardianTarvelTest_AF, "Afterform.Map.GuardianTarvel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGuardianTarvelTest_AF::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_TestArena")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));

	TSharedPtr<FTarvelTestState> State = MakeShared<FTarvelTestState>();

	// The Guardian stands on its platform under its pillar of light. The test drives it.
	ADD_LATENT_AUTOMATION_COMMAND(FTarvelStep_AF([this, State]()
	{
		for (TActorIterator<AEnemyCharacter_AF> It(GetPlayWorld()); It; ++It)
		{
			if (It->IsGuardian())
			{
				State->Tarvel = *It;
			}
		}
		AEnemyCharacter_AF* Tarvel = State->Tarvel.Get();
		if (!TestNotNull(TEXT("The arena has a Dimension Guardian"), Tarvel))
		{
			return;
		}
		TestEqual(TEXT("It is the Aspect of Tarvel"), Tarvel->GetDisplayName().ToString(), FString(TEXT("Aspect of Tarvel: Unbreakable Chain")));
		TestTrue(TEXT("A Guardian counts as a boss (boss bar, boss rules)"), Tarvel->IsBoss());
		TestEqual(TEXT("Three phases"), Tarvel->GetPhaseCount(), 3);
		TestTrue(TEXT("Tarvel shows its voxel model"), Tarvel->HasVoxelModel());
		TestTrue(TEXT("Tarvel is chained to its platform (stationary)"), Tarvel->IsStationary());
		const UStaticMeshComponent* Landmark = GetLandmark(Tarvel);
		TestTrue(TEXT("The landmark pillar is shown"), Landmark && Landmark->IsVisible() && Landmark->GetStaticMesh());
		TestTrue(TEXT("The pillar is tall (seen from afar)"), Landmark && Landmark->Bounds.BoxExtent.Z > 4000.0f);
		if (AController* AIController = Tarvel->GetController())
		{
			AIController->UnPossess();
		}
		PlaceHero(Tarvel, 1500.0f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));

	// Weight of the Chain: on the platform the hero's posture recovers much later and slower.
	ADD_LATENT_AUTOMATION_COMMAND(FTarvelStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		TestTrue(TEXT("On the platform the hero carries the Weight of the Chain"), Hero->HasGameplayTag(GameplayTags_AF::StateChainWeight));
		Hero->GetAbilitySystemComponent()->SetNumericAttributeBase(UHealthSet_AF::GetPostureAttribute(), 20.0f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FTarvelStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Tarvel = State->Tarvel.Get();
		if (!Hero || !Tarvel)
		{
			return;
		}
		// Without the weight 3 s would bring back ~50 posture (1.5 s delay, 35 per second).
		TestTrue(FString::Printf(TEXT("Under the weight posture barely recovers in 3 s (20 -> %.0f)"), Hero->GetPosture()), Hero->GetPosture() < 35.0f);
		Hero->GetAbilitySystemComponent()->SetNumericAttributeBase(UHealthSet_AF::GetPostureAttribute(), Hero->GetMaxPosture());

		// A rhythm: the chain lash falls four times in a row (1 + 3 follow-ups).
		PlaceHero(Tarvel, 1500.0f);
		State->StartHealth = Hero->GetHealth();
		TestTrue(TEXT("The rhythm of lashes starts"), Tarvel->TryStartAttack(0));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FTarvelStep_AF([this, State]()
	{
		const AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		State->FirstLoss = State->StartHealth - Hero->GetHealth();
		TestTrue(FString::Printf(TEXT("The first lash hit (-%.1f)"), State->FirstLoss), State->FirstLoss > 0.0f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.4f));
	ADD_LATENT_AUTOMATION_COMMAND(FTarvelStep_AF([this, State]()
	{
		const AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Tarvel = State->Tarvel.Get();
		if (!Hero || !Tarvel)
		{
			return;
		}
		const float TotalLoss = State->StartHealth - Hero->GetHealth();
		TestTrue(FString::Printf(TEXT("Four lashes landed (first -%.1f, all -%.1f)"), State->FirstLoss, TotalLoss), TotalLoss >= State->FirstLoss * 3.5f);
		TestTrue(FString::Printf(TEXT("The rhythm drains posture more than health (posture %.0f of %.0f)"), Hero->GetPosture(), Hero->GetMaxPosture()),
			Hero->GetMaxPosture() - Hero->GetPosture() > TotalLoss * 2.0f || Hero->HasGameplayTag(GameplayTags_AF::StateOpen));

		// Phase 2 at 66%: four chain links bind the Guardian.
		Hero->GetAbilitySystemComponent()->SetNumericAttributeBase(UHealthSet_AF::GetHealthAttribute(), Hero->GetMaxHealth());
		SetHealthFraction(Tarvel, 0.6f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FTarvelStep_AF([this, State]()
	{
		AEnemyCharacter_AF* Tarvel = State->Tarvel.Get();
		if (!Tarvel)
		{
			return;
		}
		TestEqual(TEXT("Below 66%: phase 2, Re-forged Links"), Tarvel->GetCurrentPhase(), 1);
		TestEqual(TEXT("Four chain links"), Tarvel->GetAnchorsAlive(), 4);
		TestTrue(TEXT("The links re-forge in this phase"), Tarvel->DoesPhaseReforge());
		const float Before = Tarvel->GetHealth();
		HeroHits(Tarvel, 50.0f);
		TestEqual(TEXT("Bound by the links it cannot be hurt"), Tarvel->GetHealth(), Before);
		TestEqual(TEXT("Every link can be broken"), BreakLinks(), 4);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.2f));
	ADD_LATENT_AUTOMATION_COMMAND(FTarvelStep_AF([this, State]()
	{
		AEnemyCharacter_AF* Tarvel = State->Tarvel.Get();
		if (!Tarvel)
		{
			return;
		}
		TestEqual(TEXT("No links left"), Tarvel->GetAnchorsAlive(), 0);
		TestTrue(TEXT("Exposed"), Tarvel->HasGameplayTag(GameplayTags_AF::StateOpen));
		const float Before = Tarvel->GetHealth();
		HeroHits(Tarvel, 20.0f);
		TestTrue(TEXT("Exposed, it can be hurt"), Tarvel->GetHealth() < Before);
	}));
	// The exposure window (4 s) passes while the phase still holds: the chain re-forges.
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(4.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FTarvelStep_AF([this, State]()
	{
		AEnemyCharacter_AF* Tarvel = State->Tarvel.Get();
		if (!Tarvel)
		{
			return;
		}
		TestEqual(TEXT("The links re-forged"), Tarvel->GetAnchorsAlive(), 4);
		TestTrue(TEXT("Bound again: invulnerable"), Tarvel->HasGameplayTag(GameplayTags_AF::StateInvulnerable));

		// Break them again and push it past 33% inside the window: phase 3, the links stay broken.
		BreakLinks();
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.2f));
	ADD_LATENT_AUTOMATION_COMMAND(FTarvelStep_AF([this, State]()
	{
		AEnemyCharacter_AF* Tarvel = State->Tarvel.Get();
		if (!Tarvel)
		{
			return;
		}
		SetHealthFraction(Tarvel, 0.3f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(4.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FTarvelStep_AF([this, State]()
	{
		AEnemyCharacter_AF* Tarvel = State->Tarvel.Get();
		if (!Tarvel)
		{
			return;
		}
		TestEqual(TEXT("Below 33%: phase 3, Unbreakable"), Tarvel->GetCurrentPhase(), 2);
		TestEqual(TEXT("A new phase does not re-forge the old links"), Tarvel->GetAnchorsAlive(), 0);
		TestFalse(TEXT("Phase 3 is not invulnerable"), Tarvel->HasGameplayTag(GameplayTags_AF::StateInvulnerable));

		// Defeat: the weight is lifted and the pillar goes out.
		HeroHits(Tarvel, 100000.0f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FTarvelStep_AF([this, State]()
	{
		const AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Tarvel = State->Tarvel.Get();
		if (!Hero || !Tarvel)
		{
			return;
		}
		TestFalse(TEXT("Defeated"), Tarvel->IsAlive());
		TestFalse(TEXT("The Weight of the Chain is lifted"), Hero->HasGameplayTag(GameplayTags_AF::StateChainWeight));
		const UStaticMeshComponent* Landmark = GetLandmark(Tarvel);
		TestTrue(TEXT("The pillar went out"), Landmark && !Landmark->IsVisible());
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
