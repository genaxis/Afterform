// Visual check of the voxel heroes: runs the arena in Play In Editor and saves screenshots of Hans and Gwil
// in several poses to Saved/Screenshots. Needs rendering: in a -nullrhi run it is skipped.
// Run it alone: -ExecCmds="Automation RunTests Afterform.Visual; Quit"

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AbilitySystem/Attributes/HealthSet_AF.h"
#include "AbilitySystem/Attributes/ResourceSet_AF.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/PointLight.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Characters/CharacterData_AF.h"
#include "Characters/EnemyCharacter_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Characters/StatusEffectsComponent_AF.h"
#include "Characters/VoxelAnimator_AF.h"
#include "Core/DebugSubsystem_AF.h"
#include "Core/GameMode_AF.h"
#include "Core/PlayerController_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Core/SaveData_AF.h"
#include "Core/SaveSubsystem_AF.h"
#include "Core/RunSubsystem_AF.h"
#include "Data/GameData_AF.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "ImageUtils.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "UnrealClient.h"
#include "HAL/IConsoleManager.h"
#include "Internationalization/TextLocalizationManager.h"
#include "World/AbyssDirector_AF.h"
#include "World/AbyssPortal_AF.h"
#include "World/DimensionGoal_AF.h"
#include "World/HeroSwitchPoint_AF.h"
#include "World/Obelisk_AF.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "World/PingMarker_AF.h"
#include "World/TelegraphActor_AF.h"
#include "World/TerraceField_AF.h"

namespace VisualTestUtils_AF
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

	/** Switches the Play In Editor viewport between lit and unlit rendering. */
	static void SetViewMode(EViewModeIndex Mode)
	{
		if (GEngine->GameViewport)
		{
			GEngine->GameViewport->ViewModeIndex = Mode;
		}
	}

	/** Calm spot of the arena used for portraits. */
	static const FVector PortraitSpot(-6000.0f, -6000.0f, 400.0f);

	/** Yaw the hero faces in portraits: toward the arena's sun, so the visible side is lit. */
	static float PortraitYaw = 0.0f;

	/** Finds where the sun light comes from (yaw), to light the portraits from the front. */
	static float FindSunYaw(UWorld* World)
	{
		for (TActorIterator<ADirectionalLight> It(World); It; ++It)
		{
			// Shadows in the first renders showed the light arriving from the light actor's forward side.
			return It->GetActorForwardVector().Rotation().Yaw;
		}
		return 0.0f;
	}

	/**
	 * Places the hero at the portrait spot facing the sun, and looks at it with a free camera from ViewYaw degrees
	 * around it (0 = from the front), Distance cm away, camera Height cm above the ground.
	 */
	static void Portrait(float ViewYaw, float Distance, float Height)
	{
		AHeroCharacter_AF* Hero = GetHero();
		APlayerController* PlayerController = Hero ? Cast<APlayerController>(Hero->GetController()) : nullptr;
		if (!PlayerController)
		{
			return;
		}

		PortraitYaw = FindSunYaw(Hero->GetWorld());
		Hero->SetActorLocation(PortraitSpot, false, nullptr, ETeleportType::TeleportPhysics);
		Hero->SetActorRotation(FRotator(0.0f, PortraitYaw, 0.0f));
		PlayerController->SetControlRotation(FRotator(0.0f, PortraitYaw, 0.0f));

		const FVector Feet = Hero->GetActorLocation() - FVector(0.0f, 0.0f, Hero->GetSimpleCollisionHalfHeight());
		const FVector Target = Feet + FVector(0.0f, 0.0f, 300.0f);
		const FVector CameraLocation = Feet + FRotator(0.0f, PortraitYaw + ViewYaw, 0.0f).Vector() * Distance + FVector(0.0f, 0.0f, Height);
		ACameraActor* Camera = Hero->GetWorld()->SpawnActor<ACameraActor>(CameraLocation, (Target - CameraLocation).Rotation());
		if (Camera)
		{
			Camera->GetCameraComponent()->SetFieldOfView(50.0f);
			PlayerController->SetViewTarget(Camera);
		}

		// Key light next to the camera: the portrait reads the same whatever side the sun lights.
		const FVector LightLocation = CameraLocation + FRotator(0.0f, PortraitYaw + ViewYaw + 35.0f, 0.0f).Vector() * 300.0f + FVector(0.0f, 0.0f, 400.0f);
		if (APointLight* KeyLight = Hero->GetWorld()->SpawnActor<APointLight>(LightLocation, FRotator::ZeroRotator))
		{
			KeyLight->PointLightComponent->SetMobility(EComponentMobility::Movable);
			KeyLight->PointLightComponent->SetIntensity(400000.0f);
			KeyLight->PointLightComponent->SetAttenuationRadius(6000.0f);
			KeyLight->SetLifeSpan(1.2f);
		}
	}
}

using namespace VisualTestUtils_AF;

/** Runs a lambda once as a latent step. */
DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FVisualStep_AF, TFunction<void()>, Step);
bool FVisualStep_AF::Update()
{
	Step();
	return true;
}

/** Saves a screenshot of the game scene (without HUD and editor UI). */
DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FVisualShot_AF, FString, Name);
bool FVisualShot_AF::Update()
{
	// Read the pixels of the Play In Editor viewport only (no editor panels around it).
	FViewport* Viewport = GEngine->GameViewport ? GEngine->GameViewport->Viewport : nullptr;
	TArray<FColor> Pixels;
	if (!Viewport || !Viewport->ReadPixels(Pixels))
	{
		return true;
	}
	for (FColor& Pixel : Pixels)
	{
		Pixel.A = 255;
	}

	const FIntPoint Size = Viewport->GetSizeXY();
	TArray64<uint8> Png;
	FImageUtils::PNGCompressImageArray(Size.X, Size.Y, Pixels, Png);
	FFileHelper::SaveArrayToFile(Png, *(FPaths::ProjectSavedDir() / TEXT("Screenshots/Afterform") / Name + TEXT(".png")));
	return true;
}

/** One line of the grayscale check (GDD 5.13): two spots of the world and how far apart their gray must be. */
struct FGrayProbe_AF
{
	/** What is compared, for the report. */
	FString Label;

	/** The thing that must read. */
	FVector Subject = FVector::ZeroVector;

	/** What it stands on or next to. */
	FVector Background = FVector::ZeroVector;

	/** Lowest allowed difference, 0..1 of the gray scale. */
	float MinDifference = 0.0f;

	/** Above zero: Subject is the middle of a body this many cm high. The check then measures how far the body's pixels
	 *  stand from the background on average, lighter or darker, so edges and glowing parts count, not one spot of armor. */
	float BodyHeight = 0.0f;
};

namespace VisualTestUtils_AF
{
	/** The spots the next FGrayCheck_AF measures. */
	static TArray<FGrayProbe_AF> GrayProbes;

	/** Report of the whole test, written next to the screenshots. */
	static FString GrayReport;

	/** Gray of a pixel as a grayscale screenshot shows it, 0..1. */
	static float GrayOf(const FColor& Pixel)
	{
		return (0.2126f * Pixel.R + 0.7152f * Pixel.G + 0.0722f * Pixel.B) / 255.0f;
	}

	/** Average gray of a small square around a screen point, or -1 outside the picture. */
	static float AverageGray(const TArray<FColor>& Pixels, const FIntPoint& Size, const FVector2D& Center, int32 Radius)
	{
		float Sum = 0.0f;
		int32 Count = 0;
		for (int32 Y = FMath::RoundToInt(Center.Y) - Radius; Y <= FMath::RoundToInt(Center.Y) + Radius; ++Y)
		{
			for (int32 X = FMath::RoundToInt(Center.X) - Radius; X <= FMath::RoundToInt(Center.X) + Radius; ++X)
			{
				if (X >= 0 && Y >= 0 && X < Size.X && Y < Size.Y)
				{
					Sum += GrayOf(Pixels[Y * Size.X + X]);
					++Count;
				}
			}
		}
		return Count > 0 ? Sum / Count : -1.0f;
	}
}

/** Saves a screenshot and its grayscale copy (Name_Gray), the picture of the GDD 5.13 color check. */
DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FGrayShot_AF, FString, Name);
bool FGrayShot_AF::Update()
{
	FViewport* Viewport = GEngine->GameViewport ? GEngine->GameViewport->Viewport : nullptr;
	TArray<FColor> Pixels;
	if (!Viewport || !Viewport->ReadPixels(Pixels))
	{
		return true;
	}
	const FIntPoint Size = Viewport->GetSizeXY();
	const FString Folder = FPaths::ProjectSavedDir() / TEXT("Screenshots/Afterform");
	TArray<FColor> GrayPixels = Pixels;
	for (int32 Index = 0; Index < Pixels.Num(); ++Index)
	{
		Pixels[Index].A = 255;
		const uint8 Gray = (uint8)FMath::RoundToInt(GrayOf(Pixels[Index]) * 255.0f);
		GrayPixels[Index] = FColor(Gray, Gray, Gray, 255);
	}
	TArray64<uint8> Png;
	FImageUtils::PNGCompressImageArray(Size.X, Size.Y, Pixels, Png);
	FFileHelper::SaveArrayToFile(Png, *(Folder / Name + TEXT(".png")));
	TArray64<uint8> GrayPng;
	FImageUtils::PNGCompressImageArray(Size.X, Size.Y, GrayPixels, GrayPng);
	FFileHelper::SaveArrayToFile(GrayPng, *(Folder / Name + TEXT("_Gray.png")));
	return true;
}

/** Measures GrayProbes on the picture on screen; a pair that is too close in gray fails the test. */
DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FGrayCheck_AF, FAutomationTestBase*, Test);
bool FGrayCheck_AF::Update()
{
	UWorld* World = GetPlayWorld();
	APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
	FViewport* Viewport = GEngine->GameViewport ? GEngine->GameViewport->Viewport : nullptr;
	TArray<FColor> Pixels;
	if (!PlayerController || !Viewport || !Viewport->ReadPixels(Pixels))
	{
		Test->AddError(TEXT("Grayscale check: no picture to measure"));
		return true;
	}
	const FIntPoint Size = Viewport->GetSizeXY();
	for (const FGrayProbe_AF& Probe : GrayProbes)
	{
		FVector2D SubjectSpot;
		FVector2D BackgroundSpot;
		const bool bOnScreen = PlayerController->ProjectWorldLocationToScreen(Probe.Subject, SubjectSpot)
			&& PlayerController->ProjectWorldLocationToScreen(Probe.Background, BackgroundSpot);
		const float SubjectGray = bOnScreen ? AverageGray(Pixels, Size, SubjectSpot, 2) : -1.0f;
		// The background is averaged over a wider square: the floor's plates must not decide the result.
		const float BackgroundGray = bOnScreen ? AverageGray(Pixels, Size, BackgroundSpot, 10) : -1.0f;
		if (SubjectGray < 0.0f || BackgroundGray < 0.0f)
		{
			Test->AddError(FString::Printf(TEXT("Grayscale check: %s is outside the picture"), *Probe.Label));
			continue;
		}
		float Difference = FMath::Abs(SubjectGray - BackgroundGray);
		FVector2D BodyTop;
		if (Probe.BodyHeight > 0.0f && PlayerController->ProjectWorldLocationToScreen(Probe.Subject + FVector(0.0f, 0.0f, Probe.BodyHeight * 0.5f), BodyTop))
		{
			// The middle of the figure: a quarter of its height to each side, the width of an ordinary voxel body.
			const int32 HalfHeight = FMath::Max(FMath::RoundToInt(FMath::Abs(SubjectSpot.Y - BodyTop.Y)), 2);
			const int32 HalfWidth = FMath::Max(HalfHeight / 4, 2);
			float Sum = 0.0f;
			int32 Count = 0;
			for (int32 Y = FMath::RoundToInt(SubjectSpot.Y) - HalfHeight; Y <= FMath::RoundToInt(SubjectSpot.Y) + HalfHeight; ++Y)
			{
				for (int32 X = FMath::RoundToInt(SubjectSpot.X) - HalfWidth; X <= FMath::RoundToInt(SubjectSpot.X) + HalfWidth; ++X)
				{
					if (X >= 0 && Y >= 0 && X < Size.X && Y < Size.Y)
					{
						Sum += FMath::Abs(GrayOf(Pixels[Y * Size.X + X]) - BackgroundGray);
						++Count;
					}
				}
			}
			Difference = Count > 0 ? Sum / Count : 0.0f;
		}
		const FString Line = FString::Printf(TEXT("%s: %.0f%% against %.0f%%, difference %.0f%% (needed %.0f%%)"), *Probe.Label,
			SubjectGray * 100.0f, BackgroundGray * 100.0f, Difference * 100.0f, Probe.MinDifference * 100.0f);
		GrayReport += Line + LINE_TERMINATOR;
		Test->AddInfo(Line);
		if (Difference < Probe.MinDifference)
		{
			Test->AddError(TEXT("Grayscale check failed: ") + Line);
		}
	}
	FFileHelper::SaveStringToFile(GrayReport, *(FPaths::ProjectSavedDir() / TEXT("Screenshots/Afterform/GrayCheck.txt")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVisualCheckTest_AF, "Shots.HeroModels",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FVisualCheckTest_AF::RunTest(const FString& Parameters)
{
	if (!FApp::CanEverRender())
	{
		AddInfo(TEXT("No rendering in this run (-nullrhi): visual check skipped."));
		return true;
	}

	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_TestArena")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));

	auto Shot = [this](const TCHAR* Name, float ViewYaw, TFunction<void()> Action = nullptr, float Delay = 0.8f)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([ViewYaw, Action]()
		{
			Portrait(ViewYaw, 1500.0f, 420.0f);
			if (Action)
			{
				Action();
			}
		}));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(Delay));
		ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(Name));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.4f));
	};
	auto Press = [](const FGameplayTag& InputTag) { return [InputTag]() { if (AHeroCharacter_AF* Hero = GetHero()) { Hero->GetELAbilitySystem()->AbilityInputTagPressed(InputTag); } }; };
	auto Release = [](const FGameplayTag& InputTag) { return [InputTag]() { if (AHeroCharacter_AF* Hero = GetHero()) { Hero->GetELAbilitySystem()->AbilityInputTagReleased(InputTag); } }; };
	auto Swing = [](float Arc, bool bHeavy) { return [Arc, bHeavy]() { if (AHeroCharacter_AF* Hero = GetHero()) { Hero->PlayWeaponSwing(2.0f, Arc, bHeavy); } }; };

	// The body must render the voxel model with the shared voxel material and its painted colors.
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([this]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		// The body the hero's effects use: the moving skeletal model (or the Static Mesh when there is none).
		UMeshComponent* Body = Hero ? static_cast<const ACharacterBase_AF*>(Hero)->GetBodyMeshForEffects() : nullptr;
		if (TestNotNull(TEXT("Hero has a voxel body"), Body))
		{
			const UMaterialInterface* Material = Body->GetMaterial(0);
			TestTrue(TEXT("Voxel body is visible"), Body->IsVisible());
			TestTrue(TEXT("Voxel body uses M_Voxel"), Material && Material->GetMaterial() && Material->GetMaterial()->GetName() == TEXT("M_Voxel"));
		}
	}));

	// Hans: unlit colors, front, three quarters, side, guard, swings.
	// Unlit view: shows the painted colors exactly, whatever the lighting.
	Shot(TEXT("00_HansUnlit"), 0.0f, []() { SetViewMode(VMI_Unlit); });
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]() { SetViewMode(VMI_Lit); }));
	Shot(TEXT("01_HansFront"), 0.0f);
	Shot(TEXT("02_HansThreeQuarter"), 40.0f);
	Shot(TEXT("03_HansSide"), 90.0f);
	Shot(TEXT("04_HansGuard"), 30.0f, Press(GameplayTags_AF::InputTagAttackSecondary));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF(Release(GameplayTags_AF::InputTagAttackSecondary)));
	Shot(TEXT("05_HansHeavySwing"), 60.0f, Swing(0.0f, true), 0.6f);
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.2f));
	Shot(TEXT("06_HansLightSwing"), 20.0f, Swing(120.0f, false), 0.5f);
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.2f));

	// Skill motions (gold standard, stage 3): each shot is taken 0.8 s into a motion stretched so that moment is its key
	// pose, from farther away and without the HUD, so the whole body and weapon are in the picture.
	auto Motion = [](FName Clip, float Duration, bool bHold = false) { return [Clip, Duration, bHold]() { if (AHeroCharacter_AF* Hero = GetHero()) { Hero->PlayMotion(Clip, Duration, bHold); } }; };
	auto ShowHud = [](bool bShow)
	{
		return [bShow]()
		{
			APlayerController* PlayerController = GetPlayWorld() ? GetPlayWorld()->GetFirstPlayerController() : nullptr;
			if (PlayerController && PlayerController->GetHUD())
			{
				PlayerController->GetHUD()->bShowHUD = bShow;
			}
		};
	};
	auto MotionShot = [this](const TCHAR* Name, float ViewYaw, TFunction<void()> Action, float Delay = 0.8f)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([ViewYaw, Action]()
		{
			Portrait(ViewYaw, 2700.0f, 380.0f);
			Action();
		}));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(Delay));
		ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(Name));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.4f));
	};
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF(ShowHud(false)));
	MotionShot(TEXT("35_HansAnvilStrike"), 75.0f, Motion(VoxelClips_AF::SkillAnvil, 1.1f));
	MotionShot(TEXT("36_HansBridge"), 45.0f, Motion(VoxelClips_AF::SkillBridge, 3.0f, true));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	MotionShot(TEXT("37_HansSunder"), 60.0f, Motion(VoxelClips_AF::SkillSunder, 1.0f));
	MotionShot(TEXT("38_HansAwaken"), 25.0f, Motion(VoxelClips_AF::Awaken, 0.9f));
	// A heavy hit makes the body stagger back a step (the peak comes ~0.12 s after the blow).
	MotionShot(TEXT("39_HansHitStagger"), 85.0f, []() { if (AHeroCharacter_AF* Hero = GetHero()) { Hero->GetVoxelAnimator()->PlayHitReaction(true); } }, 0.12f);
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF(ShowHud(true)));

	// Gwil: front, three quarters, aiming, drawing.
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([this]()
	{
		UWorld* World = GetPlayWorld();
		AGameMode_AF* GameMode = World ? World->GetAuthGameMode<AGameMode_AF>() : nullptr;
		UClass* GwilClass = LoadClass<AHeroCharacter_AF>(nullptr, TEXT("/Game/Afterform/Blueprints/Characters/BP_HeroGwil.BP_HeroGwil_C"));
		TestNotNull(TEXT("Switched to Gwil"), GameMode && GwilClass ? GameMode->SwitchHero(GetHero(), GwilClass, true) : nullptr);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	Shot(TEXT("07_GwilUnlit"), 0.0f, []() { SetViewMode(VMI_Unlit); });
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]() { SetViewMode(VMI_Lit); }));
	Shot(TEXT("07_GwilFront"), 0.0f);
	Shot(TEXT("08_GwilThreeQuarter"), -40.0f);
	Shot(TEXT("09_GwilAiming"), 90.0f, Press(GameplayTags_AF::InputTagAttackSecondary));
	Shot(TEXT("10_GwilDrawing"), 60.0f, Press(GameplayTags_AF::InputTagAttackHeavy));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF(Release(GameplayTags_AF::InputTagAttackHeavy)));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF(Release(GameplayTags_AF::InputTagAttackSecondary)));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));

	// Gwil's skill motions: the Ebb leap drawn in the air, Dexo's call, the snare set on one knee, the Awakening.
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF(ShowHud(false)));
	MotionShot(TEXT("40_GwilEbb"), 80.0f, Motion(VoxelClips_AF::SkillEbb, 4.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));
	MotionShot(TEXT("41_GwilDexo"), 30.0f, Motion(VoxelClips_AF::SkillDexo, 2.7f));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.6f));
	MotionShot(TEXT("42_GwilSnare"), 60.0f, Motion(VoxelClips_AF::SkillSnare, 1.35f));
	MotionShot(TEXT("43_GwilAwaken"), 25.0f, Motion(VoxelClips_AF::Awaken, 0.9f));

	// Gark and Lancer: front, three quarters, their strikes and skill motions (still without the HUD).
	auto SwitchTo = [this, ShowHud](const TCHAR* BlueprintPath)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([this, BlueprintPath]()
		{
			UWorld* World = GetPlayWorld();
			AGameMode_AF* GameMode = World ? World->GetAuthGameMode<AGameMode_AF>() : nullptr;
			UClass* HeroClass = LoadClass<AHeroCharacter_AF>(nullptr, BlueprintPath);
			TestNotNull(FString::Printf(TEXT("Switched to %s"), BlueprintPath), GameMode && HeroClass ? GameMode->SwitchHero(GetHero(), HeroClass, true) : nullptr);
		}));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
		ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF(ShowHud(false)));
	};
	auto SwingFor = [](float Duration, float Arc, bool bHeavy) { return [Duration, Arc, bHeavy]() { if (AHeroCharacter_AF* Hero = GetHero()) { Hero->PlayWeaponSwing(Duration, Arc, bHeavy); } }; };
	SwitchTo(TEXT("/Game/Afterform/Blueprints/Characters/BP_HeroGark.BP_HeroGark_C"));
	MotionShot(TEXT("60_GarkFront"), 0.0f, []() {});
	MotionShot(TEXT("61_GarkThreeQuarter"), 40.0f, []() {});
	MotionShot(TEXT("62_GarkStep"), 75.0f, Motion(VoxelClips_AF::SkillStep, 1.1f));
	MotionShot(TEXT("63_GarkVerdict"), 20.0f, SwingFor(1.6f, 330.0f, false));
	MotionShot(TEXT("64_GarkAwaken"), 25.0f, Motion(VoxelClips_AF::AwakenSentence, 0.9f));
	MotionShot(TEXT("64b_GarkMask"), 30.0f, Motion(VoxelClips_AF::SkillMask, 1.6f));
	SwitchTo(TEXT("/Game/Afterform/Blueprints/Characters/BP_HeroLancer.BP_HeroLancer_C"));
	MotionShot(TEXT("65_LancerFront"), 0.0f, []() {});
	MotionShot(TEXT("66_LancerThreeQuarter"), 40.0f, []() {});
	MotionShot(TEXT("67_LancerThrust"), 80.0f, SwingFor(1.8f, 20.0f, false));
	MotionShot(TEXT("68_LancerLunge"), 80.0f, Motion(VoxelClips_AF::SkillLunge, 1.6f));
	MotionShot(TEXT("69_LancerPlant"), 45.0f, Motion(VoxelClips_AF::SkillPlant, 3.0f, true));
	MotionShot(TEXT("70_LancerThrow"), 70.0f, Motion(VoxelClips_AF::SkillThrow, 2.6f));
	MotionShot(TEXT("71_LancerAwaken"), 25.0f, Motion(VoxelClips_AF::Awaken, 0.9f));

	// Nemo and Rice: front, three quarters, both of Nemo's protocols, Rice's shots, their skill motions; then each with the HUD.
	auto VexMode = [](bool bOn)
	{
		return [bOn]()
		{
			if (AHeroCharacter_AF* Hero = GetHero())
			{
				Hero->GetAbilitySystemComponent()->SetLooseGameplayTagCount(GameplayTags_AF::StateVexMode, bOn ? 1 : 0);
			}
		};
	};
	SwitchTo(TEXT("/Game/Afterform/Blueprints/Characters/BP_HeroNemo.BP_HeroNemo_C"));
	MotionShot(TEXT("72_NemoFront"), 0.0f, []() {});
	MotionShot(TEXT("73_NemoThreeQuarter"), 40.0f, []() {});
	MotionShot(TEXT("74_NemoSpekCut"), 30.0f, SwingFor(1.4f, 100.0f, false));
	MotionShot(TEXT("75_NemoVex"), 70.0f, VexMode(true), 0.5f);
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF(VexMode(false)));
	MotionShot(TEXT("76_NemoServo"), 80.0f, Motion(VoxelClips_AF::SkillServo, 1.6f));
	MotionShot(TEXT("77_NemoScan"), 30.0f, Motion(VoxelClips_AF::SkillScan, 1.6f));
	MotionShot(TEXT("77b_NemoSwitch"), 30.0f, Motion(VoxelClips_AF::SkillSwitch, 1.2f));
	MotionShot(TEXT("78_NemoAwaken"), 25.0f, Motion(VoxelClips_AF::Awaken, 0.9f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF(ShowHud(true)));
	Shot(TEXT("79_NemoHud"), 20.0f);
	SwitchTo(TEXT("/Game/Afterform/Blueprints/Characters/BP_HeroRice.BP_HeroRice_C"));
	MotionShot(TEXT("80_RiceFront"), 0.0f, []() {});
	MotionShot(TEXT("81_RiceThreeQuarter"), 40.0f, []() {});
	MotionShot(TEXT("82_RiceShot"), 60.0f, SwingFor(1.4f, 20.0f, false));
	MotionShot(TEXT("83_RiceJet"), 80.0f, Motion(VoxelClips_AF::SkillJet, 1.6f));
	MotionShot(TEXT("84_RiceFan"), 20.0f, Motion(VoxelClips_AF::SkillFan, 1.6f));
	MotionShot(TEXT("85_RiceBurst"), 60.0f, Motion(VoxelClips_AF::SkillBurst, 1.6f));
	MotionShot(TEXT("86_RiceAwaken"), 25.0f, Motion(VoxelClips_AF::Awaken, 0.9f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF(ShowHud(true)));
	Shot(TEXT("87_RiceHud"), 20.0f);

	// Spite and Umas: front, three quarters, throws and shots, their skill motions; then each with the HUD.
	SwitchTo(TEXT("/Game/Afterform/Blueprints/Characters/BP_HeroSpite.BP_HeroSpite_C"));
	MotionShot(TEXT("88_SpiteFront"), 0.0f, []() {});
	MotionShot(TEXT("89_SpiteThreeQuarter"), 40.0f, []() {});
	MotionShot(TEXT("90_SpiteThrow"), 70.0f, SwingFor(1.8f, 60.0f, false));
	MotionShot(TEXT("91_SpiteLob"), 70.0f, SwingFor(1.8f, 0.0f, true));
	MotionShot(TEXT("92_SpiteSpring"), 60.0f, Motion(VoxelClips_AF::SkillSpring, 1.6f));
	MotionShot(TEXT("93_SpiteGift"), 45.0f, Motion(VoxelClips_AF::SkillGift, 1.2f));
	MotionShot(TEXT("94_SpiteTarget"), 45.0f, Motion(VoxelClips_AF::SkillTarget, 1.6f));
	MotionShot(TEXT("95_SpiteAwaken"), 25.0f, Motion(VoxelClips_AF::Awaken, 1.6f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF(ShowHud(true)));
	Shot(TEXT("96_SpiteHud"), 20.0f);
	SwitchTo(TEXT("/Game/Afterform/Blueprints/Characters/BP_HeroUmas.BP_HeroUmas_C"));
	MotionShot(TEXT("97_UmasFront"), 0.0f, []() {});
	MotionShot(TEXT("98_UmasThreeQuarter"), 40.0f, []() {});
	MotionShot(TEXT("99_UmasShot"), 70.0f, SwingFor(1.8f, 0.0f, true));
	MotionShot(TEXT("100_UmasButt"), 70.0f, SwingFor(1.8f, 60.0f, false));
	MotionShot(TEXT("101_UmasSlide"), 80.0f, Motion(VoxelClips_AF::SkillSlide, 1.6f));
	MotionShot(TEXT("102_UmasDeploy"), 45.0f, Motion(VoxelClips_AF::SkillDeploy, 2.2f));
	MotionShot(TEXT("103_UmasDrone"), 30.0f, Motion(VoxelClips_AF::SkillDrone, 3.0f));
	MotionShot(TEXT("104_UmasAwaken"), 60.0f, Motion(VoxelClips_AF::Awaken, 1.2f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF(ShowHud(true)));
	Shot(TEXT("105_UmasHud"), 20.0f);

	// Callisto and Zart: front, three quarters, strikes, their skill motions; then each with the HUD.
	SwitchTo(TEXT("/Game/Afterform/Blueprints/Characters/BP_HeroCallisto.BP_HeroCallisto_C"));
	MotionShot(TEXT("106_CallistoFront"), 0.0f, []() {});
	MotionShot(TEXT("107_CallistoThreeQuarter"), 40.0f, []() {});
	MotionShot(TEXT("108_CallistoThrust"), 80.0f, SwingFor(1.8f, 20.0f, false));
	MotionShot(TEXT("109_CallistoJata"), 80.0f, SwingFor(1.8f, 0.0f, true));
	MotionShot(TEXT("110_CallistoPoint"), 60.0f, Motion(VoxelClips_AF::SkillPoint, 1.6f));
	MotionShot(TEXT("111_CallistoBanner"), 45.0f, Motion(VoxelClips_AF::SkillBanner, 1.6f));
	MotionShot(TEXT("112_CallistoOrder"), 30.0f, Motion(VoxelClips_AF::SkillOrder, 1.6f));
	MotionShot(TEXT("113_CallistoAwaken"), 25.0f, Motion(VoxelClips_AF::Awaken, 1.2f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF(ShowHud(true)));
	Shot(TEXT("114_CallistoHud"), 20.0f);
	SwitchTo(TEXT("/Game/Afterform/Blueprints/Characters/BP_HeroZart.BP_HeroZart_C"));
	MotionShot(TEXT("115_ZartFront"), 0.0f, []() {});
	MotionShot(TEXT("116_ZartThreeQuarter"), 40.0f, []() {});
	MotionShot(TEXT("117_ZartThrust"), 80.0f, SwingFor(1.8f, 20.0f, false));
	MotionShot(TEXT("117b_ZartFinish"), 65.0f, SwingFor(1.8f, 30.0f, false));
	MotionShot(TEXT("118_ZartSlam"), 60.0f, SwingFor(1.4f, 0.0f, true));
	MotionShot(TEXT("119_ZartUnroll"), 70.0f, Motion(VoxelClips_AF::SkillUnroll, 1.6f));
	MotionShot(TEXT("120_ZartSeal"), 45.0f, Motion(VoxelClips_AF::SkillSeal, 1.6f));
	MotionShot(TEXT("121_ZartCancel"), 45.0f, Motion(VoxelClips_AF::SkillCancel, 1.6f));
	MotionShot(TEXT("122_ZartAwaken"), 25.0f, Motion(VoxelClips_AF::Awaken, 1.2f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF(ShowHud(true)));
	Shot(TEXT("123_ZartHud"), 20.0f);

	// Okin and Frida: front, three quarters, strikes, their skill motions; then each with the HUD.
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF(ShowHud(false)));
	SwitchTo(TEXT("/Game/Afterform/Blueprints/Characters/BP_HeroOkin.BP_HeroOkin_C"));
	MotionShot(TEXT("140_OkinFront"), 0.0f, []() {});
	MotionShot(TEXT("141_OkinThreeQuarter"), 40.0f, []() {});
	MotionShot(TEXT("142_OkinPunch"), 80.0f, SwingFor(1.8f, 20.0f, false));
	MotionShot(TEXT("143_OkinPalmBlow"), 60.0f, SwingFor(1.8f, 170.0f, false));
	MotionShot(TEXT("144_OkinGrip"), 70.0f, SwingFor(1.4f, 0.0f, true));
	MotionShot(TEXT("145_OkinCharge"), 70.0f, Motion(VoxelClips_AF::SkillCharge, 1.6f));
	MotionShot(TEXT("146_OkinRaise"), 30.0f, Motion(VoxelClips_AF::SkillRaise, 1.6f));
	MotionShot(TEXT("147_OkinPalm"), 60.0f, Motion(VoxelClips_AF::SkillPalm, 1.6f));
	MotionShot(TEXT("148_OkinAwaken"), 25.0f, Motion(VoxelClips_AF::Awaken, 1.2f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF(ShowHud(true)));
	Shot(TEXT("149_OkinHud"), 20.0f);
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF(ShowHud(false)));
	SwitchTo(TEXT("/Game/Afterform/Blueprints/Characters/BP_HeroFrida.BP_HeroFrida_C"));
	MotionShot(TEXT("150_FridaFront"), 0.0f, []() {});
	MotionShot(TEXT("151_FridaThreeQuarter"), 40.0f, []() {});
	MotionShot(TEXT("152_FridaSwing"), 80.0f, SwingFor(1.8f, 90.0f, false));
	MotionShot(TEXT("153_FridaHeavy"), 60.0f, SwingFor(1.4f, 0.0f, true));
	MotionShot(TEXT("154_FridaToll"), 45.0f, Motion(VoxelClips_AF::SkillToll, 1.6f));
	MotionShot(TEXT("155_FridaVeil"), 45.0f, Motion(VoxelClips_AF::SkillVeil, 1.6f));
	MotionShot(TEXT("156_FridaFilter"), 30.0f, Motion(VoxelClips_AF::SkillFilter, 1.6f));
	MotionShot(TEXT("157_FridaAwaken"), 25.0f, Motion(VoxelClips_AF::Awaken, 1.2f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF(ShowHud(true)));
	Shot(TEXT("158_FridaHud"), 20.0f);
	SwitchTo(TEXT("/Game/Afterform/Blueprints/Characters/BP_HeroGwil.BP_HeroGwil_C"));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF(ShowHud(true)));

	// Gwil next to enemies, seen from his own camera: scale check.
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]()
	{
		if (AHeroCharacter_AF* Hero = GetHero())
		{
			Cast<APlayerController>(Hero->GetController())->SetViewTarget(Hero);
			AEnemyCharacter_AF* Enemy = nullptr;
			for (TActorIterator<AEnemyCharacter_AF> It(Hero->GetWorld()); It && !Enemy; ++It)
			{
				Enemy = It->IsAlive() ? *It : nullptr;
			}
			if (Enemy)
			{
				const FVector Spot = Enemy->GetActorLocation() + FVector(-1500.0f, -1500.0f, 0.0f);
				Hero->SetActorLocation(Spot, false, nullptr, ETeleportType::TeleportPhysics);
				Hero->GetController()->SetControlRotation(FRotator(-10.0f, 45.0f, 0.0f));
			}
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.6f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(TEXT("11_GwilAndEnemies")));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));

	// Enemy line-up: one of each kind side by side in front of a free camera; the two on the right start an attack (windup pose).
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([this]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		UWorld* World = Hero->GetWorld();
		TMap<FString, AEnemyCharacter_AF*> ByKind;
		for (TActorIterator<AEnemyCharacter_AF> It(World); It; ++It)
		{
			// The mini-boss stays in its own arena (it has its own shot below).
			if (It->IsAlive() && !It->IsBoss() && !ByKind.Contains(It->GetDisplayName().ToString()))
			{
				ByKind.Add(It->GetDisplayName().ToString(), *It);
			}
		}
		TestEqual(TEXT("Seven enemy kinds for the line-up (with the two elites)"), ByKind.Num(), 7);

		// The hero waits behind the camera (still on the arena floor); the enemies are held in place for the photo.
		// The Anchor Acolyte stands among them, so its chains to the nearest allies are in the shot.
		Hero->SetActorLocation(PortraitSpot + FVector(0.0f, -6500.0f, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
		static const TCHAR* Order[] = { TEXT("Spark Runner"), TEXT("Chain Worker"), TEXT("Anchor Acolyte"), TEXT("Chain Herald"),
			TEXT("Celestial Hook-Executioner"), TEXT("Forge Overseer"), TEXT("Furnace Shooter") };
		float X = -3600.0f;
		for (const TCHAR* Kind : Order)
		{
			if (AEnemyCharacter_AF* Enemy = ByKind.FindRef(Kind))
			{
				const FVector Spot = PortraitSpot + FVector(X, 0.0f, Enemy->GetSimpleCollisionHalfHeight() - 395.0f);
				Enemy->SetActorLocationAndRotation(Spot, FRotator(0.0f, -90.0f, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
				Enemy->GetCharacterMovement()->DisableMovement();
				if (FCString::Strcmp(Kind, TEXT("Forge Overseer")) == 0 || FCString::Strcmp(Kind, TEXT("Chain Worker")) == 0)
				{
					Enemy->TryStartAttack();
				}
			}
			X += 1200.0f;
		}

		APlayerController* PlayerController = Cast<APlayerController>(Hero->GetController());
		if (PlayerController->GetHUD())
		{
			PlayerController->GetHUD()->bShowHUD = false;
		}
		const FVector CameraLocation = PortraitSpot + FVector(0.0f, -6200.0f, 350.0f);
		if (ACameraActor* Camera = World->SpawnActor<ACameraActor>(CameraLocation, (PortraitSpot + FVector(0.0f, 0.0f, 200.0f) - CameraLocation).Rotation()))
		{
			Camera->GetCameraComponent()->SetFieldOfView(70.0f);
			PlayerController->SetViewTarget(Camera);
		}
		if (APointLight* KeyLight = World->SpawnActor<APointLight>(CameraLocation + FVector(1000.0f, 0.0f, 1500.0f), FRotator::ZeroRotator))
		{
			KeyLight->PointLightComponent->SetMobility(EComponentMobility::Movable);
			KeyLight->PointLightComponent->SetIntensity(2000000.0f);
			KeyLight->PointLightComponent->SetAttenuationRadius(12000.0f);
			KeyLight->SetLifeSpan(1.5f);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(TEXT("12_EnemyLineUp")));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]()
	{
		if (AHeroCharacter_AF* Hero = GetHero())
		{
			APlayerController* PlayerController = Cast<APlayerController>(Hero->GetController());
			PlayerController->SetViewTarget(Hero);
			if (PlayerController->GetHUD())
			{
				PlayerController->GetHUD()->bShowHUD = true;
			}
			Hero->SetActorLocation(PortraitSpot + FVector(0.0f, -4000.0f, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
			Hero->GetController()->SetControlRotation(FRotator(-10.0f, 90.0f, 0.0f));
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));

	// HUD states: pings of three players (close spot, enemy, one behind the camera), low health, timed statuses.
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([this]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		UWorld* World = Hero->GetWorld();
		auto SpawnPing = [World](const FVector& Location, ACharacterBase_AF* Target, const TCHAR* Owner, int32 PlayerId)
		{
			APingMarker_AF* Ping = World->SpawnActorDeferred<APingMarker_AF>(APingMarker_AF::StaticClass(), FTransform(Location));
			if (Ping)
			{
				Ping->Configure(Target, Owner, PlayerId);
				Ping->FinishSpawning(FTransform(Location));
			}
			return Ping;
		};

		const FVector Feet = Hero->GetActorLocation() - FVector(0.0f, 0.0f, Hero->GetSimpleCollisionHalfHeight());
		const FVector Forward = Hero->GetControlRotation().Vector().GetSafeNormal2D();
		TestNotNull(TEXT("Close ping spawned"), SpawnPing(Feet + Forward * 2600.0f + FVector(0.0f, 0.0f, 60.0f), nullptr, TEXT("Hero"), 0));
		for (TActorIterator<AEnemyCharacter_AF> It(World); It; ++It)
		{
			if (It->IsAlive())
			{
				SpawnPing(It->GetActorLocation(), *It, TEXT("Ally"), 1);
				break;
			}
		}
		SpawnPing(Feet - Forward * 9000.0f, nullptr, TEXT("Friend"), 2);

		UAbilitySystemComponent_AF* AbilitySystem = Hero->GetELAbilitySystem();
		AbilitySystem->SetNumericAttributeBase(UHealthSet_AF::GetHealthAttribute(), Hero->GetMaxHealth() * 0.18f);
		AbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateReturnProtection), 12.0f);

		// Negative effects in the HUD: Burning III, Poison II (strengthened by fire), Weakening building up.
		if (UStatusEffectsComponent_AF* Effects = Hero->GetStatusEffects())
		{
			Effects->AddBuildup(EStatusEffect_AF::Burning, 300.0f);
			Effects->AddBuildup(EStatusEffect_AF::Poison, 220.0f);
			Effects->AddBuildup(EStatusEffect_AF::Weakening, 70.0f);
		}
		for (TActorIterator<AEnemyCharacter_AF> It(World); It; ++It)
		{
			if (It->IsAlive() && It->GetStatusEffects())
			{
				It->GetStatusEffects()->AddBuildup(EStatusEffect_AF::Burning, 150.0f);
			}
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.7f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(TEXT("13_HudPingsLowHealth")));

	// Mini-boss: the hero stands at the edge of the Warden's arena; phase 2 raises the anchors (boss bar: anchored).
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([this]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Warden = nullptr;
		for (TActorIterator<AEnemyCharacter_AF> It(Hero ? Hero->GetWorld() : nullptr); It && Hero; ++It)
		{
			Warden = It->IsBoss() && It->GetRole() == EEnemyRole_AF::MiniBoss ? *It : Warden;
		}
		if (!TestNotNull(TEXT("Mini-boss for the boss shot"), Warden) || !Hero)
		{
			return;
		}
		if (AController* AIController = Warden->GetController())
		{
			AIController->UnPossess();
		}
		Hero->GetStatusEffects()->ClearEffect(EStatusEffect_AF::Burning);
		Hero->GetAbilitySystemComponent()->SetNumericAttributeBase(UHealthSet_AF::GetHealthAttribute(), Hero->GetMaxHealth());
		// South of the Warden, between two standing stones of the arena edge, so the camera sees the whole mask.
		const FVector Spot = Warden->GetActorLocation() + FVector(0.0f, -2600.0f, 0.0f);
		Hero->SetActorLocation(FVector(Spot.X, Spot.Y, Hero->GetActorLocation().Z), false, nullptr, ETeleportType::TeleportPhysics);
		Warden->FaceLocation(Hero->GetActorLocation());

		// A free camera beside the hero looks up at the mask; the HUD (boss bar) still draws on top.
		const FVector CameraLocation = Warden->GetActorLocation() + FVector(1100.0f, -3300.0f, -200.0f);
		if (ACameraActor* Camera = Hero->GetWorld()->SpawnActor<ACameraActor>(CameraLocation, (Warden->GetActorLocation() + FVector(0.0f, 0.0f, 150.0f) - CameraLocation).Rotation()))
		{
			Camera->GetCameraComponent()->SetFieldOfView(70.0f);
			Cast<APlayerController>(Hero->GetController())->SetViewTarget(Camera);
		}
		Warden->GetAbilitySystemComponent()->SetNumericAttributeBase(UHealthSet_AF::GetHealthAttribute(), Warden->GetMaxHealth() * 0.6f);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.2f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(TEXT("15_MiniBossWarden")));

	// Dimension boss Talos Varlo in its last phase, furnaces two-thirds hot (boss bar: furnace heat).
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([this]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Talos = nullptr;
		for (TActorIterator<AEnemyCharacter_AF> It(Hero ? Hero->GetWorld() : nullptr); It && Hero; ++It)
		{
			Talos = It->GetRole() == EEnemyRole_AF::Boss ? *It : Talos;
		}
		if (!TestNotNull(TEXT("Dimension boss for the boss shot"), Talos) || !Hero)
		{
			return;
		}
		if (AController* AIController = Talos->GetController())
		{
			AIController->UnPossess();
		}
		const FVector Spot = Talos->GetActorLocation() + FVector(2600.0f, 0.0f, 0.0f);
		Hero->SetActorLocation(FVector(Spot.X, Spot.Y, Hero->GetActorLocation().Z), false, nullptr, ETeleportType::TeleportPhysics);
		Talos->FaceLocation(Hero->GetActorLocation());
		Talos->GetAbilitySystemComponent()->SetNumericAttributeBase(UHealthSet_AF::GetHealthAttribute(), Talos->GetMaxHealth() * 0.3f);
		const FVector CameraLocation = Talos->GetActorLocation() + FVector(3300.0f, 1300.0f, -150.0f);
		if (ACameraActor* Camera = Hero->GetWorld()->SpawnActor<ACameraActor>(CameraLocation, (Talos->GetActorLocation() + FVector(0.0f, 0.0f, 100.0f) - CameraLocation).Rotation()))
		{
			Camera->GetCameraComponent()->SetFieldOfView(70.0f);
			Cast<APlayerController>(Hero->GetController())->SetViewTarget(Camera);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]()
	{
		for (TActorIterator<AEnemyCharacter_AF> It(GetHero() ? GetHero()->GetWorld() : nullptr); It; ++It)
		{
			if (It->GetRole() == EEnemyRole_AF::Boss)
			{
				It->AddHeat(68.0f);
			}
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(TEXT("16_BossTalos")));

	// Dimension Guardian: first its pillar of light seen from the start (a landmark of the whole area), ...
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([this]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Tarvel = nullptr;
		for (TActorIterator<AEnemyCharacter_AF> It(Hero ? Hero->GetWorld() : nullptr); It && Hero; ++It)
		{
			Tarvel = It->IsGuardian() ? *It : Tarvel;
		}
		if (!TestNotNull(TEXT("Guardian for the guardian shots"), Tarvel) || !Hero)
		{
			return;
		}
		if (AController* AIController = Tarvel->GetController())
		{
			AIController->UnPossess();
		}
		// Near the start, off to the side of the central obelisk, looking north at the middle of the pillar.
		Hero->SetActorLocation(FVector(3000.0f, -900.0f, Hero->GetActorLocation().Z), false, nullptr, ETeleportType::TeleportPhysics);
		const FVector CameraLocation(3000.0f, -2400.0f, 700.0f);
		const FVector PillarMiddle = Tarvel->GetActorLocation() + FVector(0.0f, 0.0f, 3000.0f);
		if (ACameraActor* Camera = Hero->GetWorld()->SpawnActor<ACameraActor>(CameraLocation, (PillarMiddle - CameraLocation).Rotation()))
		{
			Camera->GetCameraComponent()->SetFieldOfView(80.0f);
			Cast<APlayerController>(Hero->GetController())->SetViewTarget(Camera);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.8f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(TEXT("17_GuardianLandmark")));

	// ... then the Guardian itself in phase 2: four chain links bind it, the hero is under the Weight of the Chain.
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Tarvel = nullptr;
		for (TActorIterator<AEnemyCharacter_AF> It(Hero ? Hero->GetWorld() : nullptr); It && Hero; ++It)
		{
			Tarvel = It->IsGuardian() ? *It : Tarvel;
		}
		if (!Tarvel || !Hero)
		{
			return;
		}
		const FVector Spot = Tarvel->GetActorLocation() + FVector(0.0f, -3000.0f, 0.0f);
		Hero->SetActorLocation(FVector(Spot.X, Spot.Y, Hero->GetActorLocation().Z), false, nullptr, ETeleportType::TeleportPhysics);
		Tarvel->FaceLocation(Hero->GetActorLocation());
		Tarvel->GetAbilitySystemComponent()->SetNumericAttributeBase(UHealthSet_AF::GetHealthAttribute(), Tarvel->GetMaxHealth() * 0.6f);
		const FVector CameraLocation = Tarvel->GetActorLocation() + FVector(2200.0f, -4400.0f, -300.0f);
		if (ACameraActor* Camera = Hero->GetWorld()->SpawnActor<ACameraActor>(CameraLocation, (Tarvel->GetActorLocation() + FVector(0.0f, 0.0f, 300.0f) - CameraLocation).Rotation()))
		{
			Camera->GetCameraComponent()->SetFieldOfView(70.0f);
			Cast<APlayerController>(Hero->GetController())->SetViewTarget(Camera);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.2f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(TEXT("18_GuardianTarvel")));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]()
	{
		if (AHeroCharacter_AF* Hero = GetHero())
		{
			Cast<APlayerController>(Hero->GetController())->SetViewTarget(Hero);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));

	// Soul Form HUD: the hero leaves a shell and walks away from it.
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([this]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AGameMode_AF* GameMode = Hero ? Hero->GetWorld()->GetAuthGameMode<AGameMode_AF>() : nullptr;
		if (TestNotNull(TEXT("Game mode for Soul Form"), GameMode))
		{
			GameMode->StartSoulForm(Hero);
			Hero->SetActorLocation(Hero->GetActorLocation() + Hero->GetControlRotation().Vector().GetSafeNormal2D() * 2400.0f, false, nullptr, ETeleportType::TeleportPhysics);
			TestTrue(TEXT("Hero is in Soul Form"), Hero->IsInSoulForm());
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.7f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(TEXT("14_HudSoulForm")));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

/**
 * How every hero holds its gear (owner, 2026-11-12: "the axes of the gear are set badly on every hero"): each of the twelve
 * from the front right and from the left side, close, standing still. Look at the grip in the hand, where the point or the
 * muzzle goes, and whether anything hangs in the air or runs through the body.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVisualGearTest_AF, "Shots.Gear",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FVisualGearTest_AF::RunTest(const FString& Parameters)
{
	if (FApp::CanEverRender() == false)
	{
		return true;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_TestArena")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]()
	{
		APlayerController* PlayerController = GetPlayWorld() ? GetPlayWorld()->GetFirstPlayerController() : nullptr;
		if (PlayerController && PlayerController->GetHUD())
		{
			PlayerController->GetHUD()->bShowHUD = false;
		}
	}));
	for (const TCHAR* Name : { TEXT("Hans"), TEXT("Gwil"), TEXT("Gark"), TEXT("Lancer"), TEXT("Nemo"), TEXT("Rice"), TEXT("Spite"), TEXT("Umas"), TEXT("Callisto"), TEXT("Zart"), TEXT("Okin"), TEXT("Frida") })
	{
		const FString Hero(Name);
		ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([this, Hero]()
		{
			UWorld* World = GetPlayWorld();
			AGameMode_AF* GameMode = World ? World->GetAuthGameMode<AGameMode_AF>() : nullptr;
			UClass* HeroClass = LoadClass<AHeroCharacter_AF>(nullptr, *FString::Printf(TEXT("/Game/Afterform/Blueprints/Characters/BP_Hero%s.BP_Hero%s_C"), *Hero, *Hero));
			if (GameMode && HeroClass && GetHero() && GetHero()->GetClass() != HeroClass)
			{
				GameMode->SwitchHero(GetHero(), HeroClass, true);
			}
		}));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.4f));
		int32 View = 0;
		for (const float Yaw : { 35.0f, -90.0f })
		{
			ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([Yaw]() { Portrait(Yaw, 1250.0f, 360.0f); }));
			ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.7f));
			ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(FString::Printf(TEXT("G_%s_%d"), *Hero, View++)));
			ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
		}
	}
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVisualAbilitiesTest_AF, "Shots.HeroAbilities",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FVisualAbilitiesTest_AF::RunTest(const FString& Parameters)
{
	if (!FApp::CanEverRender())
	{
		AddInfo(TEXT("No rendering in this run (-nullrhi): visual check skipped."));
		return true;
	}

	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_TestArena")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	// The controls hint of a fresh start fades after 15 s.
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(14.0f));

	// Places the hero on free ground with three Chain Workers in front, held in place, and fills the ultimate.
	auto Stage = []()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		const FVector Center(2000.0f, -8000.0f, 0.0f);
		Hero->SetActorLocationAndRotation(Center + FVector(0.0f, 0.0f, Hero->GetSimpleCollisionHalfHeight() + 20.0f), FRotator(0.0f, 0.0f, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
		Hero->GetController()->SetControlRotation(FRotator(-14.0f, 0.0f, 0.0f));
		Hero->GetAbilitySystemComponent()->SetNumericAttributeBase(UResourceSet_AF::GetUltimateChargeAttribute(), 100.0f);
		Hero->GetAbilitySystemComponent()->SetNumericAttributeBase(UResourceSet_AF::GetResourceAttribute(), 70.0f);
		int32 Index = 0;
		for (TActorIterator<AEnemyCharacter_AF> It(Hero->GetWorld()); It; ++It)
		{
			if (AController* AIController = It->GetController())
			{
				AIController->UnPossess();
			}
			if (Index < 3 && !It->IsBoss() && It->GetEnemyData() && It->GetEnemyData()->EnemyCode == TEXT("ENEMY_001"))
			{
				const FVector EnemySpot = Center + FVector(1500.0f + (Index % 2) * 500.0f, -900.0f + Index * 900.0f, It->GetSimpleCollisionHalfHeight() + 20.0f);
				It->SetActorLocationAndRotation(EnemySpot, FRotator(0.0f, 180.0f, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
				++Index;
			}
		}
	};

	// The trail of a blow (owner, 2026-11-09): one ribbon along the real blade, caught twice during Hans's swing.
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([Stage]()
	{
		Stage();
		if (AHeroCharacter_AF* Hero = GetHero())
		{
			Hero->GetController()->SetControlRotation(FRotator(-14.0f, -35.0f, 0.0f));
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]()
	{
		if (AHeroCharacter_AF* Hero = GetHero())
		{
			Hero->GetELAbilitySystem()->AbilityInputTagPressed(GameplayTags_AF::InputTagAttackPrimary);
			Hero->GetELAbilitySystem()->AbilityInputTagReleased(GameplayTags_AF::InputTagAttackPrimary);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.2f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(TEXT("20_HansSwingTrail")));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.1f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(TEXT("20_HansSwingTrailLate")));

	// Hans awakens: the chain zone with its posts; the HUD shows the new slots and the white seal.
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([Stage]()
	{
		Stage();
		if (AHeroCharacter_AF* Hero = GetHero())
		{
			Hero->GetELAbilitySystem()->AbilityInputTagPressed(GameplayTags_AF::InputTagUltimate);
			Hero->GetELAbilitySystem()->AbilityInputTagReleased(GameplayTags_AF::InputTagUltimate);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(TEXT("21_HansGraceOfTheFall")));

	// Gwil: the coral snare in front, the enemies marked, Constellation Kasken links them.
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([this]()
	{
		AHeroCharacter_AF* Hans = GetHero();
		AGameMode_AF* GameMode = Hans ? Hans->GetWorld()->GetAuthGameMode<AGameMode_AF>() : nullptr;
		UClass* GwilClass = LoadClass<AHeroCharacter_AF>(nullptr, TEXT("/Game/Afterform/Blueprints/Characters/BP_HeroGwil.BP_HeroGwil_C"));
		TestNotNull(TEXT("Switched to Gwil for the ability shot"), GameMode && GwilClass ? GameMode->SwitchHero(Hans, GwilClass, true) : nullptr);
	}));
	// The controls hint of the new hero fades after 15 s.
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(15.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([Stage]()
	{
		Stage();
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		for (TActorIterator<AEnemyCharacter_AF> It(Hero->GetWorld()); It; ++It)
		{
			if (FVector::Dist2D(It->GetActorLocation(), Hero->GetActorLocation()) < 3000.0f)
			{
				It->GetELAbilitySystem()->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateMarked), 12.0f, true);
			}
		}
		for (const FGameplayTag& InputTag : TArray<FGameplayTag>{ GameplayTags_AF::InputTagSpecial.GetTag(), GameplayTags_AF::InputTagUltimate.GetTag() })
		{
			Hero->GetELAbilitySystem()->AbilityInputTagPressed(InputTag);
			Hero->GetELAbilitySystem()->AbilityInputTagReleased(InputTag);
		}
		// A camera above and behind Gwil sees the snare, the lines of Focus and the HUD at once.
		const FVector CameraLocation = Hero->GetActorLocation() + FVector(-1500.0f, -1300.0f, 1500.0f);
		const FVector LookAt = Hero->GetActorLocation() + FVector(1300.0f, 0.0f, -100.0f);
		if (ACameraActor* Camera = Hero->GetWorld()->SpawnActor<ACameraActor>(CameraLocation, (LookAt - CameraLocation).Rotation()))
		{
			Camera->GetCameraComponent()->SetFieldOfView(75.0f);
			Cast<APlayerController>(Hero->GetController())->SetViewTarget(Camera);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(TEXT("22_GwilConstellation")));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVisualForgeLookTest_AF, "Shots.ForgeLook",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FVisualForgeLookTest_AF::RunTest(const FString& Parameters)
{
	if (!FApp::CanEverRender())
	{
		AddInfo(TEXT("No rendering in this run (-nullrhi): visual check skipped."));
		return true;
	}
	GrayReport.Reset();

	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_TestArena")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.0f));

	// Free ground of the Forge, the same spot as the ability shots: the hero in the game's own camera, the enemies 25 m
	// ahead (GDD 5.12: role and contour read at 10-25 m), two telegraphs and a hazard's worth of color between them.
	static const FVector Center(2000.0f, -8000.0f, 0.0f);
	static const float TelegraphRadius = 600.0f;
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([this]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			AddError(TEXT("No hero"));
			return;
		}
		UWorld* World = Hero->GetWorld();
		Hero->SetActorLocationAndRotation(Center + FVector(0.0f, 0.0f, Hero->GetSimpleCollisionHalfHeight() + 20.0f), FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);
		Hero->GetController()->SetControlRotation(FRotator(-16.0f, 0.0f, 0.0f));

		TMap<FString, AEnemyCharacter_AF*> ByKind;
		for (TActorIterator<AEnemyCharacter_AF> It(World); It; ++It)
		{
			if (AController* AIController = It->GetController())
			{
				AIController->UnPossess();
			}
			if (It->IsAlive() && !It->IsBoss() && !ByKind.Contains(It->GetDisplayName().ToString()))
			{
				ByKind.Add(It->GetDisplayName().ToString(), *It);
			}
		}
		GrayProbes.Reset();
		const FVector Side(0.0f, 1.0f, 0.0f);
		static const EStatusEffect_AF Effects[] = { EStatusEffect_AF::Burning, EStatusEffect_AF::Poison, EStatusEffect_AF::Shock };
		int32 Index = 0;
		for (const TPair<FString, AEnemyCharacter_AF*>& Kind : ByKind)
		{
			if (Index >= 5)
			{
				break;
			}
			AEnemyCharacter_AF* Enemy = Kind.Value;
			const FVector Feet = Center + FVector(2500.0f, (Index - 2) * 1000.0f, 0.0f);
			Enemy->SetActorLocationAndRotation(Feet + FVector(0.0f, 0.0f, Enemy->GetSimpleCollisionHalfHeight() + 5.0f), FRotator(0.0f, 180.0f, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
			Enemy->GetCharacterMovement()->DisableMovement();
			if (Index < 3 && Enemy->GetStatusEffects())
			{
				Enemy->GetStatusEffects()->HoldEffect(Effects[Index], Index + 1);
			}
			// The chest against the floor beside the feet: what the eye compares when picking out a body.
			FGrayProbe_AF Probe;
			Probe.Label = FString::Printf(TEXT("Enemy %s against the floor"), *Kind.Key);
			Probe.Subject = Feet + FVector(0.0f, 0.0f, Enemy->GetSimpleCollisionHalfHeight());
			Probe.Background = Feet + Side * 400.0f;
			Probe.MinDifference = 0.1f;
			Probe.BodyHeight = Enemy->GetSimpleCollisionHalfHeight() * 2.0f;
			GrayProbes.Add(Probe);
			++Index;
		}

		FTransform CircleSpot(FRotator::ZeroRotator, Center + FVector(1300.0f, -500.0f, 0.0f));
		if (ATelegraphActor_AF* Circle = World->SpawnActorDeferred<ATelegraphActor_AF>(ATelegraphActor_AF::StaticClass(), CircleSpot))
		{
			Circle->Configure(ETelegraphShape_AF::Circle, TelegraphRadius, 0.0f, 30.0f);
			Circle->FinishSpawning(CircleSpot);
		}
		FTransform LineSpot(FRotator(0.0f, 20.0f, 0.0f), Center + FVector(900.0f, 700.0f, 0.0f));
		if (ATelegraphActor_AF* Line = World->SpawnActorDeferred<ATelegraphActor_AF>(ATelegraphActor_AF::StaticClass(), LineSpot))
		{
			Line->Configure(ETelegraphShape_AF::Line, 220.0f, 1600.0f, 30.0f);
			Line->FinishSpawning(LineSpot);
		}
		FGrayProbe_AF Edge;
		Edge.Label = TEXT("Danger outline against the floor (GDD 5.12)");
		Edge.Subject = CircleSpot.GetLocation() + Side * (TelegraphRadius - 30.0f);
		Edge.Background = CircleSpot.GetLocation() + Side * (TelegraphRadius + 240.0f);
		Edge.MinDifference = 0.35f;
		GrayProbes.Add(Edge);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FGrayShot_AF(TEXT("F01_Fight")));
	// The check measures the world: a HUD panel in front of a figure would change its numbers.
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		APlayerController* PlayerController = Hero ? Cast<APlayerController>(Hero->GetController()) : nullptr;
		if (AHUD* Hud = PlayerController ? PlayerController->GetHUD() : nullptr)
		{
			Hud->bShowHUD = false;
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FGrayCheck_AF(this));

	// Looks at the Forge from three places with a free camera, no HUD.
	auto LookFrom = [](const FVector& Location, const FVector& Target)
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		APlayerController* PlayerController = Cast<APlayerController>(Hero->GetController());
		if (ACameraActor* Camera = Hero->GetWorld()->SpawnActor<ACameraActor>(Location, (Target - Location).Rotation()))
		{
			Camera->GetCameraComponent()->SetFieldOfView(75.0f);
			PlayerController->SetViewTarget(Camera);
		}
		if (AHUD* Hud = PlayerController->GetHUD())
		{
			Hud->bShowHUD = false;
		}
	};
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([LookFrom]()
	{
		LookFrom(FVector(0.0f, -6000.0f, 900.0f), FVector(0.0f, 9000.0f, 1800.0f));
		// The obelisk, the goal of the area in this prototype, against what stands behind it (GDD 5.13: goal reads in gray).
		GrayProbes.Reset();
		FGrayProbe_AF Goal;
		Goal.Label = TEXT("Goal: the rune of the obelisk against the distance");
		Goal.Subject = FVector(0.0f, 2700.0f, 3750.0f);
		Goal.Background = FVector(1500.0f, 2700.0f, 3750.0f);
		Goal.MinDifference = 0.35f;
		GrayProbes.Add(Goal);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FGrayShot_AF(TEXT("F02_Vista")));
	ADD_LATENT_AUTOMATION_COMMAND(FGrayCheck_AF(this));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([LookFrom]() { LookFrom(FVector(-6000.0f, -4000.0f, 1800.0f), FVector(-8550.0f, -8550.0f, 300.0f)); }));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FGrayShot_AF(TEXT("F03_TalosArena")));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([LookFrom]() { LookFrom(FVector(-4000.0f, 8000.0f, 1000.0f), FVector(4000.0f, 1000.0f, 400.0f)); }));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FGrayShot_AF(TEXT("F04_Furnaces")));

	// The whole Art Bible set on one board, under the Forge's light (GDD 5.5).
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([this, LookFrom]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		if (!Hero || !Cube)
		{
			return;
		}
		static const TCHAR* Names[] = { TEXT("MI_BetweenStone"), TEXT("MI_MemoryGold"), TEXT("MI_SoulGlass"), TEXT("MI_RunicSeam"), TEXT("MI_LivingRoot"),
			TEXT("MI_LivingCrystal"), TEXT("MI_ChainIron"), TEXT("MI_MoltenCore"), TEXT("MI_AshBone"), TEXT("MI_ArchiveInk"), TEXT("MI_BellBronze"),
			TEXT("MI_FuneralIce"), TEXT("MI_ChaosFracture"), TEXT("MI_GlitchEdge") };
		const FVector Corner(-3000.0f, -7800.0f, 0.0f);
		int32 Index = 0;
		for (const TCHAR* Name : Names)
		{
			UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Afterform/Materials/%s.%s"), Name, Name));
			TestNotNull(*FString::Printf(TEXT("Material %s"), Name), Material);
			const FVector Spot = Corner + FVector((Index % 7) * 500.0f, (Index / 7) * -700.0f, 200.0f);
			if (AStaticMeshActor* Block = Hero->GetWorld()->SpawnActor<AStaticMeshActor>(Spot, FRotator::ZeroRotator))
			{
				Block->SetMobility(EComponentMobility::Movable);
				Block->GetStaticMeshComponent()->SetStaticMesh(Cube);
				Block->GetStaticMeshComponent()->SetMaterial(0, Material);
				Block->SetActorScale3D(FVector(4.0f));
			}
			++Index;
		}
		LookFrom(Corner + FVector(1500.0f, 2000.0f, 1300.0f), Corner + FVector(1500.0f, -300.0f, 200.0f));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FGrayShot_AF(TEXT("F05_MaterialBoard")));

	// Frame time over the whole Forge in view (chapter 25: GPU up to 12 ms). An editor run, so it only shows the order of size.
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([LookFrom]()
	{
		LookFrom(FVector(0.0f, -6000.0f, 900.0f), FVector(0.0f, 9000.0f, 1800.0f));
		GEngine->Exec(GetPlayWorld(), TEXT("stat unit"));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(4.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([this]()
	{
		const FStatUnitData* Stats = GEngine->GameViewport ? GEngine->GameViewport->GetStatUnitData() : nullptr;
		if (Stats)
		{
			const FIntPoint Size = GEngine->GameViewport->Viewport->GetSizeXY();
			const FString Line = FString::Printf(TEXT("Frame at %d x %d: GPU %.1f ms, whole frame %.1f ms"), Size.X, Size.Y, Stats->GPUFrameTime[0], Stats->FrameTime);
			GrayReport += Line + LINE_TERMINATOR;
			AddInfo(Line);
			FFileHelper::SaveStringToFile(GrayReport, *(FPaths::ProjectSavedDir() / TEXT("Screenshots/Afterform/GrayCheck.txt")));
		}
		GEngine->Exec(GetPlayWorld(), TEXT("stat unit"));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVisualInterworldTest_AF, "Shots.Interworld",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FVisualInterworldTest_AF::RunTest(const FString& Parameters)
{
	if (!FApp::CanEverRender())
	{
		AddInfo(TEXT("No rendering in this run (-nullrhi): visual check skipped."));
		return true;
	}

	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_Interworld")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.0f));

	// The hero's own camera at a shell: the card of that hero shows on the HUD.
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		for (TActorIterator<AHeroSwitchPoint_AF> It(Hero ? Hero->GetWorld() : nullptr); Hero && It; ++It)
		{
			if (It->GetHeroName().ToString() == TEXT("Lancer"))
			{
				const FVector ToMiddle = (FVector(0.0f, -9500.0f, 0.0f) - It->GetActorLocation()).GetSafeNormal();
				const FVector Spot = It->GetActorLocation() + ToMiddle * 600.0f + FVector(0.0f, 0.0f, Hero->GetSimpleCollisionHalfHeight() + 20.0f);
				Hero->SetActorLocationAndRotation(Spot, (-ToMiddle).Rotation(), false, nullptr, ETeleportType::TeleportPhysics);
				Hero->GetController()->SetControlRotation(FRotator(-12.0f, (-ToMiddle).Rotation().Yaw, 0.0f));
			}
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FGrayShot_AF(TEXT("H01_CircleCard")));

	// Free cameras over the zones of GDD 8.1.
	auto LookFrom = [](const FVector& Location, const FVector& Target)
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		APlayerController* PlayerController = Cast<APlayerController>(Hero->GetController());
		if (ACameraActor* Camera = Hero->GetWorld()->SpawnActor<ACameraActor>(Location, (Target - Location).Rotation()))
		{
			Camera->GetCameraComponent()->SetFieldOfView(80.0f);
			PlayerController->SetViewTarget(Camera);
		}
		if (AHUD* Hud = PlayerController->GetHUD())
		{
			Hud->bShowHUD = false;
		}
	};
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([LookFrom]() { LookFrom(FVector(0.0f, -16000.0f, 3500.0f), FVector(0.0f, -4000.0f, 0.0f)); }));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FGrayShot_AF(TEXT("H02_Overview")));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([LookFrom]() { LookFrom(FVector(0.0f, 1500.0f, 900.0f), FVector(0.0f, 26000.0f, 2500.0f)); }));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FGrayShot_AF(TEXT("H03_TowardTheEdge")));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([LookFrom]() { LookFrom(FVector(5000.0f, 2500.0f, 1400.0f), FVector(9500.0f, 0.0f, 2500.0f)); }));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FGrayShot_AF(TEXT("H04_Obelisk")));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([LookFrom]() { LookFrom(FVector(-5500.0f, 2500.0f, 1000.0f), FVector(-9500.0f, 0.0f, 300.0f)); }));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FGrayShot_AF(TEXT("H05_TrialGround")));
	// The Well and its seal (2026-11-15): dark while nobody stands on it, lit under the hero, then falling away.
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([LookFrom]() { LookFrom(FVector(0.0f, -4300.0f, 2300.0f), FVector(0.0f, 300.0f, -40.0f)); }));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FGrayShot_AF(TEXT("H06_ImmersionEdge")));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]()
	{
		if (AHeroCharacter_AF* Hero = GetHero())
		{
			Hero->SetActorLocationAndRotation(FVector(0.0f, -500.0f, 320.0f), FRotator(0.0f, 90.0f, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(TEXT("H07_SealLit")));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(TEXT("H08_SealOpens")));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVisualAbyssTest_AF, "Shots.Abyss",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FVisualAbyssTest_AF::RunTest(const FString& Parameters)
{
	if (!FApp::CanEverRender())
	{
		AddInfo(TEXT("No rendering in this run (-nullrhi): visual check skipped."));
		return true;
	}

	// A seed with an optional portal in its set shows more shapes.
	IConsoleVariable* SeedVariable = IConsoleManager::Get().FindConsoleVariable(TEXT("Afterform.Run.Seed"));
	if (SeedVariable)
	{
		SeedVariable->Set(77);
	}
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_Abyss")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));

	// Mid-fall, in the game's own camera: the floor is flying together below.
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]()
	{
		if (AHeroCharacter_AF* Hero = GetHero())
		{
			Hero->GetController()->SetControlRotation(FRotator(-65.0f, 90.0f, 0.0f));
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.2f));
	ADD_LATENT_AUTOMATION_COMMAND(FGrayShot_AF(TEXT("A01_Falling")));
	// The free fall from the side: the body flat on the wind, arms and legs spread (owner, 2026-11-12).
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]()
	{
		if (AHeroCharacter_AF* Hero = GetHero())
		{
			Hero->GetController()->SetControlRotation(FRotator(-8.0f, 150.0f, 0.0f));
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.6f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(TEXT("A01b_FreeFall")));

	// Everything from high above once it stands.
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(6.5f));
	auto LookFrom = [](const FVector& Location, const FVector& Target)
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		APlayerController* PlayerController = Cast<APlayerController>(Hero->GetController());
		if (ACameraActor* Camera = Hero->GetWorld()->SpawnActor<ACameraActor>(Location, (Target - Location).Rotation()))
		{
			Camera->GetCameraComponent()->SetFieldOfView(80.0f);
			PlayerController->SetViewTarget(Camera);
		}
		if (AHUD* Hud = PlayerController->GetHUD())
		{
			Hud->bShowHUD = false;
		}
	};
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([LookFrom]() { LookFrom(FVector(-500.0f, -14000.0f, 8000.0f), FVector(0.0f, 0.0f, 0.0f)); }));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FGrayShot_AF(TEXT("A02_Place")));

	// One portal after another, close, with the card on the HUD.
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		APlayerController* PlayerController = Hero ? Cast<APlayerController>(Hero->GetController()) : nullptr;
		if (!PlayerController)
		{
			return;
		}
		PlayerController->SetViewTarget(Hero);
		if (AHUD* Hud = PlayerController->GetHUD())
		{
			Hud->bShowHUD = true;
		}
		for (TActorIterator<AAbyssPortal_AF> It(Hero->GetWorld()); It; ++It)
		{
			if (It->GetSpec().bActive)
			{
				const FVector Spot = It->GetActorLocation() + It->GetActorForwardVector() * 700.0f + FVector(0.0f, 0.0f, Hero->GetSimpleCollisionHalfHeight() + 10.0f);
				Hero->SetActorLocation(Spot, false, nullptr, ETeleportType::TeleportPhysics);
				PlayerController->SetControlRotation(FRotator(8.0f, It->GetActorRotation().Yaw + 180.0f, 0.0f));
				break;
			}
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FGrayShot_AF(TEXT("A03_OpenPortal")));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		APlayerController* PlayerController = Hero ? Cast<APlayerController>(Hero->GetController()) : nullptr;
		if (!PlayerController)
		{
			return;
		}
		// A passed portal (2026-11-09): broken, dark, its pieces at its foot. One is set on the landing platform to be seen.
		FPortalSpec_AF Spec;
		Spec.World = EPortalWorld_AF::Mnemora;
		Spec.bActive = false;
		Spec.bSpent = true;
		Spec.Seed = 4242;
		Spec.Site = 1;
		const FTransform Place(FRotator(0.0f, 180.0f, 0.0f), FVector(1300.0f, 0.0f, 0.0f));
		if (AAbyssPortal_AF* Passed = Hero->GetWorld()->SpawnActorDeferred<AAbyssPortal_AF>(AAbyssPortal_AF::StaticClass(), Place, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
		{
			Passed->Setup(Spec);
			Passed->FinishSpawning(Place);
		}
		Hero->SetActorLocation(FVector(-300.0f, 0.0f, Hero->GetSimpleCollisionHalfHeight() + 10.0f), false, nullptr, ETeleportType::TeleportPhysics);
		PlayerController->SetControlRotation(FRotator(8.0f, 0.0f, 0.0f));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FGrayShot_AF(TEXT("A04_PassedPortal")));

	// Every outline of GDD 5.10 side by side: a test portal of each type on the landing platform.
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([LookFrom]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		int32 Index = 0;
		for (const EPortalType_AF Type : { EPortalType_AF::Normal, EPortalType_AF::Elite, EPortalType_AF::Merchant, EPortalType_AF::Treasure, EPortalType_AF::Event, EPortalType_AF::Cursed, EPortalType_AF::Broken, EPortalType_AF::Unstable })
		{
			FPortalSpec_AF Spec;
			Spec.Type = Type;
			Spec.World = (EPortalWorld_AF)(Index % 3);
			Spec.Seed = 1000 + Index;
			const FTransform Spot(FRotator(0.0f, 90.0f, 0.0f), FVector(-5250.0f + (Index % 4) * 3500.0f, Index < 4 ? 30000.0f : 33000.0f, Index < 4 ? 500.0f : 3800.0f));
			if (AAbyssPortal_AF* Portal = Hero->GetWorld()->SpawnActorDeferred<AAbyssPortal_AF>(AAbyssPortal_AF::StaticClass(), Spot))
			{
				Portal->Setup(Spec);
				Portal->FinishSpawning(Spot);
			}
			++Index;
		}
		LookFrom(FVector(0.0f, 21000.0f, 2500.0f), FVector(0.0f, 31000.0f, 2500.0f));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FGrayShot_AF(TEXT("A05_PortalShapes")));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([SeedVariable]()
	{
		if (SeedVariable)
		{
			SeedVariable->Set(0);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVisualExitsTest_AF, "Shots.Exits",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FVisualExitsTest_AF::RunTest(const FString& Parameters)
{
	if (!FApp::CanEverRender())
	{
		AddInfo(TEXT("No rendering in this run (-nullrhi): visual check skipped."));
		return true;
	}

	IConsoleVariable* SeedVariable = IConsoleManager::Get().FindConsoleVariable(TEXT("Afterform.Run.Seed"));
	if (SeedVariable)
	{
		SeedVariable->Set(77);
	}
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_Abyss")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(9.0f));

	// Through the open portal of the Abyss into a dimension.
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		for (TActorIterator<AAbyssPortal_AF> It(Hero ? Hero->GetWorld() : nullptr); Hero && It; ++It)
		{
			if (It->GetState() == EPortalState_AF::Active)
			{
				It->bHeldByTest = true;
				Hero->SetActorLocation(It->GetActorLocation() + It->GetActorForwardVector() * 500.0f + FVector(0.0f, 0.0f, Hero->GetSimpleCollisionHalfHeight() + 30.0f), false, nullptr, ETeleportType::TeleportPhysics);
				break;
			}
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(7.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FGrayShot_AF(TEXT("R01_GoalPanel")));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]()
	{
		for (TActorIterator<ADimensionGoal_AF> It(GetPlayWorld()); It; ++It)
		{
			It->ExitGatherTime = 0.5f;
		}
		if (UDebugSubsystem_AF* Debug = UDebugSubsystem_AF::Get(GetPlayWorld()))
		{
			Debug->KillAllEnemies();
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));

	// The hero in front of the two exits, in the game's own camera.
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		for (TActorIterator<ADimensionGoal_AF> It(GetPlayWorld()); Hero && It; ++It)
		{
			const FVector Spot = It->GetActorLocation() + It->GetActorForwardVector() * 2400.0f + FVector(0.0f, 0.0f, Hero->GetSimpleCollisionHalfHeight() + 30.0f);
			Hero->SetActorLocation(Spot, false, nullptr, ETeleportType::TeleportPhysics);
			Hero->GetController()->SetControlRotation(FRotator(6.0f, (-It->GetActorForwardVector()).Rotation().Yaw, 0.0f));
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FGrayShot_AF(TEXT("R02_Exits")));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([SeedVariable]()
	{
		if (SeedVariable)
		{
			SeedVariable->Set(0);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVisualResumeTest_AF, "Shots.Resume",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FVisualResumeTest_AF::RunTest(const FString& Parameters)
{
	if (!FApp::CanEverRender())
	{
		AddInfo(TEXT("No rendering in this run (-nullrhi): visual check skipped."));
		return true;
	}

	// An unfinished attempt in the test files, as a crash leaves it.
	IConsoleVariable* TestSlots = IConsoleManager::Get().FindConsoleVariable(TEXT("Afterform.Save.TestSlots"));
	TestSlots->Set(1);
	const FString ProfileName = SaveFiles_AF::GetProfileName(1);
	const FString RunName = SaveFiles_AF::GetRunName(1);
	UProfileSave_AF* Profile = NewObject<UProfileSave_AF>();
	Profile->ProfileId = TEXT("Shot");
	FSaveHeader_AF ProfileHeader = SaveFiles_AF::MakeHeader(TEXT("ProfileSave"), Profile->ProfileId);
	SaveFiles_AF::WriteAtomic(ProfileName, Profile, ProfileHeader);
	URunSave_AF* Attempt = NewObject<URunSave_AF>();
	Attempt->Run.RunId = TEXT("Shot");
	Attempt->Run.Seed = 5;
	Attempt->Run.RouteDepth = 2;
	Attempt->Run.EnteredPortal.Dimension = 1;
	FSaveHeader_AF RunHeader = SaveFiles_AF::MakeHeader(TEXT("RunSave"), Profile->ProfileId);
	SaveFiles_AF::WriteAtomic(RunName, Attempt, RunHeader);

	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_Interworld")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.0f));

	// What a returning player sees from the Circle of Embodiment.
	ADD_LATENT_AUTOMATION_COMMAND(FGrayShot_AF(TEXT("S01_HubAfterCrash")));

	// The card of the portal, in the game's own camera.
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		for (TActorIterator<AAbyssPortal_AF> It(GetPlayWorld()); Hero && It; ++It)
		{
			const FVector Spot = It->GetActorLocation() + It->GetActorForwardVector() * 900.0f + FVector(0.0f, 0.0f, Hero->GetSimpleCollisionHalfHeight() + 30.0f);
			Hero->SetActorLocation(Spot, false, nullptr, ETeleportType::TeleportPhysics);
			Hero->GetController()->SetControlRotation(FRotator(6.0f, (-It->GetActorForwardVector()).Rotation().Yaw, 0.0f));
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FGrayShot_AF(TEXT("S02_ResumePortal")));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([TestSlots, ProfileName, RunName]()
	{
		SaveFiles_AF::DeleteAll(ProfileName);
		SaveFiles_AF::DeleteAll(RunName);
		SaveFiles_AF::DeleteAll(SaveFiles_AF::GetIndexName());
		SaveFiles_AF::DeleteAll(SaveFiles_AF::GetSettingsName());
		TestSlots->Set(0);
	}));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHealthEmblemDataTest_AF, "Afterform.UI.HealthEmblems",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHealthEmblemDataTest_AF::RunTest(const FString& Parameters)
{
	const TArray<const UHeroData_AF*> Heroes = GameData_AF::GetHeroes();
	TestTrue(TEXT("All existing heroes were loaded"), Heroes.Num() >= 12);
	for (const UHeroData_AF* Hero : Heroes)
	{
		const FHealthEmblem_AF& Emblem = Hero->HealthEmblem;
		TestFalse(Hero->GetName() + TEXT(" has a configured emblem icon"), Emblem.Icon.IsNone());
		TestFalse(Hero->GetName() + TEXT(" has a tooltip title"), Emblem.Title.IsEmpty());
	}

	const UHeroData_AF* Nemo = GameData_AF::FindHero(TEXT("Nemo"));
	if (TestNotNull(TEXT("Nemo's hero data"), Nemo))
	{
		TestTrue(TEXT("Nemo keeps his straight arc cut"), Nemo->HealthEmblem.bStraight);
		TestEqual(TEXT("Nemo keeps his original tooltip key"), FTextInspector::GetKey(Nemo->HealthEmblem.Title).Get(FString()), FString(TEXT("VitalNemo")));

		const FText Title = Nemo->HealthEmblem.Title;
		const FString Original = Title.ToString();
		const FString Russian(TEXT("\u042d\u043d\u0435\u0440\u0433\u043e\u044f\u0434\u0440\u043e"));
		FTextLocalizationManager& Localization = FTextLocalizationManager::Get();
		const bool bWasPreviewing = Localization.IsGameLocalizationPreviewEnabled();
		Localization.EnableGameLocalizationPreview(TEXT("ru"));
		const double Start = FPlatformTime::Seconds();
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Title, Russian, Start]()
		{
			return Title.ToString() == Russian || FPlatformTime::Seconds() - Start > 10.0;
		}));
		const TSharedRef<double> RestoreStart = MakeShared<double>(0.0);
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Title, Russian, bWasPreviewing, RestoreStart]()
		{
			TestEqual(TEXT("Nemo's tooltip resolves its Russian translation from the saved asset"), Title.ToString(), Russian);
			FTextLocalizationManager& Manager = FTextLocalizationManager::Get();
			if (bWasPreviewing)
			{
				Manager.EnableGameLocalizationPreview();
			}
			else
			{
				Manager.DisableGameLocalizationPreview();
			}
			*RestoreStart = FPlatformTime::Seconds();
			return true;
		}));
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Title, Original, RestoreStart]()
		{
			return Title.ToString() == Original || FPlatformTime::Seconds() - *RestoreStart > 10.0;
		}));
	}
	const UHeroData_AF* Gwil = GameData_AF::FindHero(TEXT("Gwil"));
	if (TestNotNull(TEXT("Gwil's hero data"), Gwil))
	{
		TestFalse(TEXT("Gwil keeps his slanted arc cut"), Gwil->HealthEmblem.bStraight);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVisualMenuTest_AF, "Shots.Menu",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

// Task PRG-11 and the heroes' health of 2026-11-02: the menu pages in both languages (M0*) and the hero block of several
// heroes, each with its own emblem of health (V0*). The build number sits in the bottom right corner of every shot.
bool FVisualMenuTest_AF::RunTest(const FString& Parameters)
{
	if (!FApp::CanEverRender())
	{
		AddInfo(TEXT("No rendering in this run (-nullrhi): visual check skipped."));
		return true;
	}
	IConsoleVariable* TestSlots = IConsoleManager::Get().FindConsoleVariable(TEXT("Afterform.Save.TestSlots"));
	TestSlots->Set(1);
	auto ClearSaves = []()
	{
		for (int32 Slot = 1; Slot <= 10; ++Slot)
		{
			SaveFiles_AF::DeleteAll(SaveFiles_AF::GetProfileName(Slot));
			SaveFiles_AF::DeleteAll(SaveFiles_AF::GetRunName(Slot));
		}
		SaveFiles_AF::DeleteAll(SaveFiles_AF::GetIndexName());
		SaveFiles_AF::DeleteAll(SaveFiles_AF::GetSettingsName());
	};
	ClearSaves();

	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_Interworld")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));

	auto Menu = [](EMenuPage_AF Page)
	{
		AHeroCharacter_AF* Hero = GetHero();
		APlayerController_AF* Controller = Hero ? Cast<APlayerController_AF>(Hero->GetController()) : nullptr;
		if (Controller)
		{
			Controller->OpenMenu(EMenuPage_AF::None);
			Controller->OpenMenu(Page == EMenuPage_AF::Saves || Page == EMenuPage_AF::Settings ? EMenuPage_AF::Title : Page);
			if (Page == EMenuPage_AF::Saves || Page == EMenuPage_AF::Settings)
			{
				Controller->RunMenuLine(Page == EMenuPage_AF::Saves ? 1 : 3);
			}
		}
	};
	auto Shots = [Menu](const TCHAR* Prefix)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([Menu]() { Menu(EMenuPage_AF::Title); }));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.4f));
		ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(FString(Prefix) + TEXT("1_Title")));
		ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([Menu]() { Menu(EMenuPage_AF::Saves); }));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.4f));
		ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(FString(Prefix) + TEXT("2_Saves")));
		ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([Menu]() { Menu(EMenuPage_AF::Settings); }));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.4f));
		ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(FString(Prefix) + TEXT("3_Settings")));
		ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([Menu]() { Menu(EMenuPage_AF::Pause); }));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.4f));
		ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(FString(Prefix) + TEXT("4_Pause")));
		ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([Menu]()
		{
			// The key reference of the settings, its first group of keys.
			Menu(EMenuPage_AF::Controls);
		}));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.4f));
		ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(FString(Prefix) + TEXT("5_Controls")));
		// The Controls tab of the settings: its sliders stand beside their names (owner, 2026-11-16).
		ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([Menu]()
		{
			Menu(EMenuPage_AF::Settings);
			AHeroCharacter_AF* Hero = GetHero();
			if (APlayerController_AF* Controller = Hero ? Cast<APlayerController_AF>(Hero->GetController()) : nullptr)
			{
				Controller->GetMenu().SetTab(1, Controller);
			}
		}));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.4f));
		ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(FString(Prefix) + TEXT("6_Sliders")));
		// Back to the first tab, so the next pass shows the Graphics tab (a long list: its scroll bar).
		ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([Menu]()
		{
			AHeroCharacter_AF* Hero = GetHero();
			if (APlayerController_AF* Controller = Hero ? Cast<APlayerController_AF>(Hero->GetController()) : nullptr)
			{
				Controller->GetMenu().SetTab(0, Controller);
			}
			Menu(EMenuPage_AF::None);
		}));
	};

	// Three saves, so the list and Continue have something to show.
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]()
	{
		if (USaveSubsystem_AF* Save = USaveSubsystem_AF::Get(GetHero()))
		{
			for (int32 Index = 0; Index < 3; ++Index)
			{
				Save->CreateProfile();
			}
		}
	}));
	Shots(TEXT("M0"));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]() { FTextLocalizationManager::Get().EnableGameLocalizationPreview(TEXT("ru")); }));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	Shots(TEXT("M1"));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]() { FTextLocalizationManager::Get().DisableGameLocalizationPreview(); }));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());

	// The hero block of heroes with different emblems and shards: slanted blades, straight segments.
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_TestArena")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));
	int32 Shot = 1;
	// Each hero at another health, so the number of health is seen riding the edge at many places of the arc.
	static const float Fractions[] = { 1.0f, 0.75f, 0.45f, 0.2f, 0.04f, 0.92f };
	int32 HeroIndex = 0;
	for (const TCHAR* Hero : { TEXT("Hans"), TEXT("Gwil"), TEXT("Nemo"), TEXT("Callisto"), TEXT("Rice"), TEXT("Frida") })
	{
		const FString Name = Hero;
		const float Fraction = Fractions[HeroIndex++];
		ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([this, Name, Fraction]()
		{
			AHeroCharacter_AF* Current = GetHero();
			UWorld* World = GetPlayWorld();
			AGameMode_AF* GameMode = World ? World->GetAuthGameMode<AGameMode_AF>() : nullptr;
			const FString Path = FString::Printf(TEXT("/Game/Afterform/Blueprints/Characters/BP_Hero%s.BP_Hero%s_C"), *Name, *Name);
			UClass* HeroClass = LoadClass<AHeroCharacter_AF>(nullptr, *Path);
			if (GameMode && HeroClass && Current && Name != TEXT("Hans"))
			{
				Current = GameMode->SwitchHero(Current, HeroClass, true);
			}
			if (!TestNotNull(Name + TEXT(" pawn for the screenshot"), Current)
				|| !TestTrue(Name + TEXT(" is the active hero"), HeroClass && Current->IsA(HeroClass)))
			{
				return;
			}
			if (UAbilitySystemComponent_AF* AbilitySystem = Current->GetELAbilitySystem())
			{
				// The arena's enemies must not kill the low-health hero between applying the fraction and taking the shot.
				AbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateInvulnerable), 3.0f);
				AbilitySystem->SetNumericAttributeBase(UHealthSet_AF::GetHealthAttribute(), Current->GetMaxHealth() * Fraction);
			}
		}));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
		ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(FString::Printf(TEXT("V%02d_Health%s"), Shot++, Hero)));
	}

	// Movement of 2026-11-02 as it looks: Frida (the last hero above) glides on her dodge; a backflip of Gwil in the air.
	auto DodgeShot = [](const TCHAR* Name, const TCHAR* Hero, float Delay)
	{
		const FString HeroName = Hero;
		ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([HeroName]()
		{
			AHeroCharacter_AF* Current = GetHero();
			UWorld* World = GetPlayWorld();
			AGameMode_AF* GameMode = World ? World->GetAuthGameMode<AGameMode_AF>() : nullptr;
			const FString Path = FString::Printf(TEXT("/Game/Afterform/Blueprints/Characters/BP_Hero%s.BP_Hero%s_C"), *HeroName, *HeroName);
			UClass* HeroClass = LoadClass<AHeroCharacter_AF>(nullptr, *Path);
			if (GameMode && HeroClass && Current && !Current->IsA(HeroClass))
			{
				Current = GameMode->SwitchHero(Current, HeroClass, true);
			}
			if (Current)
			{
				Current->SetActorLocationAndRotation(FVector(0.0f, -5000.0f, Current->GetSimpleCollisionHalfHeight() + 30.0f), FRotator(0.0f, 0.0f, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
				Current->GetController()->SetControlRotation(FRotator(-10.0f, 0.0f, 0.0f));
			}
		}));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.6f));
		ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]()
		{
			if (AHeroCharacter_AF* Current = GetHero())
			{
				Current->GetELAbilitySystem()->AbilityInputTagPressed(GameplayTags_AF::InputTagAbilityOne);
				Current->GetELAbilitySystem()->AbilityInputTagReleased(GameplayTags_AF::InputTagAbilityOne);
			}
		}));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(Delay));
		ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(Name));
	};
	DodgeShot(TEXT("V07_GwilBackflip"), TEXT("Gwil"), 0.2f);
	DodgeShot(TEXT("V08_HansIronRoll"), TEXT("Hans"), 0.15f);
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([TestSlots, ClearSaves]()
	{
		ClearSaves();
		TestSlots->Set(0);
	}));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVisualReturnTreeTest_AF, "Shots.ReturnTree",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FVisualReturnTreeTest_AF::RunTest(const FString& Parameters)
{
	if (!FApp::CanEverRender())
	{
		AddInfo(TEXT("No rendering in this run (-nullrhi): visual check skipped."));
		return true;
	}

	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_Interworld")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.0f));

	// A bank and two returned nodes, so every state of a crystal shows.
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		URunSubsystem_AF* Run = Hero ? URunSubsystem_AF::Get(Hero) : nullptr;
		if (!Run)
		{
			return;
		}
		FWallet_AF Gift;
		Gift.Echoes = 700;
		Run->BankForGuest(Gift, TEXT("TreeShot"), 1, EAttemptOutcome_AF::Returned);
		Run->BuyTreeNode(TEXT("RT_HANS_A01"));
		Run->BuyTreeNode(TEXT("RT_HANS_E01"));

		// From the west edge of the Obelisk's ground, a little to the side: the rays of the branches spread across the picture.
		Hero->SetActorLocation(FVector(7300.0f, -900.0f, Hero->GetSimpleCollisionHalfHeight() + 60.0f), false, nullptr, ETeleportType::TeleportPhysics);
		Hero->GetController()->SetControlRotation(FRotator(-12.0f, 18.0f, 0.0f));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FGrayShot_AF(TEXT("T01_ReturnTree")));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([this]()
	{
		// The colors are what tells the states apart: say what the crystals really got.
		for (TActorIterator<AObelisk_AF> It(GetPlayWorld()); It; ++It)
		{
			TArray<UStaticMeshComponent*> Crystals;
			It->GetComponents<UStaticMeshComponent>(Crystals);
			TSet<FString> Colors;
			for (const UStaticMeshComponent* Crystal : Crystals)
			{
				FLinearColor Glow = FLinearColor::Black;
				if (const UMaterialInstanceDynamic* Material = Cast<UMaterialInstanceDynamic>(Crystal->GetMaterial(0)))
				{
					Material->GetVectorParameterValue(FHashedMaterialParameterInfo(TEXT("GlowColor")), Glow);
				}
				Colors.Add(Glow.ToFColor(true).ToHex());
			}
			AddInfo(FString::Printf(TEXT("Return Tree: %d crystals, colors %s"), Crystals.Num(), *FString::Join(Colors.Array(), TEXT(" "))));
			TestTrue(TEXT("The crystals show at least three states"), Colors.Num() >= 3);
		}
	}));

	// The card of the node next in the Arsenal branch.
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		for (TActorIterator<AObelisk_AF> It(GetPlayWorld()); Hero && It; ++It)
		{
			const FVector Spot = It->GetNodeSpot(TEXT("RT_HANS_A02"));
			Hero->SetActorLocation(Spot + FVector(0.0f, 0.0f, Hero->GetSimpleCollisionHalfHeight() + 30.0f), false, nullptr, ETeleportType::TeleportPhysics);
			Hero->GetController()->SetControlRotation(FRotator(-10.0f, 0.0f, 0.0f));
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FGrayShot_AF(TEXT("T02_NodeCard")));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVisualAmberTest_AF, "Shots.AmberMetropolis",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FVisualAmberTest_AF::RunTest(const FString& Parameters)
{
	if (!FApp::CanEverRender())
	{
		AddInfo(TEXT("No rendering in this run (-nullrhi): visual check skipped."));
		return true;
	}

	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_AmberMetropolis")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));

	// Line-up of the Metropolis roster in the empty south-east of the plaza; the Bruiser and the Spearman wind up.
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([this]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		UWorld* World = Hero->GetWorld();
		TMap<FString, AEnemyCharacter_AF*> ByKind;
		for (TActorIterator<AEnemyCharacter_AF> It(World); It; ++It)
		{
			if (AController* AIController = It->GetController())
			{
				AIController->UnPossess();
			}
			// The bosses stay in their own arenas (they have their own shots below).
			if (It->IsAlive() && !It->IsBoss() && !ByKind.Contains(It->GetDisplayName().ToString()))
			{
				ByKind.Add(It->GetDisplayName().ToString(), *It);
			}
		}
		TestEqual(TEXT("Six enemy kinds in the Metropolis"), ByKind.Num(), 6);

		// The hero waits off to the side, outside the frame.
		const FVector Center(6000.0f, -6000.0f, 0.0f);
		Hero->SetActorLocation(Center + FVector(3800.0f, -3500.0f, 400.0f), false, nullptr, ETeleportType::TeleportPhysics);
		static const TCHAR* Order[] = { TEXT("Street Spark Hound"), TEXT("Volt Spearman"), TEXT("Amber Bruiser"), TEXT("Terminal Warden"),
			TEXT("Glass-Line Sniper"), TEXT("Signal Moth") };
		float X = -2875.0f;
		for (const TCHAR* Kind : Order)
		{
			if (AEnemyCharacter_AF* Enemy = ByKind.FindRef(Kind))
			{
				const FVector Spot = Center + FVector(X, 0.0f, Enemy->GetSimpleCollisionHalfHeight() + 5.0f);
				Enemy->SetActorLocationAndRotation(Spot, FRotator(0.0f, -90.0f, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
				Enemy->GetCharacterMovement()->DisableMovement();
				if (FCString::Strcmp(Kind, TEXT("Amber Bruiser")) == 0 || FCString::Strcmp(Kind, TEXT("Volt Spearman")) == 0)
				{
					Enemy->TryStartAttack();
				}
			}
			X += 1150.0f;
		}

		APlayerController* PlayerController = Cast<APlayerController>(Hero->GetController());
		if (PlayerController->GetHUD())
		{
			PlayerController->GetHUD()->bShowHUD = false;
		}
		const FVector CameraLocation = Center + FVector(0.0f, -4600.0f, 420.0f);
		if (ACameraActor* Camera = World->SpawnActor<ACameraActor>(CameraLocation, (Center + FVector(0.0f, 0.0f, 300.0f) - CameraLocation).Rotation()))
		{
			Camera->GetCameraComponent()->SetFieldOfView(75.0f);
			PlayerController->SetViewTarget(Camera);
		}
		if (APointLight* KeyLight = World->SpawnActor<APointLight>(CameraLocation + FVector(800.0f, 1800.0f, 2600.0f), FRotator::ZeroRotator))
		{
			KeyLight->PointLightComponent->SetMobility(EComponentMobility::Movable);
			KeyLight->PointLightComponent->SetIntensity(700000.0f);
			KeyLight->PointLightComponent->SetAttenuationRadius(12000.0f);
			KeyLight->SetLifeSpan(1.5f);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.6f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(TEXT("19_AmberLineUp")));
	// The controls hint of a fresh start fades after 15 s; the HUD shot below waits for it.
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(12.0f));

	// The plaza from the hero's camera: Shock II and the signal in the HUD, terminals with their cable, the Sniper's line.
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		UWorld* World = Hero->GetWorld();
		APlayerController* PlayerController = Cast<APlayerController>(Hero->GetController());
		PlayerController->SetViewTarget(Hero);
		if (PlayerController->GetHUD())
		{
			PlayerController->GetHUD()->bShowHUD = true;
		}
		Hero->SetActorLocation(FVector(0.0f, -4500.0f, 400.0f), false, nullptr, ETeleportType::TeleportPhysics);
		PlayerController->SetControlRotation(FRotator(-12.0f, 90.0f, 0.0f));
		Hero->GetStatusEffects()->AddBuildup(EStatusEffect_AF::Shock, 220.0f);
		Hero->GetELAbilitySystem()->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateSignaled), 10.0f);
		for (TActorIterator<AEnemyCharacter_AF> It(World); It; ++It)
		{
			const FName Code = It->GetEnemyData() ? It->GetEnemyData()->EnemyCode : NAME_None;
			if (Code == TEXT("ELITEENEMY_1"))
			{
				It->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
				It->SetActorLocation(FVector(3000.0f, -1500.0f, It->GetActorLocation().Z), false, nullptr, ETeleportType::TeleportPhysics);
				It->SetCombatTarget(Hero);
				It->TryStartAttack(1);
			}
			else if (Code == TEXT("ELITEENEMY_2"))
			{
				It->SetActorLocation(FVector(0.0f, 9000.0f, 1400.0f), false, nullptr, ETeleportType::TeleportPhysics);
				It->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
				It->FaceLocation(Hero->GetActorLocation());
				It->SetCombatTarget(Hero);
				It->TryStartAttack(0);
			}
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(TEXT("20_AmberPlazaHud")));

	// The Conductor of the Thirteenth Line over its signal lanes, seen from the south end of the street.
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Conductor = nullptr;
		for (TActorIterator<AEnemyCharacter_AF> It(Hero ? Hero->GetWorld() : nullptr); It && Hero; ++It)
		{
			Conductor = It->GetEnemyData() && It->GetEnemyData()->EnemyCode == TEXT("MINIBOSSENEMY_1") ? *It : Conductor;
		}
		if (!Hero || !Conductor)
		{
			return;
		}
		Hero->GetStatusEffects()->ClearEffect(EStatusEffect_AF::Shock);
		Hero->GetAbilitySystemComponent()->SetNumericAttributeBase(UHealthSet_AF::GetHealthAttribute(), Hero->GetMaxHealth());
		const FVector Ground = Conductor->GetActorLocation() - FVector(0.0f, 0.0f, Conductor->GetSimpleCollisionHalfHeight());
		Hero->SetActorLocation(Ground + FVector(0.0f, -9500.0f, Hero->GetSimpleCollisionHalfHeight() + 20.0f), false, nullptr, ETeleportType::TeleportPhysics);
		const FVector CameraLocation = Ground + FVector(-2200.0f, -6500.0f, 2000.0f);
		if (ACameraActor* Camera = Hero->GetWorld()->SpawnActor<ACameraActor>(CameraLocation, (Ground + FVector(0.0f, -1000.0f, 600.0f) - CameraLocation).Rotation()))
		{
			Camera->GetCameraComponent()->SetFieldOfView(75.0f);
			Cast<APlayerController>(Hero->GetController())->SetViewTarget(Camera);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.6f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(TEXT("23_ConductorLanes")));

	// The Mother Traffic Core hanging over its intersection; the boss bar shows the lit signal.
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Core = nullptr;
		for (TActorIterator<AEnemyCharacter_AF> It(Hero ? Hero->GetWorld() : nullptr); It && Hero; ++It)
		{
			Core = It->GetEnemyData() && It->GetEnemyData()->EnemyCode == TEXT("BOSSENEMY_1") ? *It : Core;
		}
		if (!Hero || !Core)
		{
			return;
		}
		const FVector Ground = Core->GetActorLocation() - FVector(0.0f, 0.0f, Core->GetSimpleCollisionHalfHeight());
		Hero->SetActorLocation(Ground + FVector(2600.0f, -1500.0f, Hero->GetSimpleCollisionHalfHeight() + 20.0f), false, nullptr, ETeleportType::TeleportPhysics);
		Core->FaceLocation(Hero->GetActorLocation());
		const FVector CameraLocation = Ground + FVector(4200.0f, -2600.0f, 900.0f);
		if (ACameraActor* Camera = Hero->GetWorld()->SpawnActor<ACameraActor>(CameraLocation, (Core->GetActorLocation() + FVector(0.0f, 0.0f, 300.0f) - CameraLocation).Rotation()))
		{
			Camera->GetCameraComponent()->SetFieldOfView(75.0f);
			Cast<APlayerController>(Hero->GetController())->SetViewTarget(Camera);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(TEXT("24_MotherTrafficCore")));

	// The Aspect of Lumar: first its pillar of amber light from the plaza, then its domain with the HUD.
	auto FindLumar = []() -> AEnemyCharacter_AF*
	{
		AHeroCharacter_AF* Hero = GetHero();
		for (TActorIterator<AEnemyCharacter_AF> It(Hero ? Hero->GetWorld() : nullptr); It && Hero; ++It)
		{
			if (It->GetEnemyData() && It->GetEnemyData()->EnemyCode == TEXT("GUARDIANENEMY_1"))
			{
				return *It;
			}
		}
		return nullptr;
	};
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([FindLumar]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Lumar = FindLumar();
		if (!Hero || !Lumar)
		{
			return;
		}
		Hero->SetActorLocation(FVector(2400.0f, -3000.0f, Hero->GetActorLocation().Z + 200.0f), false, nullptr, ETeleportType::TeleportPhysics);
		const FVector CameraLocation(2400.0f, -4500.0f, 900.0f);
		if (ACameraActor* Camera = Hero->GetWorld()->SpawnActor<ACameraActor>(CameraLocation, (Lumar->GetActorLocation() + FVector(0.0f, 0.0f, 2500.0f) - CameraLocation).Rotation()))
		{
			Camera->GetCameraComponent()->SetFieldOfView(80.0f);
			Cast<APlayerController>(Hero->GetController())->SetViewTarget(Camera);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.8f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(TEXT("25_LumarLandmark")));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([FindLumar]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Lumar = FindLumar();
		if (!Hero || !Lumar)
		{
			return;
		}
		// In the domain, the last phase: the cascade charges; two dashes load the dash key.
		const FVector Ground = Lumar->GetActorLocation() - FVector(0.0f, 0.0f, Lumar->GetSimpleCollisionHalfHeight());
		Hero->SetActorLocation(Ground + FVector(0.0f, -2600.0f, Hero->GetSimpleCollisionHalfHeight() + 20.0f), false, nullptr, ETeleportType::TeleportPhysics);
		Hero->GetController()->SetControlRotation(FRotator(-8.0f, 90.0f, 0.0f));
		Cast<APlayerController>(Hero->GetController())->SetViewTarget(Hero);
		Lumar->GetAbilitySystemComponent()->SetNumericAttributeBase(UHealthSet_AF::GetHealthAttribute(), Lumar->GetMaxHealth() * 0.3f);
		Hero->GetELAbilitySystem()->AbilityInputTagPressed(GameplayTags_AF::InputTagAbilityOne);
		Hero->GetELAbilitySystem()->AbilityInputTagReleased(GameplayTags_AF::InputTagAbilityOne);
	}));
	// A dash without direction steps back: the hero is put back on its spot after each one, so it stays in the domain.
	auto BackOnSpot = [FindLumar](bool bDash)
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Lumar = FindLumar();
		if (!Hero || !Lumar)
		{
			return;
		}
		const FVector Ground = Lumar->GetActorLocation() - FVector(0.0f, 0.0f, Lumar->GetSimpleCollisionHalfHeight());
		Hero->SetActorLocation(Ground + FVector(0.0f, -2600.0f, Hero->GetSimpleCollisionHalfHeight() + 20.0f), false, nullptr, ETeleportType::TeleportPhysics);
		Hero->GetCharacterMovement()->StopMovementImmediately();
		if (bDash)
		{
			Hero->GetELAbilitySystem()->AbilityInputTagPressed(GameplayTags_AF::InputTagAbilityOne);
			Hero->GetELAbilitySystem()->AbilityInputTagReleased(GameplayTags_AF::InputTagAbilityOne);
		}
	};
	// The domain tag comes back a frame after the hero returns: give it a moment before every dash.
	for (int32 Dash = 0; Dash < 2; ++Dash)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.6f));
		ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([BackOnSpot]() { BackOnSpot(false); }));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.25f));
		ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([BackOnSpot]() { BackOnSpot(true); }));
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.4f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([BackOnSpot]() { BackOnSpot(false); }));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(TEXT("26_LumarDomainHud")));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVisualSiliconTest_AF, "Shots.SiliconTerraces",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FVisualSiliconTest_AF::RunTest(const FString& Parameters)
{
	if (!FApp::CanEverRender())
	{
		AddInfo(TEXT("No rendering in this run (-nullrhi): visual check skipped."));
		return true;
	}

	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_SiliconTerraces")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));

	// Line-up of the Terraces roster on the sand, the terraces behind; the Walker and the Needlecaster wind up.
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([this]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		UWorld* World = Hero->GetWorld();
		TMap<FString, AEnemyCharacter_AF*> ByKind;
		for (TActorIterator<AEnemyCharacter_AF> It(World); It; ++It)
		{
			if (AController* AIController = It->GetController())
			{
				AIController->UnPossess();
			}
			// The mini-boss and the boss stay in their own arenas (they have their own shots below).
			if (It->IsAlive() && !It->IsBoss() && !ByKind.Contains(It->GetDisplayName().ToString()))
			{
				ByKind.Add(It->GetDisplayName().ToString(), *It);
			}
		}
		TestEqual(TEXT("Six enemy kinds on the Terraces"), ByKind.Num(), 6);

		const FVector Center(0.0f, -6000.0f, 0.0f);
		Hero->SetActorLocation(Center + FVector(3800.0f, -3500.0f, 400.0f), false, nullptr, ETeleportType::TeleportPhysics);
		static const TCHAR* Order[] = { TEXT("Silicon Leaper"), TEXT("Terrace Needlecaster"), TEXT("Prismatic Walker"), TEXT("Obsidian Refractor"),
			TEXT("Cartographer of Mirages"), TEXT("Mirror Seed") };
		float X = -2875.0f;
		for (const TCHAR* Kind : Order)
		{
			if (AEnemyCharacter_AF* Enemy = ByKind.FindRef(Kind))
			{
				const FVector Spot = Center + FVector(X, 0.0f, Enemy->GetSimpleCollisionHalfHeight() + 5.0f);
				Enemy->SetActorLocationAndRotation(Spot, FRotator(0.0f, -90.0f, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
				Enemy->GetCharacterMovement()->DisableMovement();
				if (FCString::Strcmp(Kind, TEXT("Prismatic Walker")) == 0 || FCString::Strcmp(Kind, TEXT("Terrace Needlecaster")) == 0)
				{
					Enemy->TryStartAttack();
				}
				// In a fight the Walker starts leaving false silhouettes (they walk at the hero by the HUD shot).
				if (FCString::Strcmp(Kind, TEXT("Prismatic Walker")) == 0)
				{
					Enemy->SetCombatTarget(Hero);
				}
			}
			X += 1150.0f;
		}

		APlayerController* PlayerController = Cast<APlayerController>(Hero->GetController());
		if (PlayerController->GetHUD())
		{
			PlayerController->GetHUD()->bShowHUD = false;
		}
		const FVector CameraLocation = Center + FVector(0.0f, -4600.0f, 420.0f);
		if (ACameraActor* Camera = World->SpawnActor<ACameraActor>(CameraLocation, (Center + FVector(0.0f, 0.0f, 300.0f) - CameraLocation).Rotation()))
		{
			Camera->GetCameraComponent()->SetFieldOfView(75.0f);
			PlayerController->SetViewTarget(Camera);
		}
		if (APointLight* KeyLight = World->SpawnActor<APointLight>(CameraLocation + FVector(800.0f, 1800.0f, 2600.0f), FRotator::ZeroRotator))
		{
			KeyLight->PointLightComponent->SetMobility(EComponentMobility::Movable);
			KeyLight->PointLightComponent->SetIntensity(700000.0f);
			KeyLight->PointLightComponent->SetAttenuationRadius(12000.0f);
			KeyLight->SetLifeSpan(1.5f);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.6f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(TEXT("27_SiliconLineUp")));
	// The controls hint of a fresh start fades after 15 s; the HUD shot below waits for it.
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(12.0f));

	// The terraces from the hero's camera: Distortion II in the HUD, the Cartographer's mirage field with a true and a
	// false island around the hero, the Refractor holding two caught shots, a Walker with its false silhouette.
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		UWorld* World = Hero->GetWorld();
		APlayerController* PlayerController = Cast<APlayerController>(Hero->GetController());
		PlayerController->SetViewTarget(Hero);
		if (PlayerController->GetHUD())
		{
			PlayerController->GetHUD()->bShowHUD = true;
		}
		Hero->SetActorLocation(FVector(0.0f, -7500.0f, 400.0f), false, nullptr, ETeleportType::TeleportPhysics);
		PlayerController->SetControlRotation(FRotator(-14.0f, 90.0f, 0.0f));
		Hero->GetStatusEffects()->AddBuildup(EStatusEffect_AF::Distortion, 220.0f);
		for (TActorIterator<AEnemyCharacter_AF> It(World); It; ++It)
		{
			const FName Code = It->GetEnemyData() ? It->GetEnemyData()->EnemyCode : NAME_None;
			It->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
			if (Code == TEXT("ELITEENEMY_5"))
			{
				It->SetActorLocation(FVector(-2500.0f, -2500.0f, It->GetActorLocation().Z), false, nullptr, ETeleportType::TeleportPhysics);
				It->SetCombatTarget(Hero);
				It->TryStartAttack(0);
			}
			else if (Code == TEXT("ELITEENEMY_6"))
			{
				It->SetActorLocation(FVector(3200.0f, -3500.0f, It->GetActorLocation().Z), false, nullptr, ETeleportType::TeleportPhysics);
				It->FaceLocation(Hero->GetActorLocation());
				const FVector IntoShield = (It->GetActorLocation() - Hero->GetActorLocation()).GetSafeNormal2D();
				It->TryRefract(IntoShield);
				It->TryRefract(IntoShield);
			}
			else if (Code == TEXT("COMMONENEMY_10") && !It->IsDecoy())
			{
				It->SetActorLocation(FVector(800.0f, -3000.0f, It->GetActorLocation().Z), false, nullptr, ETeleportType::TeleportPhysics);
				It->FaceLocation(Hero->GetActorLocation());
				It->SetCombatTarget(Hero);
			}
		}
	}));
	// The mirage field is still filling (2.2 s windup).
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.6f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(TEXT("28_SiliconTerracesHud")));

	// The Architect of False Steps in Terrace Fracture: its field from the south edge - violet false steps, steady cyan
	// true ones, amber platforms about to move - and the boss bar's rule line.
	auto FindBoss = [](const TCHAR* Code) -> AEnemyCharacter_AF*
	{
		for (TActorIterator<AEnemyCharacter_AF> It(GetPlayWorld()); It; ++It)
		{
			if (It->IsAlive() && !It->IsDecoy() && It->GetEnemyData() && It->GetEnemyData()->EnemyCode == Code)
			{
				return *It;
			}
		}
		return nullptr;
	};
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([FindBoss]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Architect = FindBoss(TEXT("MINIBOSSENEMY_3"));
		if (!Hero || !Architect)
		{
			return;
		}
		Hero->GetStatusEffects()->ClearEffect(EStatusEffect_AF::Distortion);
		Hero->GetAbilitySystemComponent()->SetNumericAttributeBase(UHealthSet_AF::GetHealthAttribute(), Hero->GetMaxHealth());
		Architect->GetAbilitySystemComponent()->SetNumericAttributeBase(UHealthSet_AF::GetHealthAttribute(), Architect->GetMaxHealth() * 0.6f);
		Hero->SetActorLocation(FVector(21000.0f, -6900.0f, 400.0f), false, nullptr, ETeleportType::TeleportPhysics);
		Cast<APlayerController>(Hero->GetController())->SetControlRotation(FRotator(-20.0f, 90.0f, 0.0f));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.4f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([FindBoss]()
	{
		AEnemyCharacter_AF* Architect = FindBoss(TEXT("MINIBOSSENEMY_3"));
		if (ATerraceField_AF* Field = Architect ? Architect->GetTerraceField() : nullptr)
		{
			Field->StartCycle();
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.8f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(TEXT("29_ArchitectTerraces")));

	// Saint Parallax in Multiple Projections: its lens beam and three pale false beams converge on the hero.
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([FindBoss]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Saint = FindBoss(TEXT("BOSSENEMY_3"));
		if (!Hero || !Saint)
		{
			return;
		}
		Saint->GetAbilitySystemComponent()->SetNumericAttributeBase(UHealthSet_AF::GetHealthAttribute(), Saint->GetMaxHealth() * 0.6f);
		Hero->SetActorLocation(Saint->GetHomeLocation() + FVector(0.0f, 0.0f, 400.0f), false, nullptr, ETeleportType::TeleportPhysics);
	}));
	// The phase change pauses its attacks for 2.5 s.
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.8f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([FindBoss]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Saint = FindBoss(TEXT("BOSSENEMY_3"));
		if (!Hero || !Saint)
		{
			return;
		}
		// A high camera over the hall: the whole ring of bodies and the beams converging on the hero.
		APlayerController* PlayerController = Cast<APlayerController>(Hero->GetController());
		const FVector Home = Saint->GetHomeLocation();
		const FVector CameraLocation = Home + FVector(-4200.0f, -4200.0f, 5200.0f);
		if (ACameraActor* Camera = Hero->GetWorld()->SpawnActor<ACameraActor>(CameraLocation, (Home - CameraLocation).Rotation()))
		{
			Camera->GetCameraComponent()->SetFieldOfView(70.0f);
			PlayerController->SetViewTarget(Camera);
		}
		Saint->SetCombatTarget(Hero);
		Saint->TryStartAttack(0);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(TEXT("30_SaintParallax")));

	// The debug panel (F1): the fight frozen, capsules and weak points drawn, the area of a hero's swing shown.
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		UDebugSubsystem_AF* Debug = UDebugSubsystem_AF::Get(GetPlayWorld());
		if (!Hero || !Debug)
		{
			return;
		}
		APlayerController* PlayerController = Cast<APlayerController>(Hero->GetController());
		PlayerController->SetViewTarget(Hero);
		Debug->SetEnemiesFrozen(true);
		Debug->SetPanelOpen(true);
		Debug->SetCollisionShown(true);
		Debug->SetHeroAttackAreasShown(true);
		// Next to the Silicon Leapers' spot on the sand, looking at them.
		Hero->SetActorLocation(FVector(4800.0f, -3200.0f, 400.0f), false, nullptr, ETeleportType::TeleportPhysics);
		PlayerController->SetControlRotation(FRotator(-12.0f, 90.0f, 0.0f));
		for (TActorIterator<AEnemyCharacter_AF> It(GetPlayWorld()); It; ++It)
		{
			if (It->IsAlive() && !It->IsBoss() && It->GetEnemyData() && It->GetEnemyData()->EnemyCode == TEXT("COMMONENEMY_13"))
			{
				It->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
				It->SetActorLocation(FVector(4300.0f + FMath::FRand() * 1000.0f, -1200.0f, It->GetActorLocation().Z), false, nullptr, ETeleportType::TeleportPhysics);
			}
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]()
	{
		// A quick strike: its hit area is drawn for half a second.
		if (AHeroCharacter_AF* Hero = GetHero())
		{
			Hero->GetELAbilitySystem()->AbilityInputTagPressed(GameplayTags_AF::InputTagAttackPrimary);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]()
	{
		if (AHeroCharacter_AF* Hero = GetHero())
		{
			Hero->GetELAbilitySystem()->AbilityInputTagReleased(GameplayTags_AF::InputTagAttackPrimary);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(TEXT("31_DebugPanel")));

	// The controls reference (F2) on its combat page: key caps, Hans's ability icons and names.
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]()
	{
		if (UDebugSubsystem_AF* Debug = UDebugSubsystem_AF::Get(GetPlayWorld()))
		{
			Debug->SetPanelOpen(false);
			Debug->SetCollisionShown(false);
			Debug->SetHeroAttackAreasShown(false);
		}
		if (APlayerController_AF* PlayerController = Cast<APlayerController_AF>(GetPlayWorld()->GetFirstPlayerController()))
		{
			PlayerController->SetControlsOpen(true);
			PlayerController->SetControlsPage(1);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(TEXT("32_ControlsReference")));
	// The longest page (the gamepad): the window keeps its size, the rows go into two columns if needed.
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]()
	{
		if (APlayerController_AF* PlayerController = Cast<APlayerController_AF>(GetPlayWorld()->GetFirstPlayerController()))
		{
			PlayerController->SetControlsPage(4);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(TEXT("32b_ControlsGamepad")));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]()
	{
		if (APlayerController_AF* PlayerController = Cast<APlayerController_AF>(GetPlayWorld()->GetFirstPlayerController()))
		{
			PlayerController->SetControlsOpen(false);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));

	// The moment of a hit (the hit feel): Hans's heavy blow on a Silicon Leaper - sparks, flash, damage number.
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		for (TActorIterator<AEnemyCharacter_AF> It(GetPlayWorld()); It; ++It)
		{
			if (It->IsAlive() && !It->IsBoss() && It->GetEnemyData() && It->GetEnemyData()->EnemyCode == TEXT("COMMONENEMY_13"))
			{
				const FVector Front = It->GetActorLocation() + FVector(0.0f, -650.0f, 0.0f);
				Hero->SetActorLocationAndRotation(FVector(Front.X, Front.Y, Front.Z + 200.0f), FRotator(0.0f, 90.0f, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
				Cast<APlayerController>(Hero->GetController())->SetControlRotation(FRotator(-10.0f, 70.0f, 0.0f));
				break;
			}
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.4f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]()
	{
		if (AHeroCharacter_AF* Hero = GetHero())
		{
			Hero->GetELAbilitySystem()->TryActivateAbilitiesByTag(FGameplayTagContainer(GameplayTags_AF::AbilityAttackHeavy));
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.62f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(TEXT("33_HitFeel")));

	// Ability feedback (GDD 21.5 / 21.26): Q starts Anvil Strike - its name over the slot; Q again while it cools down -
	// the reason in red and a red slot.
	auto PressQ = []()
	{
		if (AHeroCharacter_AF* Hero = GetHero())
		{
			Hero->GetELAbilitySystem()->AbilityInputTagPressed(GameplayTags_AF::InputTagAbilityTwo);
			Hero->GetELAbilitySystem()->AbilityInputTagReleased(GameplayTags_AF::InputTagAbilityTwo);
		}
	};
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.2f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([PressQ]()
	{
		if (UDebugSubsystem_AF* Debug = UDebugSubsystem_AF::Get(GetPlayWorld()))
		{
			Debug->RefillHeroes();
		}
		PressQ();
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.35f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(TEXT("44_AbilityName")));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.6f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF(PressQ));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.15f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(TEXT("45_AbilityRefused")));

	// The boss camera: in Saint Parallax's hall the camera pulls back and rises; warnings of projections behind the
	// hero show as red markers at the screen edge.
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([FindBoss]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Saint = FindBoss(TEXT("BOSSENEMY_3"));
		if (!Hero || !Saint)
		{
			return;
		}
		const FVector Home = Saint->GetHomeLocation();
		Hero->SetActorLocation(Home + FVector(0.0f, 0.0f, 400.0f), false, nullptr, ETeleportType::TeleportPhysics);
		Cast<APlayerController>(Hero->GetController())->SetControlRotation(FRotator(-12.0f, (Saint->GetActorLocation() - Home).Rotation().Yaw, 0.0f));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([FindBoss]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Saint = FindBoss(TEXT("BOSSENEMY_3"));
		if (Hero && Saint)
		{
			Saint->SetCombatTarget(Hero);
			Saint->TryStartAttack(1);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.8f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(TEXT("34_BossCamera")));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVisualRussianTest_AF, "Shots.Russian",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

// LOC-03: the HUD in Russian, to see that the longer texts fit their panels (shots L0*).
bool FVisualRussianTest_AF::RunTest(const FString& Parameters)
{
	if (!FApp::CanEverRender())
	{
		AddInfo(TEXT("No rendering in this run (-nullrhi): visual check skipped."));
		return true;
	}

	// Play In Editor sets the preview language from the editor's settings when it starts: switch after that.
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_Interworld")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]() { FTextLocalizationManager::Get().EnableGameLocalizationPreview(TEXT("ru")); }));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));

	// The hero card at Lancer's shell, with the controls reminder of a new hero.
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		for (TActorIterator<AHeroSwitchPoint_AF> It(Hero ? Hero->GetWorld() : nullptr); Hero && It; ++It)
		{
			if (It->GetHeroName().BuildSourceString() == TEXT("Lancer"))
			{
				const FVector ToMiddle = (FVector(0.0f, -9500.0f, 0.0f) - It->GetActorLocation()).GetSafeNormal();
				const FVector Spot = It->GetActorLocation() + ToMiddle * 600.0f + FVector(0.0f, 0.0f, Hero->GetSimpleCollisionHalfHeight() + 20.0f);
				Hero->SetActorLocationAndRotation(Spot, (-ToMiddle).Rotation(), false, nullptr, ETeleportType::TeleportPhysics);
				Hero->GetController()->SetControlRotation(FRotator(-12.0f, (-ToMiddle).Rotation().Yaw, 0.0f));
			}
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(TEXT("L01_HeroCard")));

	// The controls reference: the hero's page and the page of the team and the world.
	auto ShowControls = [](int32 Page)
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (APlayerController_AF* Controller = Hero ? Cast<APlayerController_AF>(Hero->GetController()) : nullptr)
		{
			Controller->SetControlsOpen(Page >= 0);
			Controller->SetControlsPage(FMath::Max(Page, 0));
		}
	};
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([ShowControls]() { ShowControls(0); }));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(TEXT("L02_ControlsHero")));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([ShowControls]() { ShowControls(2); }));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(TEXT("L03_ControlsTeam")));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([ShowControls]() { ShowControls(-1); }));

	// A card of the Return Tree with its price.
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		for (TActorIterator<AObelisk_AF> It(GetPlayWorld()); Hero && It; ++It)
		{
			const FVector Spot = It->GetNodeSpot(TEXT("RT_HANS_A02"));
			Hero->SetActorLocation(Spot + FVector(0.0f, 0.0f, Hero->GetSimpleCollisionHalfHeight() + 30.0f), false, nullptr, ETeleportType::TeleportPhysics);
			Hero->GetController()->SetControlRotation(FRotator(-10.0f, 0.0f, 0.0f));
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(TEXT("L04_TreeCard")));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());

	// A fight in the Forge: ability slots, enemy plates, effect icons.
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_TestArena")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]() { FTextLocalizationManager::Get().EnableGameLocalizationPreview(TEXT("ru")); }));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Nearest = nullptr;
		for (TActorIterator<AEnemyCharacter_AF> It(GetPlayWorld()); Hero && It; ++It)
		{
			if (!Nearest || FVector::Dist(It->GetActorLocation(), Hero->GetActorLocation()) < FVector::Dist(Nearest->GetActorLocation(), Hero->GetActorLocation()))
			{
				Nearest = *It;
			}
		}
		if (Nearest)
		{
			const FVector Toward = (Nearest->GetActorLocation() - Hero->GetActorLocation()).GetSafeNormal2D();
			Hero->SetActorLocation(Nearest->GetActorLocation() - Toward * 900.0f + FVector(0.0f, 0.0f, 100.0f), false, nullptr, ETeleportType::TeleportPhysics);
			Hero->GetController()->SetControlRotation(FRotator(-10.0f, Toward.Rotation().Yaw, 0.0f));
		}
		// The controls reminder would cover the fight: this shot is about the plates and slots.
		APlayerController* PlayerController = Hero ? Cast<APlayerController>(Hero->GetController()) : nullptr;
		if (AHUD* Hud = PlayerController ? PlayerController->GetHUD() : nullptr)
		{
			if (FFloatProperty* Duration = FindFProperty<FFloatProperty>(Hud->GetClass(), TEXT("ControlsHintDuration")))
			{
				Duration->SetPropertyValue_InContainer(Hud, 0.0f);
			}
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(TEXT("L05_Fight")));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]() { FTextLocalizationManager::Get().DisableGameLocalizationPreview(); }));
	return true;
}


/**
 * The Forge of Heavenly Chains as a dimension (L_Forge, owner's order of 2026-11-07): the start, the places of the
 * zone from above, Gark mid-stride (his mantle now hangs from the hips), and the HUD with Xbox prompts.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVisualForgeTest_AF, "Shots.Forge",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FVisualForgeTest_AF::RunTest(const FString& Parameters)
{
	if (!FApp::CanEverRender())
	{
		AddInfo(TEXT("No rendering in this run (-nullrhi): visual check skipped."));
		return true;
	}

	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_Forge")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FGrayShot_AF(TEXT("K01_Start")));

	// Xbox prompts on the HUD.
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]()
	{
		if (IConsoleVariable* Prompts = IConsoleManager::Get().FindConsoleVariable(TEXT("Afterform.Prompts")))
		{
			Prompts->Set(2, ECVF_SetByCode);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(TEXT("K02_XboxPrompts")));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]()
	{
		if (IConsoleVariable* Prompts = IConsoleManager::Get().FindConsoleVariable(TEXT("Afterform.Prompts")))
		{
			Prompts->Set(0, ECVF_SetByCode);
		}
	}));

	// Gark walking toward the camera: the mantle must follow the hips, not the legs.
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]()
	{
		AHeroCharacter_AF* Hero = GetHero();
		AGameMode_AF* GameMode = Hero ? Hero->GetWorld()->GetAuthGameMode<AGameMode_AF>() : nullptr;
		UClass* Gark = LoadClass<AHeroCharacter_AF>(nullptr, TEXT("/Game/Afterform/Blueprints/Characters/BP_HeroGark.BP_HeroGark_C"));
		if (GameMode && Gark && !Hero->IsA(Gark))
		{
			GameMode->SwitchHero(Hero, Gark, true);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	for (int32 Frame = 0; Frame < 3; ++Frame)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([Frame]()
		{
			AHeroCharacter_AF* Hero = GetHero();
			if (!Hero)
			{
				return;
			}
			// Side view of a walk: the hero walks east, the camera stands north of it.
			Hero->SetActorLocation(FVector(-2000.0f + Frame * 60.0f, -4500.0f, Hero->GetSimpleCollisionHalfHeight() + 30.0f), false, nullptr, ETeleportType::TeleportPhysics);
			Hero->GetController()->SetControlRotation(FRotator(-10.0f, -90.0f, 0.0f));
		}));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.25f));
		for (int32 Tick = 0; Tick < 12 + Frame * 4; ++Tick)
		{
			ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]()
			{
				if (AHeroCharacter_AF* Hero = GetHero())
				{
					Hero->AddMovementInput(FVector(1.0f, 0.0f, 0.0f), 1.0f);
				}
			}));
			ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.03f));
		}
		ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(FString::Printf(TEXT("K03_GarkStride%d"), Frame)));
	}

	// The jump (owner, 2026-11-07): the push, the top, the drop and the second jump, seen from the side.
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]()
	{
		if (AHeroCharacter_AF* Hero = GetHero())
		{
			Hero->SetActorLocation(FVector(-2000.0f, -4500.0f, Hero->GetSimpleCollisionHalfHeight() + 30.0f), false, nullptr, ETeleportType::TeleportPhysics);
			Hero->GetCharacterMovement()->StopMovementImmediately();
			Hero->GetController()->SetControlRotation(FRotator(-5.0f, -90.0f, 0.0f));
			Hero->SetActorRotation(FRotator(0.0f, 0.0f, 0.0f));
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.6f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]()
	{
		if (AHeroCharacter_AF* Hero = GetHero())
		{
			Hero->GetELAbilitySystem()->AbilityInputTagPressed(GameplayTags_AF::InputTagJump);
			Hero->GetELAbilitySystem()->AbilityInputTagReleased(GameplayTags_AF::InputTagJump);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.1f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(TEXT("J01_JumpPush")));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.25f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(TEXT("J02_JumpTop")));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([]()
	{
		if (AHeroCharacter_AF* Hero = GetHero())
		{
			Hero->GetELAbilitySystem()->AbilityInputTagPressed(GameplayTags_AF::InputTagJump);
			Hero->GetELAbilitySystem()->AbilityInputTagReleased(GameplayTags_AF::InputTagJump);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.15f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(TEXT("J03_SecondJump")));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.55f));
	ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(TEXT("J04_JumpDrop")));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));

	// Free cameras over the places of the zone.
	auto LookFrom = [](const FVector& Location, const FVector& Target)
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		APlayerController* PlayerController = Cast<APlayerController>(Hero->GetController());
		if (ACameraActor* Camera = Hero->GetWorld()->SpawnActor<ACameraActor>(Location, (Target - Location).Rotation()))
		{
			Camera->GetCameraComponent()->SetFieldOfView(80.0f);
			PlayerController->SetViewTarget(Camera);
		}
		if (AHUD* Hud = PlayerController->GetHUD())
		{
			Hud->bShowHUD = false;
		}
	};
	const TPair<FVector, FVector> Views[] = {
		{ FVector(0.0f, -22000.0f, 9000.0f), FVector(0.0f, 2000.0f, 0.0f) },
		{ FVector(2000.0f, -12000.0f, 1500.0f), FVector(0.0f, -2500.0f, 3000.0f) },
		{ FVector(-8000.0f, -6000.0f, 1500.0f), FVector(-14000.0f, 0.0f, -600.0f) },
		{ FVector(9000.0f, -1500.0f, 1800.0f), FVector(14000.0f, 3500.0f, 0.0f) },
		{ FVector(0.0f, 4500.0f, 1500.0f), FVector(0.0f, 11000.0f, 400.0f) },
		{ FVector(-6000.0f, 11000.0f, 2500.0f), FVector(-12000.0f, 16000.0f, 400.0f) },
		{ FVector(6000.0f, 11000.0f, 2500.0f), FVector(12500.0f, 16500.0f, 400.0f) },
	};
	const TCHAR* Names[] = { TEXT("K04_Overview"), TEXT("K05_AnvilPlain"), TEXT("K06_SlagPits"), TEXT("K07_ChainBridge"), TEXT("K08_ChainNode"),
		TEXT("K09_GreatFurnace"), TEXT("K10_GuardiansRing") };
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Views); ++Index)
	{
		const TPair<FVector, FVector> View = Views[Index];
		ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([LookFrom, View]() { LookFrom(View.Key, View.Value); }));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
		ADD_LATENT_AUTOMATION_COMMAND(FGrayShot_AF(Names[Index]));
	}
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}


/** The open dimensions (L_Amber, L_Silicon, L_Archive, 2026-11-07): the start and the places from above. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVisualDimensionsTest_AF, "Shots.Dimensions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FVisualDimensionsTest_AF::RunTest(const FString& Parameters)
{
	if (!FApp::CanEverRender())
	{
		AddInfo(TEXT("No rendering in this run (-nullrhi): visual check skipped."));
		return true;
	}
	auto LookFrom = [](const FVector& Location, const FVector& Target)
	{
		AHeroCharacter_AF* Hero = GetHero();
		if (!Hero)
		{
			return;
		}
		APlayerController* PlayerController = Cast<APlayerController>(Hero->GetController());
		if (ACameraActor* Camera = Hero->GetWorld()->SpawnActor<ACameraActor>(Location, (Target - Location).Rotation()))
		{
			Camera->GetCameraComponent()->SetFieldOfView(80.0f);
			PlayerController->SetViewTarget(Camera);
		}
		if (AHUD* Hud = PlayerController->GetHUD())
		{
			Hud->bShowHUD = false;
		}
	};
	struct FMapViews { const TCHAR* Map; const TCHAR* Prefix; TArray<TPair<FVector, FVector>> Views; };
	const FMapViews Maps[] = {
		{ TEXT("/Game/Afterform/Maps/L_Amber"), TEXT("D1"), {
			{ FVector(0.0f, -24000.0f, 10000.0f), FVector(0.0f, 2000.0f, 0.0f) },
			{ FVector(0.0f, -15000.0f, 1500.0f), FVector(0.0f, 0.0f, 1500.0f) },
			{ FVector(-6000.0f, -2000.0f, 2500.0f), FVector(-12000.0f, -6000.0f, 0.0f) },
			{ FVector(6000.0f, -8000.0f, 3000.0f), FVector(12800.0f, -1000.0f, 0.0f) },
			{ FVector(0.0f, 3000.0f, 3000.0f), FVector(0.0f, 10000.0f, 300.0f) },
			{ FVector(-6000.0f, 9000.0f, 3500.0f), FVector(-12200.0f, 15200.0f, 300.0f) },
			{ FVector(6000.0f, 9000.0f, 3500.0f), FVector(12600.0f, 15600.0f, 300.0f) } } },
		{ TEXT("/Game/Afterform/Maps/L_Silicon"), TEXT("D2"), {
			{ FVector(0.0f, -25000.0f, 11000.0f), FVector(0.0f, 2000.0f, 0.0f) },
			{ FVector(0.0f, -16000.0f, 1500.0f), FVector(0.0f, 0.0f, 1500.0f) },
			{ FVector(8000.0f, -14000.0f, 2500.0f), FVector(14000.0f, -9000.0f, 0.0f) },
			{ FVector(-6000.0f, -16000.0f, 2000.0f), FVector(-11000.0f, -6000.0f, 800.0f) },
			{ FVector(0.0f, -2000.0f, 3500.0f), FVector(0.0f, 5000.0f, 1200.0f) },
			{ FVector(9000.0f, 6000.0f, 4500.0f), FVector(15000.0f, 15000.0f, 1200.0f) },
			{ FVector(-8000.0f, 6000.0f, 4500.0f), FVector(-14500.0f, 13000.0f, 1200.0f) },
			{ FVector(0.0f, 8000.0f, 4500.0f), FVector(0.0f, 17200.0f, 2800.0f) } } },
		// The Archive of the Nameless: overview, start, the Stacks, the Hidden Pages, the gallery, the Crypt, the Court, the Scales.
		{ TEXT("/Game/Afterform/Maps/L_Archive"), TEXT("D3"), {
			{ FVector(0.0f, -25000.0f, 11000.0f), FVector(0.0f, 3000.0f, 0.0f) },
			{ FVector(0.0f, -16000.0f, 1500.0f), FVector(0.0f, 0.0f, 1500.0f) },
			{ FVector(8000.0f, -14000.0f, 2500.0f), FVector(15000.0f, -9000.0f, 0.0f) },
			{ FVector(-6000.0f, -16000.0f, 2000.0f), FVector(-11500.0f, -7000.0f, 600.0f) },
			{ FVector(0.0f, -2000.0f, 3500.0f), FVector(0.0f, 5000.0f, 1200.0f) },
			{ FVector(9000.0f, 6000.0f, 4500.0f), FVector(15000.0f, 13500.0f, 1200.0f) },
			{ FVector(-8000.0f, 6000.0f, 4500.0f), FVector(-14500.0f, 12500.0f, 1200.0f) },
			{ FVector(0.0f, 8000.0f, 4000.0f), FVector(0.0f, 17200.0f, 2500.0f) } } },
		// The Entropy Engine: overview, start, the Shifted Halls, the Fault Steps, the deck, the Workshop, the Core, the Void Stage.
		{ TEXT("/Game/Afterform/Maps/L_Entropy"), TEXT("D4"), {
			{ FVector(0.0f, -25000.0f, 11000.0f), FVector(0.0f, 3000.0f, 0.0f) },
			{ FVector(0.0f, -16000.0f, 1500.0f), FVector(0.0f, 0.0f, 1500.0f) },
			{ FVector(8000.0f, -14000.0f, 2500.0f), FVector(15000.0f, -9000.0f, 0.0f) },
			{ FVector(-6000.0f, -16000.0f, 2000.0f), FVector(-11500.0f, -7000.0f, 600.0f) },
			{ FVector(0.0f, -2000.0f, 3500.0f), FVector(0.0f, 5000.0f, 1200.0f) },
			{ FVector(9000.0f, 6000.0f, 4500.0f), FVector(15000.0f, 13500.0f, 1200.0f) },
			{ FVector(-8000.0f, 6000.0f, 4500.0f), FVector(-14500.0f, 12500.0f, 1200.0f) },
			{ FVector(0.0f, 8000.0f, 4000.0f), FVector(0.0f, 17200.0f, 2500.0f) } } },
		// The River of Captured Faces: overview, start, the Ferry Crossing, the Market, the Toll Bridge, the Execution
		// Platform, the Accusing Pool.
		{ TEXT("/Game/Afterform/Maps/L_River"), TEXT("D5"), {
			{ FVector(0.0f, -25000.0f, 11000.0f), FVector(0.0f, 3000.0f, 0.0f) },
			{ FVector(0.0f, -16000.0f, 1500.0f), FVector(0.0f, 0.0f, 1500.0f) },
			{ FVector(2000.0f, -19000.0f, 2500.0f), FVector(11500.0f, -10000.0f, 0.0f) },
			{ FVector(0.0f, -9000.0f, 3500.0f), FVector(0.0f, 3000.0f, 600.0f) },
			{ FVector(9000.0f, 5000.0f, 4500.0f), FVector(15000.0f, 12500.0f, 1200.0f) },
			{ FVector(-8000.0f, 5000.0f, 4500.0f), FVector(-14500.0f, 12500.0f, 1200.0f) },
			{ FVector(0.0f, 8000.0f, 4000.0f), FVector(0.0f, 17200.0f, 2500.0f) } } },
		// The Heart of the Rift: overview, from the pier, from the side, from above.
		{ TEXT("/Game/Afterform/Maps/L_Heart"), TEXT("D9"), {
			{ FVector(0.0f, -20000.0f, 9000.0f), FVector(0.0f, 0.0f, 1000.0f) },
			{ FVector(0.0f, -12000.0f, 1500.0f), FVector(0.0f, 0.0f, 2000.0f) },
			{ FVector(12000.0f, -6000.0f, 3000.0f), FVector(0.0f, 0.0f, 2000.0f) },
			{ FVector(0.0f, -3000.0f, 15000.0f), FVector(0.0f, 0.0f, 0.0f) } } },
	};
	for (const FMapViews& Map : Maps)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(Map.Map));
		ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.0f));
		ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(FString(Map.Prefix) + TEXT("0_Start")));
		for (int32 Index = 0; Index < Map.Views.Num(); ++Index)
		{
			const TPair<FVector, FVector> View = Map.Views[Index];
			ADD_LATENT_AUTOMATION_COMMAND(FVisualStep_AF([LookFrom, View]() { LookFrom(View.Key, View.Value); }));
			ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
			ADD_LATENT_AUTOMATION_COMMAND(FVisualShot_AF(FString::Printf(TEXT("%s%d_View"), Map.Prefix, Index + 1)));
		}
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
		ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
