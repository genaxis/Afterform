// The elite of the Forge, Chain Herald (GDD 15: "elite control: a circular sweep and markers on the ground"),
// checked in Play In Editor: it has two attacks; the marker attack puts three circles on the ground, one under the hero,
// and hurts and burns a hero who stays inside; the sweep around the Herald hurts and weakens a hero next to it.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Characters/ELCharacterData.h"
#include "Characters/ELEnemyCharacter.h"
#include "Characters/ELHeroCharacter.h"
#include "Characters/ELStatusEffectsComponent.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "World/ELTelegraphActor.h"

namespace ELEliteTestUtils
{
	/** Values shared between the latent steps. */
	struct FEliteTestState
	{
		TWeakObjectPtr<AELEnemyCharacter> Herald;
		float HealthBefore = 0.0f;
	};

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

	/** Hero of the first player. */
	static AELHeroCharacter* GetHero()
	{
		UWorld* World = GetPlayWorld();
		APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
		return PlayerController ? Cast<AELHeroCharacter>(PlayerController->GetPawn()) : nullptr;
	}

	/** Puts the hero Distance cm in front of the Herald, both facing each other. */
	static void PlaceHero(AELEnemyCharacter* Herald, float Distance)
	{
		AELHeroCharacter* Hero = GetHero();
		if (!Hero || !Herald)
		{
			return;
		}
		const FVector Spot = Herald->GetActorLocation() + FVector(0.0f, -Distance, 0.0f);
		Hero->SetActorLocationAndRotation(FVector(Spot.X, Spot.Y, Hero->GetActorLocation().Z), FRotator(0.0f, 90.0f, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
		Hero->GetCharacterMovement()->StopMovementImmediately();
		Herald->SetActorRotation(FRotator(0.0f, -90.0f, 0.0f));
		Herald->SetCombatTarget(Hero);
	}
}

using namespace ELEliteTestUtils;

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FELEliteStep, TFunction<void()>, Step);
bool FELEliteStep::Update()
{
	Step();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FELEliteTest, "Afterform.Map.EliteChainHerald",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FELEliteTest::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_ELTestArena")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));

	TSharedPtr<FEliteTestState> State = MakeShared<FEliteTestState>();

	// The Herald exists, is an elite with two attacks and its voxel model. Its AI is switched off: the test drives it.
	ADD_LATENT_AUTOMATION_COMMAND(FELEliteStep([this, State]()
	{
		for (TActorIterator<AELEnemyCharacter> It(GetPlayWorld()); It; ++It)
		{
			// Two elites live on the arena now: pick the Herald by its register code.
			if (It->IsElite() && It->GetEnemyData() && It->GetEnemyData()->EnemyCode == TEXT("ELITE_001"))
			{
				State->Herald = *It;
			}
		}
		AELEnemyCharacter* Herald = State->Herald.Get();
		if (!TestNotNull(TEXT("The arena has an elite"), Herald))
		{
			return;
		}
		TestEqual(TEXT("The elite is the Chain Herald"), Herald->GetDisplayName().ToString(), FString(TEXT("Chain Herald")));
		TestEqual(TEXT("Two attacks: sweep and markers"), Herald->GetAttackCount(), 2);
		TestTrue(TEXT("The Herald shows its voxel model"), Herald->HasVoxelModel());
		if (AController* AIController = Herald->GetController())
		{
			AIController->UnPossess();
		}

		PlaceHero(Herald, 2400.0f);
		State->HealthBefore = GetHero() ? GetHero()->GetHealth() : 0.0f;
		TestTrue(TEXT("Marker attack starts"), Herald->TryStartAttack(1));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.2f));

	// Three markers on the ground, one under the hero.
	ADD_LATENT_AUTOMATION_COMMAND(FELEliteStep([this, State]()
	{
		const AELHeroCharacter* Hero = GetHero();
		int32 Markers = 0;
		bool bUnderHero = false;
		for (TActorIterator<AELTelegraphActor> It(GetPlayWorld()); It; ++It)
		{
			if (It->GetOwner() == State->Herald.Get())
			{
				++Markers;
				bUnderHero |= Hero && It->IsInsideArea(Hero->GetActorLocation());
			}
		}
		TestEqual(TEXT("Three ground markers"), Markers, 3);
		TestTrue(TEXT("One marker is under the hero"), bUnderHero);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.6f));

	// The hero stayed inside: hit and set on fire. Then the sweep, once the attack cooldown is over.
	ADD_LATENT_AUTOMATION_COMMAND(FELEliteStep([this, State]()
	{
		const AELHeroCharacter* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		TestTrue(FString::Printf(TEXT("The marker strike hurt the hero (%.0f -> %.0f)"), State->HealthBefore, Hero->GetHealth()), Hero->GetHealth() < State->HealthBefore);
		TestTrue(TEXT("The molten chains set the hero on fire (Burning buildup)"), Hero->GetStatusEffects()->GetBuildup(EELStatusEffect::Burning) > 0.0f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FELEliteStep([this, State]()
	{
		AELEnemyCharacter* Herald = State->Herald.Get();
		PlaceHero(Herald, 420.0f);
		State->HealthBefore = GetHero() ? GetHero()->GetHealth() : 0.0f;
		TestTrue(TEXT("Sweep starts"), Herald && Herald->TryStartAttack(0));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.4f));
	ADD_LATENT_AUTOMATION_COMMAND(FELEliteStep([this, State]()
	{
		const AELHeroCharacter* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		TestTrue(FString::Printf(TEXT("The sweep hurt the hero next to the Herald (%.0f -> %.0f)"), State->HealthBefore, Hero->GetHealth()), Hero->GetHealth() < State->HealthBefore);
		TestTrue(TEXT("The chains weaken (Weakening buildup)"), Hero->GetStatusEffects()->GetBuildup(EELStatusEffect::Weakening) > 0.0f);
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
