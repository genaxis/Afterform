// The rest of the Forge of Heavenly Chains roster (GDD 15) in Play In Editor:
// the Anchor Acolyte chains an ally (Fortified: less damage) until it dies; the Celestial Hook-Executioner hooks a hero
// standing near the edge and drags it over; the fall costs 15% health and returns the hero to the last ground.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AbilitySystem/Abilities/AbilityEnemyAttack_AF.h"
#include "AbilitySystem/Attributes/HealthSet_AF.h"
#include "AbilitySystem/Effects/GameplayEffects_AF.h"
#include "Characters/CharacterData_AF.h"
#include "Characters/EnemyCharacter_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Characters/StatusEffectsComponent_AF.h"
#include "Characters/VoxelAnimator_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"

namespace ForgeRosterTestUtils_AF
{
	/** Values shared between the latent steps. */
	struct FRosterTestState
	{
		TWeakObjectPtr<AEnemyCharacter_AF> Acolyte;
		TWeakObjectPtr<AEnemyCharacter_AF> Ally;
		TWeakObjectPtr<AEnemyCharacter_AF> Executioner;
		float FortifiedLoss = 0.0f;
		float StartHealth = 0.0f;
	};

	/** West edge of the arena ground (cm): the floor is 240 m wide around the origin. */
	static constexpr float WestEdgeX = -12000.0f;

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

	/** Puts a character on the ground at (X, Y) of the arena. */
	static void PutOnGround(ACharacterBase_AF* Character, float X, float Y, float Yaw)
	{
		Character->SetActorLocationAndRotation(FVector(X, Y, Character->GetSimpleCollisionHalfHeight() + 20.0f), FRotator(0.0f, Yaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
		Character->GetCharacterMovement()->StopMovementImmediately();
	}
}

using namespace ForgeRosterTestUtils_AF;

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FRosterStep_AF, TFunction<void()>, Step);
bool FRosterStep_AF::Update()
{
	Step();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FForgeRosterTest_AF, "Afterform.Map.ForgeRoster",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FForgeRosterTest_AF::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_TestArena")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));

	TSharedPtr<FRosterTestState> State = MakeShared<FRosterTestState>();

	// The Acolyte stands next to the Forge Overseer: a chain binds them and the Overseer is Fortified.
	ADD_LATENT_AUTOMATION_COMMAND(FRosterStep_AF([this, State]()
	{
		AEnemyCharacter_AF* Acolyte = FindByCode(TEXT("COMMONENEMY_8"));
		AEnemyCharacter_AF* Ally = FindByCode(TEXT("ENEMY_005"));
		AEnemyCharacter_AF* Executioner = FindByCode(TEXT("ELITEENEMY_4"));
		if (!TestNotNull(TEXT("The arena has an Anchor Acolyte"), Acolyte) || !TestNotNull(TEXT("The arena has a Forge Overseer"), Ally)
			|| !TestNotNull(TEXT("The arena has a Hook-Executioner"), Executioner))
		{
			return;
		}
		State->Acolyte = Acolyte;
		State->Ally = Ally;
		State->Executioner = Executioner;
		TestTrue(TEXT("The Acolyte shows its voxel model"), Acolyte->HasVoxelModel());
		TestTrue(TEXT("The Acolyte has a support aura"), Acolyte->GetSupportAuraRadius() > 0.0f);
		TestTrue(TEXT("The Hook-Executioner shows its voxel model"), Executioner->HasVoxelModel());
		TestTrue(TEXT("The Hook-Executioner is an elite"), Executioner->IsElite());
		TestEqual(TEXT("It carries the harpoon hook"), Executioner->GetVoxelAnimator()->GetWeaponComponents().Num(), 1);
		TestEqual(TEXT("Two attacks: harpoon and sweep"), Executioner->GetAttackCount(), 2);
		StopAI(Acolyte);
		StopAI(Ally);
		StopAI(Executioner);
		// Far from the heroes, side by side.
		PutOnGround(Ally, 7000.0f, -6000.0f, 0.0f);
		PutOnGround(Acolyte, 7000.0f, -6700.0f, 0.0f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.4f));
	ADD_LATENT_AUTOMATION_COMMAND(FRosterStep_AF([this, State]()
	{
		AEnemyCharacter_AF* Acolyte = State->Acolyte.Get();
		AEnemyCharacter_AF* Ally = State->Ally.Get();
		if (!Acolyte || !Ally)
		{
			return;
		}
		TArray<AEnemyCharacter_AF*> Targets;
		Acolyte->GetSupportTargets(Targets);
		TestTrue(TEXT("The Overseer is chained to the Acolyte"), Targets.Contains(Ally));
		TestTrue(TEXT("The Overseer is Fortified"), Ally->HasGameplayTag(GameplayTags_AF::StateFortified));
		TestFalse(TEXT("The Acolyte does not fortify itself"), Acolyte->HasGameplayTag(GameplayTags_AF::StateFortified));
		const float Before = Ally->GetHealth();
		HeroHits(Ally, 50.0f);
		State->FortifiedLoss = Before - Ally->GetHealth();

		// Break the Acolyte: the chain is gone.
		HeroHits(Acolyte, 1000.0f);
		TestFalse(TEXT("The Acolyte is dead"), Acolyte->IsAlive());
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FRosterStep_AF([this, State]()
	{
		AEnemyCharacter_AF* Ally = State->Ally.Get();
		if (!Ally)
		{
			return;
		}
		TestFalse(TEXT("Without the Acolyte the Overseer is no longer Fortified"), Ally->HasGameplayTag(GameplayTags_AF::StateFortified));
		const float Before = Ally->GetHealth();
		HeroHits(Ally, 50.0f);
		const float PlainLoss = Before - Ally->GetHealth();
		TestTrue(FString::Printf(TEXT("Fortified it took 30%% less (%.1f vs %.1f)"), State->FortifiedLoss, PlainLoss),
			PlainLoss > 0.0f && FMath::IsNearlyEqual(State->FortifiedLoss / PlainLoss, 0.7f, 0.02f));
	}));

	// Edge finding: next to the west edge the edge is found toward the west; in the middle of the arena there is none.
	ADD_LATENT_AUTOMATION_COMMAND(FRosterStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Executioner = State->Executioner.Get();
		if (!Hero || !Executioner)
		{
			return;
		}
		PutOnGround(Hero, WestEdgeX + 1000.0f, 1200.0f, 0.0f);
		FVector Direction;
		float Distance = 0.0f;
		TestTrue(TEXT("Near the west edge an edge is found"), UAbilityEnemyAttack_AF::FindNearestEdge(Hero, 4000.0f, Direction, Distance));
		TestTrue(FString::Printf(TEXT("It is to the west, about 10 m away (%.0f cm, dir %s)"), Distance, *Direction.ToCompactString()),
			Direction.X < -0.9f && Distance >= 900.0f && Distance <= 1200.0f);

		// The Executioner stands further east, facing the hero; the hero is between it and the edge.
		PutOnGround(Executioner, WestEdgeX + 3200.0f, 1200.0f, 180.0f);
		Executioner->SetCombatTarget(Hero);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FRosterStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Executioner = State->Executioner.Get();
		if (!Hero || !Executioner)
		{
			return;
		}
		Hero->GetAbilitySystemComponent()->SetNumericAttributeBase(UHealthSet_AF::GetHealthAttribute(), Hero->GetMaxHealth());
		State->StartHealth = Hero->GetHealth();
		TestTrue(TEXT("The harpoon starts"), Executioner->TryStartAttack(0));
	}));
	// Windup 1.5 s, the drag over the edge, the fall into the abyss and the return.
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(4.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FRosterStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		const float Lost = State->StartHealth - Hero->GetHealth();
		TestTrue(FString::Printf(TEXT("The hook and the fall cost health (lost %.1f of %.0f)"), Lost, Hero->GetMaxHealth()),
			Lost >= Hero->GetMaxHealth() * 0.15f);
		TestTrue(TEXT("The hero is alive"), Hero->IsAlive());
		TestTrue(FString::Printf(TEXT("The hero is back on the ground (%s)"), *Hero->GetActorLocation().ToCompactString()),
			Hero->GetActorLocation().X > WestEdgeX && Hero->GetActorLocation().Z > 0.0f && Hero->GetActorLocation().Z < 1500.0f);
		TestTrue(TEXT("The hook cuts: Bleeding buildup"), Hero->GetStatusEffects()->GetBuildup(EStatusEffect_AF::Bleeding) > 0.0f);
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
