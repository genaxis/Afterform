// Every hero's own dodge (the owner's decision of 2026-11-02, the Risk of Rain 2 way): each of the twelve dodges moves the
// hero, protects it while it lasts and looks its own way (roll, flip, vault, blink, vanish, spin...).

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AbilitySystem/Abilities/ELAbilityMovement.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "Characters/ELHeroCharacter.h"
#include "Core/ELGameMode.h"
#include "Core/ELGameplayTags.h"
#include "Engine/Engine.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"

namespace ELHeroDodgesTestUtils
{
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

	/** The hero of the first player. */
	static AELHeroCharacter* GetHero()
	{
		UWorld* World = GetPlayWorld();
		APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
		return PlayerController ? Cast<AELHeroCharacter>(PlayerController->GetPawn()) : nullptr;
	}

	/** Values shared between the steps of one hero. */
	struct FDodgeState
	{
		/** Where the hero stood before the dodge. */
		FVector Start = FVector::ZeroVector;

		/** True once the hero was seen protected during the dodge. */
		bool bProtected = false;
	};
}

using namespace ELHeroDodgesTestUtils;

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FELDodgeStep, TFunction<void()>, Step);
bool FELDodgeStep::Update()
{
	Step();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FELHeroDodgesTest, "Afterform.Map.HeroDodges",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FELHeroDodgesTest::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_ELTestArena")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));

	TSharedPtr<TSet<EELDodgeStyle>> Styles = MakeShared<TSet<EELDodgeStyle>>();
	// Since 2026-11-07 eight heroes have a dodge; Nemo, Rice, Umas and Okin escape with their own skills.
	for (const TCHAR* Name : { TEXT("Hans"), TEXT("Gwil"), TEXT("Gark"), TEXT("Lancer"), TEXT("Spite"), TEXT("Zart"), TEXT("Callisto"), TEXT("Frida"),
		TEXT("Nemo"), TEXT("Rice"), TEXT("Umas"), TEXT("Okin") })
	{
		const FString Hero = Name;
		TSharedPtr<FDodgeState> State = MakeShared<FDodgeState>();
		ADD_LATENT_AUTOMATION_COMMAND(FELDodgeStep([Hero]()
		{
			AELHeroCharacter* Current = GetHero();
			AELGameMode* GameMode = GetPlayWorld() ? GetPlayWorld()->GetAuthGameMode<AELGameMode>() : nullptr;
			const FString Path = FString::Printf(TEXT("/Game/Afterform/Blueprints/Characters/BP_ELHero%s.BP_ELHero%s_C"), *Hero, *Hero);
			UClass* HeroClass = LoadClass<AELHeroCharacter>(nullptr, *Path);
			if (GameMode && HeroClass && Current && !Current->IsA(HeroClass))
			{
				Current = GameMode->SwitchHero(Current, HeroClass, true);
			}
			// The open stretch of the arena, looking north: the dodge goes north, a flip south.
			if (Current)
			{
				Current->GetCharacterMovement()->StopMovementImmediately();
				Current->SetActorLocationAndRotation(FVector(0.0f, -5000.0f, Current->GetSimpleCollisionHalfHeight() + 30.0f), FRotator(0.0f, 90.0f, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
				Current->GetController()->SetControlRotation(FRotator(0.0f, 90.0f, 0.0f));
			}
		}));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
		ADD_LATENT_AUTOMATION_COMMAND(FELDodgeStep([State]()
		{
			if (AELHeroCharacter* Current = GetHero())
			{
				State->Start = Current->GetActorLocation();
				Current->GetELAbilitySystem()->AbilityInputTagPressed(ELGameplayTags::InputTagAbilityOne);
			}
		}));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.1f));
		ADD_LATENT_AUTOMATION_COMMAND(FELDodgeStep([State]()
		{
			if (AELHeroCharacter* Current = GetHero())
			{
				Current->GetELAbilitySystem()->AbilityInputTagReleased(ELGameplayTags::InputTagAbilityOne);
				State->bProtected = Current->HasGameplayTag(ELGameplayTags::StateDodging);
			}
		}));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.9f));
		ADD_LATENT_AUTOMATION_COMMAND(FELDodgeStep([this, Hero, State, Styles]()
		{
			AELHeroCharacter* Current = GetHero();
			if (!Current)
			{
				return;
			}
			const UELAbilityDodge* Dodge = Current->GetOwnDodge();
			const bool bWithout = Hero == TEXT("Nemo") || Hero == TEXT("Rice") || Hero == TEXT("Umas") || Hero == TEXT("Okin");
			if (bWithout)
			{
				TestNull(FString::Printf(TEXT("%s has no dodge"), *Hero), Dodge);
				TestFalse(FString::Printf(TEXT("%s's E does not protect"), *Hero), State->bProtected);
				return;
			}
			if (!TestNotNull(FString::Printf(TEXT("%s has a dodge of its own"), *Hero), Dodge))
			{
				return;
			}
			TestTrue(FString::Printf(TEXT("%s's dodge recovers in 3.5 s or more"), *Hero), Dodge->GetCooldownDuration() >= 3.5f);
			Styles->Add(Dodge->GetDodgeStyle());
			const float Moved = FVector::Dist2D(Current->GetActorLocation(), State->Start);
			TestTrue(FString::Printf(TEXT("%s's %s protects while it lasts"), *Hero, *Dodge->GetDisplayName().ToString()), State->bProtected);
			TestTrue(FString::Printf(TEXT("%s's %s moves the hero (%.0f cm)"), *Hero, *Dodge->GetDisplayName().ToString(), Moved), Moved > 800.0f);
		}));
	}
	ADD_LATENT_AUTOMATION_COMMAND(FELDodgeStep([this, Styles]()
	{
		TestTrue(FString::Printf(TEXT("The heroes dodge in many ways (%d styles)"), Styles->Num()), Styles->Num() >= 7);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
