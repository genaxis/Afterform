// The dimension boss Talos Varlo (GDD 15) in Play In Editor, phase by phase:
// 1 Forge Hammer - the forge slam hurts and leaves fire on the ground; 2 Chain Grip - the chain grab pulls the hero
// toward Talos; 3 Overheated Armor - armor and a closed weak point until the furnaces overheat, then exposed.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AbilitySystem/Attributes/HealthSet_AF.h"
#include "AbilitySystem/Effects/GameplayEffects_AF.h"
#include "Characters/EnemyCharacter_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Characters/VoxelAnimator_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "World/StatusZone_AF.h"

namespace BossTalosTestUtils_AF
{
	/** Values shared between the latent steps. */
	struct FTalosTestState
	{
		TWeakObjectPtr<AEnemyCharacter_AF> Talos;
		float Value = 0.0f;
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

	/** Puts the hero on the floor Distance cm in front of Talos (Talos faces it) and makes it the target. */
	static void PlaceHero(AEnemyCharacter_AF* Talos, float Distance)
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero || !Talos)
		{
			return;
		}
		const FVector Feet = Talos->GetActorLocation() - FVector(0.0f, 0.0f, Talos->GetSimpleCollisionHalfHeight());
		Hero->SetActorLocationAndRotation(Feet + FVector(Distance, 0.0f, Hero->GetSimpleCollisionHalfHeight() + 20.0f), FRotator(0.0f, 180.0f, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
		Hero->GetCharacterMovement()->StopMovementImmediately();
		Talos->SetActorRotation(FRotator(0.0f, 0.0f, 0.0f));
		Talos->SetCombatTarget(Hero);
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

	static void SetHealthFraction(AEnemyCharacter_AF* Talos, float Fraction)
	{
		Talos->GetAbilitySystemComponent()->SetNumericAttributeBase(UHealthSet_AF::GetHealthAttribute(), Talos->GetMaxHealth() * Fraction);
	}

	/** Keeps the hero alive and clean between steps (the test is about Talos, not about surviving him). */
	static void HealHero()
	{
		if (AHeroCharacter_AF* Hero = GetHero())
		{
			Hero->GetAbilitySystemComponent()->SetNumericAttributeBase(UHealthSet_AF::GetHealthAttribute(), Hero->GetMaxHealth());
		}
	}
}

using namespace BossTalosTestUtils_AF;

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FTalosStep_AF, TFunction<void()>, Step);
bool FTalosStep_AF::Update()
{
	Step();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBossTalosTest_AF, "Afterform.Map.BossTalos",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBossTalosTest_AF::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_TestArena")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));

	TSharedPtr<FTalosTestState> State = MakeShared<FTalosTestState>();

	// Talos stands in his arena: a boss with three phases, its model and the forge hammer. The test drives him.
	ADD_LATENT_AUTOMATION_COMMAND(FTalosStep_AF([this, State]()
	{
		for (TActorIterator<AEnemyCharacter_AF> It(GetPlayWorld()); It; ++It)
		{
			if (It->GetRole() == EEnemyRole_AF::Boss)
			{
				State->Talos = *It;
			}
		}
		AEnemyCharacter_AF* Talos = State->Talos.Get();
		if (!TestNotNull(TEXT("The arena has a dimension boss"), Talos))
		{
			return;
		}
		TestEqual(TEXT("It is Talos Varlo"), Talos->GetDisplayName().ToString(), FString(TEXT("Talos Varlo")));
		TestEqual(TEXT("Three phases"), Talos->GetPhaseCount(), 3);
		TestTrue(TEXT("Talos shows his voxel model"), Talos->HasVoxelModel());
		TestEqual(TEXT("Talos carries the forge hammer"), Talos->GetVoxelAnimator()->GetWeaponComponents().Num(), 1);
		TestFalse(TEXT("Talos walks (not stationary)"), Talos->IsStationary());
		if (AController* AIController = Talos->GetController())
		{
			AIController->UnPossess();
		}

		// Phase 1, Forge Hammer: the forge slam (attack 2) in front of Talos.
		PlaceHero(Talos, 1000.0f);
		State->Value = GetHero() ? GetHero()->GetHealth() : 0.0f;
		TestTrue(TEXT("Forge slam starts"), Talos->TryStartAttack(1));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FTalosStep_AF([this, State]()
	{
		const AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Talos = State->Talos.Get();
		if (!Hero || !Talos)
		{
			return;
		}
		TestTrue(FString::Printf(TEXT("The forge slam hurt the hero (%.0f -> %.0f)"), State->Value, Hero->GetHealth()), Hero->GetHealth() < State->Value);
		int32 Fires = 0;
		for (TActorIterator<AStatusZone_AF> It(GetPlayWorld()); It; ++It)
		{
			if (!It->bAffectsEnemies && FVector::Dist2D(It->GetActorLocation(), Talos->GetActorLocation()) < 2000.0f)
			{
				++Fires;
				TestTrue(TEXT("The fire burns out by itself"), It->GetLifeSpan() > 0.0f);
			}
		}
		TestEqual(TEXT("The slam left fire on the ground"), Fires, 1);

		// Phase 2 at 65%.
		HealHero();
		SetHealthFraction(Talos, 0.6f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.8f));
	ADD_LATENT_AUTOMATION_COMMAND(FTalosStep_AF([this, State]()
	{
		AEnemyCharacter_AF* Talos = State->Talos.Get();
		if (!Talos)
		{
			return;
		}
		TestEqual(TEXT("Below 65%: phase 2, Chain Grip"), Talos->GetCurrentPhase(), 1);

		// The chain grab reaches far and pulls the hero in.
		PlaceHero(Talos, 2700.0f);
		State->Value = 2700.0f;
		TestTrue(TEXT("Chain grab starts"), Talos->TryStartAttack(0));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FTalosStep_AF([this, State]()
	{
		const AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Talos = State->Talos.Get();
		if (!Hero || !Talos)
		{
			return;
		}
		const float Distance = FVector::Dist2D(Hero->GetActorLocation(), Talos->GetActorLocation());
		TestTrue(FString::Printf(TEXT("The chain pulled the hero toward Talos (2700 -> %.0f cm)"), Distance), Distance < State->Value - 800.0f);

		// Phase 3 at 35%.
		HealHero();
		SetHealthFraction(Talos, 0.3f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FTalosStep_AF([this, State]()
	{
		AEnemyCharacter_AF* Talos = State->Talos.Get();
		if (!Talos)
		{
			return;
		}
		TestEqual(TEXT("Below 35%: phase 3, Overheated Armor"), Talos->GetCurrentPhase(), 2);
		TestTrue(TEXT("Armored phase"), Talos->HasOverheatingArmor());
		TestTrue(TEXT("The furnace weak point is closed"), Talos->IsWeakPointClosed());
		const FVector Front = Talos->GetWeakPointLocation() + Talos->GetActorForwardVector() * 2000.0f;
		TestFalse(TEXT("A shot at the closed furnace is no weak point hit"), Talos->IsWeakPointHit(Front, -Talos->GetActorForwardVector(), 30.0f));
		float Before = Talos->GetHealth();
		HeroHits(Talos, 100.0f);
		TestTrue(FString::Printf(TEXT("The armor stops most of a hit (took %.0f of 100)"), Before - Talos->GetHealth()), Before - Talos->GetHealth() <= 36.0f);

		// Three strikes heat the furnaces to 100: they overheat.
		Talos->AddHeat(100.0f);
		TestTrue(TEXT("Overheated"), Talos->IsOverheated());
		TestFalse(TEXT("The weak point is open"), Talos->IsWeakPointClosed());
		TestTrue(TEXT("Now a shot at the furnace hits the weak point"), Talos->IsWeakPointHit(Front, -Talos->GetActorForwardVector(), 30.0f));
		TestTrue(TEXT("Overheated: the weak point is shown to everyone (Marked)"), Talos->IsMarked());
		Before = Talos->GetHealth();
		HeroHits(Talos, 100.0f);
		TestTrue(FString::Printf(TEXT("Without armor and Open a hit lands in full (took %.0f of 100)"), Before - Talos->GetHealth()), Before - Talos->GetHealth() >= 99.0f);
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
