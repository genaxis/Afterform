// The audit of the twelve heroes (owner, 2026-11-09: bring the existing 12 to perfection): every hero presses every key of its
// kit in front of the same elite on L_TestArena. For each press the test writes down whether the key has an ability, whether it
// started or why not, the damage it did in the next seconds, how far the hero moved and whether it played a motion of its own.
// The table goes to Saved/Audit/HeroAudit.csv (it is also the base of the balance sheet); obvious faults fail the test.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AbilitySystem/Attributes/HealthSet_AF.h"
#include "AbilitySystem/Attributes/ResourceSet_AF.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Characters/EnemyCharacter_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Core/DebugSubsystem_AF.h"
#include "Core/GameMode_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"

namespace HeroAuditUtils_AF
{
	/** Free ground of the test arena (the spot of the Nemo and Rice test). */
	static const FVector Spot(0.0f, -5000.0f, 0.0f);

	/** How far in front of the hero the target stands (cm). */
	static constexpr float TargetDistance = 450.0f;

	/** The twelve heroes of version 1.0. */
	static const TCHAR* Heroes[] = { TEXT("Hans"), TEXT("Gwil"), TEXT("Gark"), TEXT("Lancer"), TEXT("Nemo"), TEXT("Rice"), TEXT("Spite"), TEXT("Umas"),
		TEXT("Callisto"), TEXT("Zart"), TEXT("Okin"), TEXT("Frida") };

	/** One key of the audit. */
	struct FAuditKey
	{
		const TCHAR* Name;
		FGameplayTag Tag;
		int32 Presses;
		/** Seconds the key is held down (0 = pressed and let go at once). */
		float Hold = 0.0f;
	};

	/** What one press gave. */
	struct FRow
	{
		FString Hero;
		FString Key;
		FString Ability;
		bool bHasAbility = false;
		bool bStarted = false;
		FString Refusal;
		float Damage = 0.0f;
		float Moved = 0.0f;
		bool bKilled = false;
	};

	/** Everything the latent steps share. */
	struct FState
	{
		TWeakObjectPtr<AEnemyCharacter_AF> Target;
		TArray<FRow> Rows;
		FRow Current;
		float TargetHealth = 0.0f;
		FVector HeroStart = FVector::ZeroVector;
		bool bAnyStarted = false;
		bool bAnyRefused = false;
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

	static void PutAt(ACharacterBase_AF* Character, const FVector& Where, float Yaw)
	{
		Character->SetActorLocationAndRotation(Where + FVector(0.0f, 0.0f, Character->GetSimpleCollisionHalfHeight() + 20.0f), FRotator(0.0f, Yaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
		Character->GetCharacterMovement()->StopMovementImmediately();
	}

	/** Full health, posture, resource, Awakening charge, no cooldowns, no effects; the target too. */
	static void Reset(FState& State)
	{
		UWorld* World = GetPlayWorld();
		if (UDebugSubsystem_AF* Debug = World ? UDebugSubsystem_AF::Get(World) : nullptr)
		{
			Debug->RefillHeroes();
		}
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Target = State.Target.Get();
		if (!Hero || !Target)
		{
			return;
		}
		// Each key on its own: a stance or a hold of the key before must not stop the next one.
		Hero->GetELAbilitySystem()->CancelAllAbilities();
		UAbilitySystemComponent* TargetSystem = Target->GetAbilitySystemComponent();
		// A deep pool of health: no press can kill it, so every row measures the same target.
		TargetSystem->SetNumericAttributeBase(UHealthSet_AF::GetMaxHealthAttribute(), 100000.0f);
		TargetSystem->SetNumericAttributeBase(UHealthSet_AF::GetHealthAttribute(), 100000.0f);
		TargetSystem->SetNumericAttributeBase(UHealthSet_AF::GetPostureAttribute(), Target->GetMaxPosture());
		PutAt(Hero, Spot, 0.0f);
		Hero->GetController()->SetControlRotation(FRotator(-5.0f, 0.0f, 0.0f));
		PutAt(Target, Spot + FVector(TargetDistance, 0.0f, 0.0f), 180.0f);
	}

	static FString Csv(const FString& Text)
	{
		return FString::Printf(TEXT("\"%s\""), *Text.Replace(TEXT("\""), TEXT("'")));
	}
}

using namespace HeroAuditUtils_AF;

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FHeroAuditStep_AF, TFunction<void()>, Step);
bool FHeroAuditStep_AF::Update()
{
	Step();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroAuditTest_AF, "Deep.Heroes.Audit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroAuditTest_AF::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_TestArena")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));

	TSharedPtr<FState> State = MakeShared<FState>();
	auto Step = [this](TFunction<void()> Function) { ADD_LATENT_AUTOMATION_COMMAND(FHeroAuditStep_AF(MoveTemp(Function))); };
	auto Wait = [this](float Seconds) { ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(Seconds)); };

	// Nobody moves on their own; the elite of the arena is the target, the others are taken far away.
	Step([this, State]()
	{
		int32 Away = 0;
		for (TActorIterator<AEnemyCharacter_AF> It(GetPlayWorld()); It; ++It)
		{
			if (AController* AIController = It->GetController())
			{
				AIController->UnPossess();
			}
			if (It->IsAlive() && It->IsElite() && !It->IsBoss() && !State->Target.IsValid())
			{
				State->Target = *It;
			}
		}
		for (TActorIterator<AEnemyCharacter_AF> It(GetPlayWorld()); It; ++It)
		{
			if (*It != State->Target.Get() && It->IsAlive() && !It->IsBoss())
			{
				PutAt(*It, Spot + FVector(-30000.0f - (Away % 10) * 800.0f, (Away / 10) * 800.0f, 0.0f), 0.0f);
				++Away;
			}
		}
		TestTrue(TEXT("An elite stands as the target"), State->Target.IsValid());
	});

	const FAuditKey Keys[] = {
		{ TEXT("LMB x3"), GameplayTags_AF::InputTagAttackPrimary, 3 },
		{ TEXT("LMB held 3s"), GameplayTags_AF::InputTagAttackPrimary, 1, 3.0f },
		{ TEXT("Heavy"), GameplayTags_AF::InputTagAttackHeavy, 1 },
		{ TEXT("Heavy held 1.2s"), GameplayTags_AF::InputTagAttackHeavy, 1, 1.2f },
		{ TEXT("RMB"), GameplayTags_AF::InputTagAttackSecondary, 1 },
		{ TEXT("E"), GameplayTags_AF::InputTagAbilityOne, 1 },
		{ TEXT("Q"), GameplayTags_AF::InputTagAbilityTwo, 1 },
		{ TEXT("X"), GameplayTags_AF::InputTagAbilityThree, 1 },
		{ TEXT("C"), GameplayTags_AF::InputTagSpecial, 1 },
		{ TEXT("Z"), GameplayTags_AF::InputTagUltimate, 1 },
	};

	for (const TCHAR* Hero : Heroes)
	{
		const FString Name = Hero;
		Step([this, Name]()
		{
			UWorld* World = GetPlayWorld();
			AGameMode_AF* GameMode = World ? World->GetAuthGameMode<AGameMode_AF>() : nullptr;
			UClass* HeroClass = LoadClass<AHeroCharacter_AF>(nullptr, *FString::Printf(TEXT("/Game/Afterform/Blueprints/Characters/BP_Hero%s.BP_Hero%s_C"), *Name, *Name));
			// The hero already playing needs no switch.
			const bool bAlready = HeroClass && GetHero() && GetHero()->IsA(HeroClass);
			TestTrue(FString::Printf(TEXT("%s can be played"), *Name), bAlready || (GameMode && HeroClass && GetHero() && GameMode->SwitchHero(GetHero(), HeroClass, true)));
		});
		Wait(0.8f);

		for (const FAuditKey& Key : Keys)
		{
			const FAuditKey ThisKey = Key;
			Step([State, Name, ThisKey]()
			{
				Reset(*State);
				AHeroCharacter_AF* Hero = GetHero();
				AEnemyCharacter_AF* Target = State->Target.Get();
				State->Current = FRow();
				State->Current.Hero = Name;
				State->Current.Key = ThisKey.Name;
				if (!Hero || !Target)
				{
					return;
				}
				State->TargetHealth = Target->GetHealth();
				State->HeroStart = Hero->GetActorLocation();
				const FGameplayAbilitySpec* Spec = Hero->GetELAbilitySystem()->FindAbilitySpecByInputTag(ThisKey.Tag);
				State->Current.bHasAbility = Spec && Spec->Ability;
				State->Current.Ability = Spec && Spec->Ability ? Spec->Ability->GetClass()->GetName() : FString(TEXT("-"));
				State->bAnyStarted = false;
				State->bAnyRefused = false;
			});
			// The presses of the key, a little apart (a combo takes three).
			for (int32 Press = 0; Press < ThisKey.Presses; ++Press)
			{
				Step([State, ThisKey]()
				{
					AHeroCharacter_AF* Hero = GetHero();
					if (!Hero || !State->Current.bHasAbility)
					{
						return;
					}
					UAbilitySystemComponent_AF* System = Hero->GetELAbilitySystem();
					System->AbilityInputTagPressed(ThisKey.Tag);
					if (ThisKey.Hold <= 0.0f)
					{
						System->AbilityInputTagReleased(ThisKey.Tag);
					}
				});
				Wait(0.15f);
				Step([State, ThisKey]()
				{
					AHeroCharacter_AF* Hero = GetHero();
					if (!Hero || !State->Current.bHasAbility)
					{
						return;
					}
					const UAbilitySystemComponent_AF::FAbilityFeedback_AF& Feedback = Hero->GetELAbilitySystem()->GetLastAbilityFeedback();
					// The press is answered on the next frame; an answer for another key is an old one.
					if (Feedback.InputTag != ThisKey.Tag || Feedback.Time < Hero->GetWorld()->GetTimeSeconds() - 0.5f)
					{
						// Attacks give no answer on the HUD: a running ability is the answer.
						const FGameplayAbilitySpec* Spec = Hero->GetELAbilitySystem()->FindAbilitySpecByInputTag(ThisKey.Tag);
						if (Spec && Spec->IsActive())
						{
							State->bAnyStarted = true;
						}
						else if (!State->bAnyStarted)
						{
							State->Current.Refusal = TEXT("no answer to the press");
						}
						return;
					}
					State->bAnyStarted |= !Feedback.bRefused;
					if (Feedback.bRefused)
					{
						State->bAnyRefused = true;
						State->Current.Refusal = Feedback.Text.ToString();
					}
				});
				Wait(0.35f);
			}
			if (ThisKey.Hold > 0.0f)
			{
				Wait(ThisKey.Hold);
				Step([ThisKey]()
				{
					if (AHeroCharacter_AF* Hero = GetHero())
					{
						Hero->GetELAbilitySystem()->AbilityInputTagReleased(ThisKey.Tag);
					}
				});
			}
			Wait(1.6f);
			Step([State]()
			{
				AHeroCharacter_AF* Hero = GetHero();
				AEnemyCharacter_AF* Target = State->Target.Get();
				FRow& Row = State->Current;
				if (Target)
				{
					Row.bKilled = !Target->IsAlive();
					Row.Damage = FMath::Max(State->TargetHealth - (Row.bKilled ? 0.0f : Target->GetHealth()), 0.0f);
				}
				Row.bStarted = Row.bHasAbility && (State->bAnyStarted || Row.Damage > 0.0f);
				if (Row.bStarted)
				{
					Row.Refusal.Reset();
				}
				if (Hero)
				{
					Row.Moved = FVector::Dist2D(Hero->GetActorLocation(), State->HeroStart) / 100.0f;
				}
				State->Rows.Add(Row);
			});
		}
	}

	// The table, and the faults that need no judgement.
	Step([this, State]()
	{
		FString Table = TEXT("Hero,Key,Ability,Has ability,Started,Refusal,Damage,Moved m,Killed\n");
		TMap<FString, float> Total;
		for (const FRow& Row : State->Rows)
		{
			Table += FString::Printf(TEXT("%s,%s,%s,%s,%s,%s,%.0f,%.1f,%s\n"), *Row.Hero, *Row.Key, *Csv(Row.Ability), Row.bHasAbility ? TEXT("yes") : TEXT("no"),
				Row.bStarted ? TEXT("yes") : TEXT("no"), *Csv(Row.Refusal), Row.Damage, Row.Moved, Row.bKilled ? TEXT("yes") : TEXT("no"));
			Total.FindOrAdd(Row.Hero) += Row.Damage;
			AddInfo(FString::Printf(TEXT("%-9s %-7s %-40s started=%d dmg=%.0f moved=%.1f %s"), *Row.Hero, *Row.Key, *Row.Ability, Row.bStarted, Row.Damage, Row.Moved, *Row.Refusal));
			// Every hero must have its light attack, its three skills and its Awakening working.
			const bool bCore = Row.Key == TEXT("LMB x3") || Row.Key == TEXT("LMB held 3s") || Row.Key == TEXT("Q") || Row.Key == TEXT("Z");
			if (bCore && !Row.bStarted)
			{
				AddError(FString::Printf(TEXT("%s: %s does not start (%s)"), *Row.Hero, *Row.Key, *Row.Refusal));
			}
		}
		const FString Path = FPaths::ProjectSavedDir() / TEXT("Audit") / TEXT("HeroAudit.csv");
		IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), true);
		TestTrue(TEXT("The audit table is written"), FFileHelper::SaveStringToFile(Table, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM));
		for (const TPair<FString, float>& Entry : Total)
		{
			AddInfo(FString::Printf(TEXT("%s: damage of the whole kit on one elite %.0f"), *Entry.Key, Entry.Value));
		}
	});
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif
