// The Archive of the Nameless (GDD 15.9, map L_Archive) in Play In Editor:
// - the roster stands on its map (commons, elites, the Sealed Witness, the Judge, the Aspect of Ordis);
// - the new states: Held, Cut out (Redacted) and the debt seal (Indebted: enemy blows x1.3) show on the status row;
// - Sealed Witness: one real contract among false ones; a false one lashes back, the real one opens the Witness;
//   in Blind Name the false ones look real and only the real one is tied to the Witness;
// - Judge of Unwritten Names: a law in force punishes its breach; a broken law seal suspends a law; in the Verdict the
//   Judge is sealed until exactly one of two laws is broken.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AbilitySystem/Attributes/HealthSet_AF.h"
#include "AbilitySystem/Effects/GameplayEffects_AF.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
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
#include "UI/StatusCatalog_AF.h"

namespace ArchiveTestUtils_AF
{
	/** Values shared between the latent steps. */
	struct FArchiveTestState
	{
		TWeakObjectPtr<AEnemyCharacter_AF> Boss;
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

	static AHeroCharacter_AF* GetHero()
	{
		UWorld* World = GetPlayWorld();
		APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
		return PlayerController ? Cast<AHeroCharacter_AF>(PlayerController->GetPawn()) : nullptr;
	}

	/** All living enemies with this code. */
	static TArray<AEnemyCharacter_AF*> FindAllByCode(const TCHAR* Code)
	{
		TArray<AEnemyCharacter_AF*> Result;
		for (TActorIterator<AEnemyCharacter_AF> It(GetPlayWorld()); It; ++It)
		{
			if (It->IsAlive() && !It->IsActorBeingDestroyed() && It->GetEnemyData() && It->GetEnemyData()->EnemyCode == Code)
			{
				Result.Add(*It);
			}
		}
		return Result;
	}

	/** The first living enemy with this code. */
	static AEnemyCharacter_AF* FindByCode(const TCHAR* Code)
	{
		const TArray<AEnemyCharacter_AF*> All = FindAllByCode(Code);
		return All.Num() > 0 ? All[0] : nullptr;
	}

	static void StopAllAI()
	{
		for (TActorIterator<AEnemyCharacter_AF> It(GetPlayWorld()); It; ++It)
		{
			if (AController* AIController = It->GetController())
			{
				AIController->UnPossess();
			}
		}
	}

	/** A plain blow from Source (a hero or an enemy) on Target. */
	static void Strike(ACharacterBase_AF* Source, ACharacterBase_AF* Target, float Damage)
	{
		UAbilitySystemComponent* SourceSystem = Source ? Source->GetAbilitySystemComponent() : nullptr;
		if (!SourceSystem || !Target)
		{
			return;
		}
		FGameplayEffectContextHandle Context = SourceSystem->MakeEffectContext();
		Context.AddInstigator(Source, Source);
		FGameplayEffectSpecHandle Spec = SourceSystem->MakeOutgoingSpec(UDamageEffect_AF::StaticClass(), 1.0f, Context);
		Spec.Data->SetSetByCallerMagnitude(GameplayTags_AF::DataDamage, Damage);
		Spec.Data->SetSetByCallerMagnitude(GameplayTags_AF::DataPosture, 0.0f);
		SourceSystem->ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), Target->GetAbilitySystemComponent());
	}

	/** Puts the hero with its feet on Feet. */
	static void PutHero(const FVector& Feet)
	{
		if (AHeroCharacter_AF* Hero = GetHero())
		{
			Hero->SetActorLocation(Feet + FVector(0.0f, 0.0f, Hero->GetSimpleCollisionHalfHeight() + 20.0f), false, nullptr, ETeleportType::TeleportPhysics);
			Hero->GetCharacterMovement()->StopMovementImmediately();
		}
	}

	/** Feet of an enemy (the bottom of its capsule). */
	static FVector FeetOf(const AEnemyCharacter_AF* Enemy)
	{
		return Enemy->GetActorLocation() - FVector(0.0f, 0.0f, Enemy->GetSimpleCollisionHalfHeight());
	}

	/** Puts the hero Distance cm south of an enemy, on its ground. */
	static void PutHeroNear(const AEnemyCharacter_AF* Enemy, float Distance)
	{
		PutHero(FeetOf(Enemy) - FVector(0.0f, Distance, 0.0f));
	}

	/** Full health, no effects. */
	static void ResetHero()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		Hero->GetAbilitySystemComponent()->SetNumericAttributeBase(UHealthSet_AF::GetHealthAttribute(), Hero->GetMaxHealth());
		for (const EStatusEffect_AF Effect : UStatusEffectsComponent_AF::GetHandledEffects())
		{
			Hero->GetStatusEffects()->ClearEffect(Effect);
		}
	}

	static void SetHealthShare(AEnemyCharacter_AF* Boss, float Share)
	{
		Boss->GetAbilitySystemComponent()->SetNumericAttributeBase(UHealthSet_AF::GetHealthAttribute(), Boss->GetMaxHealth() * Share);
	}

	/** True if the hero's status row shows an icon of this name. */
	static bool ShowsIcon(const AHeroCharacter_AF* Hero, FName Icon)
	{
		return StatusCatalog_AF::Gather(Hero).ContainsByPredicate([Icon](const FActiveStatus_AF& Status) { return Status.Icon == Icon; });
	}
}

using namespace ArchiveTestUtils_AF;

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FArchiveStep_AF, TFunction<void()>, Step);
bool FArchiveStep_AF::Update()
{
	Step();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArchiveTest_AF, "Afterform.Map.ArchiveOfTheNameless",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FArchiveTest_AF::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_Archive")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));

	TSharedPtr<FArchiveTestState> State = MakeShared<FArchiveTestState>();

	// The roster on its map; the new states on the status row; the debt seal makes enemy blows stronger.
	ADD_LATENT_AUTOMATION_COMMAND(FArchiveStep_AF([this, State]()
	{
		StopAllAI();
		const TCHAR* Walkers[] = { TEXT("COMMONENEMY_50022"), TEXT("COMMONENEMY_50023"), TEXT("COMMONENEMY_50024"), TEXT("COMMONENEMY_50025"),
			TEXT("ELITEENEMY_60011"), TEXT("ELITEENEMY_60012"), TEXT("MINIBOSSENEMY_70006"), TEXT("BOSSENEMY_80006") };
		for (const TCHAR* Code : Walkers)
		{
			AEnemyCharacter_AF* Enemy = FindByCode(Code);
			if (TestNotNull(FString::Printf(TEXT("%s stands in the Archive"), Code), Enemy))
			{
				TestTrue(FString::Printf(TEXT("%s shows its voxel model"), Code), Enemy->HasVoxelModel());
			}
		}
		AEnemyCharacter_AF* Ordis = FindByCode(TEXT("GUARDIANENEMY_90006"));
		if (TestNotNull(TEXT("The Aspect of Ordis stands on the Scales"), Ordis))
		{
			TestTrue(TEXT("Ordis counts as a boss"), Ordis->IsBoss());
			TestEqual(TEXT("Ordis has three phases"), Ordis->GetPhaseCount(), 3);
		}

		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Bailiff = FindByCode(TEXT("COMMONENEMY_50022"));
		UAbilitySystemComponent_AF* HeroSystem = Hero ? Cast<UAbilitySystemComponent_AF>(Hero->GetAbilitySystemComponent()) : nullptr;
		if (!HeroSystem || !Bailiff)
		{
			return;
		}
		ResetHero();
		State->HeroHealth = Hero->GetHealth();
		Strike(Bailiff, Hero, 10.0f);
		State->PlainLoss = State->HeroHealth - Hero->GetHealth();

		FGameplayTagContainer Archive;
		Archive.AddTag(GameplayTags_AF::StateHeld);
		Archive.AddTag(GameplayTags_AF::StateRedacted);
		Archive.AddTag(GameplayTags_AF::StateIndebted);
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
	ADD_LATENT_AUTOMATION_COMMAND(FArchiveStep_AF([this, State]()
	{
		AEnemyCharacter_AF* Witness = FindByCode(TEXT("MINIBOSSENEMY_70006"));
		if (!Witness)
		{
			return;
		}
		State->Boss = Witness;
		TestTrue(TEXT("The Witness is a mini-boss"), Witness->IsBoss());
		TestEqual(TEXT("Three phases"), Witness->GetPhaseCount(), 3);
		TestEqual(TEXT("One real contract"), FindAllByCode(TEXT("MINIBOSSENEMY_70006_CONTRACT")).Num(), 1);
		const TArray<AEnemyCharacter_AF*> False = FindAllByCode(TEXT("MINIBOSSENEMY_70006_FALSE"));
		TestEqual(TEXT("Three false contracts"), False.Num(), 3);
		TestTrue(TEXT("The Witness is sealed by its contract"), Witness->HasGameplayTag(GameplayTags_AF::StateInvulnerable));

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
	ADD_LATENT_AUTOMATION_COMMAND(FArchiveStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Witness = State->Boss.Get();
		if (!Hero || !Witness)
		{
			return;
		}
		TestTrue(FString::Printf(TEXT("A false contract lashes back (%.1f -> %.1f)"), State->HeroHealth, Hero->GetHealth()), Hero->GetHealth() < State->HeroHealth);
		TestTrue(TEXT("...with Weakening"), Hero->GetStatusEffects()->GetBuildup(EStatusEffect_AF::Weakening) > 0.0f);
		TestTrue(TEXT("...and the Witness stays sealed"), Witness->HasGameplayTag(GameplayTags_AF::StateInvulnerable));

		// The real contract opens it.
		if (AEnemyCharacter_AF* Real = FindByCode(TEXT("MINIBOSSENEMY_70006_CONTRACT")))
		{
			Strike(Hero, Real, 999.0f);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FArchiveStep_AF([this, State]()
	{
		AEnemyCharacter_AF* Witness = State->Boss.Get();
		if (!Witness)
		{
			return;
		}
		TestFalse(TEXT("The real contract broken: the Witness is open"), Witness->HasGameplayTag(GameplayTags_AF::StateInvulnerable));
		State->BossHealth = Witness->GetHealth();
		Strike(GetHero(), Witness, 30.0f);
		TestTrue(TEXT("...and hits hurt it"), Witness->GetHealth() < State->BossHealth);
		SetHealthShare(Witness, 0.6f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FArchiveStep_AF([this, State]()
	{
		AEnemyCharacter_AF* Witness = State->Boss.Get();
		if (!Witness)
		{
			return;
		}
		TestEqual(TEXT("Below 66%: Blind Name"), Witness->GetCurrentPhase(), 1);
		TestEqual(TEXT("The visible false contracts are torn up"), FindAllByCode(TEXT("MINIBOSSENEMY_70006_FALSE")).Num(), 0);
		const TArray<AEnemyCharacter_AF*> Blind = FindAllByCode(TEXT("MINIBOSSENEMY_70006_BLIND"));
		TestEqual(TEXT("Three false contracts that look real"), Blind.Num(), 3);
		for (const AEnemyCharacter_AF* Contract : Blind)
		{
			TestTrue(TEXT("A false contract is not tied to the Witness"), Contract->GetLinkPartner() == nullptr);
		}
		const AEnemyCharacter_AF* Real = FindByCode(TEXT("MINIBOSSENEMY_70006_CONTRACT"));
		TestTrue(TEXT("The real one is tied to the Witness by a line of ink"), Real && Real->GetLinkPartner() == Witness);
		TestTrue(TEXT("The Witness is sealed again"), Witness->HasGameplayTag(GameplayTags_AF::StateInvulnerable));
	}));

	// Judge of Unwritten Names, Minor Laws: a hero in the court gets one law; breaking it is punished.
	ADD_LATENT_AUTOMATION_COMMAND(FArchiveStep_AF([this, State]()
	{
		AEnemyCharacter_AF* Judge = FindByCode(TEXT("BOSSENEMY_80006"));
		if (!Judge)
		{
			return;
		}
		State->Boss = Judge;
		ResetHero();
		PutHeroNear(Judge, 2600.0f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FArchiveStep_AF([this, State]()
	{
		AEnemyCharacter_AF* Judge = State->Boss.Get();
		if (!Judge)
		{
			return;
		}
		TestEqual(TEXT("One law in force in Minor Laws"), int32(FMath::CountBits(Judge->GetActiveLaws())), 1);
		Judge->ForceLaws(Laws_AF::Bit(ELaw_AF::NoClose));
		ResetHero();
		State->HeroHealth = GetHero() ? GetHero()->GetHealth() : 0.0f;
		PutHeroNear(Judge, 800.0f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FArchiveStep_AF([this, State]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Judge = State->Boss.Get();
		if (!Hero || !Judge)
		{
			return;
		}
		TestTrue(FString::Printf(TEXT("Standing close breaks DO NOT STAND CLOSE (%.1f -> %.1f)"), State->HeroHealth, Hero->GetHealth()), Hero->GetHealth() < State->HeroHealth);
		TestTrue(TEXT("...with Weakening"), Hero->GetStatusEffects()->GetBuildup(EStatusEffect_AF::Weakening) > 0.0f);
		ResetHero();
		PutHeroNear(Judge, 2600.0f);
		SetHealthShare(Judge, 0.6f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FArchiveStep_AF([this, State]()
	{
		AEnemyCharacter_AF* Judge = State->Boss.Get();
		if (!Judge)
		{
			return;
		}
		TestEqual(TEXT("Below 66%: Contradiction"), Judge->GetCurrentPhase(), 1);
		const TArray<AEnemyCharacter_AF*> Seals = FindAllByCode(TEXT("BOSSENEMY_80006_SEAL"));
		TestEqual(TEXT("Three law seals"), Seals.Num(), 3);
		TestFalse(TEXT("Seals do not protect the Judge"), Judge->HasGameplayTag(GameplayTags_AF::StateInvulnerable));
		Judge->ForceLaws(Laws_AF::Bit(ELaw_AF::NoJump) | Laws_AF::Bit(ELaw_AF::NoDash));
		if (Seals.Num() > 0)
		{
			Strike(GetHero(), Seals[0], 999.0f);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FArchiveStep_AF([this, State]()
	{
		AEnemyCharacter_AF* Judge = State->Boss.Get();
		if (!Judge)
		{
			return;
		}
		const uint8 Laws = Laws_AF::Bit(ELaw_AF::NoJump) | Laws_AF::Bit(ELaw_AF::NoDash);
		const uint8 Suspended = Judge->GetSuspendedLaws();
		TestTrue(FString::Printf(TEXT("A broken seal suspends one law in force (%d of %d)"), Suspended, Laws),
			FMath::CountBits(Suspended) == 1 && (Suspended & ~Laws) == 0);
		TestEqual(TEXT("Two seals stand"), FindAllByCode(TEXT("BOSSENEMY_80006_SEAL")).Num(), 2);
		SetHealthShare(Judge, 0.3f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FArchiveStep_AF([this, State]()
	{
		AEnemyCharacter_AF* Judge = State->Boss.Get();
		if (!Judge)
		{
			return;
		}
		TestEqual(TEXT("Below 33%: Verdict"), Judge->GetCurrentPhase(), 2);
		TestTrue(TEXT("The Verdict phase judges"), Judge->IsLawVerdict());
		TestTrue(TEXT("The Judge is sealed"), Judge->HasGameplayTag(GameplayTags_AF::StateInvulnerable));
		TestEqual(TEXT("The law seals go with their phase"), FindAllByCode(TEXT("BOSSENEMY_80006_SEAL")).Num(), 0);
		Judge->ForceLaws(Laws_AF::Bit(ELaw_AF::NoClose) | Laws_AF::Bit(ELaw_AF::NoJump));
		ResetHero();
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FArchiveStep_AF([this, State]()
	{
		AEnemyCharacter_AF* Judge = State->Boss.Get();
		if (!Judge)
		{
			return;
		}
		TestTrue(TEXT("Keeping both laws: still sealed"), Judge->HasGameplayTag(GameplayTags_AF::StateInvulnerable));
		// Break one (stand close), keep the other (no jump).
		PutHeroNear(Judge, 800.0f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FArchiveStep_AF([this, State]()
	{
		AEnemyCharacter_AF* Judge = State->Boss.Get();
		if (!Judge)
		{
			return;
		}
		TestTrue(TEXT("One law broken, the other kept: the Judge is open"), Judge->HasGameplayTag(GameplayTags_AF::StateOpen));
		TestFalse(TEXT("...and not sealed"), Judge->HasGameplayTag(GameplayTags_AF::StateInvulnerable));
		State->BossHealth = Judge->GetHealth();
		Strike(GetHero(), Judge, 30.0f);
		TestTrue(TEXT("...and hits hurt it"), Judge->GetHealth() < State->BossHealth);
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif
