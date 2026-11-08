// The Amber Metropolis (GDD 15.9) in Play In Editor: Shock (jolts, the tier III stun with immunity, grounding rods),
// the Amber Bruiser's charge, the Signal Moth's signal, the Glass-Line Sniper's tracking then locked line, and the
// Terminal Warden's terminals with the current between them.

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

namespace AmberTestUtils_AF
{
	/** Values shared between the latent steps. */
	struct FAmberTestState
	{
		TWeakObjectPtr<AEnemyCharacter_AF> Bruiser;
		TWeakObjectPtr<AEnemyCharacter_AF> Moth;
		TWeakObjectPtr<AEnemyCharacter_AF> Sniper;
		TWeakObjectPtr<AEnemyCharacter_AF> Warden;
		FVector BruiserStart = FVector::ZeroVector;
		float HeroHealth = 0.0f;
		bool bJolted = false;
		float PollTime = 0.0f;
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

	static AEnemyCharacter_AF* FindByCode(const TCHAR* Code)
	{
		for (TActorIterator<AEnemyCharacter_AF> It(GetPlayWorld()); It; ++It)
		{
			if (It->IsAlive() && It->GetEnemyData() && It->GetEnemyData()->EnemyCode == Code)
			{
				return *It;
			}
		}
		return nullptr;
	}

	static TArray<AEnemyCharacter_AF*> FindAllByCode(const TCHAR* Code)
	{
		TArray<AEnemyCharacter_AF*> Result;
		for (TActorIterator<AEnemyCharacter_AF> It(GetPlayWorld()); It; ++It)
		{
			if (It->IsAlive() && !It->IsActorBeingDestroyed() && It->GetEnemyData() && It->GetEnemyData()->EnemyCode == Code)
			{
				Result.Add(*It);
			}
		}
		return Result;
	}

	static void StopAI(AEnemyCharacter_AF* Enemy)
	{
		if (AController* AIController = Enemy ? Enemy->GetController() : nullptr)
		{
			AIController->UnPossess();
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

	/** Puts a character on the ground (or at height Z for its feet) at (X, Y), facing Yaw. */
	static void PutAt(ACharacterBase_AF* Character, float X, float Y, float Yaw, float FeetZ = 0.0f)
	{
		Character->SetActorLocationAndRotation(FVector(X, Y, FeetZ + Character->GetSimpleCollisionHalfHeight() + 20.0f), FRotator(0.0f, Yaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
		Character->GetCharacterMovement()->StopMovementImmediately();
	}

	/** Full health, no effects, no signal, no stun: a clean character for the next check. */
	static void ResetHero(ACharacterBase_AF* Hero)
	{
		Hero->GetAbilitySystemComponent()->SetNumericAttributeBase(UHealthSet_AF::GetHealthAttribute(), Hero->GetMaxHealth());
		for (const EStatusEffect_AF Effect : UStatusEffectsComponent_AF::GetHandledEffects())
		{
			Hero->GetStatusEffects()->ClearEffect(Effect);
		}
		FGameplayTagContainer Tags;
		Tags.AddTag(GameplayTags_AF::StateSignaled);
		Tags.AddTag(GameplayTags_AF::StateShockImmune);
		Tags.AddTag(GameplayTags_AF::StateShockDrain);
		Tags.AddTag(GameplayTags_AF::StateStunned);
		Hero->GetAbilitySystemComponent()->RemoveActiveEffectsWithGrantedTags(Tags);
	}

	/** Yaw (degrees) from one point toward another. */
	static float YawTo(const FVector& From, const FVector& To)
	{
		return (To - From).Rotation().Yaw;
	}
}

using namespace AmberTestUtils_AF;

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FAmberStep_AF, TFunction<void()>, Step);
bool FAmberStep_AF::Update()
{
	Step();
	return true;
}

/** Polls a condition every frame until it is true or Timeout seconds have passed. */
DEFINE_LATENT_AUTOMATION_COMMAND_THREE_PARAMETER(FAmberWaitFor_AF, TFunction<bool()>, Condition, float, Timeout, double, StartTime);
bool FAmberWaitFor_AF::Update()
{
	if (StartTime <= 0.0)
	{
		StartTime = FPlatformTime::Seconds();
	}
	return Condition() || FPlatformTime::Seconds() - StartTime >= Timeout;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAmberMetropolisTest_AF, "Afterform.Map.AmberMetropolis",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FAmberMetropolisTest_AF::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_AmberMetropolis")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));

	TSharedPtr<FAmberTestState> State = MakeShared<FAmberTestState>();

	// The roster stands in the city, with voxel models; the AI is stopped so every check is controlled.
	ADD_LATENT_AUTOMATION_COMMAND(FAmberStep_AF([this, State]()
	{
		struct FExpected { const TCHAR* Code; const TCHAR* Name; bool bElite; };
		for (const FExpected& Expected : { FExpected{ TEXT("COMMONENEMY_1"), TEXT("Amber Bruiser"), false }, FExpected{ TEXT("COMMONENEMY_2"), TEXT("Volt Spearman"), false },
			FExpected{ TEXT("COMMONENEMY_3"), TEXT("Signal Moth"), false }, FExpected{ TEXT("COMMONENEMY_4"), TEXT("Street Spark Hound"), false },
			FExpected{ TEXT("ELITEENEMY_1"), TEXT("Terminal Warden"), true }, FExpected{ TEXT("ELITEENEMY_2"), TEXT("Glass-Line Sniper"), true } })
		{
			const AEnemyCharacter_AF* Enemy = FindByCode(Expected.Code);
			if (TestNotNull(FString::Printf(TEXT("The Metropolis has a %s"), Expected.Name), Enemy))
			{
				TestTrue(FString::Printf(TEXT("The %s shows its voxel model"), Expected.Name), Enemy->HasVoxelModel());
				TestEqual(FString::Printf(TEXT("The %s is elite: %d"), Expected.Name, Expected.bElite), Enemy->IsElite(), Expected.bElite);
			}
		}
		for (TActorIterator<AEnemyCharacter_AF> It(GetPlayWorld()); It; ++It)
		{
			StopAI(*It);
		}
		State->Bruiser = FindByCode(TEXT("COMMONENEMY_1"));
		State->Moth = FindByCode(TEXT("COMMONENEMY_3"));
		State->Sniper = FindByCode(TEXT("ELITEENEMY_2"));
		State->Warden = FindByCode(TEXT("ELITEENEMY_1"));
	}));

	// Shock III: a stun, then immunity (no stunlock) and slower cooldowns.
	ADD_LATENT_AUTOMATION_COMMAND(FAmberStep_AF([this]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!TestNotNull(TEXT("A hero is playing"), Hero))
		{
			return;
		}
		PutAt(Hero, 6000.0f, -8000.0f, 90.0f);
		ResetHero(Hero);
		Hero->GetStatusEffects()->AddBuildup(EStatusEffect_AF::Shock, 300.0f, nullptr);
		TestEqual(TEXT("300 buildup is Shock III"), Hero->GetStatusEffects()->GetEffectTier(EStatusEffect_AF::Shock), 3);
		TestTrue(TEXT("Shock III stuns"), Hero->HasGameplayTag(GameplayTags_AF::StateStunned));
		TestTrue(TEXT("...then gives immunity to the next Shock stun"), Hero->HasGameplayTag(GameplayTags_AF::StateShockImmune));
		TestTrue(TEXT("Cooldowns are 30% longer after the stun"),
			FMath::IsNearlyEqual(UStatusEffectsComponent_AF::GetCooldownMultiplier(Hero->GetAbilitySystemComponent()), 1.3f));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FAmberStep_AF([this]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		TestFalse(TEXT("The Shock stun is short (1 s)"), Hero->HasGameplayTag(GameplayTags_AF::StateStunned));
		Hero->GetStatusEffects()->ClearEffect(EStatusEffect_AF::Shock);
		Hero->GetStatusEffects()->AddBuildup(EStatusEffect_AF::Shock, 300.0f, nullptr);
		TestFalse(TEXT("Shock III again during the immunity: no second stun"), Hero->HasGameplayTag(GameplayTags_AF::StateStunned));

		// Shock I: jolts.
		ResetHero(Hero);
		Hero->GetStatusEffects()->AddBuildup(EStatusEffect_AF::Shock, 150.0f, nullptr);
		TestEqual(TEXT("150 buildup is Shock I"), Hero->GetStatusEffects()->GetEffectTier(EStatusEffect_AF::Shock), 1);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FAmberWaitFor_AF([State]()
	{
		const AHeroCharacter_AF* Hero = GetHero();
		State->bJolted = Hero && Hero->HasGameplayTag(GameplayTags_AF::StateJolted);
		return State->bJolted;
	}, 3.0f, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FAmberStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		TestTrue(TEXT("Shock I jolts the hero (State.Jolted) within 3 s"), State->bJolted);

		// A grounding rod drains Shock.
		ResetHero(Hero);
		PutAt(Hero, -3900.0f, 900.0f, 0.0f);
		Hero->GetStatusEffects()->AddBuildup(EStatusEffect_AF::Shock, 250.0f, nullptr);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FAmberStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Bruiser = State->Bruiser.Get();
		if (!Hero || !Bruiser)
		{
			return;
		}
		const float Left = Hero->GetStatusEffects()->GetBuildup(EStatusEffect_AF::Shock);
		TestTrue(FString::Printf(TEXT("The grounding rod drains Shock (%.0f of 250 left)"), Left), Left < 100.0f);
		TestEqual(TEXT("...and the tier falls with it"), Hero->GetStatusEffects()->GetEffectTier(EStatusEffect_AF::Shock), 0);

		// Amber Bruiser: the charge line, then the rush.
		ResetHero(Hero);
		ResetHero(Bruiser);
		PutAt(Bruiser, 6000.0f, -6000.0f, -90.0f);
		PutAt(Hero, 6000.0f, -6900.0f, 90.0f);
		Bruiser->SetCombatTarget(Hero);
		State->BruiserStart = Bruiser->GetActorLocation();
		State->HeroHealth = Hero->GetHealth();
		TestTrue(TEXT("The Bruiser starts its charge"), Bruiser->TryStartAttack(0));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.6f));
	ADD_LATENT_AUTOMATION_COMMAND(FAmberStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Bruiser = State->Bruiser.Get();
		AEnemyCharacter_AF* Moth = State->Moth.Get();
		if (!Hero || !Bruiser || !Moth)
		{
			return;
		}
		const float Moved = State->BruiserStart.Y - Bruiser->GetActorLocation().Y;
		TestTrue(FString::Printf(TEXT("The Bruiser rushed forward (%.0f cm)"), Moved), Moved > 300.0f);
		TestTrue(FString::Printf(TEXT("The charge hit the hero (%.1f -> %.1f)"), State->HeroHealth, Hero->GetHealth()), Hero->GetHealth() < State->HeroHealth);

		// Signal Moth: the scan beam signals the hero.
		ResetHero(Hero);
		PutAt(Bruiser, 8000.0f, -9500.0f, 0.0f);
		ResetHero(Moth);
		PutAt(Moth, 3000.0f, -7500.0f, 0.0f);
		PutAt(Hero, 4500.0f, -7500.0f, 180.0f);
		Moth->SetCombatTarget(Hero);
		TestTrue(TEXT("The Moth starts its scan"), Moth->TryStartAttack(0));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FAmberStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Sniper = State->Sniper.Get();
		if (!Hero || !Sniper)
		{
			return;
		}
		TestTrue(TEXT("The scan beam signals the hero"), Hero->HasGameplayTag(GameplayTags_AF::StateSignaled));

		// Glass-Line Sniper on its perch: the thin line follows the hero, then locks.
		ResetHero(Hero);
		PutAt(Hero, 0.0f, 3000.0f, 90.0f);
		ResetHero(Sniper);
		Sniper->FaceLocation(Hero->GetActorLocation());
		Sniper->SetCombatTarget(Hero);
		State->HeroHealth = Hero->GetHealth();
		TestTrue(TEXT("The Sniper starts aiming"), Sniper->TryStartAttack(0));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.6f));
	ADD_LATENT_AUTOMATION_COMMAND(FAmberStep_AF([]()
	{
		if (AHeroCharacter_AF* Hero = GetHero())
		{
			PutAt(Hero, 2000.0f, 3000.0f, 90.0f);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.9f));
	ADD_LATENT_AUTOMATION_COMMAND(FAmberStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Sniper = State->Sniper.Get();
		if (!Hero || !Sniper)
		{
			return;
		}
		const float Expected = YawTo(Sniper->GetActorLocation(), FVector(2000.0f, 3000.0f, 0.0f));
		const float Actual = Sniper->GetActorRotation().Yaw;
		TestTrue(FString::Printf(TEXT("The line followed the hero (yaw %.1f, toward the hero %.1f)"), Actual, Expected),
			FMath::Abs(FRotator::NormalizeAxis(Actual - Expected)) < 6.0f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.45f));
	ADD_LATENT_AUTOMATION_COMMAND(FAmberStep_AF([]()
	{
		// The line is locked now: stepping out works.
		if (AHeroCharacter_AF* Hero = GetHero())
		{
			PutAt(Hero, -2000.0f, 3000.0f, 90.0f);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.9f));
	ADD_LATENT_AUTOMATION_COMMAND(FAmberStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Sniper = State->Sniper.Get();
		AEnemyCharacter_AF* Warden = State->Warden.Get();
		if (!Hero || !Sniper || !Warden)
		{
			return;
		}
		const float Locked = YawTo(Sniper->GetActorLocation(), FVector(2000.0f, 3000.0f, 0.0f));
		TestTrue(TEXT("After the lock the Sniper did not turn after the hero"),
			FMath::Abs(FRotator::NormalizeAxis(Sniper->GetActorRotation().Yaw - Locked)) < 6.0f);
		TestEqual(TEXT("Stepping out of the locked line avoids the shot"), Hero->GetHealth(), State->HeroHealth);

		// Terminal Warden: two terminals rise around the hero, linked by a cable.
		ResetHero(Hero);
		ResetHero(Warden);
		PutAt(Warden, 6000.0f, -5500.0f, -90.0f);
		PutAt(Hero, 6000.0f, -8000.0f, 90.0f);
		Warden->SetCombatTarget(Hero);
		TestTrue(TEXT("The Warden places its terminals"), Warden->TryStartAttack(1));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.4f));
	ADD_LATENT_AUTOMATION_COMMAND(FAmberStep_AF([this, State]()
	{
		const TArray<AEnemyCharacter_AF*> Terminals = FindAllByCode(TEXT("ELITEENEMY_1_TERMINAL"));
		TestEqual(TEXT("Two terminals rose"), Terminals.Num(), 2);
		if (Terminals.Num() == 2)
		{
			const bool bLinked = Terminals[0]->GetLinkPartner() == Terminals[1] || Terminals[1]->GetLinkPartner() == Terminals[0];
			TestTrue(TEXT("The terminals are linked"), bLinked);
			TestTrue(TEXT("Terminals are stationary"), Terminals[0]->IsStationary());

			// The hero stands in the middle of the line between them.
			if (AHeroCharacter_AF* Hero = GetHero())
			{
				const FVector Middle = (Terminals[0]->GetActorLocation() + Terminals[1]->GetActorLocation()) * 0.5f;
				PutAt(Hero, Middle.X, Middle.Y, 90.0f);
				ResetHero(Hero);
			}
		}
	}));
	// The terminals' own AI runs the current through the hero standing on the line.
	ADD_LATENT_AUTOMATION_COMMAND(FAmberWaitFor_AF([]()
	{
		const AHeroCharacter_AF* Hero = GetHero();
		return Hero && Hero->GetStatusEffects()->GetBuildup(EStatusEffect_AF::Shock) > 0.0f;
	}, 4.0f, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FAmberStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Warden = State->Warden.Get();
		if (!Hero || !Warden)
		{
			return;
		}
		TestTrue(TEXT("The current between the terminals shocks the hero"), Hero->GetStatusEffects()->GetBuildup(EStatusEffect_AF::Shock) > 0.0f);
		HeroHits(Warden, 10000.0f);
		TestFalse(TEXT("The Warden is dead"), Warden->IsAlive());
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FAmberStep_AF([this]()
	{
		TestEqual(TEXT("Its terminals shut down with it"), FindAllByCode(TEXT("ELITEENEMY_1_TERMINAL")).Num(), 0);
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
