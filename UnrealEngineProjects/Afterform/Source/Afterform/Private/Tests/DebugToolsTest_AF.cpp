// The development debug tools in Play In Editor: the F1 panel and its digit keys, freezing the fight, god mode, free
// abilities, hiding enemy telegraphs, slow motion, teleport to a boss, moving a boss to a phase, spawning and killing.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AbilitySystem/Attributes/HealthSet_AF.h"
#include "AbilitySystem/Effects/GameplayEffects_AF.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Characters/CharacterData_AF.h"
#include "Characters/EnemyCharacter_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Characters/StatusEffectsComponent_AF.h"
#include "Core/DebugSubsystem_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "World/TelegraphActor_AF.h"

namespace DebugTestUtils_AF
{
	/** Values shared between the latent steps. */
	struct FDebugTestState
	{
		TWeakObjectPtr<AEnemyCharacter_AF> Walker;
		float Distance = 0.0f;
		int32 Leapers = 0;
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

	static APlayerController* GetPlayerController()
	{
		UWorld* World = GetPlayWorld();
		return World ? World->GetFirstPlayerController() : nullptr;
	}

	static AHeroCharacter_AF* GetHero()
	{
		APlayerController* PlayerController = GetPlayerController();
		return PlayerController ? Cast<AHeroCharacter_AF>(PlayerController->GetPawn()) : nullptr;
	}

	static UDebugSubsystem_AF* GetDebug()
	{
		return UDebugSubsystem_AF::Get(GetPlayWorld());
	}

	/** A real key press through the player controller (like the keyboard). */
	static void PressKey(const FKey& Key)
	{
		if (APlayerController* PlayerController = GetPlayerController())
		{
			PlayerController->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Pressed, 1.0f));
			PlayerController->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Released, 0.0f));
		}
	}

	/** Living enemies with this code (not projections or decoys). */
	static TArray<AEnemyCharacter_AF*> FindAll(const TCHAR* Code)
	{
		TArray<AEnemyCharacter_AF*> Result;
		for (TActorIterator<AEnemyCharacter_AF> It(GetPlayWorld()); It; ++It)
		{
			if (It->IsAlive() && !It->IsDecoy() && !It->IsActorBeingDestroyed() && It->GetEnemyData() && It->GetEnemyData()->EnemyCode == Code)
			{
				Result.Add(*It);
			}
		}
		return Result;
	}

	/** Damages the hero by itself (like an enemy hit that cannot be blocked). */
	static void HurtHero(float Damage)
	{
		AHeroCharacter_AF* Hero = GetHero();
		UAbilitySystemComponent* AbilitySystem = Hero ? Hero->GetAbilitySystemComponent() : nullptr;
		if (!AbilitySystem)
		{
			return;
		}
		FGameplayEffectSpecHandle Spec = AbilitySystem->MakeOutgoingSpec(UDamageEffect_AF::StaticClass(), 1.0f, AbilitySystem->MakeEffectContext());
		Spec.Data->SetSetByCallerMagnitude(GameplayTags_AF::DataDamage, Damage);
		Spec.Data->SetSetByCallerMagnitude(GameplayTags_AF::DataPosture, 0.0f);
		Spec.Data->AddDynamicAssetTag(GameplayTags_AF::DamageTypeUnblockable);
		AbilitySystem->ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
	}
}

using namespace DebugTestUtils_AF;

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FDebugStep_AF, TFunction<void()>, Step);
bool FDebugStep_AF::Update()
{
	Step();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDebugToolsTest_AF, "Afterform.Map.DebugTools",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDebugToolsTest_AF::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_SiliconTerraces")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));

	TSharedPtr<FDebugTestState> State = MakeShared<FDebugTestState>();

	// F1 opens the panel; with it open, 1 freezes the fight. A walker in reach stands still.
	ADD_LATENT_AUTOMATION_COMMAND(FDebugStep_AF([this, State]()
	{
		UDebugSubsystem_AF* Debug = GetDebug();
		AHeroCharacter_AF* Hero = GetHero();
		if (!TestNotNull(TEXT("The debug subsystem lives in the play world"), Debug) || !TestNotNull(TEXT("A hero is playing"), Hero))
		{
			return;
		}
		PressKey(EKeys::F1);
		TestTrue(TEXT("F1 opens the debug panel"), Debug->IsPanelOpen());
		TestEqual(TEXT("The panel has ten lines (1..9, 0)"), Debug->GetPanelLines().Num(), 10);
		PressKey(EKeys::One);
		TestTrue(TEXT("Key 1 freezes the enemies"), Debug->GetEnemiesFrozen());

		const TArray<AEnemyCharacter_AF*> Walkers = FindAll(TEXT("COMMONENEMY_10"));
		if (TestTrue(TEXT("There is a Prismatic Walker"), Walkers.Num() > 0))
		{
			State->Walker = Walkers[0];
			const FVector Spot = Walkers[0]->GetActorLocation() + FVector(0.0f, 1500.0f, 0.0f);
			Hero->SetActorLocation(Spot, false, nullptr, ETeleportType::TeleportPhysics);
			State->Distance = FVector::Dist2D(Walkers[0]->GetActorLocation(), Hero->GetActorLocation());
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FDebugStep_AF([this, State]()
	{
		UDebugSubsystem_AF* Debug = GetDebug();
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Walker = State->Walker.Get();
		if (!Debug || !Hero || !Walker)
		{
			return;
		}
		const float Now = FVector::Dist2D(Walker->GetActorLocation(), Hero->GetActorLocation());
		TestTrue(FString::Printf(TEXT("Frozen: the walker did not come (%.0f -> %.0f cm)"), State->Distance, Now), FMath::Abs(Now - State->Distance) < 150.0f);
		TestFalse(TEXT("Frozen: it does not attack"), Walker->HasGameplayTag(GameplayTags_AF::StateAttacking));

		// F1 closes the panel; then the digits go to the game again (no switch changes).
		PressKey(EKeys::F1);
		TestFalse(TEXT("F1 closes the panel"), Debug->IsPanelOpen());
		PressKey(EKeys::Two);
		TestFalse(TEXT("With the panel closed, 2 does not turn god mode on"), Debug->GetGodMode());

		Debug->SetEnemiesFrozen(false);
		State->Distance = Now;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FDebugStep_AF([this, State]()
	{
		UDebugSubsystem_AF* Debug = GetDebug();
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Walker = State->Walker.Get();
		if (!Debug || !Hero || !Walker)
		{
			return;
		}
		const float Now = FVector::Dist2D(Walker->GetActorLocation(), Hero->GetActorLocation());
		TestTrue(FString::Printf(TEXT("Resumed: the walker comes at the hero (%.0f -> %.0f cm)"), State->Distance, Now), Now < State->Distance - 300.0f);
		Debug->SetEnemiesFrozen(true);

		// God mode: no damage, no effects.
		Debug->SetGodMode(true);
		const float Health = Hero->GetHealth();
		HurtHero(30.0f);
		Hero->GetStatusEffects()->AddBuildup(EStatusEffect_AF::Burning, 150.0f, nullptr);
		TestEqual(TEXT("God mode: no damage"), Hero->GetHealth(), Health);
		TestEqual(TEXT("God mode: no effects"), Hero->GetStatusEffects()->GetBuildup(EStatusEffect_AF::Burning), 0.0f);
		Debug->SetGodMode(false);
		HurtHero(30.0f);
		TestTrue(TEXT("God mode off: damage again"), Hero->GetHealth() < Health);

		// Free abilities: two dodges in a row (no cooldown), and the hero is refilled.
		Debug->SetAbilitiesFree(true);
		TestEqual(TEXT("Free abilities refill the hero"), Hero->GetHealth(), Hero->GetMaxHealth());
		UAbilitySystemComponent_AF* AbilitySystem = Hero->GetELAbilitySystem();
		TestTrue(TEXT("A dodge"), AbilitySystem->TryActivateAbilitiesByTag(FGameplayTagContainer(GameplayTags_AF::AbilityDodge)));
		TestEqual(TEXT("...leaves no cooldown"), AbilitySystem->GetCooldownRemaining(GameplayTags_AF::CooldownDodge), 0.0f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FDebugStep_AF([this, State]()
	{
		UDebugSubsystem_AF* Debug = GetDebug();
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Walker = State->Walker.Get();
		if (!Debug || !Hero || !Walker)
		{
			return;
		}
		TestTrue(TEXT("...so the next dodge starts at once"), Hero->GetELAbilitySystem()->TryActivateAbilitiesByTag(FGameplayTagContainer(GameplayTags_AF::AbilityDodge)));
		Debug->SetAbilitiesFree(false);

		// Hidden telegraphs: an attack still shows its telegraph actor, but it is not drawn.
		Debug->SetEnemiesFrozen(false);
		Debug->SetEnemyTelegraphsShown(false);
		Walker->SetCombatTarget(Hero);
		// It may have swung while the fight ran: its cooldown is cleared so the check does not depend on that.
		Walker->GetAbilitySystemComponent()->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(GameplayTags_AF::CooldownEnemyAttack));
		TestTrue(TEXT("The walker starts an attack"), Walker->TryStartAttack(0));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.2f));
	ADD_LATENT_AUTOMATION_COMMAND(FDebugStep_AF([this, State]()
	{
		UDebugSubsystem_AF* Debug = GetDebug();
		if (!Debug)
		{
			return;
		}
		int32 Telegraphs = 0;
		int32 Hidden = 0;
		for (TActorIterator<ATelegraphActor_AF> It(GetPlayWorld()); It; ++It)
		{
			++Telegraphs;
			Hidden += It->IsHidden() ? 1 : 0;
		}
		TestTrue(TEXT("The attack has a telegraph"), Telegraphs > 0);
		TestEqual(TEXT("Hidden telegraphs are not drawn"), Hidden, Telegraphs);
		Debug->SetEnemyTelegraphsShown(true);
		Debug->SetEnemiesFrozen(true);

		// Slow motion.
		Debug->CycleTimeScale();
		TestTrue(TEXT("Game speed x0.5"), FMath::IsNearlyEqual(GetPlayWorld()->GetWorldSettings()->TimeDilation, 0.5f));
		Debug->CycleTimeScale();
		TestTrue(TEXT("Game speed x0.25"), FMath::IsNearlyEqual(GetPlayWorld()->GetWorldSettings()->TimeDilation, 0.25f));
		Debug->CycleTimeScale();
		TestTrue(TEXT("Game speed back to x1"), FMath::IsNearlyEqual(GetPlayWorld()->GetWorldSettings()->TimeDilation, 1.0f));

		// Teleport to the first boss (by name: the Architect of False Steps) and move it to phase 2.
		Debug->TeleportToNextBoss();
		AHeroCharacter_AF* Hero = GetHero();
		const TArray<AEnemyCharacter_AF*> Architects = FindAll(TEXT("MINIBOSSENEMY_3"));
		if (Hero && Architects.Num() == 1)
		{
			const float Distance = FVector::Dist2D(Hero->GetActorLocation(), Architects[0]->GetActorLocation());
			TestTrue(FString::Printf(TEXT("Teleported in front of the Architect (%.0f cm)"), Distance), Distance < 3500.0f);
		}
		Debug->SetBossPhase(2);
		State->Leapers = FindAll(TEXT("COMMONENEMY_13")).Num();
		Debug->SpawnEnemies(TEXT("SiliconLeaper"), 2);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FDebugStep_AF([this, State]()
	{
		UDebugSubsystem_AF* Debug = GetDebug();
		if (!Debug)
		{
			return;
		}
		const TArray<AEnemyCharacter_AF*> Architects = FindAll(TEXT("MINIBOSSENEMY_3"));
		if (Architects.Num() == 1)
		{
			TestEqual(TEXT("BossPhase 2 moved the nearest boss to its phase 2"), Architects[0]->GetCurrentPhase(), 1);
		}
		TestEqual(TEXT("Spawn added two Silicon Leapers"), FindAll(TEXT("COMMONENEMY_13")).Num(), State->Leapers + 2);
		Debug->KillAllEnemies();
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FDebugStep_AF([this]()
	{
		int32 Living = 0;
		for (TActorIterator<AEnemyCharacter_AF> It(GetPlayWorld()); It; ++It)
		{
			Living += It->IsAlive() && !It->IsActorBeingDestroyed() ? 1 : 0;
		}
		TestEqual(TEXT("Kill all leaves no living enemy (bosses and seals included)"), Living, 0);
		if (UDebugSubsystem_AF* Debug = GetDebug())
		{
			Debug->SetEnemiesFrozen(false);
		}
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
