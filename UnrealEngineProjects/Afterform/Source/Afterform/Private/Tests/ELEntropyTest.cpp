// The Guardian of the Silicon Terraces and the Entropy Engine (GDD 15.9) in Play In Editor:
// - Aspect of Lumar: Lens Without a Center: the pupil (weak point) wanders between spots, projections in phase 2, its
//   domain cuts out the heroes' markers in phase 3;
// - Entropy Engine: the roster on L_ELEntropy; rules of the area (heavy gravity, acceleration) reach the heroes in range;
//   the Paradox Engineer repairs an ally, a hero in the beam turns the repair against it; a Recursive Bit left alone
//   splits; the Core's hearts must stop in their order (a wrong one brings them back); the Inverted Mechanic's repair
//   pylons mend it without protecting it; the Law That Never Existed sets rules when heroes come near.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AbilitySystem/Attributes/ELHealthSet.h"
#include "AbilitySystem/Effects/ELGameplayEffects.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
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
#include "UI/ELStatusCatalog.h"

namespace ELEntropyTestUtils
{
	/** Values shared between the latent steps. */
	struct FEntropyTestState
	{
		TWeakObjectPtr<AELEnemyCharacter> Boss;
		TWeakObjectPtr<AELEnemyCharacter> Other;
		float Health = 0.0f;
		float OtherHealth = 0.0f;
		float Gravity = 0.0f;
		FVector Spot = FVector::ZeroVector;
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

	static AELHeroCharacter* GetHero()
	{
		UWorld* World = GetPlayWorld();
		APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
		return PlayerController ? Cast<AELHeroCharacter>(PlayerController->GetPawn()) : nullptr;
	}

	/** All living enemies with this code (projections and copies included when asked). */
	static TArray<AELEnemyCharacter*> FindAllByCode(const TCHAR* Code, bool bWithDecoys = false)
	{
		TArray<AELEnemyCharacter*> Result;
		for (TActorIterator<AELEnemyCharacter> It(GetPlayWorld()); It; ++It)
		{
			if (It->IsAlive() && !It->IsActorBeingDestroyed() && (bWithDecoys || (!It->IsDecoy() && !It->IsMirrorCopy()))
				&& It->GetEnemyData() && It->GetEnemyData()->EnemyCode == Code)
			{
				Result.Add(*It);
			}
		}
		return Result;
	}

	static AELEnemyCharacter* FindByCode(const TCHAR* Code)
	{
		const TArray<AELEnemyCharacter*> All = FindAllByCode(Code);
		return All.Num() > 0 ? All[0] : nullptr;
	}

	static void StopAllAI()
	{
		for (TActorIterator<AELEnemyCharacter> It(GetPlayWorld()); It; ++It)
		{
			if (AController* AIController = It->GetController())
			{
				AIController->UnPossess();
			}
		}
	}

	/** A plain blow from the hero. */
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

	static FVector FeetOf(const AActor* Actor)
	{
		return Actor->GetActorLocation() - FVector(0.0f, 0.0f, Actor->GetSimpleCollisionHalfHeight());
	}

	/** Puts the hero with its feet on Feet. */
	static void PutHero(const FVector& Feet)
	{
		if (AELHeroCharacter* Hero = GetHero())
		{
			Hero->SetActorLocation(Feet + FVector(0.0f, 0.0f, Hero->GetSimpleCollisionHalfHeight() + 20.0f), false, nullptr, ETeleportType::TeleportPhysics);
			Hero->GetCharacterMovement()->StopMovementImmediately();
		}
	}

	/** Puts the hero Distance cm south of an enemy, on its ground. */
	static void PutHeroNear(const AActor* Enemy, float Distance)
	{
		PutHero(FeetOf(Enemy) - FVector(0.0f, Distance, 0.0f));
	}

	static void ResetHero()
	{
		AELHeroCharacter* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		Hero->GetAbilitySystemComponent()->SetNumericAttributeBase(UELHealthSet::GetHealthAttribute(), Hero->GetMaxHealth());
		for (const EELStatusEffect Effect : UELStatusEffectsComponent::GetHandledEffects())
		{
			Hero->GetStatusEffects()->ClearEffect(Effect);
		}
	}

	static void SetHealthShare(AELEnemyCharacter* Enemy, float Share)
	{
		Enemy->GetAbilitySystemComponent()->SetNumericAttributeBase(UELHealthSet::GetHealthAttribute(), Enemy->GetMaxHealth() * Share);
	}
}

using namespace ELEntropyTestUtils;

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FELEntropyStep, TFunction<void()>, Step);
bool FELEntropyStep::Update()
{
	Step();
	return true;
}

// ---------------------------------------------------------------------------------------------
// The Guardian of the Silicon Terraces.
// ---------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FELGuardianLensTest, "Afterform.Map.GuardianLens",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FELGuardianLensTest::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_ELSilicon")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));
	TSharedPtr<FEntropyTestState> State = MakeShared<FEntropyTestState>();

	ADD_LATENT_AUTOMATION_COMMAND(FELEntropyStep([this, State]()
	{
		StopAllAI();
		AELEnemyCharacter* Lens = FindByCode(TEXT("GUARDIANENEMY_90003"));
		if (!TestNotNull(TEXT("The Lens Without a Center stands over the Terraces"), Lens))
		{
			return;
		}
		State->Boss = Lens;
		TestTrue(TEXT("It counts as a boss"), Lens->IsBoss());
		TestEqual(TEXT("Three phases"), Lens->GetPhaseCount(), 3);
		TestTrue(TEXT("Its pupil wanders from the start"), Lens->GetWeakPointSpot() > 0);
		State->Spot = Lens->GetWeakPointLocation();
		Lens->SetWeakPointSpot(Lens->GetWeakPointSpot() == 1 ? 2 : 1);
		TestFalse(TEXT("Another spot moves the weak point"), Lens->GetWeakPointLocation().Equals(State->Spot, 10.0f));
		SetHealthShare(Lens, 0.6f);
		ResetHero();
		PutHeroNear(Lens, 3000.0f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FELEntropyStep([this, State]()
	{
		AELEnemyCharacter* Lens = State->Boss.Get();
		if (!Lens)
		{
			return;
		}
		TestEqual(TEXT("Below 66%: Many Lenses"), Lens->GetCurrentPhase(), 1);
		const int32 Eyes = FindAllByCode(TEXT("GUARDIANENEMY_90003"), true).Num();
		TestTrue(FString::Printf(TEXT("False eyes stand beside it (%d eyes)"), Eyes), Eyes >= 3);
		SetHealthShare(Lens, 0.3f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FELEntropyStep([this, State]()
	{
		AELEnemyCharacter* Lens = State->Boss.Get();
		AELHeroCharacter* Hero = GetHero();
		if (!Lens || !Hero)
		{
			return;
		}
		TestEqual(TEXT("Below 33%: No Center"), Lens->GetCurrentPhase(), 2);
		TestTrue(TEXT("In its domain the hero's markers are cut out"), Hero->HasGameplayTag(ELGameplayTags::StateRedacted));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

// ---------------------------------------------------------------------------------------------
// The Entropy Engine.
// ---------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FELEntropyEngineTest, "Afterform.Map.EntropyEngine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FELEntropyEngineTest::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_ELEntropy")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));
	TSharedPtr<FEntropyTestState> State = MakeShared<FEntropyTestState>();

	// The roster; the Gear's rules reach the hero.
	ADD_LATENT_AUTOMATION_COMMAND(FELEntropyStep([this, State]()
	{
		StopAllAI();
		const TCHAR* Walkers[] = { TEXT("COMMONENEMY_50034"), TEXT("COMMONENEMY_50035"), TEXT("COMMONENEMY_50036"), TEXT("COMMONENEMY_50037"),
			TEXT("ELITEENEMY_60017"), TEXT("ELITEENEMY_60018"), TEXT("MINIBOSSENEMY_70009") };
		for (const TCHAR* Code : Walkers)
		{
			AELEnemyCharacter* Enemy = FindByCode(Code);
			if (TestNotNull(FString::Printf(TEXT("%s stands in the Engine"), Code), Enemy))
			{
				TestTrue(FString::Printf(TEXT("%s shows its voxel model"), Code), Enemy->HasVoxelModel());
			}
		}
		TestNotNull(TEXT("The Entropy Engine Core stands in its hall"), FindByCode(TEXT("BOSSENEMY_80009")));
		TestNotNull(TEXT("The Law That Never Existed stands at the end"), FindByCode(TEXT("GUARDIANENEMY_90009")));

		AELEnemyCharacter* Gear = FindByCode(TEXT("ELITEENEMY_60017"));
		AELHeroCharacter* Hero = GetHero();
		if (!Gear || !Hero)
		{
			return;
		}
		State->Boss = Gear;
		ResetHero();
		PutHeroNear(Gear, 1500.0f);
		State->Gravity = Hero->GetCharacterMovement()->GravityScale;
		Gear->ForceRules(ELRules::Bit(EELAreaRule::Gravity) | ELRules::Bit(EELAreaRule::Haste));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FELEntropyStep([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		AELEnemyCharacter* Gear = State->Boss.Get();
		if (!Hero || !Gear)
		{
			return;
		}
		TestTrue(TEXT("Heavy gravity holds the hero"), Hero->HasGameplayTag(ELGameplayTags::StateHeavyGravity));
		TestTrue(FString::Printf(TEXT("...and its gravity grew (%.1f -> %.1f)"), State->Gravity, Hero->GetCharacterMovement()->GravityScale),
			Hero->GetCharacterMovement()->GravityScale > State->Gravity * 1.3f);
		TestTrue(TEXT("Acceleration holds the hero"), Hero->HasGameplayTag(ELGameplayTags::StateHaste));
		const uint8 Rules = AELEnemyCharacter::GetRulesAt(Gear->GetWorld(), Hero->GetActorLocation());
		TestTrue(TEXT("The rules are in force where the hero stands"), (Rules & ELRules::Bit(EELAreaRule::Gravity)) != 0);
		// The Paradox Engineer: an ally hurt near it.
		AELEnemyCharacter* Engineer = FindByCode(TEXT("ELITEENEMY_60018"));
		AELEnemyCharacter* Ally = nullptr;
		float Best = 1e9f;
		for (TActorIterator<AELEnemyCharacter> It(Hero->GetWorld()); It && Engineer; ++It)
		{
			const float Distance = FVector::Dist2D(It->GetActorLocation(), Engineer->GetActorLocation());
			if (*It != Engineer && It->IsAlive() && !It->IsBoss() && It->GetEnemyData() && It->GetEnemyData()->RepairAmount <= 0.0f && Distance < Best)
			{
				Best = Distance;
				Ally = *It;
			}
		}
		if (!TestNotNull(TEXT("The Paradox Engineer"), Engineer) || !TestNotNull(TEXT("...with an ally near it"), Ally))
		{
			return;
		}
		Gear->ForceRules(0);
		State->Boss = Engineer;
		State->Other = Ally;
		Ally->SetActorLocation(Engineer->GetActorLocation() + FVector(1200.0f, 0.0f, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
		SetHealthShare(Ally, 0.4f);
		State->OtherHealth = Ally->GetHealth();
		PutHeroNear(Engineer, 2500.0f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.6f));
	ADD_LATENT_AUTOMATION_COMMAND(FELEntropyStep([this, State]()
	{
		AELEnemyCharacter* Engineer = State->Boss.Get();
		AELEnemyCharacter* Ally = State->Other.Get();
		AELHeroCharacter* Hero = GetHero();
		if (!Engineer || !Ally || !Hero)
		{
			return;
		}
		TestTrue(TEXT("The Engineer repairs the hurt ally"), Engineer->GetRepairTarget() == Ally);
		TestTrue(FString::Printf(TEXT("...and the ally's health grows (%.1f -> %.1f)"), State->OtherHealth, Ally->GetHealth()), Ally->GetHealth() > State->OtherHealth);
		// A hero standing in the middle of the beam turns the repair against the Engineer.
		PutHero((FeetOf(Engineer) + FeetOf(Ally)) * 0.5f);
		State->Health = Engineer->GetHealth();
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.6f));
	ADD_LATENT_AUTOMATION_COMMAND(FELEntropyStep([this, State]()
	{
		AELEnemyCharacter* Engineer = State->Boss.Get();
		if (!Engineer)
		{
			return;
		}
		TestTrue(FString::Printf(TEXT("A hero in the beam turns the repair into a blow on the Engineer (%.1f -> %.1f)"), State->Health, Engineer->GetHealth()),
			Engineer->GetHealth() < State->Health);
		// The Recursive Bit: left alone with a hero near, it splits.
		AELEnemyCharacter* Bit = FindByCode(TEXT("COMMONENEMY_50036"));
		if (TestNotNull(TEXT("A Recursive Bit"), Bit))
		{
			State->Boss = Bit;
			PutHeroNear(Bit, 1500.0f);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(6.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FELEntropyStep([this, State]()
	{
		AELEnemyCharacter* Bit = State->Boss.Get();
		if (Bit)
		{
			TestTrue(FString::Printf(TEXT("A Recursive Bit left alone splits (%d copies)"), Bit->GetSplitCount()), Bit->GetSplitCount() >= 1);
		}
		// The Core: Law of Cause.
		AELEnemyCharacter* Core = FindByCode(TEXT("BOSSENEMY_80009"));
		if (!TestNotNull(TEXT("The Core"), Core))
		{
			return;
		}
		State->Boss = Core;
		ResetHero();
		PutHeroNear(Core, 3000.0f);
		SetHealthShare(Core, 0.3f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.4f));
	ADD_LATENT_AUTOMATION_COMMAND(FELEntropyStep([this, State]()
	{
		AELEnemyCharacter* Core = State->Boss.Get();
		if (!Core)
		{
			return;
		}
		TestEqual(TEXT("Below 33%: Law of Cause"), Core->GetCurrentPhase(), 2);
		TestTrue(TEXT("The hearts protect the Core"), Core->HasGameplayTag(ELGameplayTags::StateInvulnerable));
		TArray<AELEnemyCharacter*> Hearts;
		for (const TCHAR* Code : { TEXT("BOSSENEMY_80009_HEART1"), TEXT("BOSSENEMY_80009_HEART2"), TEXT("BOSSENEMY_80009_HEART3") })
		{
			if (AELEnemyCharacter* Heart = FindByCode(Code))
			{
				Hearts.Add(Heart);
			}
		}
		if (!TestEqual(TEXT("Three hearts"), Hearts.Num(), 3))
		{
			return;
		}
		// The second heart first: the wrong cause.
		HeroHits(Hearts[1], 999.0f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.4f));
	ADD_LATENT_AUTOMATION_COMMAND(FELEntropyStep([this, State]()
	{
		TArray<AELEnemyCharacter*> Hearts;
		for (const TCHAR* Code : { TEXT("BOSSENEMY_80009_HEART1"), TEXT("BOSSENEMY_80009_HEART2"), TEXT("BOSSENEMY_80009_HEART3") })
		{
			if (AELEnemyCharacter* Heart = FindByCode(Code))
			{
				Hearts.Add(Heart);
			}
		}
		TestEqual(TEXT("A heart stopped out of order: all three beat again"), Hearts.Num(), 3);
		if (Hearts.Num() == 3)
		{
			HeroHits(Hearts[0], 999.0f);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FELEntropyStep([this, State]()
	{
		if (AELEnemyCharacter* Heart = FindByCode(TEXT("BOSSENEMY_80009_HEART2")))
		{
			HeroHits(Heart, 999.0f);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FELEntropyStep([this, State]()
	{
		if (AELEnemyCharacter* Heart = FindByCode(TEXT("BOSSENEMY_80009_HEART3")))
		{
			HeroHits(Heart, 999.0f);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FELEntropyStep([this, State]()
	{
		AELEnemyCharacter* Core = State->Boss.Get();
		if (!Core)
		{
			return;
		}
		TestFalse(TEXT("The hearts stopped in order: the Core is open"), Core->HasGameplayTag(ELGameplayTags::StateInvulnerable));
		// The Inverted Mechanic: Repair Paradox.
		AELEnemyCharacter* Mechanic = FindByCode(TEXT("MINIBOSSENEMY_70009"));
		if (!TestNotNull(TEXT("The Inverted Mechanic"), Mechanic))
		{
			return;
		}
		State->Boss = Mechanic;
		PutHeroNear(Mechanic, 3200.0f);
		SetHealthShare(Mechanic, 0.3f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.4f));
	ADD_LATENT_AUTOMATION_COMMAND(FELEntropyStep([this, State]()
	{
		AELEnemyCharacter* Mechanic = State->Boss.Get();
		if (!Mechanic)
		{
			return;
		}
		TestEqual(TEXT("Below 33%: Repair Paradox"), Mechanic->GetCurrentPhase(), 2);
		TestEqual(TEXT("Three repair pylons"), FindAllByCode(TEXT("MINIBOSSENEMY_70009_PYLON")).Num(), 3);
		TestFalse(TEXT("The pylons do not protect it"), Mechanic->HasGameplayTag(ELGameplayTags::StateInvulnerable));
		SetHealthShare(Mechanic, 0.2f);
		State->Health = Mechanic->GetHealth();
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.6f));
	ADD_LATENT_AUTOMATION_COMMAND(FELEntropyStep([this, State]()
	{
		AELEnemyCharacter* Mechanic = State->Boss.Get();
		if (Mechanic)
		{
			TestTrue(FString::Printf(TEXT("The pylons repair it (%.1f -> %.1f)"), State->Health, Mechanic->GetHealth()), Mechanic->GetHealth() > State->Health);
		}
		// The Guardian sets rules when heroes come near.
		AELEnemyCharacter* Law = FindByCode(TEXT("GUARDIANENEMY_90009"));
		if (TestNotNull(TEXT("The Law That Never Existed"), Law))
		{
			State->Boss = Law;
			PutHeroNear(Law, 3000.0f);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FELEntropyStep([this, State]()
	{
		AELEnemyCharacter* Law = State->Boss.Get();
		if (Law)
		{
			TestTrue(TEXT("The Law That Never Existed sets a rule as heroes come near"), Law->GetActiveRules() != 0);
		}
		// The Error Leech's jam shows on the status row.
		AELHeroCharacter* Hero = GetHero();
		if (UELAbilitySystemComponent* HeroSystem = Hero ? Cast<UELAbilitySystemComponent>(Hero->GetAbilitySystemComponent()) : nullptr)
		{
			HeroSystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateStalled), 3.0f, true);
			TestTrue(TEXT("Jammed shows as a lock"), ELStatusCatalog::Gather(Hero).ContainsByPredicate([](const FELActiveStatus& Status) { return Status.Icon == TEXT("Lock"); }));
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif
