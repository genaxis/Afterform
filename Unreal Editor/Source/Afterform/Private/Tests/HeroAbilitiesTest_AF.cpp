// Hans's and Gwil's active abilities (Q, X, C) and Awakenings (Z) in Play In Editor (prototype kit, GDD 18.2 / 18.3):
// Anvil Strike lunges and adds Fracture, three stacks crack the armor (+25%), Sundering spends Resolve on a blow around
// Hans, Stand on the Bridge blocks from behind (first blow perfect), Grace of the Fall binds enemies in a chain zone;
// Ebb leaps back and slows, Dexo's volley hits the marked enemy, the Coral Snare roots and marks, Constellation Kasken
// carries damage between marked enemies. The ultimate charge fills from hits.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AbilitySystem/Attributes/HealthSet_AF.h"
#include "AbilitySystem/Attributes/ResourceSet_AF.h"
#include "AbilitySystem/Effects/GameplayEffects_AF.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Characters/CharacterData_AF.h"
#include "Characters/EnemyCharacter_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Core/GameMode_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "World/ChainZone_AF.h"
#include "World/SnareTrap_AF.h"

namespace HeroAbilitiesTestUtils_AF
{
	/** Values shared between the latent steps. */
	struct FAbilitiesTestState
	{
		TArray<TWeakObjectPtr<AEnemyCharacter_AF>> Workers;
		TArray<TWeakObjectPtr<AEnemyCharacter_AF>> Runners;
		TWeakObjectPtr<AEnemyCharacter_AF> Herald;
		TWeakObjectPtr<AEnemyCharacter_AF> Overseer;
		TWeakObjectPtr<AEnemyCharacter_AF> Executioner;
		FVector HeroStart = FVector::ZeroVector;
		float HealthBefore = 0.0f;
		float OtherHealthBefore = 0.0f;
		float FirstLoss = 0.0f;
	};

	/** Free ground in the south-east of the arena where every check happens. */
	static const FVector Spot(6000.0f, -6000.0f, 0.0f);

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

	static TArray<AEnemyCharacter_AF*> FindAllByCode(const TCHAR* Code)
	{
		TArray<AEnemyCharacter_AF*> Result;
		for (TActorIterator<AEnemyCharacter_AF> It(GetPlayWorld()); It; ++It)
		{
			if (It->IsAlive() && It->GetEnemyData() && It->GetEnemyData()->EnemyCode == Code)
			{
				Result.Add(*It);
			}
		}
		return Result;
	}

	/** Puts a character on the ground at Location + (X, Y), facing Yaw. */
	static void PutAt(ACharacterBase_AF* Character, float X, float Y, float Yaw)
	{
		Character->SetActorLocationAndRotation(Spot + FVector(X, Y, Character->GetSimpleCollisionHalfHeight() + 20.0f), FRotator(0.0f, Yaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
		Character->GetCharacterMovement()->StopMovementImmediately();
	}

	/** The hero at the spot looking along +X (the camera too: abilities face the camera). */
	static void PlaceHero(AHeroCharacter_AF* Hero, float X = 0.0f, float Y = 0.0f)
	{
		PutAt(Hero, X, Y, 0.0f);
		Hero->GetController()->SetControlRotation(FRotator(-5.0f, 0.0f, 0.0f));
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

	static float GetAttribute(const ACharacterBase_AF* Character, const FGameplayAttribute& Attribute)
	{
		bool bFound = false;
		return Character->GetAbilitySystemComponent()->GetGameplayAttributeValue(Attribute, bFound);
	}

	/** A plain hit with no posture damage from Source on Target; Origin tells the block where it came from. */
	static void Hit(ACharacterBase_AF* Source, ACharacterBase_AF* Target, float Damage, bool bThroughHitReport = false)
	{
		UAbilitySystemComponent_AF* SourceAbilitySystem = Source ? Source->GetELAbilitySystem() : nullptr;
		if (!SourceAbilitySystem || !Target)
		{
			return;
		}
		FGameplayEffectContextHandle Context = SourceAbilitySystem->MakeEffectContext();
		Context.AddInstigator(Source, Source);
		Context.AddOrigin(Source->GetActorLocation());
		FGameplayEffectSpecHandle Spec = SourceAbilitySystem->MakeOutgoingSpec(UDamageEffect_AF::StaticClass(), 1.0f, Context);
		Spec.Data->SetSetByCallerMagnitude(GameplayTags_AF::DataDamage, Damage);
		Spec.Data->SetSetByCallerMagnitude(GameplayTags_AF::DataPosture, 0.0f);
		if (bThroughHitReport)
		{
			SourceAbilitySystem->ApplyHitSpecToTarget(*Spec.Data.Get(), Target->GetAbilitySystemComponent(), false);
		}
		else
		{
			SourceAbilitySystem->ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), Target->GetAbilitySystemComponent());
		}
	}

	static void Heal(ACharacterBase_AF* Character)
	{
		SetAttribute(Character, UHealthSet_AF::GetHealthAttribute(), Character->GetMaxHealth());
		SetAttribute(Character, UHealthSet_AF::GetPostureAttribute(), Character->GetMaxPosture());
	}
}

using namespace HeroAbilitiesTestUtils_AF;

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FAbilitiesStep_AF, TFunction<void()>, Step);
bool FAbilitiesStep_AF::Update()
{
	Step();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroAbilitiesTest_AF, "Afterform.Map.HeroAbilities",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroAbilitiesTest_AF::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_TestArena")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));

	TSharedPtr<FAbilitiesTestState> State = MakeShared<FAbilitiesTestState>();
	auto Step = [this](TFunction<void()> Function) { ADD_LATENT_AUTOMATION_COMMAND(FAbilitiesStep_AF(MoveTemp(Function))); };
	auto Wait = [this](float Seconds) { ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(Seconds)); };

	// The kits: every slot has an ability; the enemies stand still.
	Step([this, State]()
	{
		AHeroCharacter_AF* Hans = GetHero();
		if (!TestNotNull(TEXT("Hans is playing"), Hans))
		{
			return;
		}
		for (const FGameplayTag& InputTag : TArray<FGameplayTag>{ GameplayTags_AF::InputTagAbilityTwo.GetTag(), GameplayTags_AF::InputTagAbilityThree.GetTag(), GameplayTags_AF::InputTagSpecial.GetTag(), GameplayTags_AF::InputTagUltimate.GetTag() })
		{
			TestNotNull(FString::Printf(TEXT("Hans has an ability on %s"), *InputTag.ToString()), Hans->GetELAbilitySystem()->FindAbilitySpecByInputTag(InputTag));
		}
		for (TActorIterator<AEnemyCharacter_AF> It(GetPlayWorld()); It; ++It)
		{
			if (AController* AIController = It->GetController())
			{
				AIController->UnPossess();
			}
		}
		for (AEnemyCharacter_AF* Enemy : FindAllByCode(TEXT("ENEMY_001")))
		{
			State->Workers.Add(Enemy);
		}
		for (AEnemyCharacter_AF* Enemy : FindAllByCode(TEXT("ENEMY_003")))
		{
			State->Runners.Add(Enemy);
		}
		const TArray<AEnemyCharacter_AF*> Heralds = FindAllByCode(TEXT("ELITE_001"));
		const TArray<AEnemyCharacter_AF*> Overseers = FindAllByCode(TEXT("ENEMY_005"));
		const TArray<AEnemyCharacter_AF*> Executioners = FindAllByCode(TEXT("ELITEENEMY_4"));
		TestTrue(TEXT("Enough enemies for the checks"), State->Workers.Num() >= 3 && State->Runners.Num() >= 2 && Heralds.Num() > 0 && Overseers.Num() > 0 && Executioners.Num() > 0);
		if (Heralds.Num() == 0 || Overseers.Num() == 0 || Executioners.Num() == 0 || State->Workers.Num() < 3 || State->Runners.Num() < 2)
		{
			return;
		}
		State->Herald = Heralds[0];
		State->Overseer = Overseers[0];
		State->Executioner = Executioners[0];

		// Q - Anvil Strike: an enemy 7 m ahead.
		PlaceHero(Hans);
		SetAttribute(Hans, UResourceSet_AF::GetUltimateChargeAttribute(), 0.0f);
		AEnemyCharacter_AF* Worker = State->Workers[0].Get();
		PutAt(Worker, 700.0f, 0.0f, 180.0f);
		State->HeroStart = Hans->GetActorLocation();
		State->HealthBefore = Worker->GetHealth();
		Press(Hans, GameplayTags_AF::InputTagAbilityTwo);
	});
	Wait(0.9f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Hans = GetHero();
		AEnemyCharacter_AF* Worker = State->Workers.Num() > 0 ? State->Workers[0].Get() : nullptr;
		AEnemyCharacter_AF* Herald = State->Herald.Get();
		if (!Hans || !Worker || !Herald)
		{
			return;
		}
		const float Lunge = Hans->GetActorLocation().X - State->HeroStart.X;
		TestTrue(FString::Printf(TEXT("Anvil Strike lunges forward (%.0f cm)"), Lunge), Lunge > 250.0f);
		TestTrue(FString::Printf(TEXT("Anvil Strike hits (%.0f -> %.0f)"), State->HealthBefore, Worker->GetHealth()), Worker->GetHealth() < State->HealthBefore);
		TestEqual(TEXT("...and adds one Fracture"), Worker->GetFractureStacks(), 1);
		TestTrue(TEXT("Q is on cooldown"), Hans->GetELAbilitySystem()->GetCooldownRemaining(GameplayTags_AF::CooldownSkillQ) > 5.0f);
		TestTrue(FString::Printf(TEXT("The hit filled the ultimate charge (%.1f)"), Hans->GetUltimateCharge()), Hans->GetUltimateCharge() > 5.0f);
		const UAbilitySystemComponent_AF::FAbilityFeedback_AF& Used = Hans->GetELAbilitySystem()->GetLastAbilityFeedback();
		TestTrue(FString::Printf(TEXT("The HUD names the skill that started (%s)"), *Used.Text.ToString()),
			Used.InputTag == GameplayTags_AF::InputTagAbilityTwo && !Used.bRefused && Used.Text.ToString() == TEXT("Anvil Strike"));

		// Fracture x3 = Carapace Crack: hits deal 25% more.
		Heal(Herald);
		const float Before = Herald->GetHealth();
		Hit(Hans, Herald, 20.0f);
		State->FirstLoss = Before - Herald->GetHealth();
		Herald->AddFracture(3);
		TestTrue(TEXT("Three Fracture stacks crack the armor"), Herald->HasGameplayTag(GameplayTags_AF::StateCarapaceCrack));
		const float CrackedBefore = Herald->GetHealth();
		Hit(Hans, Herald, 20.0f);
		const float CrackedLoss = CrackedBefore - Herald->GetHealth();
		TestTrue(FString::Printf(TEXT("Carapace Crack: +25%% damage (%.1f vs %.1f)"), CrackedLoss, State->FirstLoss),
			State->FirstLoss > 0.0f && FMath::IsNearlyEqual(CrackedLoss / State->FirstLoss, 1.25f, 0.02f));

		// Q again while it cools down: the HUD says why nothing happened.
		Press(Hans, GameplayTags_AF::InputTagAbilityTwo);
	});
	Wait(0.2f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Hans = GetHero();
		if (!Hans || !State->Overseer.IsValid() || !State->Executioner.IsValid())
		{
			return;
		}
		const UAbilitySystemComponent_AF::FAbilityFeedback_AF& Refused = Hans->GetELAbilitySystem()->GetLastAbilityFeedback();
		TestTrue(FString::Printf(TEXT("A press during the cooldown is refused with the time left (%s)"), *Refused.Text.ToString()),
			Refused.bRefused && Refused.Text.ToString().Contains(TEXT("ready in")));

		// C - Sundering: 80 Resolve, two enemies around Hans.
		AEnemyCharacter_AF* Overseer = State->Overseer.Get();
		AEnemyCharacter_AF* Executioner = State->Executioner.Get();
		PlaceHero(Hans);
		PutAt(Overseer, 0.0f, 500.0f, -90.0f);
		PutAt(Executioner, 0.0f, -550.0f, 90.0f);
		Heal(Overseer);
		Heal(Executioner);
		State->HealthBefore = Overseer->GetHealth();
		State->OtherHealthBefore = Executioner->GetHealth();
		SetAttribute(Hans, UResourceSet_AF::GetResourceAttribute(), 80.0f);
		Press(Hans, GameplayTags_AF::InputTagSpecial);
	});
	Wait(1.4f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Hans = GetHero();
		AEnemyCharacter_AF* Overseer = State->Overseer.Get();
		AEnemyCharacter_AF* Executioner = State->Executioner.Get();
		if (!Hans || !Overseer || !Executioner)
		{
			return;
		}
		// 60 of 80 spent; the two hits give a little back (Resolve from landed blows).
		TestTrue(FString::Printf(TEXT("Sundering spends 60 of 80 Resolve (%.0f left)"), Hans->GetResource()), Hans->GetResource() >= 19.0f && Hans->GetResource() <= 30.0f);
		TestTrue(TEXT("Sundering hits the enemy on one side"), Overseer->GetHealth() < State->HealthBefore);
		TestTrue(TEXT("...and on the other"), Executioner->GetHealth() < State->OtherHealthBefore);
		TestTrue(TEXT("...and adds Fracture"), Overseer->GetFractureStacks() >= 1);

		// X - Stand on the Bridge: the Overseer strikes Hans from behind.
		PlaceHero(Hans);
		PutAt(Overseer, -500.0f, 0.0f, 0.0f);
		Heal(Hans);
		SetAttribute(Hans, UResourceSet_AF::GetResourceAttribute(), 50.0f);
		Press(Hans, GameplayTags_AF::InputTagAbilityThree);
	});
	Wait(0.2f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Hans = GetHero();
		AEnemyCharacter_AF* Overseer = State->Overseer.Get();
		if (!Hans || !Overseer)
		{
			return;
		}
		TestTrue(TEXT("The stance blocks from every side"), Hans->HasGameplayTag(GameplayTags_AF::StateAllRoundGuard));
		TestTrue(FString::Printf(TEXT("The stance costs 25 Resolve (%.0f left)"), Hans->GetResource()), FMath::IsNearlyEqual(Hans->GetResource(), 25.0f, 1.0f));
		const float Before = Hans->GetHealth();
		Hit(Overseer, Hans, 20.0f);
		TestEqual(TEXT("The first blow from behind is a perfect block"), Hans->GetHealth(), Before);
	});
	Wait(0.2f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Hans = GetHero();
		AEnemyCharacter_AF* Overseer = State->Overseer.Get();
		if (!Hans || !Overseer)
		{
			return;
		}
		const float Before = Hans->GetHealth();
		Hit(Overseer, Hans, 20.0f);
		const float Loss = Before - Hans->GetHealth();
		TestTrue(FString::Printf(TEXT("The next blow from behind is blocked (lost %.1f of 20)"), Loss), Loss > 0.0f && Loss < 6.0f);
	});
	Wait(4.0f);

	// Z - Grace of the Fall: a full charge, the chain zone binds the Executioner, Hans's hits add Fracture.
	Step([this, State]()
	{
		AHeroCharacter_AF* Hans = GetHero();
		AEnemyCharacter_AF* Executioner = State->Executioner.Get();
		if (!Hans || !Executioner)
		{
			return;
		}
		PlaceHero(Hans);
		PutAt(Executioner, 450.0f, 0.0f, 180.0f);
		Heal(Executioner);
		SetAttribute(Hans, UResourceSet_AF::GetUltimateChargeAttribute(), 100.0f);
		Press(Hans, GameplayTags_AF::InputTagUltimate);
	});
	Wait(0.3f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Hans = GetHero();
		AEnemyCharacter_AF* Executioner = State->Executioner.Get();
		if (!Hans || !Executioner)
		{
			return;
		}
		TestTrue(TEXT("Grace of the Fall spends the whole charge"), Hans->GetUltimateCharge() < 1.0f);
		TestTrue(TEXT("Hans is Awakened"), Hans->HasGameplayTag(GameplayTags_AF::StateAwakeningChain));
		int32 Zones = 0;
		for (TActorIterator<AChainZone_AF> It(GetPlayWorld()); It; ++It)
		{
			++Zones;
		}
		TestEqual(TEXT("A chain zone lies around Hans"), Zones, 1);
		TestTrue(TEXT("The Executioner is bound by the chains"), Executioner->HasGameplayTag(GameplayTags_AF::StateChainBound));
		TestTrue(TEXT("...and slowed"), Executioner->GetCharacterMovement()->MaxWalkSpeed < Executioner->GetEnemyData()->Attributes.MoveSpeed * 0.8f);
		State->HealthBefore = Executioner->GetFractureStacks();
		Press(Hans, GameplayTags_AF::InputTagAttackPrimary);
	});
	Wait(0.6f);
	Step([this, State]()
	{
		AEnemyCharacter_AF* Executioner = State->Executioner.Get();
		if (!Executioner)
		{
			return;
		}
		TestTrue(FString::Printf(TEXT("In the zone a plain strike of Hans adds Fracture (%d)"), Executioner->GetFractureStacks()),
			Executioner->GetFractureStacks() > static_cast<int32>(State->HealthBefore) || Executioner->HasGameplayTag(GameplayTags_AF::StateCarapaceCrack));

		// Gwil.
		AHeroCharacter_AF* Hans = GetHero();
		AGameMode_AF* GameMode = GetPlayWorld()->GetAuthGameMode<AGameMode_AF>();
		UClass* GwilClass = LoadClass<AHeroCharacter_AF>(nullptr, TEXT("/Game/Afterform/Blueprints/Characters/BP_HeroGwil.BP_HeroGwil_C"));
		AHeroCharacter_AF* Gwil = GameMode && GwilClass && Hans ? GameMode->SwitchHero(Hans, GwilClass, true) : nullptr;
		if (!TestNotNull(TEXT("Switched to Gwil"), Gwil))
		{
			return;
		}
		PutAt(Executioner, 0.0f, 9000.0f, 0.0f);
	});
	Wait(0.5f);

	// Q - Ebb: leap back, the arrow slows the enemy ahead.
	Step([this, State]()
	{
		AHeroCharacter_AF* Gwil = GetHero();
		AEnemyCharacter_AF* Worker = State->Workers.Num() > 1 ? State->Workers[1].Get() : nullptr;
		if (!Gwil || !Worker)
		{
			return;
		}
		for (const FGameplayTag& InputTag : TArray<FGameplayTag>{ GameplayTags_AF::InputTagAbilityTwo.GetTag(), GameplayTags_AF::InputTagAbilityThree.GetTag(), GameplayTags_AF::InputTagSpecial.GetTag(), GameplayTags_AF::InputTagUltimate.GetTag() })
		{
			TestNotNull(FString::Printf(TEXT("Gwil has an ability on %s"), *InputTag.ToString()), Gwil->GetELAbilitySystem()->FindAbilitySpecByInputTag(InputTag));
		}
		// 25 m north of the spot: the arena's stone right behind the spot would stop the leap back (and the arrow).
		PlaceHero(Gwil, 0.0f, 2500.0f);
		PutAt(Worker, 2200.0f, 2500.0f, 180.0f);
	});
	// The camera takes the new look on its next update; Ebb aims with the camera.
	Wait(0.2f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Gwil = GetHero();
		if (Gwil)
		{
			State->HeroStart = Gwil->GetActorLocation();
			Press(Gwil, GameplayTags_AF::InputTagAbilityTwo);
		}
	});
	Wait(0.9f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Gwil = GetHero();
		AEnemyCharacter_AF* Worker = State->Workers.Num() > 1 ? State->Workers[1].Get() : nullptr;
		AEnemyCharacter_AF* Herald = State->Herald.Get();
		if (!Gwil || !Worker || !Herald)
		{
			return;
		}
		const float Leap = State->HeroStart.X - Gwil->GetActorLocation().X;
		TestTrue(FString::Printf(TEXT("Ebb leaps back (%.0f cm)"), Leap), Leap > 400.0f);
		TestTrue(TEXT("The Ebb arrow slows the enemy"), Worker->HasGameplayTag(GameplayTags_AF::StateSlowed));

		// X - Dexo Volley at the marked Herald.
		PlaceHero(Gwil);
		PutAt(Worker, 0.0f, 9000.0f, 0.0f);
		PutAt(Herald, 2500.0f, 600.0f, 180.0f);
		Heal(Herald);
		Herald->GetELAbilitySystem()->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateMarked), 10.0f, true);
		State->HealthBefore = Herald->GetHealth();
		SetAttribute(Gwil, UResourceSet_AF::GetResourceAttribute(), 60.0f);
		Press(Gwil, GameplayTags_AF::InputTagAbilityThree);
	});
	Wait(3.8f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Gwil = GetHero();
		AEnemyCharacter_AF* Herald = State->Herald.Get();
		AEnemyCharacter_AF* Worker = State->Workers.Num() > 2 ? State->Workers[2].Get() : nullptr;
		if (!Gwil || !Herald || !Worker)
		{
			return;
		}
		const float Loss = State->HealthBefore - Herald->GetHealth();
		TestTrue(FString::Printf(TEXT("Dexo's arrows hit the marked Herald (lost %.1f)"), Loss), Loss >= 8.0f);
		TestTrue(TEXT("X is on cooldown"), Gwil->GetELAbilitySystem()->GetCooldownRemaining(GameplayTags_AF::CooldownSkillX) > 0.0f);

		// C - Coral Snare in front of Gwil.
		PutAt(Herald, 0.0f, 9500.0f, 0.0f);
		PlaceHero(Gwil);
		SetAttribute(Gwil, UResourceSet_AF::GetResourceAttribute(), 30.0f);
		Press(Gwil, GameplayTags_AF::InputTagSpecial);
	});
	Wait(0.7f);
	Step([this, State]()
	{
		AEnemyCharacter_AF* Worker = State->Workers.Num() > 2 ? State->Workers[2].Get() : nullptr;
		ASnareTrap_AF* Trap = nullptr;
		for (TActorIterator<ASnareTrap_AF> It(GetPlayWorld()); It; ++It)
		{
			Trap = *It;
		}
		if (!TestNotNull(TEXT("The Coral Snare is set"), Trap) || !Worker)
		{
			return;
		}
		TestTrue(FString::Printf(TEXT("It costs 15 Focus (%.0f left)"), GetHero()->GetResource()), FMath::IsNearlyEqual(GetHero()->GetResource(), 15.0f, 1.0f));
		const FVector TrapSpot = Trap->GetActorLocation() - Spot;
		PutAt(Worker, TrapSpot.X, TrapSpot.Y, 180.0f);
	});
	Wait(0.3f);
	Step([this, State]()
	{
		AEnemyCharacter_AF* Worker = State->Workers.Num() > 2 ? State->Workers[2].Get() : nullptr;
		if (!Worker)
		{
			return;
		}
		TestTrue(TEXT("The snare roots a common enemy"), Worker->HasGameplayTag(GameplayTags_AF::StateRooted));
		TestTrue(TEXT("...and marks it"), Worker->HasGameplayTag(GameplayTags_AF::StateMarked));

		// Z - Constellation Kasken: damage to one marked enemy carries to another.
		AHeroCharacter_AF* Gwil = GetHero();
		AEnemyCharacter_AF* First = State->Runners[0].Get();
		AEnemyCharacter_AF* Second = State->Runners[1].Get();
		if (!Gwil || !First || !Second)
		{
			return;
		}
		PutAt(Worker, 0.0f, 9000.0f, 0.0f);
		PlaceHero(Gwil);
		PutAt(First, 1500.0f, 400.0f, 180.0f);
		PutAt(Second, 1500.0f, -400.0f, 180.0f);
		Heal(First);
		Heal(Second);
		for (AEnemyCharacter_AF* Star : { First, Second })
		{
			Star->GetELAbilitySystem()->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateMarked), 10.0f, true);
		}
		SetAttribute(Gwil, UResourceSet_AF::GetUltimateChargeAttribute(), 100.0f);
		Press(Gwil, GameplayTags_AF::InputTagUltimate);
	});
	Wait(0.3f);
	Step([this, State]()
	{
		AHeroCharacter_AF* Gwil = GetHero();
		AEnemyCharacter_AF* First = State->Runners[0].Get();
		AEnemyCharacter_AF* Second = State->Runners[1].Get();
		if (!Gwil || !First || !Second)
		{
			return;
		}
		TestTrue(TEXT("Gwil is Awakened"), Gwil->HasGameplayTag(GameplayTags_AF::StateAwakeningConstellation));
		TestTrue(TEXT("The Awakening spent the charge"), Gwil->GetUltimateCharge() < 1.0f);
		const float FirstBefore = First->GetHealth();
		const float SecondBefore = Second->GetHealth();
		Hit(Gwil, First, 20.0f, true);
		const float FirstLoss = FirstBefore - First->GetHealth();
		const float SecondLoss = SecondBefore - Second->GetHealth();
		TestTrue(FString::Printf(TEXT("40%% of the damage carries along the line (%.1f of %.1f)"), SecondLoss, FirstLoss),
			FirstLoss > 0.0f && FMath::IsNearlyEqual(SecondLoss, FirstLoss * 0.4f, 0.3f));
		TestTrue(TEXT("No ultimate charge while Awakened"), Gwil->GetUltimateCharge() < 1.0f);
	});

	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
