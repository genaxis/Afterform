// Callisto's and Zart's kits in Play In Editor (prototype kits, GDD 18.4 / 18.17):
// Callisto - the first thrust names the Command Target, hits on it earn Command, Jata opens a window on it (+30%), Order
// Target moves the mark, Orders Assault and Shield reach him, Firo makes a repeated order free, the banner marks enemies,
// Archive of War repeats his orders stronger. Zart - the third Nori strike stabilizes an enemy (its attack leaves no effect),
// the slam cleanses and gives Stability, the seal stops a hazard zone (and pays for it), the carpet protects from one, a
// dodge across a zone edge gives a shield, Cancel stops an attack that is winding up, Closed Protocol shields and breaks
// decoys.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AbilitySystem/Attributes/HealthSet_AF.h"
#include "AbilitySystem/Attributes/ResourceSet_AF.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Characters/CharacterData_AF.h"
#include "Characters/EnemyCharacter_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Characters/StatusEffectsComponent_AF.h"
#include "Core/GameMode_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Heroes/Callisto/CallistoCharacter_AF.h"
#include "Heroes/Zart/ZartCharacter_AF.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "World/CallistoBanner_AF.h"
#include "World/StatusZone_AF.h"
#include "World/ZartGear_AF.h"

namespace CallistoZartTestUtils_AF
{
	/** Values shared between the latent steps. */
	struct FCallistoZartState
	{
		TArray<TWeakObjectPtr<AEnemyCharacter_AF>> Workers;
		TWeakObjectPtr<AEnemyCharacter_AF> Herald;
		TWeakObjectPtr<AStatusZone_AF> Zone;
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

	static AHeroCharacter_AF* GetHero()
	{
		UWorld* World = GetPlayWorld();
		APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
		return PlayerController ? Cast<AHeroCharacter_AF>(PlayerController->GetPawn()) : nullptr;
	}

	/** Switches the player to the hero of a blueprint (as a pedestal does). */
	static void SwitchTo(const TCHAR* BlueprintPath)
	{
		UWorld* World = GetPlayWorld();
		AGameMode_AF* GameMode = World ? World->GetAuthGameMode<AGameMode_AF>() : nullptr;
		UClass* HeroClass = LoadClass<AHeroCharacter_AF>(nullptr, BlueprintPath);
		if (GameMode && HeroClass && GetHero())
		{
			GameMode->SwitchHero(GetHero(), HeroClass, true);
		}
	}

	/** Puts a character on the ground at the spot + (X, Y), facing Yaw. */
	static void PutAt(ACharacterBase_AF* Character, float X, float Y, float Yaw)
	{
		if (Character)
		{
			Character->SetActorLocationAndRotation(Spot + FVector(X, Y, Character->GetSimpleCollisionHalfHeight() + 20.0f), FRotator(0.0f, Yaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
			Character->GetCharacterMovement()->StopMovementImmediately();
		}
	}

	/** The hero at the spot looking along +X (the camera too: abilities face the camera). */
	static void PlaceHero(AHeroCharacter_AF* Hero)
	{
		PutAt(Hero, 0.0f, 0.0f, 0.0f);
		Hero->GetController()->SetControlRotation(FRotator(-5.0f, 0.0f, 0.0f));
	}

	/** Turns the camera so the crosshair rests on Target. */
	static void AimAt(AHeroCharacter_AF* Hero, const AActor* Target)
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
	static void Press(AHeroCharacter_AF* Hero, const FGameplayTag& InputTag)
	{
		Hero->GetELAbilitySystem()->AbilityInputTagPressed(InputTag);
		Hero->GetELAbilitySystem()->AbilityInputTagReleased(InputTag);
	}

	static void SetAttribute(ACharacterBase_AF* Character, const FGameplayAttribute& Attribute, float Value)
	{
		Character->GetAbilitySystemComponent()->SetNumericAttributeBase(Attribute, Value);
	}

	/** Full health and posture. */
	static void Refresh(ACharacterBase_AF* Character)
	{
		if (Character)
		{
			SetAttribute(Character, UHealthSet_AF::GetHealthAttribute(), Character->GetMaxHealth());
			SetAttribute(Character, UHealthSet_AF::GetPostureAttribute(), Character->GetMaxPosture());
		}
	}

	/** The cooldowns of the hero are gone (each check starts ready). */
	static void ClearCooldowns(AHeroCharacter_AF* Hero)
	{
		Hero->GetAbilitySystemComponent()->RemoveActiveEffects(FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(GameplayTags_AF::Cooldown)));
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

using namespace CallistoZartTestUtils_AF;

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FCallistoZartStep_AF, TFunction<void()>, Step);
bool FCallistoZartStep_AF::Update()
{
	Step();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCallistoZartTest_AF, "Afterform.Map.CallistoZart",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCallistoZartTest_AF::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_TestArena")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));

	TSharedPtr<FCallistoZartState> State = MakeShared<FCallistoZartState>();
	auto Step = [this](TFunction<void()> Function) { ADD_LATENT_AUTOMATION_COMMAND(FCallistoZartStep_AF(MoveTemp(Function))); };
	auto Wait = [this](float Seconds) { ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(Seconds)); };

	// The enemies stand still; Callisto takes the field.
	Step([this, State]()
	{
		for (TActorIterator<AEnemyCharacter_AF> It(GetPlayWorld()); It; ++It)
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
		SwitchTo(TEXT("/Game/Afterform/Blueprints/Characters/BP_HeroCallisto.BP_HeroCallisto_C"));
	});
	Wait(0.5f);

	// ---------- Callisto ----------
	Step([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!TestTrue(TEXT("Callisto is playing"), Hero && Hero->IsA<ACallistoCharacter_AF>()) || State->Workers.Num() < 3)
		{
			return;
		}
		PlaceHero(Hero);
		SetAttribute(Hero, UResourceSet_AF::GetResourceAttribute(), 0.0f);
		PutAt(State->Workers[0].Get(), 600.0f, 0.0f, 180.0f);
		Refresh(State->Workers[0].Get());
		PutAt(State->Workers[1].Get(), 2000.0f, 1500.0f, 180.0f);
		PutAt(State->Workers[2].Get(), 2000.0f, -1500.0f, 180.0f);
		PutAt(State->Herald.Get(), -2000.0f, 2000.0f, 0.0f);
		Press(Hero, GameplayTags_AF::InputTagAttackPrimary);
	});
	Wait(0.7f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Target = State->Workers[0].Get();
		if (!Hero || !Target)
		{
			return;
		}
		TestTrue(TEXT("The first thrust names the Command Target"), Target->HasGameplayTag(GameplayTags_AF::StateCommandTarget));
		Press(Hero, GameplayTags_AF::InputTagAttackPrimary);
	});
	Wait(0.8f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Target = State->Workers[0].Get();
		if (!Hero || !Target)
		{
			return;
		}
		TestTrue(FString::Printf(TEXT("Hits on the Target earn Command (%.0f)"), Hero->GetResource()), Hero->GetResource() >= 1.0f);

		// Hold LMB: Jata from 8 m.
		PlaceHero(Hero);
		PutAt(Target, 800.0f, 0.0f, 180.0f);
		Press(Hero, GameplayTags_AF::InputTagAttackHeavy);
	});
	Wait(0.6f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Target = State->Workers[0].Get();
		if (!Hero || !Target)
		{
			return;
		}
		TestTrue(TEXT("Jata opens a window on the Target"), Target->HasGameplayTag(GameplayTags_AF::StateCommandWindow));
		TestTrue(FString::Printf(TEXT("...lunging at it (%.0f cm)"), Hero->GetActorLocation().X - Spot.X), Hero->GetActorLocation().X - Spot.X > 150.0f);

		// C: Order Assault with one charge.
		PlaceHero(Hero);
		SetAttribute(Hero, UResourceSet_AF::GetResourceAttribute(), 1.0f);
		Press(Hero, GameplayTags_AF::InputTagSpecial);
	});
	Wait(0.6f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		TestTrue(TEXT("Order Assault reaches Callisto himself"), Hero->HasGameplayTag(GameplayTags_AF::StateOrderAssault));
		TestEqual(TEXT("...for one charge"), Hero->GetResource(), 0.0f);

		// Firo: the same order again with no charges left is free.
		ClearCooldowns(Hero);
		Press(Hero, GameplayTags_AF::InputTagSpecial);
	});
	Wait(0.6f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		TestTrue(TEXT("Firo repeats the order for free"), Hero->GetELAbilitySystem()->GetCooldownRemaining(GameplayTags_AF::CooldownSkillC) > 0.0f);
		// The next one is not free again.
		ClearCooldowns(Hero);
		Press(Hero, GameplayTags_AF::InputTagSpecial);
	});
	Wait(0.6f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Next = State->Workers[1].Get();
		if (!Hero || !Next)
		{
			return;
		}
		TestTrue(TEXT("...only once"), Hero->GetELAbilitySystem()->GetCooldownRemaining(GameplayTags_AF::CooldownSkillC) <= 0.0f);

		// Q: Order Target moves the mark to the enemy under the crosshair.
		PlaceHero(Hero);
		SetAttribute(Hero, UResourceSet_AF::GetResourceAttribute(), 1.0f);
		PutAt(State->Workers[0].Get(), -2000.0f, -2000.0f, 0.0f);
		PutAt(Next, 1400.0f, 0.0f, 180.0f);
		AimAt(Hero, Next);
	});
	Wait(0.15f);
	Step([State]()
	{
		if (AHeroCharacter_AF* Hero = GetHero())
		{
			AimAt(Hero, State->Workers[1].Get());
			Press(Hero, GameplayTags_AF::InputTagAbilityTwo);
		}
	});
	Wait(0.5f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Next = State->Workers[1].Get();
		AEnemyCharacter_AF* Old = State->Workers[0].Get();
		if (!Hero || !Next)
		{
			return;
		}
		TestTrue(TEXT("Order Target names the enemy under the crosshair"), Next->HasGameplayTag(GameplayTags_AF::StateCommandTarget));
		TestTrue(TEXT("...and the old Target is free"), !Old || !Old->HasGameplayTag(GameplayTags_AF::StateCommandTarget));

		// X: the banner marks the enemy near it.
		PlaceHero(Hero);
		PutAt(Next, 800.0f, 0.0f, 180.0f);
		Press(Hero, GameplayTags_AF::InputTagAbilityThree);
	});
	Wait(1.2f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Next = State->Workers[1].Get();
		if (!Hero || !Next)
		{
			return;
		}
		TestEqual(TEXT("Morf stands"), CountActors<ACallistoBanner_AF>(), 1);
		TestTrue(TEXT("...the enemy near it is marked"), Next->HasGameplayTag(GameplayTags_AF::StateMarked));
		TestTrue(TEXT("...and allies are under it"), Hero->HasGameplayTag(GameplayTags_AF::StateUnderBanner));

		// Z: Archive of War repeats the last orders stronger.
		Hero->GetAbilitySystemComponent()->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(GameplayTags_AF::StateOrderAssault));
		SetAttribute(Hero, UResourceSet_AF::GetUltimateChargeAttribute(), Hero->GetMaxUltimateCharge());
		Press(Hero, GameplayTags_AF::InputTagUltimate);
	});
	Wait(0.5f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		TestTrue(TEXT("Archive of War awakens"), Hero->HasGameplayTag(GameplayTags_AF::StateAwakeningArchiveOfWar));
		TestTrue(TEXT("...and repeats the Assault"), Hero->HasGameplayTag(GameplayTags_AF::StateOrderAssault));
		TestTrue(TEXT("...stronger"), Hero->HasGameplayTag(GameplayTags_AF::StateOrderEmpowered));
		SwitchTo(TEXT("/Game/Afterform/Blueprints/Characters/BP_HeroZart.BP_HeroZart_C"));
	});
	Wait(0.5f);

	// ---------- Zart ----------
	Step([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Target = State->Workers[1].Get();
		if (!TestTrue(TEXT("Zart is playing"), Hero && Hero->IsA<AZartCharacter_AF>()) || !Target)
		{
			return;
		}
		TestFalse(TEXT("Callisto's orders do not follow into the next hero"), Hero->HasGameplayTag(GameplayTags_AF::StateOrderAssault));
		// LMB three times: the third strike stabilizes.
		PlaceHero(Hero);
		PutAt(Target, 600.0f, 0.0f, 180.0f);
		Refresh(Target);
		SetAttribute(Hero, UResourceSet_AF::GetResourceAttribute(), 0.0f);
	});
	for (int32 Strike = 0; Strike < 3; ++Strike)
	{
		Step([]()
		{
			if (AHeroCharacter_AF* Hero = GetHero())
			{
				Press(Hero, GameplayTags_AF::InputTagAttackPrimary);
			}
		});
		// Pressed while the blow before it lasts: the combo goes on.
		Wait(0.35f);
	}
	Wait(0.9f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Target = State->Workers[1].Get();
		if (!Hero || !Target)
		{
			return;
		}
		TestTrue(TEXT("The third strike of Nori stabilizes the enemy"), Target->HasGameplayTag(GameplayTags_AF::StateStabilized));
		PutAt(Target, 2000.0f, 1500.0f, 180.0f);

		// Hold LMB: the slam takes Shock and Poison off and pays for them.
		SetAttribute(Hero, UResourceSet_AF::GetResourceAttribute(), 0.0f);
		Hero->GetStatusEffects()->AddBuildup(EStatusEffect_AF::Shock, 120.0f, nullptr);
		Hero->GetStatusEffects()->AddBuildup(EStatusEffect_AF::Poison, 120.0f, nullptr);
		TestTrue(TEXT("Zart carries two effects"), Hero->GetStatusEffects()->GetEffectTier(EStatusEffect_AF::Poison) > 0 && Hero->GetStatusEffects()->GetEffectTier(EStatusEffect_AF::Shock) > 0);
	});
	Wait(1.3f);
	Step([]()
	{
		if (AHeroCharacter_AF* Hero = GetHero())
		{
			Press(Hero, GameplayTags_AF::InputTagAttackHeavy);
		}
	});
	Wait(1.2f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		TestEqual(TEXT("The slam cleanses Poison"), Hero->GetStatusEffects()->GetEffectTier(EStatusEffect_AF::Poison), 0);
		TestEqual(TEXT("...and Shock"), Hero->GetStatusEffects()->GetEffectTier(EStatusEffect_AF::Shock), 0);
		TestTrue(FString::Printf(TEXT("...each one gives Stability (%.0f)"), Hero->GetResource()), Hero->GetResource() >= 2.0f);

		// X: a hazard zone 12 m ahead, the seal on it. The hero stands in a second copy of it to feel it first.
		PlaceHero(Hero);
		Refresh(Hero);
		Hero->GetController()->SetControlRotation(FRotator(-14.0f, 0.0f, 0.0f));
		const FVector Center = Spot + FVector(0.0f, 0.0f, 4.0f);
		const FTransform Transform(FRotator::ZeroRotator, Center);
		if (AStatusZone_AF* Zone = GetPlayWorld()->SpawnActorDeferred<AStatusZone_AF>(AStatusZone_AF::StaticClass(), Transform))
		{
			Zone->Effect = EStatusEffect_AF::Poison;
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
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		const float Buildup = Hero->GetStatusEffects()->GetBuildup(EStatusEffect_AF::Poison);
		TestTrue(FString::Printf(TEXT("The zone poisons the hero standing in it (%.0f)"), Buildup), Buildup > 20.0f);

		// Q: on the carpet the same zone does nothing.
		Hero->GetStatusEffects()->ClearEffect(EStatusEffect_AF::Poison);
		Press(Hero, GameplayTags_AF::InputTagAbilityTwo);
	});
	Wait(1.0f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		TestEqual(TEXT("The carpet lies on the ground"), CountActors<AZartCarpet_AF>(), 1);
		TestTrue(TEXT("...Zart on it is safe"), Hero->HasGameplayTag(GameplayTags_AF::StateSafePassage));
		Hero->GetStatusEffects()->ClearEffect(EStatusEffect_AF::Poison);
		State->ResourceBefore = Hero->GetResource();
	});
	Wait(0.5f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		TestTrue(TEXT("...the zone does nothing to him"), Hero->GetStatusEffects()->GetBuildup(EStatusEffect_AF::Poison) < 1.0f);

		// X: the seal holds the zone down. The camera looks down at the feet.
		for (TActorIterator<AZartCarpet_AF> It(GetPlayWorld()); It; ++It)
		{
			It->Destroy();
		}
		PlaceHero(Hero);
		Hero->GetController()->SetControlRotation(FRotator(-65.0f, 0.0f, 0.0f));
	});
	Wait(0.6f);
	Step([]()
	{
		if (AHeroCharacter_AF* Hero = GetHero())
		{
			Press(Hero, GameplayTags_AF::InputTagAbilityThree);
		}
	});
	Wait(1.0f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AStatusZone_AF* Zone = State->Zone.Get();
		if (!Hero || !Zone)
		{
			return;
		}
		const AZartSeal_AF* Seal = TActorIterator<AZartSeal_AF>(GetPlayWorld()) ? *TActorIterator<AZartSeal_AF>(GetPlayWorld()) : nullptr;
		if (TestNotNull(TEXT("The seal is laid"), Seal))
		{
			AddInfo(FString::Printf(TEXT("Seal at %s"), *Seal->GetActorLocation().ToString()));
		}
		TestTrue(TEXT("...it holds the zone down"), AZartSeal_AF::SuppressesZone(Zone));
		TestTrue(FString::Printf(TEXT("...and pays Stability (%.0f, was %.0f)"), Hero->GetResource(), State->ResourceBefore), Hero->GetResource() >= State->ResourceBefore + 1.0f);
		TestTrue(TEXT("...the hero inside is sealed"), Hero->HasGameplayTag(GameplayTags_AF::StateSealed));
		Hero->GetStatusEffects()->ClearEffect(EStatusEffect_AF::Poison);
	});
	Wait(0.4f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		TestTrue(TEXT("...and the zone does nothing"), Hero->GetStatusEffects()->GetBuildup(EStatusEffect_AF::Poison) < 1.0f);
		for (TActorIterator<AZartSeal_AF> It(GetPlayWorld()); It; ++It)
		{
			It->Destroy();
		}

		// E: a dodge from inside the zone to outside gives the shield.
		Hero->GetStatusEffects()->ClearEffect(EStatusEffect_AF::Poison);
		PlaceHero(Hero);
		ClearCooldowns(Hero);
		Press(Hero, GameplayTags_AF::InputTagAbilityOne);
	});
	Wait(0.25f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		TestTrue(TEXT("A dodge across the zone's edge gives a shield"), Hero->HasGameplayTag(GameplayTags_AF::StateErrorStep));
		if (State->Zone.IsValid())
		{
			State->Zone->Destroy();
		}
	});
	Wait(0.6f);

	// C: Cancel stops a Herald's attack in its windup.
	Step([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Herald = State->Herald.Get();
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
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Herald = State->Herald.Get();
		if (!Hero || !Herald)
		{
			return;
		}
		AimAt(Hero, Herald);
		SetAttribute(Hero, UResourceSet_AF::GetResourceAttribute(), 3.0f);
		Herald->SetCombatTarget(Hero);
		TestTrue(TEXT("The Herald starts an attack"), Herald->TryStartAttack(0));
	});
	Wait(0.15f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Herald = State->Herald.Get();
		if (!Hero || !Herald)
		{
			return;
		}
		TestTrue(TEXT("...it is winding up"), Herald->HasGameplayTag(GameplayTags_AF::StateTelegraphing));
		Press(Hero, GameplayTags_AF::InputTagSpecial);
	});
	Wait(0.25f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Herald = State->Herald.Get();
		if (!Hero || !Herald)
		{
			return;
		}
		TestFalse(TEXT("Cancel stops the attack"), Herald->HasGameplayTag(GameplayTags_AF::StateTelegraphing));
		TestEqual(TEXT("...for 2 Stability"), Hero->GetResource(), 1.0f);
		State->HealthBefore = Hero->GetHealth();

		// Z: Closed Protocol shields and breaks a decoy.
		AEnemyCharacter_AF* Decoy = State->Workers[2].Get();
		if (Decoy)
		{
			Decoy->SetDecoy();
			PutAt(Decoy, 500.0f, 700.0f, 180.0f);
		}
		PutAt(Herald, -2000.0f, 2000.0f, 0.0f);
		SetAttribute(Hero, UResourceSet_AF::GetUltimateChargeAttribute(), Hero->GetMaxUltimateCharge());
		Press(Hero, GameplayTags_AF::InputTagUltimate);
	});
	Wait(0.6f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		AEnemyCharacter_AF* Decoy = State->Workers[2].Get();
		TestTrue(TEXT("Closed Protocol awakens"), Hero->HasGameplayTag(GameplayTags_AF::StateAwakeningClosedProtocol));
		TestTrue(TEXT("...the hero inside is shielded"), Hero->HasGameplayTag(GameplayTags_AF::StateClosedProtocol));
		TestTrue(TEXT("...and the decoy inside breaks"), !Decoy || !Decoy->IsAlive());
	});

	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
