// The Archive of the Nameless (GDD 15.9, map L_ELArchive) in Play In Editor:
// - the roster stands on its map (commons, elites, the Sealed Witness, the Judge, the Aspect of Ordis);
// - the new states: Held, Cut out (Redacted) and the debt seal (Indebted: enemy blows x1.3) show on the status row;
// - Sealed Witness: one real contract among false ones; a false one lashes back, the real one opens the Witness;
//   in Blind Name the false ones look real and only the real one is tied to the Witness;
// - Judge of Unwritten Names: a law in force punishes its breach; a broken law seal suspends a law; in the Verdict the
//   Judge is sealed until exactly one of two laws is broken.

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

namespace ELArchiveTestUtils
{
	/** Values shared between the latent steps. */
	struct FArchiveTestState
	{
		TWeakObjectPtr<AELEnemyCharacter> Boss;
		float HeroHealth = 0.0f;
		float BossHealth = 0.0f;
		float PlainLoss = 0.0f;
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

	/** All living enemies with this code. */
	static TArray<AELEnemyCharacter*> FindAllByCode(const TCHAR* Code)
	{
		TArray<AELEnemyCharacter*> Result;
		for (TActorIterator<AELEnemyCharacter> It(GetPlayWorld()); It; ++It)
		{
			if (It->IsAlive() && !It->IsActorBeingDestroyed() && It->GetEnemyData() && It->GetEnemyData()->EnemyCode == Code)
			{
				Result.Add(*It);
			}
		}
		return Result;
	}

	/** The first living enemy with this code. */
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

	/** A plain blow from Source (a hero or an enemy) on Target. */
	static void Strike(AELCharacterBase* Source, AELCharacterBase* Target, float Damage)
	{
		UAbilitySystemComponent* SourceSystem = Source ? Source->GetAbilitySystemComponent() : nullptr;
		if (!SourceSystem || !Target)
		{
			return;
		}
		FGameplayEffectContextHandle Context = SourceSystem->MakeEffectContext();
		Context.AddInstigator(Source, Source);
		FGameplayEffectSpecHandle Spec = SourceSystem->MakeOutgoingSpec(UELDamageEffect::StaticClass(), 1.0f, Context);
		Spec.Data->SetSetByCallerMagnitude(ELGameplayTags::DataDamage, Damage);
		Spec.Data->SetSetByCallerMagnitude(ELGameplayTags::DataPosture, 0.0f);
		SourceSystem->ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), Target->GetAbilitySystemComponent());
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

	/** Feet of an enemy (the bottom of its capsule). */
	static FVector FeetOf(const AELEnemyCharacter* Enemy)
	{
		return Enemy->GetActorLocation() - FVector(0.0f, 0.0f, Enemy->GetSimpleCollisionHalfHeight());
	}

	/** Puts the hero Distance cm south of an enemy, on its ground. */
	static void PutHeroNear(const AELEnemyCharacter* Enemy, float Distance)
	{
		PutHero(FeetOf(Enemy) - FVector(0.0f, Distance, 0.0f));
	}

	/** Full health, no effects. */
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

	static void SetHealthShare(AELEnemyCharacter* Boss, float Share)
	{
		Boss->GetAbilitySystemComponent()->SetNumericAttributeBase(UELHealthSet::GetHealthAttribute(), Boss->GetMaxHealth() * Share);
	}

	/** True if the hero's status row shows an icon of this name. */
	static bool ShowsIcon(const AELHeroCharacter* Hero, FName Icon)
	{
		return ELStatusCatalog::Gather(Hero).ContainsByPredicate([Icon](const FELActiveStatus& Status) { return Status.Icon == Icon; });
	}
}

using namespace ELArchiveTestUtils;

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FELArchiveStep, TFunction<void()>, Step);
bool FELArchiveStep::Update()
{
	Step();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FELArchiveTest, "Afterform.Map.ArchiveOfTheNameless",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FELArchiveTest::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_ELArchive")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));

	TSharedPtr<FArchiveTestState> State = MakeShared<FArchiveTestState>();

	// The roster on its map; the new states on the status row; the debt seal makes enemy blows stronger.
	ADD_LATENT_AUTOMATION_COMMAND(FELArchiveStep([this, State]()
	{
		StopAllAI();
		const TCHAR* Walkers[] = { TEXT("COMMONENEMY_50022"), TEXT("COMMONENEMY_50023"), TEXT("COMMONENEMY_50024"), TEXT("COMMONENEMY_50025"),
			TEXT("ELITEENEMY_60011"), TEXT("ELITEENEMY_60012"), TEXT("MINIBOSSENEMY_70006"), TEXT("BOSSENEMY_80006") };
		for (const TCHAR* Code : Walkers)
		{
			AELEnemyCharacter* Enemy = FindByCode(Code);
			if (TestNotNull(FString::Printf(TEXT("%s stands in the Archive"), Code), Enemy))
			{
				TestTrue(FString::Printf(TEXT("%s shows its voxel model"), Code), Enemy->HasVoxelModel());
			}
		}
		AELEnemyCharacter* Ordis = FindByCode(TEXT("GUARDIANENEMY_90006"));
		if (TestNotNull(TEXT("The Aspect of Ordis stands on the Scales"), Ordis))
		{
			TestTrue(TEXT("Ordis counts as a boss"), Ordis->IsBoss());
			TestEqual(TEXT("Ordis has three phases"), Ordis->GetPhaseCount(), 3);
		}

		AELHeroCharacter* Hero = GetHero();
		AELEnemyCharacter* Bailiff = FindByCode(TEXT("COMMONENEMY_50022"));
		UELAbilitySystemComponent* HeroSystem = Hero ? Cast<UELAbilitySystemComponent>(Hero->GetAbilitySystemComponent()) : nullptr;
		if (!HeroSystem || !Bailiff)
		{
			return;
		}
		ResetHero();
		State->HeroHealth = Hero->GetHealth();
		Strike(Bailiff, Hero, 10.0f);
		State->PlainLoss = State->HeroHealth - Hero->GetHealth();

		FGameplayTagContainer Archive;
		Archive.AddTag(ELGameplayTags::StateHeld);
		Archive.AddTag(ELGameplayTags::StateRedacted);
		Archive.AddTag(ELGameplayTags::StateIndebted);
		HeroSystem->ApplyTimedTags(Archive, 3.0f, true);
		TestTrue(TEXT("Held shows as a snare"), ShowsIcon(Hero, TEXT("Snare")));
		TestTrue(TEXT("Cut out shows as an eye"), ShowsIcon(Hero, TEXT("Eye")));
		TestTrue(TEXT("The debt seal shows as a seal"), ShowsIcon(Hero, TEXT("Seal")));

		ResetHero();
		State->HeroHealth = Hero->GetHealth();
		Strike(Bailiff, Hero, 10.0f);
		const float SealedLoss = State->HeroHealth - Hero->GetHealth();
		TestTrue(FString::Printf(TEXT("The debt seal makes an enemy blow 30%% stronger (%.2f -> %.2f)"), State->PlainLoss, SealedLoss),
			State->PlainLoss > 0.0f && FMath::IsNearlyEqual(SealedLoss / State->PlainLoss, 1.3f, 0.06f));
	}));

	// Sealed Witness, False Testimony: one real contract and three false ones around it; the Witness is sealed.
	ADD_LATENT_AUTOMATION_COMMAND(FELArchiveStep([this, State]()
	{
		AELEnemyCharacter* Witness = FindByCode(TEXT("MINIBOSSENEMY_70006"));
		if (!Witness)
		{
			return;
		}
		State->Boss = Witness;
		TestTrue(TEXT("The Witness is a mini-boss"), Witness->IsBoss());
		TestEqual(TEXT("Three phases"), Witness->GetPhaseCount(), 3);
		TestEqual(TEXT("One real contract"), FindAllByCode(TEXT("MINIBOSSENEMY_70006_CONTRACT")).Num(), 1);
		const TArray<AELEnemyCharacter*> False = FindAllByCode(TEXT("MINIBOSSENEMY_70006_FALSE"));
		TestEqual(TEXT("Three false contracts"), False.Num(), 3);
		TestTrue(TEXT("The Witness is sealed by its contract"), Witness->HasGameplayTag(ELGameplayTags::StateInvulnerable));

		// Breaking a false contract lashes back at the hero beside it.
		ResetHero();
		if (False.Num() > 0)
		{
			PutHero(FeetOf(False[0]) + FVector(300.0f, 0.0f, 0.0f));
			State->HeroHealth = GetHero() ? GetHero()->GetHealth() : 0.0f;
			Strike(GetHero(), False[0], 999.0f);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FELArchiveStep([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		AELEnemyCharacter* Witness = State->Boss.Get();
		if (!Hero || !Witness)
		{
			return;
		}
		TestTrue(FString::Printf(TEXT("A false contract lashes back (%.1f -> %.1f)"), State->HeroHealth, Hero->GetHealth()), Hero->GetHealth() < State->HeroHealth);
		TestTrue(TEXT("...with Weakening"), Hero->GetStatusEffects()->GetBuildup(EELStatusEffect::Weakening) > 0.0f);
		TestTrue(TEXT("...and the Witness stays sealed"), Witness->HasGameplayTag(ELGameplayTags::StateInvulnerable));

		// The real contract opens it.
		if (AELEnemyCharacter* Real = FindByCode(TEXT("MINIBOSSENEMY_70006_CONTRACT")))
		{
			Strike(Hero, Real, 999.0f);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FELArchiveStep([this, State]()
	{
		AELEnemyCharacter* Witness = State->Boss.Get();
		if (!Witness)
		{
			return;
		}
		TestFalse(TEXT("The real contract broken: the Witness is open"), Witness->HasGameplayTag(ELGameplayTags::StateInvulnerable));
		State->BossHealth = Witness->GetHealth();
		Strike(GetHero(), Witness, 30.0f);
		TestTrue(TEXT("...and hits hurt it"), Witness->GetHealth() < State->BossHealth);
		SetHealthShare(Witness, 0.6f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FELArchiveStep([this, State]()
	{
		AELEnemyCharacter* Witness = State->Boss.Get();
		if (!Witness)
		{
			return;
		}
		TestEqual(TEXT("Below 66%: Blind Name"), Witness->GetCurrentPhase(), 1);
		TestEqual(TEXT("The visible false contracts are torn up"), FindAllByCode(TEXT("MINIBOSSENEMY_70006_FALSE")).Num(), 0);
		const TArray<AELEnemyCharacter*> Blind = FindAllByCode(TEXT("MINIBOSSENEMY_70006_BLIND"));
		TestEqual(TEXT("Three false contracts that look real"), Blind.Num(), 3);
		for (const AELEnemyCharacter* Contract : Blind)
		{
			TestTrue(TEXT("A false contract is not tied to the Witness"), Contract->GetLinkPartner() == nullptr);
		}
		const AELEnemyCharacter* Real = FindByCode(TEXT("MINIBOSSENEMY_70006_CONTRACT"));
		TestTrue(TEXT("The real one is tied to the Witness by a line of ink"), Real && Real->GetLinkPartner() == Witness);
		TestTrue(TEXT("The Witness is sealed again"), Witness->HasGameplayTag(ELGameplayTags::StateInvulnerable));
	}));

	// Judge of Unwritten Names, Minor Laws: a hero in the court gets one law; breaking it is punished.
	ADD_LATENT_AUTOMATION_COMMAND(FELArchiveStep([this, State]()
	{
		AELEnemyCharacter* Judge = FindByCode(TEXT("BOSSENEMY_80006"));
		if (!Judge)
		{
			return;
		}
		State->Boss = Judge;
		ResetHero();
		PutHeroNear(Judge, 2600.0f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FELArchiveStep([this, State]()
	{
		AELEnemyCharacter* Judge = State->Boss.Get();
		if (!Judge)
		{
			return;
		}
		TestEqual(TEXT("One law in force in Minor Laws"), int32(FMath::CountBits(Judge->GetActiveLaws())), 1);
		Judge->ForceLaws(ELLaws::Bit(EELLaw::NoClose));
		ResetHero();
		State->HeroHealth = GetHero() ? GetHero()->GetHealth() : 0.0f;
		PutHeroNear(Judge, 800.0f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FELArchiveStep([this, State]()
	{
		AELHeroCharacter* Hero = GetHero();
		AELEnemyCharacter* Judge = State->Boss.Get();
		if (!Hero || !Judge)
		{
			return;
		}
		TestTrue(FString::Printf(TEXT("Standing close breaks DO NOT STAND CLOSE (%.1f -> %.1f)"), State->HeroHealth, Hero->GetHealth()), Hero->GetHealth() < State->HeroHealth);
		TestTrue(TEXT("...with Weakening"), Hero->GetStatusEffects()->GetBuildup(EELStatusEffect::Weakening) > 0.0f);
		ResetHero();
		PutHeroNear(Judge, 2600.0f);
		SetHealthShare(Judge, 0.6f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FELArchiveStep([this, State]()
	{
		AELEnemyCharacter* Judge = State->Boss.Get();
		if (!Judge)
		{
			return;
		}
		TestEqual(TEXT("Below 66%: Contradiction"), Judge->GetCurrentPhase(), 1);
		const TArray<AELEnemyCharacter*> Seals = FindAllByCode(TEXT("BOSSENEMY_80006_SEAL"));
		TestEqual(TEXT("Three law seals"), Seals.Num(), 3);
		TestFalse(TEXT("Seals do not protect the Judge"), Judge->HasGameplayTag(ELGameplayTags::StateInvulnerable));
		Judge->ForceLaws(ELLaws::Bit(EELLaw::NoJump) | ELLaws::Bit(EELLaw::NoDash));
		if (Seals.Num() > 0)
		{
			Strike(GetHero(), Seals[0], 999.0f);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FELArchiveStep([this, State]()
	{
		AELEnemyCharacter* Judge = State->Boss.Get();
		if (!Judge)
		{
			return;
		}
		const uint8 Laws = ELLaws::Bit(EELLaw::NoJump) | ELLaws::Bit(EELLaw::NoDash);
		const uint8 Suspended = Judge->GetSuspendedLaws();
		TestTrue(FString::Printf(TEXT("A broken seal suspends one law in force (%d of %d)"), Suspended, Laws),
			FMath::CountBits(Suspended) == 1 && (Suspended & ~Laws) == 0);
		TestEqual(TEXT("Two seals stand"), FindAllByCode(TEXT("BOSSENEMY_80006_SEAL")).Num(), 2);
		SetHealthShare(Judge, 0.3f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FELArchiveStep([this, State]()
	{
		AELEnemyCharacter* Judge = State->Boss.Get();
		if (!Judge)
		{
			return;
		}
		TestEqual(TEXT("Below 33%: Verdict"), Judge->GetCurrentPhase(), 2);
		TestTrue(TEXT("The Verdict phase judges"), Judge->IsLawVerdict());
		TestTrue(TEXT("The Judge is sealed"), Judge->HasGameplayTag(ELGameplayTags::StateInvulnerable));
		TestEqual(TEXT("The law seals go with their phase"), FindAllByCode(TEXT("BOSSENEMY_80006_SEAL")).Num(), 0);
		Judge->ForceLaws(ELLaws::Bit(EELLaw::NoClose) | ELLaws::Bit(EELLaw::NoJump));
		ResetHero();
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FELArchiveStep([this, State]()
	{
		AELEnemyCharacter* Judge = State->Boss.Get();
		if (!Judge)
		{
			return;
		}
		TestTrue(TEXT("Keeping both laws: still sealed"), Judge->HasGameplayTag(ELGameplayTags::StateInvulnerable));
		// Break one (stand close), keep the other (no jump).
		PutHeroNear(Judge, 800.0f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FELArchiveStep([this, State]()
	{
		AELEnemyCharacter* Judge = State->Boss.Get();
		if (!Judge)
		{
			return;
		}
		TestTrue(TEXT("One law broken, the other kept: the Judge is open"), Judge->HasGameplayTag(ELGameplayTags::StateOpen));
		TestFalse(TEXT("...and not sealed"), Judge->HasGameplayTag(ELGameplayTags::StateInvulnerable));
		State->BossHealth = Judge->GetHealth();
		Strike(GetHero(), Judge, 30.0f);
		TestTrue(TEXT("...and hits hurt it"), Judge->GetHealth() < State->BossHealth);
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif
