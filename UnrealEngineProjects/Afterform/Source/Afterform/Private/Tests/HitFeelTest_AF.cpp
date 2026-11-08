// The hit feel and hitboxes in Play In Editor (the "gold standard" of Hans and Gwil, stage 1): the swing sector hits the
// enemy in front and not the ones beside or behind it; a hit shows freeze frames, a flash, voxel sparks, a camera kick and
// a damage number; a heavy blow knocks the enemy back; Afterform.CameraShake 0 turns the kick off.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AbilitySystem/Attributes/HealthSet_AF.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Characters/CharacterData_AF.h"
#include "Characters/EnemyCharacter_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Core/PlayerController_AF.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "World/ImpactBurst_AF.h"

namespace HitFeelTestUtils_AF
{
	/** Values shared between the latent steps. */
	struct FHitFeelState
	{
		TArray<TWeakObjectPtr<AEnemyCharacter_AF>> Workers;
		TArray<float> Health;
		FVector HeavyTargetStart = FVector::ZeroVector;
		float FlashTime = 0.0f;
	};

	/** A calm corner of the test arena. */
	static const FVector Spot(-6000.0f, -6000.0f, 0.0f);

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

	static APlayerController_AF* GetPlayerController()
	{
		UWorld* World = GetPlayWorld();
		return World ? Cast<APlayerController_AF>(World->GetFirstPlayerController()) : nullptr;
	}

	static AHeroCharacter_AF* GetHero()
	{
		APlayerController_AF* PlayerController = GetPlayerController();
		return PlayerController ? Cast<AHeroCharacter_AF>(PlayerController->GetPawn()) : nullptr;
	}

	/** Puts a character on the ground at Spot + (X, Y), facing Yaw. */
	static void PutAt(ACharacterBase_AF* Character, float X, float Y, float Yaw)
	{
		Character->SetActorLocationAndRotation(Spot + FVector(X, Y, Character->GetSimpleCollisionHalfHeight() + 20.0f), FRotator(0.0f, Yaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
		Character->GetCharacterMovement()->StopMovementImmediately();
	}

	static int32 CountBursts()
	{
		int32 Count = 0;
		for (TActorIterator<AImpactBurst_AF> It(GetPlayWorld()); It; ++It)
		{
			Count += It->IsActorBeingDestroyed() ? 0 : 1;
		}
		return Count;
	}
}

using namespace HitFeelTestUtils_AF;

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FHitFeelStep_AF, TFunction<void()>, Step);
bool FHitFeelStep_AF::Update()
{
	Step();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHitFeelTest_AF, "Afterform.Map.HitFeel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHitFeelTest_AF::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_TestArena")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));

	TSharedPtr<FHitFeelState> State = MakeShared<FHitFeelState>();

	// Three Chain Workers around Hans: one in front, one at his side, one behind. One strike of Nesk.
	ADD_LATENT_AUTOMATION_COMMAND(FHitFeelStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hans = GetHero();
		if (!TestNotNull(TEXT("Hans is playing"), Hans))
		{
			return;
		}
		for (TActorIterator<AEnemyCharacter_AF> It(GetPlayWorld()); It; ++It)
		{
			if (AController* AIController = It->GetController())
			{
				AIController->UnPossess();
			}
			if (It->IsAlive() && It->GetEnemyData() && It->GetEnemyData()->EnemyCode == TEXT("ENEMY_001") && State->Workers.Num() < 3)
			{
				State->Workers.Add(*It);
			}
		}
		if (!TestEqual(TEXT("Three Chain Workers for the checks"), State->Workers.Num(), 3))
		{
			return;
		}
		PutAt(Hans, 0.0f, 0.0f, 0.0f);
		Cast<APlayerController>(Hans->GetController())->SetControlRotation(FRotator(0.0f, 0.0f, 0.0f));
		PutAt(State->Workers[0].Get(), 520.0f, 0.0f, 180.0f);    // in front
		PutAt(State->Workers[1].Get(), 0.0f, 620.0f, -90.0f);    // at the side, 90 degrees
		PutAt(State->Workers[2].Get(), -520.0f, 0.0f, 0.0f);     // behind
		for (const TWeakObjectPtr<AEnemyCharacter_AF>& Worker : State->Workers)
		{
			State->Health.Add(Worker->GetHealth());
		}
		State->FlashTime = State->Workers[0]->GetLastHitFlashTime();
		Hans->GetELAbilitySystem()->AbilityInputTagPressed(GameplayTags_AF::InputTagAttackPrimary);
		Hans->GetELAbilitySystem()->AbilityInputTagReleased(GameplayTags_AF::InputTagAttackPrimary);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.6f));
	ADD_LATENT_AUTOMATION_COMMAND(FHitFeelStep_AF([this, State]()
	{
		APlayerController_AF* PlayerController = GetPlayerController();
		if (State->Workers.Num() < 3 || !PlayerController)
		{
			return;
		}
		TestTrue(FString::Printf(TEXT("The sector hits the enemy in front (%.0f -> %.0f)"), State->Health[0], State->Workers[0]->GetHealth()), State->Workers[0]->GetHealth() < State->Health[0]);
		TestEqual(TEXT("...not the one at the side (outside the 140-degree swing)"), State->Workers[1]->GetHealth(), State->Health[1]);
		TestEqual(TEXT("...not the one behind"), State->Workers[2]->GetHealth(), State->Health[2]);
		TestTrue(TEXT("The hit enemy flashed"), State->Workers[0]->GetLastHitFlashTime() > State->FlashTime);
		TestTrue(TEXT("A damage number appeared for the player"), PlayerController->GetDamageNumbers().Num() > 0);

		// The feel of one heavy hit, played directly: freeze frames on both, sparks, the attacker's camera kicks.
		AHeroCharacter_AF* Hans = GetHero();
		AEnemyCharacter_AF* Target = State->Workers[2].Get();
		const int32 Bursts = CountBursts();
		Target->PlayHitImpact(Target->GetActorLocation(), FVector(1.0f, 0.0f, 0.0f), EImpactWeight_AF::Heavy, false, Hans);
		TestTrue(TEXT("Freeze frames on the target"), Target->IsInHitStop());
		TestTrue(TEXT("...and on the melee attacker"), Hans->IsInHitStop());
		TestTrue(TEXT("Voxel sparks burst"), CountBursts() > Bursts);
		TestTrue(TEXT("The attacker's camera kicks"), Hans->GetCameraTrauma() > 0.1f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.7f));
	ADD_LATENT_AUTOMATION_COMMAND(FHitFeelStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hans = GetHero();
		if (!Hans || State->Workers.Num() < 3)
		{
			return;
		}
		TestFalse(TEXT("The freeze frames are short"), State->Workers[2]->IsInHitStop() || Hans->IsInHitStop());
		TestEqual(TEXT("The sparks are gone"), CountBursts(), 0);
		TestTrue(TEXT("The camera kick fades"), Hans->GetCameraTrauma() < 0.05f);

		// Reduced camera shake (GDD 21.18): 0 turns the kick off.
		IConsoleVariable* Shake = IConsoleManager::Get().FindConsoleVariable(TEXT("Afterform.CameraShake"));
		if (TestNotNull(TEXT("Afterform.CameraShake exists"), Shake))
		{
			Shake->Set(0.0f);
			Hans->AddCameraTrauma(0.5f);
			TestEqual(TEXT("Camera shake 0: no kick"), Hans->GetCameraTrauma(), 0.0f);
			Shake->Set(1.0f);
		}

		// A heavy blow (hold LMB) knocks a Chain Worker back.
		AEnemyCharacter_AF* Target = State->Workers[1].Get();
		PutAt(Hans, 0.0f, 0.0f, 0.0f);
		PutAt(Target, 560.0f, 0.0f, 180.0f);
		State->HeavyTargetStart = Target->GetActorLocation();
		State->Health[1] = Target->GetHealth();
		Hans->GetELAbilitySystem()->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(GameplayTags_AF::Cooldown));
		Hans->GetELAbilitySystem()->TryActivateAbilitiesByTag(FGameplayTagContainer(GameplayTags_AF::AbilityAttackHeavy));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.2f));
	ADD_LATENT_AUTOMATION_COMMAND(FHitFeelStep_AF([this, State]()
	{
		if (State->Workers.Num() < 3)
		{
			return;
		}
		AEnemyCharacter_AF* Target = State->Workers[1].Get();
		TestTrue(TEXT("The heavy blow hit"), !Target || !Target->IsAlive() || Target->GetHealth() < State->Health[1]);
		if (Target && Target->IsAlive())
		{
			const float Pushed = FVector::Dist2D(Target->GetActorLocation(), State->HeavyTargetStart);
			TestTrue(FString::Printf(TEXT("...and knocked the enemy back (%.0f cm)"), Pushed), Pushed > 250.0f);
		}
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
