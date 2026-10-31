// Okin's and Frida's kits in Play In Editor (prototype kits, GDD 18.27 / 18.7):
// Okin - Stand First on the first blow, the grip pulls, stuns and marks, hits on the mark earn Authority (an ally's more) and
// hurt posture 20% more, the dash marks, the raised arm covers and stops Distortion but forbids attacks, Rift Palm spends all
// Authority and stuns at 100, Rift Command gathers damage on the mark and strikes on the second press.
// Frida - Ashen Toll lowers the strongest effect and gives Grace, a tier III effect drops two for a charge, Prayer Veil gives a
// shield that takes a hit and keeps the last effect out, Living Filter holds effects without their damage and bursts into a wave,
// the Ashen Mark gives strikers a shield, the dodge leaves a trail, the Sanctuary covers heroes and exposes enemies.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AbilitySystem/Attributes/ELHealthSet.h"
#include "AbilitySystem/Attributes/ELResourceSet.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "Characters/ELCharacterData.h"
#include "Characters/ELEnemyCharacter.h"
#include "Characters/ELHeroCharacter.h"
#include "Characters/ELStatusEffectsComponent.h"
#include "Core/ELGameMode.h"
#include "Core/ELGameplayTags.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Heroes/Frida/ELFridaCharacter.h"
#include "Heroes/Okin/ELOkinCharacter.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "World/ELFridaGear.h"
#include "World/ELLancerLine.h"

namespace ELOkinFridaTestUtils
{
	/** Values shared between the latent steps. */
	struct FOkinFridaState
	{
		TArray<TWeakObjectPtr<AELEnemyCharacter>> Workers;
		float HealthBefore = 0.0f;
		float PostureBefore = 0.0f;
		float ResourceBefore = 0.0f;
		FVector PlaceBefore = FVector::ZeroVector;
	};

	/** Free ground south of the start (nothing stands within 22 m) where every check happens. */
	static const FVector Spot(0.0f, -5000.0f, 0.0f);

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

	static AELHeroCharacter* GetHero()
	{
		UWorld* World = GetPlayWorld();
		APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
		return PlayerController ? Cast<AELHeroCharacter>(PlayerController->GetPawn()) : nullptr;
	}

	/** Switches the player to the hero of a blueprint (as a pedestal does). */
	static void SwitchTo(const TCHAR* BlueprintPath)
	{
		UWorld* World = GetPlayWorld();
		AELGameMode* GameMode = World ? World->GetAuthGameMode<AELGameMode>() : nullptr;
		UClass* HeroClass = LoadClass<AELHeroCharacter>(nullptr, BlueprintPath);
		if (GameMode && HeroClass && GetHero())
		{
			GameMode->SwitchHero(GetHero(), HeroClass, true);
		}
	}

	/** Puts a character on the ground at the spot + (X, Y), facing Yaw. */
	static void PutAt(AELCharacterBase* Character, float X, float Y, float Yaw)
	{
		if (Character)
		{
			Character->SetActorLocationAndRotation(Spot + FVector(X, Y, Character->GetSimpleCollisionHalfHeight() + 20.0f), FRotator(0.0f, Yaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
			Character->GetCharacterMovement()->StopMovementImmediately();
		}
	}

	/** The hero at the spot looking along +X (the camera too: abilities face the camera). */
	static void PlaceHero(AELHeroCharacter* Hero)
	{
		PutAt(Hero, 0.0f, 0.0f, 0.0f);
		Hero->GetController()->SetControlRotation(FRotator(-5.0f, 0.0f, 0.0f));
	}

	/** Turns the camera so the crosshair rests on Target. */
	static void AimAt(AELHeroCharacter* Hero, const AActor* Target)
	{
		APlayerController* PlayerController = Cast<APlayerController>(Hero->GetController());
		if (PlayerController && Target)
		{
			FVector ViewLocation;
			FRotator ViewRotation;
			PlayerController->GetPlayerViewPoint(ViewLocation, ViewRotation);
			PlayerController->SetControlRotation((Target->GetActorLocation() - ViewLocation).Rotation());
		}
	}

	/** Presses and releases an ability key of the hero. */
	static void Press(AELHeroCharacter* Hero, const FGameplayTag& InputTag)
	{
		Hero->GetELAbilitySystem()->AbilityInputTagPressed(InputTag);
		Hero->GetELAbilitySystem()->AbilityInputTagReleased(InputTag);
	}

	static void SetAttribute(AELCharacterBase* Character, const FGameplayAttribute& Attribute, float Value)
	{
		Character->GetAbilitySystemComponent()->SetNumericAttributeBase(Attribute, Value);
	}

	/** Full health and posture. */
	static void Refresh(AELCharacterBase* Character)
	{
		if (Character)
		{
			SetAttribute(Character, UELHealthSet::GetHealthAttribute(), Character->GetMaxHealth());
			SetAttribute(Character, UELHealthSet::GetPostureAttribute(), Character->GetMaxPosture());
		}
	}

	/** The cooldowns of the hero are gone (each check starts ready). */
	static void ClearCooldowns(AELHeroCharacter* Hero)
	{
		Hero->GetAbilitySystemComponent()->RemoveActiveEffects(FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(ELGameplayTags::Cooldown)));
	}

	/** A full ultimate charge. */
	static void FillUltimate(AELHeroCharacter* Hero)
	{
		SetAttribute(Hero, UELResourceSet::GetUltimateChargeAttribute(), Hero->GetMaxUltimateCharge());
	}

	/** How many actors of a class are in the world. */
	template <typename TActor>
	static int32 CountActors()
	{
		int32 Count = 0;
		for (TActorIterator<TActor> It(GetPlayWorld()); It; ++It)
		{
			++Count;
		}
		return Count;
	}
}

using namespace ELOkinFridaTestUtils;

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FELOkinFridaStep, TFunction<void()>, Step);
bool FELOkinFridaStep::Update()
{
	Step();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FELOkinFridaTest, "Afterform.Map.OkinFrida",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FELOkinFridaTest::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_ELTestArena")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));

	TSharedPtr<FOkinFridaState> State = MakeShared<FOkinFridaState>();
	auto Step = [this](TFunction<void()> Function) { ADD_LATENT_AUTOMATION_COMMAND(FELOkinFridaStep(MoveTemp(Function))); };
	auto Wait = [this](float Seconds) { ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(Seconds)); };

	// The enemies stand still; Okin takes the field.
	Step([this, State]()
	{
		for (TActorIterator<AELEnemyCharacter> It(GetPlayWorld()); It; ++It)
		{
			if (AController* AIController = It->GetController())
			{
				AIController->UnPossess();
			}
			if (It->IsAlive() && !It->IsBoss() && !It->IsElite() && It->GetEnemyData() && It->GetEnemyData()->EnemyCode == TEXT("ENEMY_001"))
			{
				State->Workers.Add(*It);
			}
		}
		TestTrue(TEXT("Enough enemies for the checks"), State->Workers.Num() >= 3);
		SwitchTo(TEXT("/Game/Afterform/Blueprints/Characters/BP_ELHeroOkin.BP_ELHeroOkin_C"));
	});
	Wait(0.5f);

	// ---------- Okin ----------
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		if (!TestTrue(TEXT("Okin is playing"), Hero && Hero->IsA<AELOkinCharacter>()) || State->Workers.Num() < 3)
		{
			return;
		}
		PlaceHero(Hero);
		SetAttribute(Hero, UELResourceSet::GetResourceAttribute(), 0.0f);
		PutAt(State->Workers[0].Get(), 600.0f, 0.0f, 180.0f);
		Refresh(State->Workers[0].Get());
		PutAt(State->Workers[1].Get(), 2500.0f, 2000.0f, 180.0f);
		PutAt(State->Workers[2].Get(), 2500.0f, -2000.0f, 180.0f);
		Press(Hero, ELGameplayTags::InputTagAttackPrimary);
	});
	Wait(0.7f);
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		const AELEnemyCharacter* Worker = State->Workers.IsValidIndex(0) ? State->Workers[0].Get() : nullptr;
		if (!Hero || !Worker)
		{
			return;
		}
		TestTrue(TEXT("Toria hits"), Worker->GetHealth() < Worker->GetMaxHealth());
		TestTrue(TEXT("The first blow on an untouched enemy: Stand First"), Hero->HasGameplayTag(ELGameplayTags::StateStandFirst));
		TestTrue(FString::Printf(TEXT("A hit outside the mark earns a little Authority (%.0f)"), Hero->GetResource()), Hero->GetResource() >= 2.0f);
	});
	Wait(0.8f);

	// The grip pulls a worker in from 12 m, stuns and marks it.
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		AELEnemyCharacter* Worker = State->Workers.IsValidIndex(1) ? State->Workers[1].Get() : nullptr;
		if (!Hero || !Worker)
		{
			return;
		}
		ClearCooldowns(Hero);
		PlaceHero(Hero);
		PutAt(State->Workers[0].Get(), -2500.0f, 2000.0f, 180.0f);
		PutAt(Worker, 1200.0f, 0.0f, 180.0f);
		Refresh(Worker);
		AimAt(Hero, Worker);
		Press(Hero, ELGameplayTags::InputTagAttackHeavy);
	});
	Wait(0.5f);
	Step([this, State]()
	{
		const AELHeroCharacter* Hero = GetHero();
		const AELEnemyCharacter* Worker = State->Workers.IsValidIndex(1) ? State->Workers[1].Get() : nullptr;
		if (!Hero || !Worker)
		{
			return;
		}
		TestTrue(TEXT("The grip marks the enemy"), Worker->HasGameplayTag(ELGameplayTags::StateToriaMark));
		TestTrue(TEXT("...and stuns it"), Worker->HasGameplayTag(ELGameplayTags::StateStunned));
	});
	Wait(0.6f);

	// Hits on the mark: his own, an ally's, and 20% more posture damage.
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		AELEnemyCharacter* Worker = State->Workers.IsValidIndex(1) ? State->Workers[1].Get() : nullptr;
		if (!Hero || !Worker)
		{
			return;
		}
		TestTrue(FString::Printf(TEXT("The enemy was pulled in (%.0f cm)"), FVector::Dist2D(Worker->GetActorLocation(), Hero->GetActorLocation())),
			FVector::Dist2D(Worker->GetActorLocation(), Hero->GetActorLocation()) < 1000.0f);
		PlaceHero(Hero);
		PutAt(Worker, 600.0f, 0.0f, 180.0f);
		Refresh(Worker);
		State->ResourceBefore = Hero->GetResource();
		State->PostureBefore = Worker->GetPosture();
		Press(Hero, ELGameplayTags::InputTagAttackPrimary);
	});
	Wait(0.6f);
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		AELEnemyCharacter* Worker = State->Workers.IsValidIndex(1) ? State->Workers[1].Get() : nullptr;
		if (!Hero || !Worker)
		{
			return;
		}
		TestEqual(TEXT("His hit on the mark: +6 Authority"), Hero->GetResource() - State->ResourceBefore, 6.0f);
		TestEqual(TEXT("The mark takes 20% more posture damage"), State->PostureBefore - Worker->GetPosture(), 24.0f, 0.5f);
		State->ResourceBefore = Hero->GetResource();
		AELOkinCharacter::NoteHitOnMark(Worker, State->Workers[0].Get(), 10.0f);
		TestEqual(TEXT("An ally's hit on the mark: +8 Authority"), Hero->GetResource() - State->ResourceBefore, 8.0f);
	});
	Wait(0.6f);

	// Command Dash.
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		AELEnemyCharacter* Worker = State->Workers.IsValidIndex(2) ? State->Workers[2].Get() : nullptr;
		if (!Hero || !Worker)
		{
			return;
		}
		Cast<AELOkinCharacter>(Hero)->ClearMark();
		ClearCooldowns(Hero);
		PlaceHero(Hero);
		PutAt(State->Workers[1].Get(), -2500.0f, -2000.0f, 180.0f);
		PutAt(Worker, 1100.0f, 0.0f, 180.0f);
		Refresh(Worker);
		AimAt(Hero, Worker);
		State->PlaceBefore = Hero->GetActorLocation();
		Press(Hero, ELGameplayTags::InputTagAbilityTwo);
	});
	Wait(0.8f);
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		const AELEnemyCharacter* Worker = State->Workers.IsValidIndex(2) ? State->Workers[2].Get() : nullptr;
		if (!Hero || !Worker)
		{
			return;
		}
		TestTrue(TEXT("The dash carries him forward"), FVector::Dist2D(Hero->GetActorLocation(), State->PlaceBefore) > 300.0f);
		TestTrue(TEXT("...the blow lands"), Worker->GetHealth() < Worker->GetMaxHealth());
		TestTrue(TEXT("...and marks the enemy"), Worker->HasGameplayTag(ELGameplayTags::StateToriaMark));

		// The Pointing Arm.
		ClearCooldowns(Hero);
		Press(Hero, ELGameplayTags::InputTagAbilityThree);
	});
	Wait(0.5f);
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		TestTrue(TEXT("The arm covers the hero"), Hero->HasGameplayTag(ELGameplayTags::StateArmCover));
		Hero->GetStatusEffects()->AddBuildup(EELStatusEffect::Distortion, 150.0f);
		TestEqual(TEXT("...no Distortion builds up under it"), Hero->GetStatusEffects()->GetEffectTier(EELStatusEffect::Distortion), 0);
		State->HealthBefore = Hero->GetHealth();
		Press(Hero, ELGameplayTags::InputTagAttackPrimary);
	});
	Wait(0.1f);
	Step([this, State]()
	{
		const AELHeroCharacter* Hero = GetHero();
		if (Hero)
		{
			TestFalse(TEXT("...and he cannot attack while it is up"), Hero->HasGameplayTag(ELGameplayTags::StateAttacking));
		}
	});
	Wait(5.0f);

	// Rift Palm at full Authority.
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		AELOkinCharacter* Okin = Cast<AELOkinCharacter>(Hero);
		AELEnemyCharacter* Worker = State->Workers.IsValidIndex(2) ? State->Workers[2].Get() : nullptr;
		if (!Okin || !Worker)
		{
			return;
		}
		TestFalse(TEXT("The arm comes down"), Hero->HasGameplayTag(ELGameplayTags::StatePointingArm));
		ClearCooldowns(Hero);
		PlaceHero(Hero);
		PutAt(Worker, 700.0f, 0.0f, 180.0f);
		Refresh(Worker);
		SetAttribute(Worker, UELHealthSet::GetMaxHealthAttribute(), 500.0f);
		SetAttribute(Worker, UELHealthSet::GetHealthAttribute(), 500.0f);
		Okin->SetMark(Worker, 8.0f);
		SetAttribute(Hero, UELResourceSet::GetResourceAttribute(), 100.0f);
		Press(Hero, ELGameplayTags::InputTagSpecial);
	});
	Wait(0.7f);
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		const AELEnemyCharacter* Worker = State->Workers.IsValidIndex(2) ? State->Workers[2].Get() : nullptr;
		if (!Hero || !Worker)
		{
			return;
		}
		// The palm's own hit, no longer on the mark, brings back the usual +2.
		TestEqual(TEXT("Rift Palm spends all Authority"), Hero->GetResource(), 2.0f);
		TestEqual(TEXT("...hits for 20 + 0.5 x 100"), Worker->GetMaxHealth() - Worker->GetHealth(), 70.0f, 1.0f);
		TestFalse(TEXT("...takes the mark off"), Worker->HasGameplayTag(ELGameplayTags::StateToriaMark));
		TestTrue(TEXT("...and at 100 stuns"), Worker->HasGameplayTag(ELGameplayTags::StateStunned));
	});
	Wait(1.8f);

	// Rift Command: damage on the mark gathers, the second press strikes.
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		AELOkinCharacter* Okin = Cast<AELOkinCharacter>(Hero);
		AELEnemyCharacter* Worker = State->Workers.IsValidIndex(2) ? State->Workers[2].Get() : nullptr;
		if (!Okin || !Worker)
		{
			return;
		}
		ClearCooldowns(Hero);
		PlaceHero(Hero);
		PutAt(Worker, 600.0f, 0.0f, 180.0f);
		Refresh(Worker);
		Okin->SetMark(Worker, 8.0f);
		FillUltimate(Hero);
		Press(Hero, ELGameplayTags::InputTagUltimate);
	});
	Wait(0.3f);
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		const AELEnemyCharacter* Worker = State->Workers.IsValidIndex(2) ? State->Workers[2].Get() : nullptr;
		if (!Hero || !Worker)
		{
			return;
		}
		TestTrue(TEXT("Rift Command is on"), Hero->HasGameplayTag(ELGameplayTags::StateAwakeningRiftCommand));
		Press(Hero, ELGameplayTags::InputTagAttackPrimary);
	});
	Wait(1.2f);
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		const AELOkinCharacter* Okin = Cast<AELOkinCharacter>(Hero);
		const AELEnemyCharacter* Worker = State->Workers.IsValidIndex(2) ? State->Workers[2].Get() : nullptr;
		if (!Okin || !Worker)
		{
			return;
		}
		TestTrue(FString::Printf(TEXT("Damage on the mark gathers (%.1f)"), Okin->GetStoredStrike()), Okin->GetStoredStrike() > 0.0f);
		State->HealthBefore = Worker->GetHealth();
		Press(Hero, ELGameplayTags::InputTagUltimate);
	});
	Wait(0.3f);
	Step([this, State]()
	{
		const AELHeroCharacter* Hero = GetHero();
		const AELEnemyCharacter* Worker = State->Workers.IsValidIndex(2) ? State->Workers[2].Get() : nullptr;
		if (!Hero || !Worker)
		{
			return;
		}
		TestFalse(TEXT("The second press ends it"), Hero->HasGameplayTag(ELGameplayTags::StateAwakeningRiftCommand));
		TestTrue(TEXT("...and the shared strike lands"), Worker->GetHealth() < State->HealthBefore);
		SwitchTo(TEXT("/Game/Afterform/Blueprints/Characters/BP_ELHeroFrida.BP_ELHeroFrida_C"));
	});
	Wait(0.5f);

	// ---------- Frida ----------
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		if (!TestTrue(TEXT("Frida is playing"), Hero && Hero->IsA<AELFridaCharacter>()))
		{
			return;
		}
		PlaceHero(Hero);
		Refresh(Hero);
		TestEqual(TEXT("Frida starts with one charge of Grace"), Hero->GetResource(), 1.0f);
		Hero->GetStatusEffects()->AddBuildup(EELStatusEffect::Burning, 220.0f);
		State->ResourceBefore = Hero->GetResource();
		TestEqual(TEXT("Burning II"), Hero->GetStatusEffects()->GetEffectTier(EELStatusEffect::Burning), 2);
		Press(Hero, ELGameplayTags::InputTagAbilityTwo);
	});
	Wait(0.7f);
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		TestEqual(TEXT("Ashen Toll lowers the effect one tier"), Hero->GetStatusEffects()->GetEffectTier(EELStatusEffect::Burning), 1);
		TestEqual(TEXT("...and gives a charge of Grace"), Hero->GetResource() - State->ResourceBefore, 1.0f);
		Hero->GetStatusEffects()->ClearEffect(EELStatusEffect::Burning);
		Hero->GetStatusEffects()->AddBuildup(EELStatusEffect::Poison, 300.0f);
		State->ResourceBefore = Hero->GetResource();
		ClearCooldowns(Hero);
		Press(Hero, ELGameplayTags::InputTagAbilityTwo);
	});
	Wait(0.7f);
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		TestEqual(TEXT("A tier III effect drops two tiers"), Hero->GetStatusEffects()->GetEffectTier(EELStatusEffect::Poison), 1);
		TestEqual(TEXT("...for one charge (and one comes back for the cleansing)"), Hero->GetResource(), State->ResourceBefore);

		// Prayer Veil on herself.
		Hero->GetStatusEffects()->ClearEffect(EELStatusEffect::Poison);
		Hero->GetStatusEffects()->LowerEffect(EELStatusEffect::Burning, 1);
		ClearCooldowns(Hero);
		SetAttribute(Hero, UELResourceSet::GetResourceAttribute(), 2.0f);
		Hero->GetStatusEffects()->AddBuildup(EELStatusEffect::Burning, 120.0f);
		Hero->GetStatusEffects()->LowerEffect(EELStatusEffect::Burning, 1);
		Press(Hero, ELGameplayTags::InputTagAbilityThree);
	});
	Wait(0.6f);
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		AELEnemyCharacter* Worker = State->Workers.IsValidIndex(2) ? State->Workers[2].Get() : nullptr;
		if (!Hero || !Worker)
		{
			return;
		}
		TestEqual(TEXT("Prayer Veil gives a shield of 30"), Hero->GetShield(), 30.0f);
		Hero->GetStatusEffects()->AddBuildup(EELStatusEffect::Burning, 150.0f);
		TestEqual(TEXT("...the effect taken off last stays out"), Hero->GetStatusEffects()->GetEffectTier(EELStatusEffect::Burning), 0);
		State->HealthBefore = Hero->GetHealth();
		AELLancerLine::DealHeroDamage(Worker, Hero, 10.0f, 0.0f);
		TestEqual(TEXT("...a hit goes into the shield first"), Hero->GetShield(), 20.0f);
		TestEqual(TEXT("...and the health stays"), Hero->GetHealth(), State->HealthBefore);
	});
	Wait(6.2f);

	// Living Filter: she takes the effects in and bursts them out.
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		AELEnemyCharacter* Worker = State->Workers.IsValidIndex(2) ? State->Workers[2].Get() : nullptr;
		if (!Hero || !Worker)
		{
			return;
		}
		TestEqual(TEXT("The shield fades with time"), Hero->GetShield(), 0.0f);
		ClearCooldowns(Hero);
		PlaceHero(Hero);
		PutAt(Worker, 500.0f, 0.0f, 180.0f);
		SetAttribute(Worker, UELHealthSet::GetHealthAttribute(), Worker->GetMaxHealth());
		SetAttribute(Worker, UELHealthSet::GetPostureAttribute(), Worker->GetMaxPosture());
		Hero->GetStatusEffects()->AddBuildup(EELStatusEffect::Burning, 220.0f);
		Hero->GetStatusEffects()->AddBuildup(EELStatusEffect::Poison, 110.0f);
		SetAttribute(Hero, UELResourceSet::GetResourceAttribute(), 2.0f);
		Press(Hero, ELGameplayTags::InputTagSpecial);
	});
	Wait(0.4f);
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		TestTrue(TEXT("Living Filter holds the effects"), Hero->HasGameplayTag(ELGameplayTags::StateLivingFilter));
		TestEqual(TEXT("...one tier lower"), Hero->GetStatusEffects()->GetEffectTier(EELStatusEffect::Burning), 1);
		TestEqual(TEXT("...the weakest are gone"), Hero->GetStatusEffects()->GetEffectTier(EELStatusEffect::Poison), 0);
		State->HealthBefore = Hero->GetHealth();
	});
	Wait(3.0f);
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		const AELEnemyCharacter* Worker = State->Workers.IsValidIndex(2) ? State->Workers[2].Get() : nullptr;
		if (!Hero || !Worker)
		{
			return;
		}
		TestEqual(TEXT("...without their damage"), Hero->GetHealth(), State->HealthBefore);
		TestEqual(TEXT("...then they are gone"), Hero->GetStatusEffects()->GetEffectTier(EELStatusEffect::Burning), 0);
		TestEqual(TEXT("...in a wave of 8 for each of the 3 tiers"), Worker->GetMaxHealth() - Worker->GetHealth(), 24.0f, 1.0f);

		// The Ashen Mark.
		ClearCooldowns(Hero);
		PlaceHero(Hero);
		Press(Hero, ELGameplayTags::InputTagAttackHeavy);
	});
	Wait(1.2f);
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		const AELEnemyCharacter* Worker = State->Workers.IsValidIndex(2) ? State->Workers[2].Get() : nullptr;
		if (!Hero || !Worker)
		{
			return;
		}
		TestTrue(TEXT("The heavy swing leaves the Ashen Mark"), Worker->HasGameplayTag(ELGameplayTags::StateAshenMark));
		Press(Hero, ELGameplayTags::InputTagAttackPrimary);
	});
	Wait(0.6f);
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		TestTrue(FString::Printf(TEXT("A strike on the mark gives a shield (%.0f)"), Hero->GetShield()), Hero->GetShield() > 0.0f);

		// Lamp Step.
		ClearCooldowns(Hero);
		Press(Hero, ELGameplayTags::InputTagAbilityOne);
	});
	Wait(0.3f);
	Step([this, State]()
	{
		TestTrue(TEXT("The dodge leaves a trail of light"), CountActors<AELFridaCircle>() >= 1);
	});
	Wait(3.2f);

	// The Sanctuary of the Last Bell.
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		PlaceHero(Hero);
		PutAt(State->Workers[2].Get(), 700.0f, 0.0f, 180.0f);
		FillUltimate(Hero);
		Press(Hero, ELGameplayTags::InputTagUltimate);
	});
	Wait(0.6f);
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		const AELEnemyCharacter* Worker = State->Workers.IsValidIndex(2) ? State->Workers[2].Get() : nullptr;
		if (!Hero || !Worker)
		{
			return;
		}
		TestTrue(TEXT("The sanctuary covers the hero"), Hero->HasGameplayTag(ELGameplayTags::StateSanctuary));
		TestTrue(TEXT("...and exposes the enemy"), Worker->HasGameplayTag(ELGameplayTags::StateSanctuaryExposed));
		const float Before = Hero->GetStatusEffects()->GetBuildup(EELStatusEffect::Weakening);
		Hero->GetStatusEffects()->AddBuildup(EELStatusEffect::Weakening, 100.0f);
		TestEqual(TEXT("...heroes build effects up 70% slower"), Hero->GetStatusEffects()->GetBuildup(EELStatusEffect::Weakening) - Before, 30.0f, 0.5f);
	});

	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif
