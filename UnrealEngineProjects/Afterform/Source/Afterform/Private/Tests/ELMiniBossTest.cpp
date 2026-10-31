// The mini-boss Warden of the Celestial Chain (GDD 15) in Play In Editor, phase by phase:
// 1 Chain Corridor - radial chain lines, the first one at the hero; 2 Hooks and Anchors - three anchors keep the Warden
// invulnerable, breaking them exposes it; 3 Tension - the middle of the arena burns (heroes only); defeat cleans up.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AbilitySystem/Attributes/ELHealthSet.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "AbilitySystem/Effects/ELGameplayEffects.h"
#include "Characters/ELCharacterData.h"
#include "Characters/ELEnemyCharacter.h"
#include "Characters/ELHeroCharacter.h"
#include "Characters/ELStatusEffectsComponent.h"
#include "Core/ELGameplayTags.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "World/ELStatusZone.h"
#include "World/ELTelegraphActor.h"

namespace ELMiniBossTestUtils
{
	/** Values shared between the latent steps. */
	struct FBossTestState
	{
		TWeakObjectPtr<AELEnemyCharacter> Warden;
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
	static AELHeroCharacter* GetHero()
	{
		UWorld* World = GetPlayWorld();
		APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
		return PlayerController ? Cast<AELHeroCharacter>(PlayerController->GetPawn()) : nullptr;
	}

	/** Puts the hero on the floor Distance cm from the Warden (south of it) and makes it the Warden's target. */
	static void PlaceHero(AELEnemyCharacter* Warden, float Distance)
	{
		AELHeroCharacter* Hero = GetHero();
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

	/** Sets the Warden's health to a share of its maximum (to jump to a phase threshold). */
	static void SetHealthFraction(AELEnemyCharacter* Warden, float Fraction)
	{
		Warden->GetAbilitySystemComponent()->SetNumericAttributeBase(UELHealthSet::GetHealthAttribute(), Warden->GetMaxHealth() * Fraction);
	}

	/** Living anchors in the world. */
	static TArray<AELEnemyCharacter*> FindAnchors()
	{
		TArray<AELEnemyCharacter*> Anchors;
		for (TActorIterator<AELEnemyCharacter> It(GetPlayWorld()); It; ++It)
		{
			if (It->IsAlive() && It->GetDisplayName().ToString() == TEXT("Chain Anchor"))
			{
				Anchors.Add(*It);
			}
		}
		return Anchors;
	}
}

using namespace ELMiniBossTestUtils;

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FELBossStep, TFunction<void()>, Step);
bool FELBossStep::Update()
{
	Step();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FELMiniBossTest, "Afterform.Map.MiniBossWarden",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FELMiniBossTest::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_ELTestArena")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));

	TSharedPtr<FBossTestState> State = MakeShared<FBossTestState>();

	// The Warden stands in its arena: a mini-boss with three phases and its voxel model. The test drives it (no AI).
	ADD_LATENT_AUTOMATION_COMMAND(FELBossStep([this, State]()
	{
		for (TActorIterator<AELEnemyCharacter> It(GetPlayWorld()); It; ++It)
		{
			if (It->IsBoss() && It->GetRole() == EELEnemyRole::MiniBoss)
			{
				State->Warden = *It;
			}
		}
		AELEnemyCharacter* Warden = State->Warden.Get();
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
	ADD_LATENT_AUTOMATION_COMMAND(FELBossStep([this, State]()
	{
		const AELHeroCharacter* Hero = GetHero();
		int32 Lines = 0;
		bool bOnHero = false;
		for (TActorIterator<AELTelegraphActor> It(GetPlayWorld()); It; ++It)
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
	ADD_LATENT_AUTOMATION_COMMAND(FELBossStep([this, State]()
	{
		const AELHeroCharacter* Hero = GetHero();
		TestTrue(TEXT("A hero who stayed on the line was hit"), Hero && Hero->GetHealth() < State->Value);

		// Phase 2 at 66% health.
		SetHealthFraction(State->Warden.Get(), 0.6f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.4f));
	ADD_LATENT_AUTOMATION_COMMAND(FELBossStep([this, State]()
	{
		AELEnemyCharacter* Warden = State->Warden.Get();
		if (!Warden)
		{
			return;
		}
		TestEqual(TEXT("Below 66%: phase 2, Hooks and Anchors"), Warden->GetCurrentPhase(), 1);
		TestEqual(TEXT("Three anchors stand"), Warden->GetAnchorsAlive(), 3);
		TestEqual(TEXT("Three anchors in the world"), FindAnchors().Num(), 3);
		TestTrue(TEXT("Anchors use their voxel model"), FindAnchors().Num() > 0 && FindAnchors()[0]->GetEnemyData()->StaticModel != nullptr);
		TestTrue(TEXT("Anchored Warden is invulnerable"), Warden->HasGameplayTag(ELGameplayTags::StateInvulnerable));
		const float Before = Warden->GetHealth();
		HeroHits(Warden, 50.0f);
		TestEqual(TEXT("Hitting the anchored Warden does nothing"), Warden->GetHealth(), Before);

		for (AELEnemyCharacter* Anchor : FindAnchors())
		{
			HeroHits(Anchor, 1000.0f);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FELBossStep([this, State]()
	{
		AELEnemyCharacter* Warden = State->Warden.Get();
		if (!Warden)
		{
			return;
		}
		TestEqual(TEXT("All anchors broken"), Warden->GetAnchorsAlive(), 0);
		TestFalse(TEXT("The Warden is no longer invulnerable"), Warden->HasGameplayTag(ELGameplayTags::StateInvulnerable));
		TestTrue(TEXT("Breaking the anchors exposes it (Open)"), Warden->HasGameplayTag(ELGameplayTags::StateOpen));
		const float Before = Warden->GetHealth();
		HeroHits(Warden, 20.0f);
		TestTrue(TEXT("Now hits hurt it"), Warden->GetHealth() < Before);

		// Phase 3 at 33% health; the hero stands on the floor in the middle of the arena.
		SetHealthFraction(Warden, 0.3f);
		PlaceHero(Warden, 1000.0f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.2f));
	ADD_LATENT_AUTOMATION_COMMAND(FELBossStep([this, State]()
	{
		AELEnemyCharacter* Warden = State->Warden.Get();
		const AELHeroCharacter* Hero = GetHero();
		if (!Warden || !Hero)
		{
			return;
		}
		TestEqual(TEXT("Below 33%: phase 3, Tension"), Warden->GetCurrentPhase(), 2);
		int32 Zones = 0;
		for (TActorIterator<AELStatusZone> It(GetPlayWorld()); It; ++It)
		{
			if (FVector::Dist2D(It->GetActorLocation(), Warden->GetActorLocation()) < 100.0f)
			{
				++Zones;
				TestFalse(TEXT("The boss fire only hurts heroes"), It->bAffectsEnemies);
			}
		}
		TestEqual(TEXT("The middle of the arena is on fire"), Zones, 1);
		TestTrue(TEXT("A hero on the floor there starts burning"), Hero->GetStatusEffects()->GetBuildup(EELStatusEffect::Burning) > 0.0f);

		// Defeat: the fire and everything the Warden raised disappear.
		HeroHits(Warden, 100000.0f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FELBossStep([this, State]()
	{
		const AELEnemyCharacter* Warden = State->Warden.Get();
		TestTrue(TEXT("The Warden is defeated"), !Warden || !Warden->IsAlive());
		int32 Zones = 0;
		for (TActorIterator<AELStatusZone> It(GetPlayWorld()); It; ++It)
		{
			Zones += It->bAffectsEnemies ? 0 : 1;
		}
		TestEqual(TEXT("The boss fire is gone"), Zones, 0);
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
