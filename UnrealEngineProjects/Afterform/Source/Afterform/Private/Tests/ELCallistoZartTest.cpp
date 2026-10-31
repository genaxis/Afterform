// Callisto's and Zart's kits in Play In Editor (prototype kits, GDD 18.4 / 18.17):
// Callisto - the first thrust names the Command Target, hits on it earn Command, Jata opens a window on it (+30%), Order
// Target moves the mark, Orders Assault and Shield reach him, Firo makes a repeated order free, the banner marks enemies,
// Archive of War repeats his orders stronger. Zart - the third Nori strike stabilizes an enemy (its attack leaves no effect),
// the slam cleanses and gives Stability, the seal stops a hazard zone (and pays for it), the carpet protects from one, a
// dodge across a zone edge gives a shield, Cancel stops an attack that is winding up, Closed Protocol shields and breaks
// decoys.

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
#include "Heroes/Callisto/ELCallistoCharacter.h"
#include "Heroes/Zart/ELZartCharacter.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "World/ELCallistoBanner.h"
#include "World/ELStatusZone.h"
#include "World/ELZartGear.h"

namespace ELCallistoZartTestUtils
{
	/** Values shared between the latent steps. */
	struct FCallistoZartState
	{
		TArray<TWeakObjectPtr<AELEnemyCharacter>> Workers;
		TWeakObjectPtr<AELEnemyCharacter> Herald;
		TWeakObjectPtr<AELStatusZone> Zone;
		float HealthBefore = 0.0f;
		float ResourceBefore = 0.0f;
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

using namespace ELCallistoZartTestUtils;

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FELCallistoZartStep, TFunction<void()>, Step);
bool FELCallistoZartStep::Update()
{
	Step();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FELCallistoZartTest, "Afterform.Map.CallistoZart",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FELCallistoZartTest::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_ELTestArena")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));

	TSharedPtr<FCallistoZartState> State = MakeShared<FCallistoZartState>();
	auto Step = [this](TFunction<void()> Function) { ADD_LATENT_AUTOMATION_COMMAND(FELCallistoZartStep(MoveTemp(Function))); };
	auto Wait = [this](float Seconds) { ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(Seconds)); };

	// The enemies stand still; Callisto takes the field.
	Step([this, State]()
	{
		for (TActorIterator<AELEnemyCharacter> It(GetPlayWorld()); It; ++It)
		{
			if (AController* AIController = It->GetController())
			{
				AIController->UnPossess();
			}
			if (!It->IsAlive() || It->IsBoss())
			{
				continue;
			}
			if (It->IsElite() && !State->Herald.IsValid())
			{
				State->Herald = *It;
			}
			else if (!It->IsElite() && It->GetEnemyData() && It->GetEnemyData()->EnemyCode == TEXT("ENEMY_001"))
			{
				State->Workers.Add(*It);
			}
		}
		TestTrue(TEXT("Enough enemies for the checks"), State->Workers.Num() >= 3 && State->Herald.IsValid());
		SwitchTo(TEXT("/Game/Afterform/Blueprints/Characters/BP_ELHeroCallisto.BP_ELHeroCallisto_C"));
	});
	Wait(0.5f);

	// ---------- Callisto ----------
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		if (!TestTrue(TEXT("Callisto is playing"), Hero && Hero->IsA<AELCallistoCharacter>()) || State->Workers.Num() < 3)
		{
			return;
		}
		PlaceHero(Hero);
		SetAttribute(Hero, UELResourceSet::GetResourceAttribute(), 0.0f);
		PutAt(State->Workers[0].Get(), 600.0f, 0.0f, 180.0f);
		Refresh(State->Workers[0].Get());
		PutAt(State->Workers[1].Get(), 2000.0f, 1500.0f, 180.0f);
		PutAt(State->Workers[2].Get(), 2000.0f, -1500.0f, 180.0f);
		PutAt(State->Herald.Get(), -2000.0f, 2000.0f, 0.0f);
		Press(Hero, ELGameplayTags::InputTagAttackPrimary);
	});
	Wait(0.7f);
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		AELEnemyCharacter* Target = State->Workers[0].Get();
		if (!Hero || !Target)
		{
			return;
		}
		TestTrue(TEXT("The first thrust names the Command Target"), Target->HasGameplayTag(ELGameplayTags::StateCommandTarget));
		Press(Hero, ELGameplayTags::InputTagAttackPrimary);
	});
	Wait(0.8f);
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		AELEnemyCharacter* Target = State->Workers[0].Get();
		if (!Hero || !Target)
		{
			return;
		}
		TestTrue(FString::Printf(TEXT("Hits on the Target earn Command (%.0f)"), Hero->GetResource()), Hero->GetResource() >= 1.0f);

		// Hold LMB: Jata from 8 m.
		PlaceHero(Hero);
		PutAt(Target, 800.0f, 0.0f, 180.0f);
		Press(Hero, ELGameplayTags::InputTagAttackHeavy);
	});
	Wait(0.6f);
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		AELEnemyCharacter* Target = State->Workers[0].Get();
		if (!Hero || !Target)
		{
			return;
		}
		TestTrue(TEXT("Jata opens a window on the Target"), Target->HasGameplayTag(ELGameplayTags::StateCommandWindow));
		TestTrue(FString::Printf(TEXT("...lunging at it (%.0f cm)"), Hero->GetActorLocation().X - Spot.X), Hero->GetActorLocation().X - Spot.X > 150.0f);

		// C: Order Assault with one charge.
		PlaceHero(Hero);
		SetAttribute(Hero, UELResourceSet::GetResourceAttribute(), 1.0f);
		Press(Hero, ELGameplayTags::InputTagSpecial);
	});
	Wait(0.6f);
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		TestTrue(TEXT("Order Assault reaches Callisto himself"), Hero->HasGameplayTag(ELGameplayTags::StateOrderAssault));
		TestEqual(TEXT("...for one charge"), Hero->GetResource(), 0.0f);

		// Firo: the same order again with no charges left is free.
		ClearCooldowns(Hero);
		Press(Hero, ELGameplayTags::InputTagSpecial);
	});
	Wait(0.6f);
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		TestTrue(TEXT("Firo repeats the order for free"), Hero->GetELAbilitySystem()->GetCooldownRemaining(ELGameplayTags::CooldownSkillC) > 0.0f);
		// The next one is not free again.
		ClearCooldowns(Hero);
		Press(Hero, ELGameplayTags::InputTagSpecial);
	});
	Wait(0.6f);
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		AELEnemyCharacter* Next = State->Workers[1].Get();
		if (!Hero || !Next)
		{
			return;
		}
		TestTrue(TEXT("...only once"), Hero->GetELAbilitySystem()->GetCooldownRemaining(ELGameplayTags::CooldownSkillC) <= 0.0f);

		// Q: Order Target moves the mark to the enemy under the crosshair.
		PlaceHero(Hero);
		SetAttribute(Hero, UELResourceSet::GetResourceAttribute(), 1.0f);
		PutAt(State->Workers[0].Get(), -2000.0f, -2000.0f, 0.0f);
		PutAt(Next, 1400.0f, 0.0f, 180.0f);
		AimAt(Hero, Next);
	});
	Wait(0.15f);
	Step([State]()
	{
		if (AELHeroCharacter* Hero = GetHero())
		{
			AimAt(Hero, State->Workers[1].Get());
			Press(Hero, ELGameplayTags::InputTagAbilityTwo);
		}
	});
	Wait(0.5f);
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		AELEnemyCharacter* Next = State->Workers[1].Get();
		AELEnemyCharacter* Old = State->Workers[0].Get();
		if (!Hero || !Next)
		{
			return;
		}
		TestTrue(TEXT("Order Target names the enemy under the crosshair"), Next->HasGameplayTag(ELGameplayTags::StateCommandTarget));
		TestTrue(TEXT("...and the old Target is free"), !Old || !Old->HasGameplayTag(ELGameplayTags::StateCommandTarget));

		// X: the banner marks the enemy near it.
		PlaceHero(Hero);
		PutAt(Next, 800.0f, 0.0f, 180.0f);
		Press(Hero, ELGameplayTags::InputTagAbilityThree);
	});
	Wait(1.2f);
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		AELEnemyCharacter* Next = State->Workers[1].Get();
		if (!Hero || !Next)
		{
			return;
		}
		TestEqual(TEXT("Morf stands"), CountActors<AELCallistoBanner>(), 1);
		TestTrue(TEXT("...the enemy near it is marked"), Next->HasGameplayTag(ELGameplayTags::StateMarked));
		TestTrue(TEXT("...and allies are under it"), Hero->HasGameplayTag(ELGameplayTags::StateUnderBanner));

		// Z: Archive of War repeats the last orders stronger.
		Hero->GetAbilitySystemComponent()->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(ELGameplayTags::StateOrderAssault));
		SetAttribute(Hero, UELResourceSet::GetUltimateChargeAttribute(), Hero->GetMaxUltimateCharge());
		Press(Hero, ELGameplayTags::InputTagUltimate);
	});
	Wait(0.5f);
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		TestTrue(TEXT("Archive of War awakens"), Hero->HasGameplayTag(ELGameplayTags::StateAwakeningArchiveOfWar));
		TestTrue(TEXT("...and repeats the Assault"), Hero->HasGameplayTag(ELGameplayTags::StateOrderAssault));
		TestTrue(TEXT("...stronger"), Hero->HasGameplayTag(ELGameplayTags::StateOrderEmpowered));
		SwitchTo(TEXT("/Game/Afterform/Blueprints/Characters/BP_ELHeroZart.BP_ELHeroZart_C"));
	});
	Wait(0.5f);

	// ---------- Zart ----------
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		AELEnemyCharacter* Target = State->Workers[1].Get();
		if (!TestTrue(TEXT("Zart is playing"), Hero && Hero->IsA<AELZartCharacter>()) || !Target)
		{
			return;
		}
		TestFalse(TEXT("Callisto's orders do not follow into the next hero"), Hero->HasGameplayTag(ELGameplayTags::StateOrderAssault));
		// LMB three times: the third strike stabilizes.
		PlaceHero(Hero);
		PutAt(Target, 600.0f, 0.0f, 180.0f);
		Refresh(Target);
		SetAttribute(Hero, UELResourceSet::GetResourceAttribute(), 0.0f);
	});
	for (int32 Strike = 0; Strike < 3; ++Strike)
	{
		Step([]()
		{
			if (AELHeroCharacter* Hero = GetHero())
			{
				Press(Hero, ELGameplayTags::InputTagAttackPrimary);
			}
		});
		// Pressed while the blow before it lasts: the combo goes on.
		Wait(0.35f);
	}
	Wait(0.9f);
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		AELEnemyCharacter* Target = State->Workers[1].Get();
		if (!Hero || !Target)
		{
			return;
		}
		TestTrue(TEXT("The third strike of Nori stabilizes the enemy"), Target->HasGameplayTag(ELGameplayTags::StateStabilized));
		PutAt(Target, 2000.0f, 1500.0f, 180.0f);

		// Hold LMB: the slam takes Shock and Poison off and pays for them.
		SetAttribute(Hero, UELResourceSet::GetResourceAttribute(), 0.0f);
		Hero->GetStatusEffects()->AddBuildup(EELStatusEffect::Shock, 120.0f, nullptr);
		Hero->GetStatusEffects()->AddBuildup(EELStatusEffect::Poison, 120.0f, nullptr);
		TestTrue(TEXT("Zart carries two effects"), Hero->GetStatusEffects()->GetEffectTier(EELStatusEffect::Poison) > 0 && Hero->GetStatusEffects()->GetEffectTier(EELStatusEffect::Shock) > 0);
	});
	Wait(1.3f);
	Step([]()
	{
		if (AELHeroCharacter* Hero = GetHero())
		{
			Press(Hero, ELGameplayTags::InputTagAttackHeavy);
		}
	});
	Wait(1.2f);
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		TestEqual(TEXT("The slam cleanses Poison"), Hero->GetStatusEffects()->GetEffectTier(EELStatusEffect::Poison), 0);
		TestEqual(TEXT("...and Shock"), Hero->GetStatusEffects()->GetEffectTier(EELStatusEffect::Shock), 0);
		TestTrue(FString::Printf(TEXT("...each one gives Stability (%.0f)"), Hero->GetResource()), Hero->GetResource() >= 2.0f);

		// X: a hazard zone 12 m ahead, the seal on it. The hero stands in a second copy of it to feel it first.
		PlaceHero(Hero);
		Refresh(Hero);
		Hero->GetController()->SetControlRotation(FRotator(-14.0f, 0.0f, 0.0f));
		const FVector Center = Spot + FVector(0.0f, 0.0f, 4.0f);
		const FTransform Transform(FRotator::ZeroRotator, Center);
		if (AELStatusZone* Zone = GetPlayWorld()->SpawnActorDeferred<AELStatusZone>(AELStatusZone::StaticClass(), Transform))
		{
			Zone->Effect = EELStatusEffect::Poison;
			Zone->BuildupPerSecond = 100.0f;
			Zone->Radius = 500.0f;
			Zone->Height = 300.0f;
			Zone->bAffectsEnemies = false;
			Zone->bShowLight = false;
			Zone->FinishSpawning(Transform);
			State->Zone = Zone;
		}
	});
	Wait(0.5f);
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		const float Buildup = Hero->GetStatusEffects()->GetBuildup(EELStatusEffect::Poison);
		TestTrue(FString::Printf(TEXT("The zone poisons the hero standing in it (%.0f)"), Buildup), Buildup > 20.0f);

		// Q: on the carpet the same zone does nothing.
		Hero->GetStatusEffects()->ClearEffect(EELStatusEffect::Poison);
		Press(Hero, ELGameplayTags::InputTagAbilityTwo);
	});
	Wait(1.0f);
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		TestEqual(TEXT("The carpet lies on the ground"), CountActors<AELZartCarpet>(), 1);
		TestTrue(TEXT("...Zart on it is safe"), Hero->HasGameplayTag(ELGameplayTags::StateSafePassage));
		Hero->GetStatusEffects()->ClearEffect(EELStatusEffect::Poison);
		State->ResourceBefore = Hero->GetResource();
	});
	Wait(0.5f);
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		TestTrue(TEXT("...the zone does nothing to him"), Hero->GetStatusEffects()->GetBuildup(EELStatusEffect::Poison) < 1.0f);

		// X: the seal holds the zone down. The camera looks down at the feet.
		for (TActorIterator<AELZartCarpet> It(GetPlayWorld()); It; ++It)
		{
			It->Destroy();
		}
		PlaceHero(Hero);
		Hero->GetController()->SetControlRotation(FRotator(-65.0f, 0.0f, 0.0f));
	});
	Wait(0.6f);
	Step([]()
	{
		if (AELHeroCharacter* Hero = GetHero())
		{
			Press(Hero, ELGameplayTags::InputTagAbilityThree);
		}
	});
	Wait(1.0f);
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		AELStatusZone* Zone = State->Zone.Get();
		if (!Hero || !Zone)
		{
			return;
		}
		const AELZartSeal* Seal = TActorIterator<AELZartSeal>(GetPlayWorld()) ? *TActorIterator<AELZartSeal>(GetPlayWorld()) : nullptr;
		if (TestNotNull(TEXT("The seal is laid"), Seal))
		{
			AddInfo(FString::Printf(TEXT("Seal at %s"), *Seal->GetActorLocation().ToString()));
		}
		TestTrue(TEXT("...it holds the zone down"), AELZartSeal::SuppressesZone(Zone));
		TestTrue(FString::Printf(TEXT("...and pays Stability (%.0f, was %.0f)"), Hero->GetResource(), State->ResourceBefore), Hero->GetResource() >= State->ResourceBefore + 1.0f);
		TestTrue(TEXT("...the hero inside is sealed"), Hero->HasGameplayTag(ELGameplayTags::StateSealed));
		Hero->GetStatusEffects()->ClearEffect(EELStatusEffect::Poison);
	});
	Wait(0.4f);
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		TestTrue(TEXT("...and the zone does nothing"), Hero->GetStatusEffects()->GetBuildup(EELStatusEffect::Poison) < 1.0f);
		for (TActorIterator<AELZartSeal> It(GetPlayWorld()); It; ++It)
		{
			It->Destroy();
		}

		// E: a dodge from inside the zone to outside gives the shield.
		Hero->GetStatusEffects()->ClearEffect(EELStatusEffect::Poison);
		PlaceHero(Hero);
		ClearCooldowns(Hero);
		Press(Hero, ELGameplayTags::InputTagAbilityOne);
	});
	Wait(0.25f);
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		TestTrue(TEXT("A dodge across the zone's edge gives a shield"), Hero->HasGameplayTag(ELGameplayTags::StateErrorStep));
		if (State->Zone.IsValid())
		{
			State->Zone->Destroy();
		}
	});
	Wait(0.6f);

	// C: Cancel stops a Herald's attack in its windup.
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		AELEnemyCharacter* Herald = State->Herald.Get();
		if (!Hero || !Herald)
		{
			return;
		}
		PlaceHero(Hero);
		Refresh(Hero);
		PutAt(Herald, 1000.0f, 0.0f, 180.0f);
		AimAt(Hero, Herald);
	});
	Wait(0.3f);
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		AELEnemyCharacter* Herald = State->Herald.Get();
		if (!Hero || !Herald)
		{
			return;
		}
		AimAt(Hero, Herald);
		SetAttribute(Hero, UELResourceSet::GetResourceAttribute(), 3.0f);
		Herald->SetCombatTarget(Hero);
		TestTrue(TEXT("The Herald starts an attack"), Herald->TryStartAttack(0));
	});
	Wait(0.15f);
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		AELEnemyCharacter* Herald = State->Herald.Get();
		if (!Hero || !Herald)
		{
			return;
		}
		TestTrue(TEXT("...it is winding up"), Herald->HasGameplayTag(ELGameplayTags::StateTelegraphing));
		Press(Hero, ELGameplayTags::InputTagSpecial);
	});
	Wait(0.25f);
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		AELEnemyCharacter* Herald = State->Herald.Get();
		if (!Hero || !Herald)
		{
			return;
		}
		TestFalse(TEXT("Cancel stops the attack"), Herald->HasGameplayTag(ELGameplayTags::StateTelegraphing));
		TestEqual(TEXT("...for 2 Stability"), Hero->GetResource(), 1.0f);
		State->HealthBefore = Hero->GetHealth();

		// Z: Closed Protocol shields and breaks a decoy.
		AELEnemyCharacter* Decoy = State->Workers[2].Get();
		if (Decoy)
		{
			Decoy->SetDecoy();
			PutAt(Decoy, 500.0f, 700.0f, 180.0f);
		}
		PutAt(Herald, -2000.0f, 2000.0f, 0.0f);
		SetAttribute(Hero, UELResourceSet::GetUltimateChargeAttribute(), Hero->GetMaxUltimateCharge());
		Press(Hero, ELGameplayTags::InputTagUltimate);
	});
	Wait(0.6f);
	Step([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		AELEnemyCharacter* Decoy = State->Workers[2].Get();
		TestTrue(TEXT("Closed Protocol awakens"), Hero->HasGameplayTag(ELGameplayTags::StateAwakeningClosedProtocol));
		TestTrue(TEXT("...the hero inside is shielded"), Hero->HasGameplayTag(ELGameplayTags::StateClosedProtocol));
		TestTrue(TEXT("...and the decoy inside breaks"), !Decoy || !Decoy->IsAlive());
	});

	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
