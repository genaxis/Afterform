// A crowd of enemies around the hero (rendered): every body must stay drawn from frame to frame (no flicker, no popping),
// nobody may jump around, and the HUD must not cover the view with plates. Screenshots: Saved/Screenshots/Afterform/50_Crowd*.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Characters/EnemyCharacter_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Characters/StatusEffectsComponent_AF.h"
#include "Components/PoseableMeshComponent.h"
#include "Core/DebugSubsystem_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Core/PlayerController_AF.h"
#include "AbilitySystemComponent.h"
#include "UI/HUD_AF.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "ImageUtils.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "UnrealClient.h"

namespace CrowdTestUtils_AF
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

	/** Returns the hero of the first player. */
	static AHeroCharacter_AF* GetHero()
	{
		UWorld* World = GetPlayWorld();
		APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
		return PlayerController ? Cast<AHeroCharacter_AF>(PlayerController->GetPawn()) : nullptr;
	}

	/** What the frame-by-frame watch saw. */
	struct FCrowdStats
	{
		/** Frames watched. */
		int32 Frames = 0;

		/** Times a body in front of the camera switched between drawn and not drawn. */
		int32 RenderToggles = 0;

		/** Times a body switched its visibility flag. */
		int32 VisibilityToggles = 0;

		/** Times an enemy moved more than a step in one frame. */
		int32 Jumps = 0;

		/** Most enemy plates visible in one frame. */
		int32 MostPlates = 0;

		/** Last state of each body: drawn last frame, visible flag, location. */
		TMap<TWeakObjectPtr<AEnemyCharacter_AF>, bool> WasRendered;
		TMap<TWeakObjectPtr<AEnemyCharacter_AF>, bool> WasVisible;
		TMap<TWeakObjectPtr<AEnemyCharacter_AF>, FVector> LastLocation;
	};
}

using namespace CrowdTestUtils_AF;

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FCrowdStep_AF, TFunction<void()>, Step);
bool FCrowdStep_AF::Update()
{
	Step();
	return true;
}

/** Watches the crowd for FrameCount frames. */
DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FCrowdWatch_AF, TSharedPtr<FCrowdStats>, Stats, int32, FrameCount);
bool FCrowdWatch_AF::Update()
{
	UWorld* World = GetPlayWorld();
	AHeroCharacter_AF* Hero = GetHero();
	if (!World || !Hero)
	{
		return true;
	}
	const float DeltaSeconds = FMath::Max(World->GetDeltaSeconds(), 0.001f);
	for (TActorIterator<AEnemyCharacter_AF> It(World); It; ++It)
	{
		AEnemyCharacter_AF* Enemy = *It;
		const UPoseableMeshComponent* Body = Enemy->FindComponentByClass<UPoseableMeshComponent>();
		if (!Enemy->IsAlive() || !Body || FVector::Dist(Enemy->GetActorLocation(), Hero->GetActorLocation()) > 6000.0f)
		{
			continue;
		}
		const TWeakObjectPtr<AEnemyCharacter_AF> Key(Enemy);
		const bool bRendered = Body->WasRecentlyRendered(0.0f);
		const bool bVisible = Body->IsVisible();
		if (const bool* Before = Stats->WasRendered.Find(Key); Before && *Before != bRendered)
		{
			++Stats->RenderToggles;
		}
		if (const bool* Before = Stats->WasVisible.Find(Key); Before && *Before != bVisible)
		{
			++Stats->VisibilityToggles;
		}
		// A run is ~20 m/s at most here; anything much faster in one frame is a teleport or a push-out.
		if (const FVector* Before = Stats->LastLocation.Find(Key); Before && FVector::Dist(*Before, Enemy->GetActorLocation()) > FMath::Max(150.0f, 4000.0f * DeltaSeconds))
		{
			++Stats->Jumps;
		}
		Stats->WasRendered.Add(Key, bRendered);
		Stats->WasVisible.Add(Key, bVisible);
		Stats->LastLocation.Add(Key, Enemy->GetActorLocation());
	}
	if (const AHUD_AF* Hud = Cast<AHUD_AF>(World->GetFirstPlayerController()->GetHUD()))
	{
		Stats->MostPlates = FMath::Max(Stats->MostPlates, Hud->CountVisiblePlates());
	}
	++Stats->Frames;
	return Stats->Frames >= FrameCount;
}

/** Saves a screenshot of the Play In Editor viewport. */
DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FCrowdShot_AF, FString, Name);
bool FCrowdShot_AF::Update()
{
	FViewport* Viewport = GEngine->GameViewport ? GEngine->GameViewport->Viewport : nullptr;
	TArray<FColor> Pixels;
	if (Viewport && Viewport->ReadPixels(Pixels))
	{
		for (FColor& Pixel : Pixels)
		{
			Pixel.A = 255;
		}
		TArray64<uint8> Png;
		FImageUtils::PNGCompressImageArray(Viewport->GetSizeXY().X, Viewport->GetSizeXY().Y, Pixels, Png);
		FFileHelper::SaveArrayToFile(Png, *(FPaths::ProjectSavedDir() / TEXT("Screenshots/Afterform") / Name + TEXT(".png")));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCrowdTest_AF, "Afterform.Visual.Crowd",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCrowdTest_AF::RunTest(const FString& Parameters)
{
	if (!FApp::CanEverRender())
	{
		AddInfo(TEXT("No rendering in this run (-nullrhi): crowd check skipped."));
		return true;
	}

	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_TestArena")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));

	// Two packs of twenty in front of the hero (the debug spawn command), the hero cannot die.
	ADD_LATENT_AUTOMATION_COMMAND(FCrowdStep_AF([]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		UDebugSubsystem_AF* Debug = UDebugSubsystem_AF::Get(GetPlayWorld());
		if (!Hero || !Debug)
		{
			return;
		}
		Hero->SetActorLocation(FVector(0.0f, -9000.0f, 400.0f), false, nullptr, ETeleportType::TeleportPhysics);
		Hero->GetController()->SetControlRotation(FRotator(-15.0f, 90.0f, 0.0f));
		Hero->SetActorRotation(FRotator(0.0f, 90.0f, 0.0f));
		Debug->SetGodMode(true);
		Debug->SpawnEnemies(TEXT("ChainWorker"), 20);
		Debug->SpawnEnemies(TEXT("SparkRunner"), 20);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.5f));

	TSharedPtr<FCrowdStats> Stats = MakeShared<FCrowdStats>();
	ADD_LATENT_AUTOMATION_COMMAND(FCrowdShot_AF(TEXT("50_CrowdA")));
	ADD_LATENT_AUTOMATION_COMMAND(FCrowdWatch_AF(Stats, 90));
	ADD_LATENT_AUTOMATION_COMMAND(FCrowdShot_AF(TEXT("50_CrowdB")));
	ADD_LATENT_AUTOMATION_COMMAND(FCrowdStep_AF([]() {}));
	ADD_LATENT_AUTOMATION_COMMAND(FCrowdShot_AF(TEXT("50_CrowdC")));
	ADD_LATENT_AUTOMATION_COMMAND(FCrowdStep_AF([this, Stats]()
	{
		const int32 Watched = Stats->WasRendered.Num();
		AddInfo(FString::Printf(TEXT("Crowd: %d bodies over %d frames: %d render toggles, %d visibility toggles, %d jumps"),
			Watched, Stats->Frames, Stats->RenderToggles, Stats->VisibilityToggles, Stats->Jumps));
		TestTrue(FString::Printf(TEXT("A crowd was watched (%d bodies)"), Watched), Watched >= 20);
		// A body may leave the screen or die now and then, but not blink every few frames.
		TestTrue(FString::Printf(TEXT("Bodies do not blink (%d visibility toggles)"), Stats->VisibilityToggles), Stats->VisibilityToggles <= Watched / 4);
		TestTrue(FString::Printf(TEXT("Bodies do not pop in and out of rendering (%d toggles)"), Stats->RenderToggles), Stats->RenderToggles <= Watched / 2);
		TestTrue(FString::Printf(TEXT("Nobody jumps around (%d jumps)"), Stats->Jumps), Stats->Jumps <= Watched / 4);
		TestTrue(FString::Printf(TEXT("A crowd shows only a few plates (at most %d)"), Stats->MostPlates), Stats->MostPlates > 0 && Stats->MostPlates <= 6);
	}));

	// Status tiles and their tooltips: Burning I, Distortion building, Sheltered (a buff); the cursor comes out (as with
	// Left Alt) and points at the first tile.
	ADD_LATENT_AUTOMATION_COMMAND(FCrowdStep_AF([]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		UDebugSubsystem_AF* Debug = UDebugSubsystem_AF::Get(GetPlayWorld());
		if (!Hero || !Debug)
		{
			return;
		}
		Debug->KillAllEnemies();
		// God mode blocks status buildup (invulnerable characters take none).
		Debug->SetGodMode(false);
		Hero->GetStatusEffects()->AddBuildup(EStatusEffect_AF::Burning, 150.0f);
		Hero->GetStatusEffects()->AddBuildup(EStatusEffect_AF::Distortion, 60.0f);
		Hero->GetAbilitySystemComponent()->AddLooseGameplayTag(GameplayTags_AF::StateSheltered);
		Cast<APlayerController_AF>(Hero->GetController())->SetFreeCursor(true);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FCrowdStep_AF([]()
	{
		APlayerController_AF* PlayerController = Cast<APlayerController_AF>(GetPlayWorld()->GetFirstPlayerController());
		const AHUD_AF* Hud = PlayerController ? Cast<AHUD_AF>(PlayerController->GetHUD()) : nullptr;
		if (Hud && Hud->GetStatusTileRects().Num() > 0)
		{
			const FVector2D Center = Hud->GetStatusTileRects()[0].GetCenter();
			PlayerController->SetMouseLocation(FMath::RoundToInt(Center.X), FMath::RoundToInt(Center.Y));
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FCrowdShot_AF(TEXT("51_StatusTooltip")));
	ADD_LATENT_AUTOMATION_COMMAND(FCrowdStep_AF([this]()
	{
		APlayerController_AF* PlayerController = Cast<APlayerController_AF>(GetPlayWorld()->GetFirstPlayerController());
		const AHUD_AF* Hud = PlayerController ? Cast<AHUD_AF>(PlayerController->GetHUD()) : nullptr;
		if (!TestNotNull(TEXT("The HUD is there"), Hud))
		{
			return;
		}
		TestTrue(FString::Printf(TEXT("Three status tiles (%d)"), Hud->GetStatusTileRects().Num()), Hud->GetStatusTileRects().Num() == 3);
		TestTrue(TEXT("The cursor is out"), PlayerController->IsFreeCursor() && PlayerController->bShowMouseCursor);
		TestTrue(FString::Printf(TEXT("Pointing at the first tile explains Burning (%s)"), *Hud->GetLastTooltip().Title),
			Hud->GetLastTooltip().bValid && Hud->GetLastTooltip().Title.StartsWith(TEXT("Burning")) && !Hud->GetLastTooltip().Body.IsEmpty());
		PlayerController->SetFreeCursor(false);
		TestFalse(TEXT("...and the cursor hides again"), PlayerController->bShowMouseCursor);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
