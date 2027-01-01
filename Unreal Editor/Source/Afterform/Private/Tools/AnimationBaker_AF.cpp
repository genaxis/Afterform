// Bakes the code-authored voxel poses (VoxelPose_AF) into real animation assets (UAnimSequence) that can be opened,
// previewed and edited in the editor, and assigns them to the hero data.
// Run in the editor console, or headless: UnrealEditor-Cmd.exe Afterform.uproject -ExecCmds="Afterform.BakeAnimations; Quit" -unattended -nullrhi

#include "CoreMinimal.h"

#if WITH_EDITOR

#include "Animation/AnimData/IAnimationDataController.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Characters/CharacterData_AF.h"
#include "Characters/VoxelAnimator_AF.h"
#include "Characters/VoxelPose_AF.h"
#include "Engine/SkeletalMesh.h"
#include "Afterform.h"
#include "HAL/IConsoleManager.h"
#include "Misc/PackageName.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

namespace AnimationBaker_AF
{
	/** Frames per second of the baked clips. */
	constexpr int32 FrameRate = 30;

	/** One clip: name, length in seconds, and the pose input at a given progress (0..1) and time. */
	struct FClipDefinition
	{
		FName Name;
		float Length;
		TFunction<void(float Alpha, float Time, FVoxelPoseInput_AF& Input)> Setup;
	};

	/** Breathing period of the idle pose (seconds): loops of standing clips last exactly one breath. */
	const float BreathPeriod = 2.0f * UE_PI / 1.6f;

	/** Clips every voxel character gets, plus the ones of its weapon style. */
	static TArray<FClipDefinition> MakeClips(EVoxelPoseStyle_AF Style)
	{
		auto Locomotion = [](float Stride)
		{
			return [Stride](float Alpha, float Time, FVoxelPoseInput_AF& In) { In.Stride = Stride; In.WalkPhase = Alpha * 2.0f * UE_PI; In.Time = Time; };
		};

		TArray<FClipDefinition> Clips = {
			{ VoxelClips_AF::Idle, 2.0f * BreathPeriod, [](float, float Time, FVoxelPoseInput_AF& In) { In.Time = Time; } },
			{ VoxelClips_AF::Walk, 1.25f, Locomotion(0.45f) },
			{ VoxelClips_AF::Jog, 0.75f, Locomotion(1.0f) },
			{ VoxelClips_AF::Run, 0.55f, Locomotion(1.4f) },
			// The arc of a jump, scrubbed by the vertical speed (VoxelPoseInput_AF::AirAlpha), and the second jump.
			{ VoxelClips_AF::Fall, 1.0f, [](float Alpha, float Time, FVoxelPoseInput_AF& In) { In.bFalling = true; In.AirAlpha = Alpha; In.Time = Time; } },
			{ VoxelClips_AF::AirJump, VoxelPose_AF::AirJumpLength, [](float Alpha, float, FVoxelPoseInput_AF& In) { In.bFalling = true; In.AirJumpAlpha = Alpha; } },
			// A long fall: spread on the wind, one loop of its shake.
			{ VoxelClips_AF::FreeFall, 2.0f * UE_PI / 1.1f, [](float, float Time, FVoxelPoseInput_AF& In) { In.bFalling = true; In.bFreeFall = true; In.Time = Time; } },
			{ VoxelClips_AF::Dodge, 0.3f, [](float Alpha, float, FVoxelPoseInput_AF& In) { In.DodgeAlpha = Alpha; } },
			{ VoxelClips_AF::Mantle, 0.65f, [](float Alpha, float, FVoxelPoseInput_AF& In) { In.MantleAlpha = Alpha; } },
			{ VoxelClips_AF::Stunned, 2.0f * UE_PI / 5.0f, [](float, float Time, FVoxelPoseInput_AF& In) { In.bStunned = true; In.Time = Time; } },
			{ VoxelClips_AF::Death, 0.8f, [](float Alpha, float, FVoxelPoseInput_AF& In) { In.DeathAlpha = Alpha; } },
			{ VoxelClips_AF::Soul, UE_PI, [](float, float Time, FVoxelPoseInput_AF& In) { In.SoulAlpha = 0.0f; In.Time = Time; } },
			{ VoxelClips_AF::Ping, 0.8f, [](float Alpha, float Time, FVoxelPoseInput_AF& In) { In.PingAlpha = Alpha; In.Time = Time; } },
			// Reactions (the animator adds only their change, so they are baked over the plain standing pose).
			{ VoxelClips_AF::HitReact, VoxelPose_AF::HitReactLength, [](float Alpha, float, FVoxelPoseInput_AF& In) { In.HitAlpha = Alpha; } },
			{ VoxelClips_AF::HitStagger, VoxelPose_AF::HitStaggerLength, [](float Alpha, float, FVoxelPoseInput_AF& In) { In.HitAlpha = Alpha; In.bHitHeavy = true; } },
			{ VoxelClips_AF::Land, VoxelPose_AF::LandLength, [](float Alpha, float, FVoxelPoseInput_AF& In) { In.LandAlpha = Alpha; } },
		};

		// Skill motions: the animator stretches them over the skill's own timing.
		auto Motion = [](FName Name)
		{
			return [Name](float Alpha, float Time, FVoxelPoseInput_AF& In) { In.Motion = Name; In.MotionAlpha = Alpha; In.Time = Time; };
		};

		// Resting in the Interworld: every character can (only the heroes do).
		for (const FName& Rest : { VoxelClips_AF::HubSit, VoxelClips_AF::HubKneel, VoxelClips_AF::HubLean, VoxelClips_AF::HubWatch })
		{
			Clips.Add({ Rest, 0.6f, Motion(Rest) });
		}

		auto Swing = [](float Arc, bool bHeavy)
		{
			return [Arc, bHeavy](float Alpha, float Time, FVoxelPoseInput_AF& In) { In.SwingAlpha = Alpha; In.SwingArc = Arc; In.bSwingHeavy = bHeavy; In.Time = Time; };
		};
		auto Stance = [](bool FVoxelPoseInput_AF::* Flag)
		{
			return [Flag](float, float Time, FVoxelPoseInput_AF& In) { In.*Flag = true; In.Time = Time; };
		};

		switch (Style)
		{
		case EVoxelPoseStyle_AF::Sword:
			Clips.Add({ VoxelClips_AF::AttackLight1, 0.5f, Swing(120.0f, false) });
			Clips.Add({ VoxelClips_AF::AttackLight2, 0.5f, Swing(-120.0f, false) });
			Clips.Add({ VoxelClips_AF::AttackLight3, 0.82f, Swing(170.0f, false) });
			Clips.Add({ VoxelClips_AF::AttackHeavy, 1.15f, Swing(0.0f, true) });
			Clips.Add({ VoxelClips_AF::Guard, BreathPeriod, Stance(&FVoxelPoseInput_AF::bBlocking) });
			Clips.Add({ VoxelClips_AF::SkillAnvil, 0.75f, Motion(VoxelClips_AF::SkillAnvil) });
			Clips.Add({ VoxelClips_AF::SkillBridge, 0.4f, Motion(VoxelClips_AF::SkillBridge) });
			Clips.Add({ VoxelClips_AF::SkillSunder, 0.85f, Motion(VoxelClips_AF::SkillSunder) });
			Clips.Add({ VoxelClips_AF::Awaken, 0.7f, Motion(VoxelClips_AF::Awaken) });
			// Gark shares the sword style: his three motions of 2026-11-09.
			Clips.Add({ VoxelClips_AF::SkillStep, 0.75f, Motion(VoxelClips_AF::SkillStep) });
			Clips.Add({ VoxelClips_AF::SkillMask, 0.7f, Motion(VoxelClips_AF::SkillMask) });
			Clips.Add({ VoxelClips_AF::AwakenSentence, 0.9f, Motion(VoxelClips_AF::AwakenSentence) });
			break;
		case EVoxelPoseStyle_AF::Spear:
			// Thrusts: the sign of the arc only aims them a little left or right (see VoxelPose_AF).
			Clips.Add({ VoxelClips_AF::AttackLight1, 0.45f, Swing(20.0f, false) });
			Clips.Add({ VoxelClips_AF::AttackLight2, 0.45f, Swing(-20.0f, false) });
			Clips.Add({ VoxelClips_AF::AttackHeavy, 1.05f, Swing(0.0f, true) });
			Clips.Add({ VoxelClips_AF::Guard, BreathPeriod, Stance(&FVoxelPoseInput_AF::bBlocking) });
			Clips.Add({ VoxelClips_AF::SkillLunge, 0.6f, Motion(VoxelClips_AF::SkillLunge) });
			Clips.Add({ VoxelClips_AF::SkillPlant, 0.5f, Motion(VoxelClips_AF::SkillPlant) });
			Clips.Add({ VoxelClips_AF::SkillThrow, 0.55f, Motion(VoxelClips_AF::SkillThrow) });
			Clips.Add({ VoxelClips_AF::Awaken, 0.7f, Motion(VoxelClips_AF::Awaken) });
			break;
		case EVoxelPoseStyle_AF::Hybrid:
			// Spek: quick one-handed sweeps and an overhead cut; Vex: the aimed stance and a shot's recoil.
			Clips.Add({ VoxelClips_AF::AttackLight1, 0.42f, Swing(110.0f, false) });
			Clips.Add({ VoxelClips_AF::AttackLight2, 0.42f, Swing(-110.0f, false) });
			Clips.Add({ VoxelClips_AF::AttackLight3, 0.6f, Swing(160.0f, false) });
			Clips.Add({ VoxelClips_AF::AttackHeavy, 0.95f, Swing(0.0f, true) });
			Clips.Add({ VoxelClips_AF::Guard, BreathPeriod, Stance(&FVoxelPoseInput_AF::bBlocking) });
			Clips.Add({ VoxelClips_AF::Aim, BreathPeriod, Stance(&FVoxelPoseInput_AF::bAltMode) });
			Clips.Add({ VoxelClips_AF::Release, 0.25f, [](float Alpha, float Time, FVoxelPoseInput_AF& In) { In.SwingAlpha = Alpha; In.SwingArc = 0.0f; In.bAltMode = true; In.Time = Time; } });
			Clips.Add({ VoxelClips_AF::SkillServo, 0.4f, Motion(VoxelClips_AF::SkillServo) });
			Clips.Add({ VoxelClips_AF::SkillScan, 0.7f, Motion(VoxelClips_AF::SkillScan) });
			Clips.Add({ VoxelClips_AF::SkillSwitch, 0.45f, Motion(VoxelClips_AF::SkillSwitch) });
			Clips.Add({ VoxelClips_AF::Awaken, 0.7f, Motion(VoxelClips_AF::Awaken) });
			break;
		case EVoxelPoseStyle_AF::Akimbo:
			// The right pistol, the left one (negative arc), both together (heavy); the aimed stance.
			Clips.Add({ VoxelClips_AF::AttackLight1, 0.22f, Swing(20.0f, false) });
			Clips.Add({ VoxelClips_AF::AttackLight2, 0.22f, Swing(-20.0f, false) });
			Clips.Add({ VoxelClips_AF::AttackHeavy, 0.3f, Swing(0.0f, true) });
			Clips.Add({ VoxelClips_AF::Aim, BreathPeriod, Stance(&FVoxelPoseInput_AF::bAiming) });
			Clips.Add({ VoxelClips_AF::SkillJet, 0.4f, Motion(VoxelClips_AF::SkillJet) });
			Clips.Add({ VoxelClips_AF::SkillFan, 0.6f, Motion(VoxelClips_AF::SkillFan) });
			Clips.Add({ VoxelClips_AF::SkillBurst, 0.7f, Motion(VoxelClips_AF::SkillBurst) });
			Clips.Add({ VoxelClips_AF::Awaken, 0.7f, Motion(VoxelClips_AF::Awaken) });
			break;
		case EVoxelPoseStyle_AF::Commander:
			// Halberd thrusts, the wide sweep, the rapier's lunge (heavy), the shield; pointing, the banner, an order.
			Clips.Add({ VoxelClips_AF::AttackLight1, 0.45f, Swing(20.0f, false) });
			Clips.Add({ VoxelClips_AF::AttackLight2, 0.45f, Swing(-20.0f, false) });
			Clips.Add({ VoxelClips_AF::AttackLight3, 0.7f, Swing(170.0f, false) });
			Clips.Add({ VoxelClips_AF::AttackHeavy, 0.7f, Swing(0.0f, true) });
			Clips.Add({ VoxelClips_AF::Guard, BreathPeriod, Stance(&FVoxelPoseInput_AF::bBlocking) });
			Clips.Add({ VoxelClips_AF::SkillPoint, 0.6f, Motion(VoxelClips_AF::SkillPoint) });
			Clips.Add({ VoxelClips_AF::SkillBanner, 0.7f, Motion(VoxelClips_AF::SkillBanner) });
			Clips.Add({ VoxelClips_AF::SkillOrder, 0.6f, Motion(VoxelClips_AF::SkillOrder) });
			Clips.Add({ VoxelClips_AF::Awaken, 0.8f, Motion(VoxelClips_AF::Awaken) });
			break;
		case EVoxelPoseStyle_AF::Staff:
			// Two probing thrusts, a turning finishing thrust, the slam (heavy), the guard; the carpet, the seal, the cancel.
			Clips.Add({ VoxelClips_AF::AttackLight1, 0.45f, Swing(20.0f, false) });
			Clips.Add({ VoxelClips_AF::AttackLight2, 0.45f, Swing(-20.0f, false) });
			Clips.Add({ VoxelClips_AF::AttackLight3, 0.62f, Swing(30.0f, false) });
			Clips.Add({ VoxelClips_AF::AttackHeavy, 1.0f, Swing(0.0f, true) });
			Clips.Add({ VoxelClips_AF::Guard, BreathPeriod, Stance(&FVoxelPoseInput_AF::bBlocking) });
			Clips.Add({ VoxelClips_AF::SkillRefill, 0.7f, Motion(VoxelClips_AF::SkillRefill) });
			Clips.Add({ VoxelClips_AF::SkillSmallAnomalies, 0.75f, Motion(VoxelClips_AF::SkillSmallAnomalies) });
			Clips.Add({ VoxelClips_AF::Awaken, 0.8f, Motion(VoxelClips_AF::Awaken) });
			break;
		case EVoxelPoseStyle_AF::MechArm:
			// Two punches, the palm from above, the grip (heavy), the guard; the dash, the raised arm, Rift Palm.
			Clips.Add({ VoxelClips_AF::AttackLight1, 0.6f, Swing(20.0f, false) });
			Clips.Add({ VoxelClips_AF::AttackLight2, 0.6f, Swing(-20.0f, false) });
			Clips.Add({ VoxelClips_AF::AttackLight3, 0.9f, Swing(170.0f, false) });
			Clips.Add({ VoxelClips_AF::AttackHeavy, 0.7f, Swing(0.0f, true) });
			Clips.Add({ VoxelClips_AF::Guard, BreathPeriod, Stance(&FVoxelPoseInput_AF::bBlocking) });
			Clips.Add({ VoxelClips_AF::SkillCharge, 0.6f, Motion(VoxelClips_AF::SkillCharge) });
			Clips.Add({ VoxelClips_AF::SkillRaise, 0.5f, Motion(VoxelClips_AF::SkillRaise) });
			Clips.Add({ VoxelClips_AF::SkillPalm, 0.9f, Motion(VoxelClips_AF::SkillPalm) });
			Clips.Add({ VoxelClips_AF::Awaken, 0.8f, Motion(VoxelClips_AF::Awaken) });
			break;
		case EVoxelPoseStyle_AF::Censer:
			// Wide swings of the censer, the overhead one (heavy), the veil guard; the bell, the veil, the filter.
			Clips.Add({ VoxelClips_AF::AttackLight1, 0.5f, Swing(90.0f, false) });
			Clips.Add({ VoxelClips_AF::AttackLight2, 0.5f, Swing(-90.0f, false) });
			Clips.Add({ VoxelClips_AF::AttackLight3, 0.7f, Swing(160.0f, false) });
			Clips.Add({ VoxelClips_AF::AttackHeavy, 0.95f, Swing(0.0f, true) });
			Clips.Add({ VoxelClips_AF::Guard, BreathPeriod, Stance(&FVoxelPoseInput_AF::bBlocking) });
			Clips.Add({ VoxelClips_AF::SkillToll, 0.7f, Motion(VoxelClips_AF::SkillToll) });
			Clips.Add({ VoxelClips_AF::SkillVeil, 0.6f, Motion(VoxelClips_AF::SkillVeil) });
			Clips.Add({ VoxelClips_AF::SkillFilter, 0.6f, Motion(VoxelClips_AF::SkillFilter) });
			Clips.Add({ VoxelClips_AF::Awaken, 0.8f, Motion(VoxelClips_AF::Awaken) });
			break;
		case EVoxelPoseStyle_AF::Thrower:
			// An overhand throw, a sidearm flick, the spinning third throw, the big lob; aiming a throw.
			Clips.Add({ VoxelClips_AF::AttackLight1, 0.45f, Swing(60.0f, false) });
			Clips.Add({ VoxelClips_AF::AttackLight2, 0.4f, Swing(-60.0f, false) });
			Clips.Add({ VoxelClips_AF::AttackLight3, 0.6f, Swing(170.0f, false) });
			Clips.Add({ VoxelClips_AF::AttackHeavy, 0.7f, Swing(0.0f, true) });
			Clips.Add({ VoxelClips_AF::Aim, BreathPeriod, Stance(&FVoxelPoseInput_AF::bAiming) });
			Clips.Add({ VoxelClips_AF::SkillSpring, 0.7f, Motion(VoxelClips_AF::SkillSpring) });
			Clips.Add({ VoxelClips_AF::SkillGift, 0.6f, Motion(VoxelClips_AF::SkillGift) });
			Clips.Add({ VoxelClips_AF::SkillTarget, 0.6f, Motion(VoxelClips_AF::SkillTarget) });
			Clips.Add({ VoxelClips_AF::Awaken, 0.8f, Motion(VoxelClips_AF::Awaken) });
			break;
		case EVoxelPoseStyle_AF::Rifle:
			// A shot's recoil, a precision shot's, the rifle butt; aiming standing and on one knee (Draw).
			Clips.Add({ VoxelClips_AF::Release, 0.35f, Swing(0.0f, false) });
			Clips.Add({ VoxelClips_AF::AttackHeavy, 0.5f, Swing(0.0f, true) });
			Clips.Add({ VoxelClips_AF::Kick, 0.45f, Swing(60.0f, false) });
			Clips.Add({ VoxelClips_AF::Aim, BreathPeriod, Stance(&FVoxelPoseInput_AF::bAiming) });
			Clips.Add({ VoxelClips_AF::Draw, BreathPeriod, [](float, float Time, FVoxelPoseInput_AF& In) { In.bAiming = true; In.bAltMode = true; In.Time = Time; } });
			Clips.Add({ VoxelClips_AF::SkillSlide, 0.6f, Motion(VoxelClips_AF::SkillSlide) });
			Clips.Add({ VoxelClips_AF::SkillDeploy, 0.7f, Motion(VoxelClips_AF::SkillDeploy) });
			Clips.Add({ VoxelClips_AF::SkillDrone, 0.7f, Motion(VoxelClips_AF::SkillDrone) });
			Clips.Add({ VoxelClips_AF::Awaken, 0.8f, Motion(VoxelClips_AF::Awaken) });
			break;
		case EVoxelPoseStyle_AF::Bow:
			Clips.Add({ VoxelClips_AF::Aim, BreathPeriod, Stance(&FVoxelPoseInput_AF::bAiming) });
			Clips.Add({ VoxelClips_AF::Draw, BreathPeriod, Stance(&FVoxelPoseInput_AF::bDrawing) });
			Clips.Add({ VoxelClips_AF::Release, 0.3f, Swing(0.0f, false) });
			Clips.Add({ VoxelClips_AF::Kick, 0.47f, Swing(60.0f, false) });
			Clips.Add({ VoxelClips_AF::SkillEbb, 0.5f, Motion(VoxelClips_AF::SkillEbb) });
			Clips.Add({ VoxelClips_AF::SkillDexo, 0.6f, Motion(VoxelClips_AF::SkillDexo) });
			Clips.Add({ VoxelClips_AF::SkillSnare, 0.6f, Motion(VoxelClips_AF::SkillSnare) });
			Clips.Add({ VoxelClips_AF::Awaken, 0.7f, Motion(VoxelClips_AF::Awaken) });
			break;
		default:
			Clips.Add({ VoxelClips_AF::Punch, 0.6f, Swing(90.0f, false) });
			Clips.Add({ VoxelClips_AF::Slam, 1.4f, Swing(0.0f, true) });
			// Enemy telegraph poses: rise over WindupRaiseTime, the animator then holds the last frame.
			Clips.Add({ VoxelClips_AF::WindupSlam, 0.45f, [](float Alpha, float Time, FVoxelPoseInput_AF& In) { In.WindupAlpha = Alpha; In.bSwingHeavy = true; In.Time = Time; } });
			Clips.Add({ VoxelClips_AF::WindupPunch, 0.45f, [](float Alpha, float Time, FVoxelPoseInput_AF& In) { In.WindupAlpha = Alpha; In.bSwingHeavy = false; In.Time = Time; } });
			break;
		}
		return Clips;
	}

	/** Saves a package to its file. */
	static bool SavePackage(UPackage* Package, UObject* Asset)
	{
		const FString Filename = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		Args.Error = GError;
		return UPackage::SavePackage(Package, Asset, *Filename, Args);
	}

	/** Bakes one clip into /Game/<Folder>/A_<Prefix>_<Clip>. */
	static UAnimSequence* BakeClip(USkeletalMesh* Mesh, const TArray<FQuat>& RefComponentRotations, EVoxelPoseStyle_AF Style,
		const FString& Folder, const FString& Prefix, const FClipDefinition& Clip)
	{
		const FString AssetName = FString::Printf(TEXT("A_%s_%s"), *Prefix, *Clip.Name.ToString());
		UPackage* Package = CreatePackage(*(Folder / AssetName));
		Package->FullyLoad();

		UAnimSequence* Sequence = FindObject<UAnimSequence>(Package, *AssetName);
		if (!Sequence)
		{
			Sequence = NewObject<UAnimSequence>(Package, *AssetName, RF_Public | RF_Standalone);
			FAssetRegistryModule::AssetCreated(Sequence);
		}
		Sequence->SetSkeleton(Mesh->GetSkeleton());
		Sequence->SetPreviewMesh(Mesh);

		const FReferenceSkeleton& Skeleton = Mesh->GetRefSkeleton();
		const int32 Frames = FMath::Max(1, FMath::RoundToInt(Clip.Length * FrameRate));
		const int32 BoneCount = Skeleton.GetNum();
		TArray<TArray<FVector3f>> Positions;
		TArray<TArray<FQuat4f>> Rotations;
		TArray<TArray<FVector3f>> Scales;
		Positions.SetNum(BoneCount);
		Rotations.SetNum(BoneCount);
		Scales.SetNum(BoneCount);

		for (int32 Frame = 0; Frame <= Frames; ++Frame)
		{
			const float Alpha = float(Frame) / float(Frames);
			FVoxelPoseInput_AF Input;
			Input.Style = Style;
			Clip.Setup(Alpha, Alpha * Clip.Length, Input);

			FVoxelPoseResult_AF Pose;
			VoxelPose_AF::Build(Input, Pose);
			TArray<FTransform> Local;
			VoxelPose_AF::ToLocalTransforms(Skeleton, RefComponentRotations, Pose, Local);
			for (int32 Bone = 0; Bone < BoneCount; ++Bone)
			{
				Positions[Bone].Add(FVector3f(Local[Bone].GetTranslation()));
				Rotations[Bone].Add(FQuat4f(Local[Bone].GetRotation()));
				Scales[Bone].Add(FVector3f(Local[Bone].GetScale3D()));
			}
		}

		IAnimationDataController& Controller = Sequence->GetController();
		Controller.OpenBracket(FText::FromString(TEXT("Bake voxel animation")), false);
		Controller.InitializeModel();
		Controller.RemoveAllBoneTracks(false);
		Controller.SetFrameRate(FFrameRate(FrameRate, 1), false);
		Controller.SetNumberOfFrames(FFrameNumber(Frames), false);
		for (int32 Bone = 0; Bone < BoneCount; ++Bone)
		{
			const FName BoneName = Skeleton.GetBoneName(Bone);
			Controller.AddBoneCurve(BoneName, false);
			Controller.SetBoneTrackKeys(BoneName, Positions[Bone], Rotations[Bone], Scales[Bone], false);
		}
		Controller.NotifyPopulated();
		Controller.CloseBracket(false);

		Package->MarkPackageDirty();
		if (!SavePackage(Package, Sequence))
		{
			UE_LOG(LogAfterform, Error, TEXT("Could not save %s"), *AssetName);
		}
		return Sequence;
	}

	/** Bakes every clip of one model into OutAnimations and saves the data asset that owns the map. */
	static void BakeModel(UPrimaryDataAsset* Data, USkeletalMesh* Mesh, EVoxelPoseStyle_AF Style, const TCHAR* Prefix, TMap<FName, TObjectPtr<UAnimSequence>>& OutAnimations)
	{
		if (!Mesh || !Mesh->GetSkeleton())
		{
			UE_LOG(LogAfterform, Error, TEXT("Afterform.BakeAnimations: %s has no voxel model."), Prefix);
			return;
		}

		// A re-imported model can have bones its old skeleton lacks: the clips need them, and Unreal warns about them on every start.
		USkeleton* Skeleton = Mesh->GetSkeleton();
		bool bMissingBones = false;
		for (const FMeshBoneInfo& Bone : Mesh->GetRefSkeleton().GetRefBoneInfo())
		{
			bMissingBones |= Skeleton->GetReferenceSkeleton().FindBoneIndex(Bone.Name) == INDEX_NONE;
		}
		if (bMissingBones)
		{
			// Merging refuses a mesh whose bones hang differently from the skeleton's. Each model has its own skeleton, so build it anew.
			const bool bRepaired = Skeleton->MergeAllBonesToBoneTree(Mesh, false) || Skeleton->RecreateBoneTree(Mesh);
			if (bRepaired)
			{
				Skeleton->MarkPackageDirty();
				SavePackage(Skeleton->GetPackage(), Skeleton);
			}
			UE_LOG(LogAfterform, Display, TEXT("Afterform.BakeAnimations: %s: bones of %s %s."), Prefix, *Skeleton->GetName(), bRepaired ? TEXT("repaired") : TEXT("could NOT be repaired"));
		}

		TArray<FQuat> RefComponentRotations;
		VoxelPose_AF::ComputeRefComponentRotations(Mesh->GetRefSkeleton(), RefComponentRotations);
		const FString Folder = FString::Printf(TEXT("/Game/Afterform/Art/Animations/%s"), Prefix);

		OutAnimations.Reset();
		for (const FClipDefinition& Clip : MakeClips(Style))
		{
			if (UAnimSequence* Sequence = BakeClip(Mesh, RefComponentRotations, Style, Folder, Prefix, Clip))
			{
				OutAnimations.Add(Clip.Name, Sequence);
			}
		}
		Data->MarkPackageDirty();
		SavePackage(Data->GetPackage(), Data);
		UE_LOG(LogAfterform, Display, TEXT("Afterform.BakeAnimations: %s -> %d clips in %s"), Prefix, OutAnimations.Num(), *Folder);
	}

	/** Bakes the clips of a hero (pose style from its data). */
	static void BakeHero(const TCHAR* DataPath, const TCHAR* Prefix)
	{
		if (UHeroData_AF* Data = LoadObject<UHeroData_AF>(nullptr, DataPath))
		{
			BakeModel(Data, Data->BodyModel, Data->PoseStyle, Prefix, Data->Animations);
		}
	}

	/** Bakes the clips of an enemy (always unarmed: punches, slams and their windups). */
	static void BakeEnemy(const TCHAR* DataPath, const TCHAR* Prefix)
	{
		if (UEnemyData_AF* Data = LoadObject<UEnemyData_AF>(nullptr, DataPath))
		{
			BakeModel(Data, Data->BodyModel, EVoxelPoseStyle_AF::Unarmed, Prefix, Data->Animations);
		}
	}

	/** Bakes the clips of every voxel hero and enemy. */
	static void BakeAll()
	{
		BakeHero(TEXT("/Game/Afterform/Data/Heroes/DA_HeroHans.DA_HeroHans"), TEXT("Hans"));
		BakeHero(TEXT("/Game/Afterform/Data/Heroes/DA_HeroGwil.DA_HeroGwil"), TEXT("Gwil"));
		BakeHero(TEXT("/Game/Afterform/Data/Heroes/DA_HeroGark.DA_HeroGark"), TEXT("Gark"));
		BakeHero(TEXT("/Game/Afterform/Data/Heroes/DA_HeroLancer.DA_HeroLancer"), TEXT("Lancer"));
		BakeHero(TEXT("/Game/Afterform/Data/Heroes/DA_HeroNemo.DA_HeroNemo"), TEXT("Nemo"));
		BakeHero(TEXT("/Game/Afterform/Data/Heroes/DA_HeroRice.DA_HeroRice"), TEXT("Rice"));
		BakeHero(TEXT("/Game/Afterform/Data/Heroes/DA_HeroSpite.DA_HeroSpite"), TEXT("Spite"));
		BakeHero(TEXT("/Game/Afterform/Data/Heroes/DA_HeroUmas.DA_HeroUmas"), TEXT("Umas"));
		BakeHero(TEXT("/Game/Afterform/Data/Heroes/DA_HeroCallisto.DA_HeroCallisto"), TEXT("Callisto"));
		BakeHero(TEXT("/Game/Afterform/Data/Heroes/DA_HeroZart.DA_HeroZart"), TEXT("Zart"));
		BakeHero(TEXT("/Game/Afterform/Data/Heroes/DA_HeroOkin.DA_HeroOkin"), TEXT("Okin"));
		BakeHero(TEXT("/Game/Afterform/Data/Heroes/DA_HeroFrida.DA_HeroFrida"), TEXT("Frida"));
		BakeEnemy(TEXT("/Game/Afterform/Data/Enemies/DA_EnemyChainWorker.DA_EnemyChainWorker"), TEXT("ChainWorker"));
		// The echo dummy is a Chain Worker's echo: it shares the worker's model and clips.
		const UEnemyData_AF* Worker = LoadObject<UEnemyData_AF>(nullptr, TEXT("/Game/Afterform/Data/Enemies/DA_EnemyChainWorker.DA_EnemyChainWorker"));
		if (UEnemyData_AF* Dummy = LoadObject<UEnemyData_AF>(nullptr, TEXT("/Game/Afterform/Data/Enemies/DA_EnemyEchoDummy.DA_EnemyEchoDummy")))
		{
			Dummy->Animations = Worker ? Worker->Animations : TMap<FName, TObjectPtr<UAnimSequence>>();
			Dummy->MarkPackageDirty();
			SavePackage(Dummy->GetPackage(), Dummy);
		}
		BakeEnemy(TEXT("/Game/Afterform/Data/Enemies/DA_EnemyForgeOverseer.DA_EnemyForgeOverseer"), TEXT("ForgeOverseer"));
		BakeEnemy(TEXT("/Game/Afterform/Data/Enemies/DA_EnemyFurnaceShooter.DA_EnemyFurnaceShooter"), TEXT("FurnaceShooter"));
		BakeEnemy(TEXT("/Game/Afterform/Data/Enemies/DA_EnemySparkRunner.DA_EnemySparkRunner"), TEXT("SparkRunner"));
		BakeEnemy(TEXT("/Game/Afterform/Data/Enemies/DA_EnemyChainHerald.DA_EnemyChainHerald"), TEXT("ChainHerald"));
		BakeEnemy(TEXT("/Game/Afterform/Data/Enemies/DA_EnemyChainWarden.DA_EnemyChainWarden"), TEXT("ChainWarden"));
		BakeEnemy(TEXT("/Game/Afterform/Data/Enemies/DA_EnemyTalosVarlo.DA_EnemyTalosVarlo"), TEXT("TalosVarlo"));
		BakeEnemy(TEXT("/Game/Afterform/Data/Enemies/DA_EnemyTarvel.DA_EnemyTarvel"), TEXT("Tarvel"));
		BakeEnemy(TEXT("/Game/Afterform/Data/Enemies/DA_EnemyAnchorAcolyte.DA_EnemyAnchorAcolyte"), TEXT("AnchorAcolyte"));
		BakeEnemy(TEXT("/Game/Afterform/Data/Enemies/DA_EnemyHookExecutioner.DA_EnemyHookExecutioner"), TEXT("HookExecutioner"));
		// Amber Metropolis, Silicon Terraces, the Archive of the Nameless, the Entropy Engine and the River of Captured Faces.
		for (const TCHAR* Name : { TEXT("AmberBruiser"), TEXT("VoltSpearman"), TEXT("SignalMoth"), TEXT("StreetSparkHound"), TEXT("TerminalWarden"), TEXT("GlassLineSniper"), TEXT("Conductor"),
			TEXT("PrismaticWalker"), TEXT("TerraceNeedlecaster"), TEXT("MirrorSeed"), TEXT("SiliconLeaper"), TEXT("Cartographer"), TEXT("ObsidianRefractor"),
			TEXT("Architect"), TEXT("SaintParallax"),
			TEXT("ContractBailiff"), TEXT("InkScribe"), TEXT("PageLeech"), TEXT("IndexHand"), TEXT("EditorOfNames"), TEXT("LibrarianOfOaths"),
			TEXT("SealedWitness"), TEXT("Judge"),
			TEXT("PistonOfLawlessness"), TEXT("GlitchArcher"), TEXT("RecursiveBit"), TEXT("ErrorLeech"), TEXT("RulebreakersGear"),
			TEXT("ParadoxEngineer"), TEXT("InvertedMechanic"),
			TEXT("FaceThief"), TEXT("BridgeButcher"), TEXT("MaskedEel"), TEXT("SorrowfulFerryman"), TEXT("CollectorOfFaces"),
			TEXT("DuelistOfTheRedRiver"), TEXT("TollCollector"), TEXT("BorrowedExecutioner") })
		{
			BakeEnemy(*FString::Printf(TEXT("/Game/Afterform/Data/Enemies/DA_Enemy%s.DA_Enemy%s"), Name, Name), Name);
		}
	}

	static FAutoConsoleCommand BakeCommand(
		TEXT("Afterform.BakeAnimations"),
		TEXT("Bakes the code-authored voxel poses into animation assets and assigns them to the hero data."),
		FConsoleCommandDelegate::CreateStatic(&BakeAll));
}

#endif // WITH_EDITOR
