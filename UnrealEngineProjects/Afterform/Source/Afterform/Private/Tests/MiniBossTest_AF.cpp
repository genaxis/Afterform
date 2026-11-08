// The mini-boss Warden of the Celestial Chain (GDD 15) in Play In Editor, phase by phase:
// 1 Chain Corridor - radial chain lines, the first one at the hero; 2 Hooks and Anchors - three anchors keep the Warden
// invulnerable, breaking them exposes it; 3 Tension - the middle of the arena burns (heroes only); defeat cleans up.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AbilitySystem/Attributes/HealthSet_AF.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "AbilitySystem/Effects/GameplayEffects_AF.h"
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
#include "World/StatusZone_AF.h"
#include "World/TelegraphActor_AF.h"

namespace MiniBossTestUtils_AF
{
	/** Values shared between the latent steps. */
	struct FBossTestState
	{
		TWeakObjectPtr<AEnemyCharacter_AF> Warden;
		float Value = 0.0f;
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
	static AHeroCharacter_AF* GetHero()
	{
		UWorld* World = GetPlayWorld();
		APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
		return PlayerController ? Cast<AHeroCharacter_AF>(PlayerController->GetPawn()) : nullptr;
	}

	/** Puts the hero on the floor Distance cm from the Warden (south of it) and makes it the Warden's target. */
	static void PlaceHero(AEnemyCharacter_AF* Warden, float Distance)
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero || !Warden)
		{
			return;
		}
		const FVector Feet = Warden->GetActorLocation() - FVector(0.0f, 0.0f, Warden->GetSimpleCollisionHalfHeight());
		const FVector Spot = Feet + FVector(0.0f, -Distance, Hero->GetSimpleCollisionHalfHeight() + 20.0f);
		Hero->SetActorLocationAndRotation(Spot, FRotator(0.0f, 90.0f, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
		Hero->GetCharacterMovement()->StopMovementImmediately();
		Warden->SetCombatTarget(Hero);
		Warden->FaceLocation(Hero->GetActorLocation());
	}

	/** A hit from the hero, like an ability deals it. */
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

	/** Sets the Warden's health to a share of its maximum (to jump to a phase threshold). */
	static void SetHealthFraction(AEnemyCharacter_AF* Warden, float Fraction)
	{
		Warden->GetAbilitySystemComponent()->SetNumericAttributeBase(UHealthSet_AF::GetHealthAttribute(), Warden->GetMaxHealth() * Fraction);
	}

	/** Living anchors in the world. */
	static TArray<AEnemyCharacter_AF*> FindAnchors()
	{
		TArray<AEnemyCharacter_AF*> Anchors;
		for (TActorIterator<AEnemyCharacter_AF> It(GetPlayWorld()); It; ++It)
		{
			if (It->IsAlive() && It->GetDisplayName().ToString() == TEXT("Chain Anchor"))
			{
				Anchors.Add(*It);
			}
		}
		return Anchors;
	}
}

using namespace MiniBossTestUtils_AF;

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FBossStep_AF, TFunction<void()>, Step);
bool FBossStep_AF::Update()
{
	Step();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMiniBossTest_AF, "Afterform.Map.MiniBossWarden",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMiniBossTest_AF::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_TestArena")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));

	TSharedPtr<FBossTestState> State = MakeShared<FBossTestState>();

	// The Warden stands in its arena: a mini-boss with three phases and its voxel model. The test drives it (no AI).
	ADD_LATENT_AUTOMATION_COMMAND(FBossStep_AF([this, State]()
	{
		for (TActorIterator<AEnemyCharacter_AF> It(GetPlayWorld()); It; ++It)
		{
			if (It->IsBoss() && It->GetRole() == EEnemyRole_AF::MiniBoss)
			{
				State->Warden = *It;
			}
		}
		AEnemyCharacter_AF* Warden = State->Warden.Get();
		if (!TestNotNull(TEXT("The arena has a mini-boss"), Warden))
		{
			return;
		}
		TestEqual(TEXT("It is the Warden of the Celestial Chain"), Warden->GetDisplayName().ToString(), FString(TEXT("Warden of the Celestial Chain")));
		TestEqual(TEXT("Three phases"), Warden->GetPhaseCount(), 3);
		TestEqual(TEXT("Starts in phase 1"), Warden->GetCurrentPhase(), 0);
		TestTrue(TEXT("The Warden shows its voxel model"), Warden->HasVoxelModel());
		if (AController* AIController = Warden->GetController())
		{
			AIController->UnPossess();
		}

		// Phase 1, Chain Corridor: four chain lines, the first one at the hero.
		PlaceHero(Warden, 1500.0f);
		State->Value = GetHero() ? GetHero()->GetHealth() : 0.0f;
		TestTrue(TEXT("Chain lines start"), Warden->TryStartAttack(0));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.2f));
	ADD_LATENT_AUTOMATION_COMMAND(FBossStep_AF([this, State]()
	{
		const AHeroCharacter_AF* Hero = GetHero();
		int32 Lines = 0;
		bool bOnHero = false;
		for (TActorIterator<ATelegraphActor_AF> It(GetPlayWorld()); It; ++It)
		{
			if (It->GetOwner() == State->Warden.Get())
			{
				++Lines;
				bOnHero |= Hero && It->IsInsideArea(Hero->GetActorLocation());
			}
		}
		TestEqual(TEXT("Four chain lines (corridors between them)"), Lines, 4);
		TestTrue(TEXT("The first line runs through the hero"), bOnHero);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.7f));
	ADD_LATENT_AUTOMATION_COMMAND(FBossStep_AF([this, State]()
	{
		const AHeroCharacter_AF* Hero = GetHero();
		TestTrue(TEXT("A hero who stayed on the line was hit"), Hero && Hero->GetHealth() < State->Value);

		// Phase 2 at 66% health.
		SetHealthFraction(State->Warden.Get(), 0.6f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.4f));
	ADD_LATENT_AUTOMATION_COMMAND(FBossStep_AF([this, State]()
	{
		AEnemyCharacter_AF* Warden = State->Warden.Get();
		if (!Warden)
		{
			return;
		}
		TestEqual(TEXT("Below 66%: phase 2, Hooks and Anchors"), Warden->GetCurrentPhase(), 1);
		TestEqual(TEXT("Three anchors stand"), Warden->GetAnchorsAlive(), 3);
		TestEqual(TEXT("Three anchors in the world"), FindAnchors().Num(), 3);
		TestTrue(TEXT("Anchors use their voxel model"), FindAnchors().Num() > 0 && FindAnchors()[0]->GetEnemyData()->StaticModel != nullptr);
		TestTrue(TEXT("Anchored Warden is invulnerable"), Warden->HasGameplayTag(GameplayTags_AF::StateInvulnerable));
		const float Before = Warden->GetHealth();
		HeroHits(Warden, 50.0f);
		TestEqual(TEXT("Hitting the anchored Warden does nothing"), Warden->GetHealth(), Before);

		for (AEnemyCharacter_AF* Anchor : FindAnchors())
		{
			HeroHits(Anchor, 1000.0f);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FBossStep_AF([this, State]()
	{
		AEnemyCharacter_AF* Warden = State->Warden.Get();
		if (!Warden)
		{
			return;
		}
		TestEqual(TEXT("All anchors broken"), Warden->GetAnchorsAlive(), 0);
		TestFalse(TEXT("The Warden is no longer invulnerable"), Warden->HasGameplayTag(GameplayTags_AF::StateInvulnerable));
		TestTrue(TEXT("Breaking the anchors exposes it (Open)"), Warden->HasGameplayTag(GameplayTags_AF::StateOpen));
		const float Before = Warden->GetHealth();
		HeroHits(Warden, 20.0f);
		TestTrue(TEXT("Now hits hurt it"), Warden->GetHealth() < Before);

		// Phase 3 at 33% health; the hero stands on the floor in the middle of the arena.
		SetHealthFraction(Warden, 0.3f);
		PlaceHero(Warden, 1000.0f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.2f));
	ADD_LATENT_AUTOMATION_COMMAND(FBossStep_AF([this, State]()
	{
		AEnemyCharacter_AF* Warden = State->Warden.Get();
		const AHeroCharacter_AF* Hero = GetHero();
		if (!Warden || !Hero)
		{
			return;
		}
		TestEqual(TEXT("Below 33%: phase 3, Tension"), Warden->GetCurrentPhase(), 2);
		int32 Zones = 0;
		for (TActorIterator<AStatusZone_AF> It(GetPlayWorld()); It; ++It)
		{
			if (FVector::Dist2D(It->GetActorLocation(), Warden->GetActorLocation()) < 100.0f)
			{
				++Zones;
				TestFalse(TEXT("The boss fire only hurts heroes"), It->bAffectsEnemies);
			}
		}
		TestEqual(TEXT("The middle of the arena is on fire"), Zones, 1);
		TestTrue(TEXT("A hero on the floor there starts burning"), Hero->GetStatusEffects()->GetBuildup(EStatusEffect_AF::Burning) > 0.0f);

		// Defeat: the fire and everything the Warden raised disappear.
		HeroHits(Warden, 100000.0f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FBossStep_AF([this, State]()
	{
		const AEnemyCharacter_AF* Warden = State->Warden.Get();
		TestTrue(TEXT("The Warden is defeated"), !Warden || !Warden->IsAlive());
		int32 Zones = 0;
		for (TActorIterator<AStatusZone_AF> It(GetPlayWorld()); It; ++It)
		{
			Zones += It->bAffectsEnemies ? 0 : 1;
		}
		TestEqual(TEXT("The boss fire is gone"), Zones, 0);
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
