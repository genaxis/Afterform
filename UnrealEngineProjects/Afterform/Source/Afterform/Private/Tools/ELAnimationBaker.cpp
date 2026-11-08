// Bakes the code-authored voxel poses (ELVoxelPose) into real animation assets (UAnimSequence) that can be opened,
// previewed and edited in the editor, and assigns them to the hero data.
// Run in the editor console, or headless: UnrealEditor-Cmd.exe Afterform.uproject -ExecCmds="Afterform.BakeAnimations; Quit" -unattended -nullrhi

#include "CoreMinimal.h"

#if WITH_EDITOR

#include "Animation/AnimData/IAnimationDataController.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Characters/ELCharacterData.h"
#include "Characters/ELVoxelAnimator.h"
#include "Characters/ELVoxelPose.h"
#include "Engine/SkeletalMesh.h"
#include "Afterform.h"
#include "HAL/IConsoleManager.h"
#include "Misc/PackageName.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

namespace ELAnimationBaker
{
	/** Frames per second of the baked clips. */
	constexpr int32 FrameRate = 30;

	/** One clip: name, length in seconds, and the pose input at a given progress (0..1) and time. */
	struct FClipDefinition
	{
		FName Name;
		float Length;
		TFunction<void(float Alpha, float Time, FELVoxelPoseInput& Input)> Setup;
	};

	/** Breathing period of the idle pose (seconds): loops of standing clips last exactly one breath. */
	const float BreathPeriod = 2.0f * UE_PI / 1.6f;

	/** Clips every voxel character gets, plus the ones of its weapon style. */
	static TArray<FClipDefinition> MakeClips(EELVoxelPoseStyle Style)
	{
		auto Locomotion = [](float Stride)
		{
			return [Stride](float Alpha, float Time, FELVoxelPoseInput& In) { In.Stride = Stride; In.WalkPhase = Alpha * 2.0f * UE_PI; In.Time = Time; };
		};

		TArray<FClipDefinition> Clips = {
			{ ELVoxelClips::Idle, 2.0f * BreathPeriod, [](float, float Time, FELVoxelPoseInput& In) { In.Time = Time; } },
			{ ELVoxelClips::Walk, 1.25f, Locomotion(0.45f) },
			{ ELVoxelClips::Jog, 0.75f, Locomotion(1.0f) },
			{ ELVoxelClips::Run, 0.55f, Locomotion(1.4f) },
			// The arc of a jump, scrubbed by the vertical speed (ELVoxelPoseInput::AirAlpha), and the second jump.
			{ ELVoxelClips::Fall, 1.0f, [](float Alpha, float Time, FELVoxelPoseInput& In) { In.bFalling = true; In.AirAlpha = Alpha; In.Time = Time; } },
			{ ELVoxelClips::AirJump, ELVoxelPose::AirJumpLength, [](float Alpha, float, FELVoxelPoseInput& In) { In.bFalling = true; In.AirJumpAlpha = Alpha; } },
			{ ELVoxelClips::Dodge, 0.3f, [](float Alpha, float, FELVoxelPoseInput& In) { In.DodgeAlpha = Alpha; } },
			{ ELVoxelClips::Mantle, 0.65f, [](float Alpha, float, FELVoxelPoseInput& In) { In.MantleAlpha = Alpha; } },
			{ ELVoxelClips::Stunned, 2.0f * UE_PI / 5.0f, [](float, float Time, FELVoxelPoseInput& In) { In.bStunned = true; In.Time = Time; } },
			{ ELVoxelClips::Death, 0.8f, [](float Alpha, float, FELVoxelPoseInput& In) { In.DeathAlpha = Alpha; } },
			{ ELVoxelClips::Soul, UE_PI, [](float, float Time, FELVoxelPoseInput& In) { In.SoulAlpha = 0.0f; In.Time = Time; } },
			{ ELVoxelClips::Ping, 0.8f, [](float Alpha, float Time, FELVoxelPoseInput& In) { In.PingAlpha = Alpha; In.Time = Time; } },
			// Reactions (the animator adds only their change, so they are baked over the plain standing pose).
			{ ELVoxelClips::HitReact, ELVoxelPose::HitReactLength, [](float Alpha, float, FELVoxelPoseInput& In) { In.HitAlpha = Alpha; } },
			{ ELVoxelClips::HitStagger, ELVoxelPose::HitStaggerLength, [](float Alpha, float, FELVoxelPoseInput& In) { In.HitAlpha = Alpha; In.bHitHeavy = true; } },
			{ ELVoxelClips::Land, ELVoxelPose::LandLength, [](float Alpha, float, FELVoxelPoseInput& In) { In.LandAlpha = Alpha; } },
		};

		// Skill motions: the animator stretches them over the skill's own timing.
		auto Motion = [](FName Name)
		{
			return [Name](float Alpha, float Time, FELVoxelPoseInput& In) { In.Motion = Name; In.MotionAlpha = Alpha; In.Time = Time; };
		};

		auto Swing = [](float Arc, bool bHeavy)
		{
			return [Arc, bHeavy](float Alpha, float Time, FELVoxelPoseInput& In) { In.SwingAlpha = Alpha; In.SwingArc = Arc; In.bSwingHeavy = bHeavy; In.Time = Time; };
		};
		auto Stance = [](bool FELVoxelPoseInput::* Flag)
		{
			return [Flag](float, float Time, FELVoxelPoseInput& In) { In.*Flag = true; In.Time = Time; };
		};

		switch (Style)
		{
		case EELVoxelPoseStyle::Sword:
			Clips.Add({ ELVoxelClips::AttackLight1, 0.5f, Swing(120.0f, false) });
			Clips.Add({ ELVoxelClips::AttackLight2, 0.5f, Swing(-120.0f, false) });
			Clips.Add({ ELVoxelClips::AttackLight3, 0.82f, Swing(170.0f, false) });
			Clips.Add({ ELVoxelClips::AttackHeavy, 1.15f, Swing(0.0f, true) });
			Clips.Add({ ELVoxelClips::Guard, BreathPeriod, Stance(&FELVoxelPoseInput::bBlocking) });
			Clips.Add({ ELVoxelClips::SkillAnvil, 0.75f, Motion(ELVoxelClips::SkillAnvil) });
			Clips.Add({ ELVoxelClips::SkillBridge, 0.4f, Motion(ELVoxelClips::SkillBridge) });
			Clips.Add({ ELVoxelClips::SkillSunder, 0.85f, Motion(ELVoxelClips::SkillSunder) });
			Clips.Add({ ELVoxelClips::Awaken, 0.7f, Motion(ELVoxelClips::Awaken) });
			break;
		case EELVoxelPoseStyle::Spear:
			// Thrusts: the sign of the arc only aims them a little left or right (see ELVoxelPose).
			Clips.Add({ ELVoxelClips::AttackLight1, 0.45f, Swing(20.0f, false) });
			Clips.Add({ ELVoxelClips::AttackLight2, 0.45f, Swing(-20.0f, false) });
			Clips.Add({ ELVoxelClips::AttackHeavy, 1.05f, Swing(0.0f, true) });
			Clips.Add({ ELVoxelClips::Guard, BreathPeriod, Stance(&FELVoxelPoseInput::bBlocking) });
			Clips.Add({ ELVoxelClips::SkillLunge, 0.6f, Motion(ELVoxelClips::SkillLunge) });
			Clips.Add({ ELVoxelClips::SkillPlant, 0.5f, Motion(ELVoxelClips::SkillPlant) });
			Clips.Add({ ELVoxelClips::SkillThrow, 0.55f, Motion(ELVoxelClips::SkillThrow) });
			Clips.Add({ ELVoxelClips::Awaken, 0.7f, Motion(ELVoxelClips::Awaken) });
			break;
		case EELVoxelPoseStyle::Hybrid:
			// Spek: quick one-handed sweeps and an overhead cut; Vex: the aimed stance and a shot's recoil.
			Clips.Add({ ELVoxelClips::AttackLight1, 0.42f, Swing(110.0f, false) });
			Clips.Add({ ELVoxelClips::AttackLight2, 0.42f, Swing(-110.0f, false) });
			Clips.Add({ ELVoxelClips::AttackLight3, 0.6f, Swing(160.0f, false) });
			Clips.Add({ ELVoxelClips::AttackHeavy, 0.95f, Swing(0.0f, true) });
			Clips.Add({ ELVoxelClips::Guard, BreathPeriod, Stance(&FELVoxelPoseInput::bBlocking) });
			Clips.Add({ ELVoxelClips::Aim, BreathPeriod, Stance(&FELVoxelPoseInput::bAltMode) });
			Clips.Add({ ELVoxelClips::Release, 0.25f, [](float Alpha, float Time, FELVoxelPoseInput& In) { In.SwingAlpha = Alpha; In.SwingArc = 0.0f; In.bAltMode = true; In.Time = Time; } });
			Clips.Add({ ELVoxelClips::SkillServo, 0.4f, Motion(ELVoxelClips::SkillServo) });
			Clips.Add({ ELVoxelClips::SkillScan, 0.7f, Motion(ELVoxelClips::SkillScan) });
			Clips.Add({ ELVoxelClips::Awaken, 0.7f, Motion(ELVoxelClips::Awaken) });
			break;
		case EELVoxelPoseStyle::Akimbo:
			// The right pistol, the left one (negative arc), both together (heavy); the aimed stance.
			Clips.Add({ ELVoxelClips::AttackLight1, 0.22f, Swing(20.0f, false) });
			Clips.Add({ ELVoxelClips::AttackLight2, 0.22f, Swing(-20.0f, false) });
			Clips.Add({ ELVoxelClips::AttackHeavy, 0.3f, Swing(0.0f, true) });
			Clips.Add({ ELVoxelClips::Aim, BreathPeriod, Stance(&FELVoxelPoseInput::bAiming) });
			Clips.Add({ ELVoxelClips::SkillJet, 0.4f, Motion(ELVoxelClips::SkillJet) });
			Clips.Add({ ELVoxelClips::SkillFan, 0.6f, Motion(ELVoxelClips::SkillFan) });
			Clips.Add({ ELVoxelClips::SkillBurst, 0.7f, Motion(ELVoxelClips::SkillBurst) });
			Clips.Add({ ELVoxelClips::Awaken, 0.7f, Motion(ELVoxelClips::Awaken) });
			break;
		case EELVoxelPoseStyle::Commander:
			// Halberd thrusts, the wide sweep, the rapier's lunge (heavy), the shield; pointing, the banner, an order.
			Clips.Add({ ELVoxelClips::AttackLight1, 0.45f, Swing(20.0f, false) });
			Clips.Add({ ELVoxelClips::AttackLight2, 0.45f, Swing(-20.0f, false) });
			Clips.Add({ ELVoxelClips::AttackLight3, 0.7f, Swing(170.0f, false) });
			Clips.Add({ ELVoxelClips::AttackHeavy, 0.7f, Swing(0.0f, true) });
			Clips.Add({ ELVoxelClips::Guard, BreathPeriod, Stance(&FELVoxelPoseInput::bBlocking) });
			Clips.Add({ ELVoxelClips::SkillPoint, 0.6f, Motion(ELVoxelClips::SkillPoint) });
			Clips.Add({ ELVoxelClips::SkillBanner, 0.7f, Motion(ELVoxelClips::SkillBanner) });
			Clips.Add({ ELVoxelClips::SkillOrder, 0.6f, Motion(ELVoxelClips::SkillOrder) });
			Clips.Add({ ELVoxelClips::Awaken, 0.8f, Motion(ELVoxelClips::Awaken) });
			break;
		case EELVoxelPoseStyle::Staff:
			// Thrusts of the pole, the slam (heavy), the guard; the carpet, the seal, the cancel.
			Clips.Add({ ELVoxelClips::AttackLight1, 0.45f, Swing(20.0f, false) });
			Clips.Add({ ELVoxelClips::AttackLight2, 0.45f, Swing(-20.0f, false) });
			Clips.Add({ ELVoxelClips::AttackHeavy, 1.0f, Swing(0.0f, true) });
			Clips.Add({ ELVoxelClips::Guard, BreathPeriod, Stance(&FELVoxelPoseInput::bBlocking) });
			Clips.Add({ ELVoxelClips::SkillUnroll, 0.7f, Motion(ELVoxelClips::SkillUnroll) });
			Clips.Add({ ELVoxelClips::SkillSeal, 0.7f, Motion(ELVoxelClips::SkillSeal) });
			Clips.Add({ ELVoxelClips::SkillCancel, 0.6f, Motion(ELVoxelClips::SkillCancel) });
			Clips.Add({ ELVoxelClips::Awaken, 0.8f, Motion(ELVoxelClips::Awaken) });
			break;
		case EELVoxelPoseStyle::MechArm:
			// Two punches, the palm from above, the grip (heavy), the guard; the dash, the raised arm, Rift Palm.
			Clips.Add({ ELVoxelClips::AttackLight1, 0.6f, Swing(20.0f, false) });
			Clips.Add({ ELVoxelClips::AttackLight2, 0.6f, Swing(-20.0f, false) });
			Clips.Add({ ELVoxelClips::AttackLight3, 0.9f, Swing(170.0f, false) });
			Clips.Add({ ELVoxelClips::AttackHeavy, 0.7f, Swing(0.0f, true) });
			Clips.Add({ ELVoxelClips::Guard, BreathPeriod, Stance(&FELVoxelPoseInput::bBlocking) });
			Clips.Add({ ELVoxelClips::SkillCharge, 0.6f, Motion(ELVoxelClips::SkillCharge) });
			Clips.Add({ ELVoxelClips::SkillRaise, 0.5f, Motion(ELVoxelClips::SkillRaise) });
			Clips.Add({ ELVoxelClips::SkillPalm, 0.9f, Motion(ELVoxelClips::SkillPalm) });
			Clips.Add({ ELVoxelClips::Awaken, 0.8f, Motion(ELVoxelClips::Awaken) });
			break;
		case EELVoxelPoseStyle::Censer:
			// Wide swings of the censer, the overhead one (heavy), the veil guard; the bell, the veil, the filter.
			Clips.Add({ ELVoxelClips::AttackLight1, 0.5f, Swing(90.0f, false) });
			Clips.Add({ ELVoxelClips::AttackLight2, 0.5f, Swing(-90.0f, false) });
			Clips.Add({ ELVoxelClips::AttackLight3, 0.7f, Swing(160.0f, false) });
			Clips.Add({ ELVoxelClips::AttackHeavy, 0.95f, Swing(0.0f, true) });
			Clips.Add({ ELVoxelClips::Guard, BreathPeriod, Stance(&FELVoxelPoseInput::bBlocking) });
			Clips.Add({ ELVoxelClips::SkillToll, 0.7f, Motion(ELVoxelClips::SkillToll) });
			Clips.Add({ ELVoxelClips::SkillVeil, 0.6f, Motion(ELVoxelClips::SkillVeil) });
			Clips.Add({ ELVoxelClips::SkillFilter, 0.6f, Motion(ELVoxelClips::SkillFilter) });
			Clips.Add({ ELVoxelClips::Awaken, 0.8f, Motion(ELVoxelClips::Awaken) });
			break;
		case EELVoxelPoseStyle::Thrower:
			// An overhand throw, a sidearm flick, the spinning third throw, the big lob; aiming a throw.
			Clips.Add({ ELVoxelClips::AttackLight1, 0.45f, Swing(60.0f, false) });
			Clips.Add({ ELVoxelClips::AttackLight2, 0.4f, Swing(-60.0f, false) });
			Clips.Add({ ELVoxelClips::AttackLight3, 0.6f, Swing(170.0f, false) });
			Clips.Add({ ELVoxelClips::AttackHeavy, 0.7f, Swing(0.0f, true) });
			Clips.Add({ ELVoxelClips::Aim, BreathPeriod, Stance(&FELVoxelPoseInput::bAiming) });
			Clips.Add({ ELVoxelClips::SkillSpring, 0.7f, Motion(ELVoxelClips::SkillSpring) });
			Clips.Add({ ELVoxelClips::SkillGift, 0.6f, Motion(ELVoxelClips::SkillGift) });
			Clips.Add({ ELVoxelClips::SkillTarget, 0.6f, Motion(ELVoxelClips::SkillTarget) });
			Clips.Add({ ELVoxelClips::Awaken, 0.8f, Motion(ELVoxelClips::Awaken) });
			break;
		case EELVoxelPoseStyle::Rifle:
			// A shot's recoil, a precision shot's, the rifle butt; aiming standing and on one knee (Draw).
			Clips.Add({ ELVoxelClips::Release, 0.35f, Swing(0.0f, false) });
			Clips.Add({ ELVoxelClips::AttackHeavy, 0.5f, Swing(0.0f, true) });
			Clips.Add({ ELVoxelClips::Kick, 0.45f, Swing(60.0f, false) });
			Clips.Add({ ELVoxelClips::Aim, BreathPeriod, Stance(&FELVoxelPoseInput::bAiming) });
			Clips.Add({ ELVoxelClips::Draw, BreathPeriod, [](float, float Time, FELVoxelPoseInput& In) { In.bAiming = true; In.bAltMode = true; In.Time = Time; } });
			Clips.Add({ ELVoxelClips::SkillSlide, 0.6f, Motion(ELVoxelClips::SkillSlide) });
			Clips.Add({ ELVoxelClips::SkillDeploy, 0.7f, Motion(ELVoxelClips::SkillDeploy) });
			Clips.Add({ ELVoxelClips::SkillDrone, 0.7f, Motion(ELVoxelClips::SkillDrone) });
			Clips.Add({ ELVoxelClips::Awaken, 0.8f, Motion(ELVoxelClips::Awaken) });
			break;
		case EELVoxelPoseStyle::Bow:
			Clips.Add({ ELVoxelClips::Aim, BreathPeriod, Stance(&FELVoxelPoseInput::bAiming) });
			Clips.Add({ ELVoxelClips::Draw, BreathPeriod, Stance(&FELVoxelPoseInput::bDrawing) });
			Clips.Add({ ELVoxelClips::Release, 0.3f, Swing(0.0f, false) });
			Clips.Add({ ELVoxelClips::Kick, 0.47f, Swing(60.0f, false) });
			Clips.Add({ ELVoxelClips::SkillEbb, 0.5f, Motion(ELVoxelClips::SkillEbb) });
			Clips.Add({ ELVoxelClips::SkillDexo, 0.6f, Motion(ELVoxelClips::SkillDexo) });
			Clips.Add({ ELVoxelClips::SkillSnare, 0.6f, Motion(ELVoxelClips::SkillSnare) });
			Clips.Add({ ELVoxelClips::Awaken, 0.7f, Motion(ELVoxelClips::Awaken) });
			break;
		default:
			Clips.Add({ ELVoxelClips::Punch, 0.6f, Swing(90.0f, false) });
			Clips.Add({ ELVoxelClips::Slam, 1.4f, Swing(0.0f, true) });
			// Enemy telegraph poses: rise over WindupRaiseTime, the animator then holds the last frame.
			Clips.Add({ ELVoxelClips::WindupSlam, 0.45f, [](float Alpha, float Time, FELVoxelPoseInput& In) { In.WindupAlpha = Alpha; In.bSwingHeavy = true; In.Time = Time; } });
			Clips.Add({ ELVoxelClips::WindupPunch, 0.45f, [](float Alpha, float Time, FELVoxelPoseInput& In) { In.WindupAlpha = Alpha; In.bSwingHeavy = false; In.Time = Time; } });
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
	static UAnimSequence* BakeClip(USkeletalMesh* Mesh, const TArray<FQuat>& RefComponentRotations, EELVoxelPoseStyle Style,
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
			FELVoxelPoseInput Input;
			Input.Style = Style;
			Clip.Setup(Alpha, Alpha * Clip.Length, Input);

			FELVoxelPoseResult Pose;
			ELVoxelPose::Build(Input, Pose);
			TArray<FTransform> Local;
			ELVoxelPose::ToLocalTransforms(Skeleton, RefComponentRotations, Pose, Local);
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
	static void BakeModel(UPrimaryDataAsset* Data, USkeletalMesh* Mesh, EELVoxelPoseStyle Style, const TCHAR* Prefix, TMap<FName, TObjectPtr<UAnimSequence>>& OutAnimations)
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
		ELVoxelPose::ComputeRefComponentRotations(Mesh->GetRefSkeleton(), RefComponentRotations);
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
		if (UELHeroData* Data = LoadObject<UELHeroData>(nullptr, DataPath))
		{
			BakeModel(Data, Data->BodyModel, Data->PoseStyle, Prefix, Data->Animations);
		}
	}

	/** Bakes the clips of an enemy (always unarmed: punches, slams and their windups). */
	static void BakeEnemy(const TCHAR* DataPath, const TCHAR* Prefix)
	{
		if (UELEnemyData* Data = LoadObject<UELEnemyData>(nullptr, DataPath))
		{
			BakeModel(Data, Data->BodyModel, EELVoxelPoseStyle::Unarmed, Prefix, Data->Animations);
		}
	}

	/** Bakes the clips of every voxel hero and enemy. */
	static void BakeAll()
	{
		BakeHero(TEXT("/Game/Afterform/Data/Heroes/DA_ELHeroHans.DA_ELHeroHans"), TEXT("Hans"));
		BakeHero(TEXT("/Game/Afterform/Data/Heroes/DA_ELHeroGwil.DA_ELHeroGwil"), TEXT("Gwil"));
		BakeHero(TEXT("/Game/Afterform/Data/Heroes/DA_ELHeroGark.DA_ELHeroGark"), TEXT("Gark"));
		BakeHero(TEXT("/Game/Afterform/Data/Heroes/DA_ELHeroLancer.DA_ELHeroLancer"), TEXT("Lancer"));
		BakeHero(TEXT("/Game/Afterform/Data/Heroes/DA_ELHeroNemo.DA_ELHeroNemo"), TEXT("Nemo"));
		BakeHero(TEXT("/Game/Afterform/Data/Heroes/DA_ELHeroRice.DA_ELHeroRice"), TEXT("Rice"));
		BakeHero(TEXT("/Game/Afterform/Data/Heroes/DA_ELHeroSpite.DA_ELHeroSpite"), TEXT("Spite"));
		BakeHero(TEXT("/Game/Afterform/Data/Heroes/DA_ELHeroUmas.DA_ELHeroUmas"), TEXT("Umas"));
		BakeHero(TEXT("/Game/Afterform/Data/Heroes/DA_ELHeroCallisto.DA_ELHeroCallisto"), TEXT("Callisto"));
		BakeHero(TEXT("/Game/Afterform/Data/Heroes/DA_ELHeroZart.DA_ELHeroZart"), TEXT("Zart"));
		BakeHero(TEXT("/Game/Afterform/Data/Heroes/DA_ELHeroOkin.DA_ELHeroOkin"), TEXT("Okin"));
		BakeHero(TEXT("/Game/Afterform/Data/Heroes/DA_ELHeroFrida.DA_ELHeroFrida"), TEXT("Frida"));
		BakeEnemy(TEXT("/Game/Afterform/Data/Enemies/DA_ELEnemyChainWorker.DA_ELEnemyChainWorker"), TEXT("ChainWorker"));
		// The echo dummy is a Chain Worker's echo: it shares the worker's model and clips.
		const UELEnemyData* Worker = LoadObject<UELEnemyData>(nullptr, TEXT("/Game/Afterform/Data/Enemies/DA_ELEnemyChainWorker.DA_ELEnemyChainWorker"));
		if (UELEnemyData* Dummy = LoadObject<UELEnemyData>(nullptr, TEXT("/Game/Afterform/Data/Enemies/DA_ELEnemyEchoDummy.DA_ELEnemyEchoDummy")))
		{
			Dummy->Animations = Worker ? Worker->Animations : TMap<FName, TObjectPtr<UAnimSequence>>();
			Dummy->MarkPackageDirty();
			SavePackage(Dummy->GetPackage(), Dummy);
		}
		BakeEnemy(TEXT("/Game/Afterform/Data/Enemies/DA_ELEnemyForgeOverseer.DA_ELEnemyForgeOverseer"), TEXT("ForgeOverseer"));
		BakeEnemy(TEXT("/Game/Afterform/Data/Enemies/DA_ELEnemyFurnaceShooter.DA_ELEnemyFurnaceShooter"), TEXT("FurnaceShooter"));
		BakeEnemy(TEXT("/Game/Afterform/Data/Enemies/DA_ELEnemySparkRunner.DA_ELEnemySparkRunner"), TEXT("SparkRunner"));
		BakeEnemy(TEXT("/Game/Afterform/Data/Enemies/DA_ELEnemyChainHerald.DA_ELEnemyChainHerald"), TEXT("ChainHerald"));
		BakeEnemy(TEXT("/Game/Afterform/Data/Enemies/DA_ELEnemyChainWarden.DA_ELEnemyChainWarden"), TEXT("ChainWarden"));
		BakeEnemy(TEXT("/Game/Afterform/Data/Enemies/DA_ELEnemyTalosVarlo.DA_ELEnemyTalosVarlo"), TEXT("TalosVarlo"));
		BakeEnemy(TEXT("/Game/Afterform/Data/Enemies/DA_ELEnemyTarvel.DA_ELEnemyTarvel"), TEXT("Tarvel"));
		BakeEnemy(TEXT("/Game/Afterform/Data/Enemies/DA_ELEnemyAnchorAcolyte.DA_ELEnemyAnchorAcolyte"), TEXT("AnchorAcolyte"));
		BakeEnemy(TEXT("/Game/Afterform/Data/Enemies/DA_ELEnemyHookExecutioner.DA_ELEnemyHookExecutioner"), TEXT("HookExecutioner"));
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
			BakeEnemy(*FString::Printf(TEXT("/Game/Afterform/Data/Enemies/DA_ELEnemy%s.DA_ELEnemy%s"), Name, Name), Name);
		}
	}

	static FAutoConsoleCommand BakeCommand(
		TEXT("Afterform.BakeAnimations"),
		TEXT("Bakes the code-authored voxel poses into animation assets and assigns them to the hero data."),
		FConsoleCommandDelegate::CreateStatic(&BakeAll));
}

#endif // WITH_EDITOR
