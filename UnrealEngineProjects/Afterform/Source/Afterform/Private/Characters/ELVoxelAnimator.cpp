#include "Characters/ELVoxelAnimator.h"

#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Characters/ELCharacterBase.h"
#include "Characters/ELVoxelPose.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/ELGameplayTags.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace ELVoxelClips
{
	const FName Idle(TEXT("Idle"));
	const FName Walk(TEXT("Walk"));
	const FName Jog(TEXT("Jog"));
	const FName Run(TEXT("Run"));
	const FName Fall(TEXT("Fall"));
	const FName AirJump(TEXT("AirJump"));
	const FName Dodge(TEXT("Dodge"));
	const FName Mantle(TEXT("Mantle"));
	const FName Stunned(TEXT("Stunned"));
	const FName Death(TEXT("Death"));
	const FName Soul(TEXT("Soul"));
	const FName AttackLight1(TEXT("AttackLight1"));
	const FName AttackLight2(TEXT("AttackLight2"));
	const FName AttackLight3(TEXT("AttackLight3"));
	const FName AttackHeavy(TEXT("AttackHeavy"));
	const FName Guard(TEXT("Guard"));
	const FName Aim(TEXT("Aim"));
	const FName Draw(TEXT("Draw"));
	const FName Release(TEXT("Release"));
	const FName Kick(TEXT("Kick"));
	const FName Punch(TEXT("Punch"));
	const FName Slam(TEXT("Slam"));
	const FName Ping(TEXT("Ping"));
	const FName WindupSlam(TEXT("WindupSlam"));
	const FName WindupPunch(TEXT("WindupPunch"));
	const FName SkillAnvil(TEXT("SkillAnvil"));
	const FName SkillBridge(TEXT("SkillBridge"));
	const FName SkillSunder(TEXT("SkillSunder"));
	const FName SkillEbb(TEXT("SkillEbb"));
	const FName SkillDexo(TEXT("SkillDexo"));
	const FName SkillSnare(TEXT("SkillSnare"));
	const FName SkillLunge(TEXT("SkillLunge"));
	const FName SkillPlant(TEXT("SkillPlant"));
	const FName SkillThrow(TEXT("SkillThrow"));
	const FName SkillServo(TEXT("SkillServo"));
	const FName SkillScan(TEXT("SkillScan"));
	const FName SkillJet(TEXT("SkillJet"));
	const FName SkillFan(TEXT("SkillFan"));
	const FName SkillBurst(TEXT("SkillBurst"));
	const FName SkillSpring(TEXT("SkillSpring"));
	const FName SkillGift(TEXT("SkillGift"));
	const FName SkillTarget(TEXT("SkillTarget"));
	const FName SkillSlide(TEXT("SkillSlide"));
	const FName SkillDeploy(TEXT("SkillDeploy"));
	const FName SkillDrone(TEXT("SkillDrone"));
	const FName SkillPoint(TEXT("SkillPoint"));
	const FName SkillBanner(TEXT("SkillBanner"));
	const FName SkillOrder(TEXT("SkillOrder"));
	const FName SkillUnroll(TEXT("SkillUnroll"));
	const FName SkillSeal(TEXT("SkillSeal"));
	const FName SkillCancel(TEXT("SkillCancel"));
	const FName SkillCharge(TEXT("SkillCharge"));
	const FName SkillRaise(TEXT("SkillRaise"));
	const FName SkillPalm(TEXT("SkillPalm"));
	const FName SkillToll(TEXT("SkillToll"));
	const FName SkillVeil(TEXT("SkillVeil"));
	const FName SkillFilter(TEXT("SkillFilter"));
	const FName Awaken(TEXT("Awaken"));
	const FName HitReact(TEXT("HitReact"));
	const FName HitStagger(TEXT("HitStagger"));
	const FName Land(TEXT("Land"));
}

namespace ELVoxelAnimatorHelpers
{
	/** Blends B into A with weight W (per bone, optionally only where Mask is true). */
	static void BlendInto(TArray<FTransform>& A, const TArray<FTransform>& B, float W, const TArray<bool>* Mask = nullptr)
	{
		if (W <= KINDA_SMALL_NUMBER)
		{
			return;
		}
		for (int32 Index = 0; Index < A.Num() && Index < B.Num(); ++Index)
		{
			if (Mask && !(*Mask)[Index])
			{
				continue;
			}
			A[Index].SetRotation(FQuat::Slerp(A[Index].GetRotation(), B[Index].GetRotation(), W).GetNormalized());
			A[Index].SetTranslation(FMath::Lerp(A[Index].GetTranslation(), B[Index].GetTranslation(), W));
		}
	}

	/** Sword orientation while a swing runs: the blade (mesh +Z) continues the hand bone (its X axis points out of the arm). */
	static const FQuat SwordAlongArm(FVector(0.0f, 1.0f, 0.0f), FMath::DegreesToRadians(90.0f));

	/** Turns a weapon mesh so its length lies on +Z (every weapon rule treats weapons as +Z-long). */
	static FQuat AxisFix(EELWeaponAxis Axis)
	{
		const FVector Long = Axis == EELWeaponAxis::PlusX ? FVector(1.0f, 0.0f, 0.0f) : Axis == EELWeaponAxis::MinusY ? FVector(0.0f, -1.0f, 0.0f) : FVector(0.0f, 0.0f, 1.0f);
		return FQuat::FindBetweenNormals(Long, FVector(0.0f, 0.0f, 1.0f));
	}
}

UELVoxelAnimator::UELVoxelAnimator()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UELVoxelAnimator::Setup(UPoseableMeshComponent* InBody, USkeletalMesh* Model, EELVoxelPoseStyle InStyle, const TArray<FELWeaponModel>& Weapons,
	const TMap<FName, TObjectPtr<UAnimSequence>>& InClips, float InJogSpeed)
{
	for (UStaticMeshComponent* Weapon : WeaponComponents)
	{
		if (Weapon)
		{
			Weapon->DestroyComponent();
		}
	}
	WeaponComponents.Reset();
	WeaponModels.Reset();
	Clips.Reset();
	bHasModel = false;

	Body = InBody;
	Style = InStyle;
	JogSpeed = FMath::Max(InJogSpeed, 1.0f);
	if (!Body || !Model)
	{
		return;
	}

	Body->SetSkinnedAssetAndUpdate(Model);
	const FReferenceSkeleton& Skeleton = Model->GetRefSkeleton();
	ReferencePose = Skeleton.GetRefBonePose();
	ELVoxelPose::ComputeRefComponentRotations(Skeleton, RefComponentRotations);
	CurrentPose = ReferencePose;
	bHasModel = ReferencePose.Num() > 0;

	// Clips must belong to this skeleton.
	USkeleton* SkeletonAsset = Model->GetSkeleton();
	for (const TPair<FName, TObjectPtr<UAnimSequence>>& Clip : InClips)
	{
		if (Clip.Value && Clip.Value->GetSkeleton() == SkeletonAsset)
		{
			Clips.Add(Clip.Key, Clip.Value);
		}
	}
	MeshToSkeleton.SetNum(ReferencePose.Num());
	UpperBodyMask.SetNum(ReferencePose.Num());
	for (int32 Index = 0; Index < ReferencePose.Num(); ++Index)
	{
		MeshToSkeleton[Index] = SkeletonAsset ? SkeletonAsset->GetSkeletonBoneIndexFromMeshBoneIndex(Model, Index) : INDEX_NONE;

		// Upper body = spine_01 and everything under it.
		bool bUpper = false;
		for (int32 Bone = Index; Bone != INDEX_NONE; Bone = Skeleton.GetParentIndex(Bone))
		{
			if (Skeleton.GetBoneName(Bone) == ELVoxelPose::Bones::Spine01)
			{
				bUpper = true;
				break;
			}
		}
		UpperBodyMask[Index] = bUpper;
	}

	for (const FELWeaponModel& WeaponModel : Weapons)
	{
		const int32 BoneIndex = Body->GetBoneIndex(WeaponModel.Bone);
		if (!WeaponModel.Mesh || BoneIndex == INDEX_NONE)
		{
			continue;
		}

		UStaticMeshComponent* Weapon = NewObject<UStaticMeshComponent>(GetOwner());
		Weapon->SetStaticMesh(WeaponModel.Mesh);
		Weapon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Weapon->SetCanEverAffectNavigation(false);
		Weapon->SetupAttachment(Body, WeaponModel.Bone);
		Weapon->RegisterComponent();

		// The offset is authored in the model's axes; the bone's own axes point along the limb.
		const FQuat BoneRest = RefComponentRotations[BoneIndex];
		Weapon->SetRelativeLocation(BoneRest.Inverse().RotateVector(WeaponModel.Offset));

		// Rigid weapons keep the hand-relative rotation they have in the rest pose.
		FQuat RestBone = BoneRest;
		if (ELVoxelPose::HasHandWeapon(Style) && WeaponModel.Bone == ELVoxelPose::Bones::HandR)
		{
			RestBone = ELVoxelPose::CarryHand(Style) * BoneRest;
		}
		Weapon->SetRelativeRotation((WeaponModel.bAlongArm
			? ELVoxelAnimatorHelpers::SwordAlongArm * WeaponModel.RestRotation.Quaternion()
			: RestBone.Inverse() * WeaponModel.RestRotation.Quaternion()) * ELVoxelAnimatorHelpers::AxisFix(WeaponModel.LongAxis));

		WeaponComponents.Add(Weapon);
		WeaponModels.Add(WeaponModel);
	}
}

void UELVoxelAnimator::PlaySwing(float Duration, float ArcDegrees, bool bHeavy)
{
	SwingDuration = FMath::Max(Duration, 0.05f);
	SwingElapsed = 0.0f;

	// After an enemy windup the arms are already up: the slam starts right at its downswing (the hit lands now).
	if (bHeavy && LastAction == ELVoxelClips::WindupSlam && ActionWeight > 0.3f)
	{
		SwingElapsed = SwingDuration * 0.52f;
	}
	SwingArc = ArcDegrees;
	bSwingHeavy = bHeavy;
}

void UELVoxelAnimator::PlayPing()
{
	PingElapsed = 0.0f;
}

void UELVoxelAnimator::PlayMotion(FName Clip, float Duration, bool bHoldLastFrame)
{
	if (Clip.IsNone())
	{
		return;
	}
	// A skill motion takes over the body: a running swing and a flinch give way to it.
	Motion = Clip;
	MotionElapsed = 0.0f;
	MotionDuration = FMath::Max(Duration, 0.05f);
	bMotionHold = bHoldLastFrame;
	SwingDuration = 0.0f;
	HitElapsed = -1.0f;
}

void UELVoxelAnimator::PlayHitReaction(bool bHeavy)
{
	// The windup of an enemy's attack must stay readable, and a skill motion is not interrupted.
	if (DeathTime >= 0.0f || WindupTime >= 0.0f || MotionDuration > 0.0f)
	{
		return;
	}
	// In the middle of its own swing a character only flinches (it does not step back out of its blow).
	HitElapsed = 0.0f;
	bHitHeavy = bHeavy && SwingDuration <= 0.0f;
}

void UELVoxelAnimator::SetWeaponsVisible(bool bVisible)
{
	bWeaponsShown = bVisible;
	for (UStaticMeshComponent* Weapon : WeaponComponents)
	{
		if (Weapon)
		{
			Weapon->SetVisibility(bVisible);
		}
	}
}

const UAnimSequence* UELVoxelAnimator::FindClip(FName Name) const
{
	const TObjectPtr<UAnimSequence>* Found = Clips.Find(Name);
	return Found ? Found->Get() : nullptr;
}

void UELVoxelAnimator::GatherInput(float DeltaTime, FELVoxelPoseInput& In)
{
	const AELCharacterBase* Character = Cast<AELCharacterBase>(GetOwner());
	In.Style = Style;
	IdleTime += DeltaTime;
	In.Time = IdleTime;
	if (!Character)
	{
		return;
	}

	// One-shot timers.
	if (SwingDuration > 0.0f)
	{
		SwingElapsed += DeltaTime;
		if (SwingElapsed >= SwingDuration)
		{
			SwingDuration = 0.0f;
		}
	}
	if (PingElapsed >= 0.0f)
	{
		PingElapsed += DeltaTime;
		if (PingElapsed >= PingDuration)
		{
			PingElapsed = -1.0f;
		}
	}
	if (MotionDuration > 0.0f)
	{
		MotionElapsed += DeltaTime;
		if (MotionElapsed >= MotionDuration)
		{
			MotionDuration = 0.0f;
		}
	}
	if (HitElapsed >= 0.0f)
	{
		HitElapsed += DeltaTime;
		if (HitElapsed >= (bHitHeavy ? ELVoxelPose::HitStaggerLength : ELVoxelPose::HitReactLength))
		{
			HitElapsed = -1.0f;
		}
	}
	if (LandElapsed >= 0.0f)
	{
		LandElapsed += DeltaTime;
		if (LandElapsed >= ELVoxelPose::LandLength)
		{
			LandElapsed = -1.0f;
		}
	}
	auto Track = [DeltaTime](bool bActive, float& Timer)
	{
		Timer = bActive ? (Timer < 0.0f ? 0.0f : Timer + DeltaTime) : -1.0f;
	};
	Track(Character->HasGameplayTag(ELGameplayTags::StateDead), DeathTime);
	Track(Character->HasGameplayTag(ELGameplayTags::StateMantling), MantleTime);
	Track(Character->HasGameplayTag(ELGameplayTags::StateDodging), DodgeTime);
	Track(Character->HasGameplayTag(ELGameplayTags::StateTelegraphing), WindupTime);

	// Movement in the model's axes.
	const UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
	const FVector Velocity = Character->GetVelocity();
	const float Speed = Velocity.Size2D();
	const float ForwardSpeed = FVector::DotProduct(Velocity, Character->GetActorForwardVector());
	const float RightSpeed = FVector::DotProduct(Velocity, Character->GetActorRightVector());
	WalkPhase = FMath::Fmod(WalkPhase + Speed * DeltaTime / StrideLength * 2.0f * UE_PI, 2.0f * UE_PI);

	In.WalkPhase = WalkPhase;
	In.Stride = Speed / JogSpeed;
	In.MoveDirection = FVector(-RightSpeed, ForwardSpeed, 0.0f).GetSafeNormal();
	In.bBackward = ForwardSpeed < -10.0f;
	In.bFalling = Movement && Movement->IsFalling() && MantleTime < 0.0f;

	// The arc of a jump follows the vertical speed; a sudden rise while already in the air is the second jump.
	In.AirAlpha = FMath::Clamp(0.5f - Velocity.Z / (2.0f * ELVoxelPose::AirArcSpeed), 0.0f, 1.0f);
	if (In.bFalling && bWasFalling && Velocity.Z - LastVerticalSpeed > 900.0f)
	{
		AirJumpElapsed = 0.0f;
	}
	else if (AirJumpElapsed >= 0.0f)
	{
		AirJumpElapsed += DeltaTime;
		if (AirJumpElapsed >= ELVoxelPose::AirJumpLength || !In.bFalling)
		{
			AirJumpElapsed = -1.0f;
		}
	}
	LastVerticalSpeed = Velocity.Z;
	In.AirJumpAlpha = AirJumpElapsed >= 0.0f ? AirJumpElapsed / ELVoxelPose::AirJumpLength : -1.0f;

	// A real fall (not a hop) ends with a landing crouch; the harder the fall, the deeper it is.
	if (In.bFalling)
	{
		LastFallSpeed = -Velocity.Z;
	}
	else if (bWasFalling && LastFallSpeed > LandSpeed && DodgeTime < 0.0f && MantleTime < 0.0f && DeathTime < 0.0f)
	{
		LandElapsed = 0.0f;
		LandStrength = FMath::Clamp((LastFallSpeed - LandSpeed) / (LandSpeed * 2.0f) + 0.4f, 0.4f, 1.0f);
	}
	bWasFalling = In.bFalling;
	In.bStunned = Character->HasGameplayTag(ELGameplayTags::StateStunned);
	In.bBlocking = Character->HasGameplayTag(ELGameplayTags::StateBlocking);
	In.bAiming = Character->HasGameplayTag(ELGameplayTags::StateAiming);
	In.bDrawing = Character->HasGameplayTag(ELGameplayTags::StateDrawing);
	// The second mode of a style: Nemo's Vex protocol, Umas settled by his positioning kit (he kneels to aim).
	In.bAltMode = Character->HasGameplayTag(ELGameplayTags::StateVexMode) || Character->HasGameplayTag(ELGameplayTags::StatePositioned);
	In.DeathAlpha = DeathTime >= 0.0f ? FMath::Clamp(DeathTime / DeathDuration, 0.0f, 1.0f) : -1.0f;
	In.SoulAlpha = Character->HasGameplayTag(ELGameplayTags::StateSoul) ? 0.0f : -1.0f;
	In.MantleAlpha = MantleTime >= 0.0f ? FMath::Clamp(MantleTime / MantleDuration, 0.0f, 1.0f) : -1.0f;
	In.DodgeAlpha = DodgeTime >= 0.0f ? FMath::Clamp(DodgeTime / DodgeDuration, 0.0f, 1.0f) : -1.0f;
	In.AimPitch = FMath::Clamp(FRotator::NormalizeAxis(Character->GetBaseAimRotation().Pitch), -45.0f, 45.0f);
	In.SwingAlpha = SwingDuration > 0.0f ? FMath::Clamp(SwingElapsed / SwingDuration, 0.0f, 1.0f) : -1.0f;
	In.SwingArc = SwingArc;
	In.bSwingHeavy = bSwingHeavy;
	In.PingAlpha = PingElapsed >= 0.0f ? FMath::Clamp(PingElapsed / PingDuration, 0.0f, 1.0f) : -1.0f;
	In.WindupAlpha = WindupTime >= 0.0f ? FMath::Clamp(WindupTime / WindupRaiseTime, 0.0f, 1.0f) : -1.0f;
	if (In.WindupAlpha >= 0.0f && In.SwingAlpha < 0.0f)
	{
		In.bSwingHeavy = bHeavyAttacks;
	}

	// Skill motion and reactions (the live poses use them directly; the clips are sampled by time in PoseFromClips).
	In.Motion = Motion;
	In.MotionAlpha = MotionDuration > 0.0f ? FMath::Clamp(MotionElapsed / MotionDuration, 0.0f, 1.0f) : -1.0f;
	In.HitAlpha = HitElapsed >= 0.0f ? HitElapsed / (bHitHeavy ? ELVoxelPose::HitStaggerLength : ELVoxelPose::HitReactLength) : -1.0f;
	In.bHitHeavy = bHitHeavy;
	In.LandAlpha = LandElapsed >= 0.0f ? LandElapsed / ELVoxelPose::LandLength : -1.0f;
}

void UELVoxelAnimator::AddClipDelta(const UAnimSequence* Clip, float Time, float Weight, const TArray<bool>* Mask, TArray<FTransform>& InOut) const
{
	if (!Clip || Weight <= KINDA_SMALL_NUMBER)
	{
		return;
	}
	TArray<FTransform> Start;
	TArray<FTransform> Now;
	SampleClip(Clip, 0.0f, Start);
	SampleClip(Clip, Time, Now);
	for (int32 Index = 0; Index < InOut.Num() && Index < Now.Num(); ++Index)
	{
		if (Mask && !(*Mask)[Index])
		{
			continue;
		}
		// The bone's own turn between the clip's first frame and now, applied in the bone's space.
		const FQuat Delta = FQuat::Slerp(FQuat::Identity, (Start[Index].GetRotation().Inverse() * Now[Index].GetRotation()).GetNormalized(), Weight);
		InOut[Index].SetRotation((InOut[Index].GetRotation() * Delta).GetNormalized());
		InOut[Index].AddToTranslation((Now[Index].GetTranslation() - Start[Index].GetTranslation()) * Weight);
	}
}

void UELVoxelAnimator::SampleClip(const UAnimSequence* Clip, float Time, TArray<FTransform>& OutLocal) const
{
	OutLocal = ReferencePose;
	if (!Clip)
	{
		return;
	}

	const FAnimExtractContext Context(static_cast<double>(FMath::Clamp(Time, 0.0f, Clip->GetPlayLength())), false);
	for (int32 Index = 0; Index < OutLocal.Num(); ++Index)
	{
		if (MeshToSkeleton[Index] != INDEX_NONE)
		{
			Clip->GetBoneTransform(OutLocal[Index], FSkeletonPoseBoneIndex(MeshToSkeleton[Index]), Context, false);
		}
	}
}

void UELVoxelAnimator::PoseFromClips(const FELVoxelPoseInput& In, TArray<FTransform>& OutLocal)
{
	using namespace ELVoxelAnimatorHelpers;
	const float Cycle = In.WalkPhase / (2.0f * UE_PI);

	// ---------- Locomotion: idle / walk / jog / run blended by speed (all cycles are phase-aligned) ----------
	struct FLocoKey
	{
		FName Clip;
		float Stride;
	};
	static const FLocoKey Keys[] = { { ELVoxelClips::Idle, 0.0f }, { ELVoxelClips::Walk, 0.45f }, { ELVoxelClips::Jog, 1.0f }, { ELVoxelClips::Run, 1.45f } };
	const float Stride = FMath::Clamp(In.Stride, 0.0f, 1.45f);
	int32 Upper = 1;
	while (Upper < UE_ARRAY_COUNT(Keys) - 1 && Stride > Keys[Upper].Stride)
	{
		++Upper;
	}
	const FLocoKey& A = Keys[Upper - 1];
	const FLocoKey& B = Keys[Upper];
	const float Mix = FMath::Clamp((Stride - A.Stride) / (B.Stride - A.Stride), 0.0f, 1.0f);

	auto SampleLoop = [this, Cycle](FName Name, TArray<FTransform>& Out)
	{
		const UAnimSequence* Clip = FindClip(Name);
		const float Length = Clip ? Clip->GetPlayLength() : 1.0f;
		const float Time = Name == ELVoxelClips::Idle ? FMath::Fmod(IdleTime, Length) : Cycle * Length;
		SampleClip(Clip, Time, Out);
	};

	SampleLoop(A.Clip, OutLocal);
	if (Mix > KINDA_SMALL_NUMBER)
	{
		TArray<FTransform> Other;
		SampleLoop(B.Clip, Other);
		BlendInto(OutLocal, Other, Mix);
	}

	const float DeltaTime = GetWorld() ? GetWorld()->GetDeltaSeconds() : 0.016f;
	const float LayerAlpha = 1.0f - FMath::Exp(-LayerBlendSpeed * DeltaTime);

	// ---------- Upper-body action ----------
	FName Action = NAME_None;
	float ActionTime = 0.0f;
	if (In.SwingAlpha >= 0.0f)
	{
		// A sword sweeps and a spear thrusts, but both use the same clip names (each baked in its own style).
		// Nemo's blaster shot is a "swing" without an arc (the recoil of the left hand).
		if (Style == EELVoxelPoseStyle::Hybrid && FMath::IsNearlyZero(In.SwingArc) && !In.bSwingHeavy)
		{
			Action = ELVoxelClips::Release;
		}
		else if (ELVoxelPose::HasHandWeapon(Style))
		{
			Action = In.bSwingHeavy ? ELVoxelClips::AttackHeavy
				: (FMath::Abs(In.SwingArc) >= 150.0f ? ELVoxelClips::AttackLight3 : (In.SwingArc < 0.0f ? ELVoxelClips::AttackLight2 : ELVoxelClips::AttackLight1));
		}
		else if (Style == EELVoxelPoseStyle::Akimbo)
		{
			// Rice: the right pistol, the left one (negative arc), or both (heavy).
			Action = In.bSwingHeavy ? ELVoxelClips::AttackHeavy : (In.SwingArc < 0.0f ? ELVoxelClips::AttackLight2 : ELVoxelClips::AttackLight1);
		}
		else if (Style == EELVoxelPoseStyle::Thrower)
		{
			// Spite: an overhand throw, a sidearm flick (negative arc), a spinning third throw, the big lob (heavy).
			Action = In.bSwingHeavy ? ELVoxelClips::AttackHeavy
				: (FMath::Abs(In.SwingArc) >= 150.0f ? ELVoxelClips::AttackLight3 : (In.SwingArc < 0.0f ? ELVoxelClips::AttackLight2 : ELVoxelClips::AttackLight1));
		}
		else if (Style == EELVoxelPoseStyle::Rifle)
		{
			// Umas: a shot's recoil, a precision shot's bigger one (heavy), the rifle butt (an arc).
			Action = !FMath::IsNearlyZero(In.SwingArc) ? ELVoxelClips::Kick : (In.bSwingHeavy ? ELVoxelClips::AttackHeavy : ELVoxelClips::Release);
		}
		else if (Style == EELVoxelPoseStyle::Bow)
		{
			Action = FMath::IsNearlyZero(In.SwingArc) ? ELVoxelClips::Release : ELVoxelClips::Kick;
		}
		else
		{
			Action = In.bSwingHeavy ? ELVoxelClips::Slam : ELVoxelClips::Punch;
		}
		const UAnimSequence* Clip = FindClip(Action);
		ActionTime = Clip ? In.SwingAlpha * Clip->GetPlayLength() : 0.0f;
	}
	else if (In.PingAlpha >= 0.0f)
	{
		Action = ELVoxelClips::Ping;
		const UAnimSequence* Clip = FindClip(Action);
		ActionTime = Clip ? In.PingAlpha * Clip->GetPlayLength() : 0.0f;
	}
	else if (In.WindupAlpha >= 0.0f)
	{
		// Enemy telegraph: raise into the windup pose, then hold it until the hit.
		Action = bHeavyAttacks ? ELVoxelClips::WindupSlam : ELVoxelClips::WindupPunch;
		const UAnimSequence* Clip = FindClip(Action);
		ActionTime = Clip ? In.WindupAlpha * Clip->GetPlayLength() : 0.0f;
	}
	else if (In.bDrawing)
	{
		// Nemo charging Vex holds the blaster aimed (his style has no draw of its own).
		Action = Style == EELVoxelPoseStyle::Hybrid ? ELVoxelClips::Aim : ELVoxelClips::Draw;
	}
	else if (In.bAiming && Style == EELVoxelPoseStyle::Rifle && In.bAltMode)
	{
		// Umas settled by his kit aims on one knee (baked as his Draw clip).
		Action = ELVoxelClips::Draw;
	}
	else if (In.bAiming || (Style == EELVoxelPoseStyle::Hybrid && In.bAltMode && !In.bBlocking))
	{
		// Nemo in Vex mode keeps the blaster raised.
		Action = ELVoxelClips::Aim;
	}
	else if (In.bBlocking)
	{
		Action = ELVoxelClips::Guard;
	}
	if (Action != NAME_None && FindClip(Action) && In.SwingAlpha < 0.0f && In.PingAlpha < 0.0f && In.WindupAlpha < 0.0f)
	{
		// Held stances loop.
		ActionTime = FMath::Fmod(IdleTime, FindClip(Action)->GetPlayLength());
	}
	if (Action != NAME_None && FindClip(Action))
	{
		LastAction = Action;
	}
	ActionWeight = FMath::Lerp(ActionWeight, Action != NAME_None && FindClip(Action) ? 1.0f : 0.0f, LayerAlpha);
	if (ActionWeight > 0.01f && FindClip(LastAction))
	{
		TArray<FTransform> ActionPose;
		SampleClip(FindClip(LastAction), Action == LastAction ? ActionTime : FindClip(LastAction)->GetPlayLength(), ActionPose);

		// A kick moves the legs too; everything else only the upper body.
		const bool bFullBodyAction = LastAction == ELVoxelClips::Kick || LastAction == ELVoxelClips::Slam || LastAction == ELVoxelClips::WindupSlam;
		BlendInto(OutLocal, ActionPose, ActionWeight, bFullBodyAction ? nullptr : &UpperBodyMask);
	}

	// ---------- Whole-body states ----------
	FName FullBody = NAME_None;
	float FullBodyTime = 0.0f;
	if (In.DeathAlpha >= 0.0f)
	{
		FullBody = ELVoxelClips::Death;
		FullBodyTime = In.DeathAlpha;
	}
	else if (In.SoulAlpha >= 0.0f)
	{
		FullBody = ELVoxelClips::Soul;
		FullBodyTime = -1.0f;
	}
	else if (In.MantleAlpha >= 0.0f)
	{
		FullBody = ELVoxelClips::Mantle;
		FullBodyTime = In.MantleAlpha;
	}
	else if (In.bStunned)
	{
		FullBody = ELVoxelClips::Stunned;
		FullBodyTime = -1.0f;
	}
	else if (In.DodgeAlpha >= 0.0f)
	{
		FullBody = ELVoxelClips::Dodge;
		FullBodyTime = In.DodgeAlpha;
	}
	else if (In.AirJumpAlpha >= 0.0f && FindClip(ELVoxelClips::AirJump))
	{
		FullBody = ELVoxelClips::AirJump;
		FullBodyTime = In.AirJumpAlpha;
	}
	else if (In.bFalling)
	{
		// The jump's arc: the clip is played at the point of the flight the vertical speed gives.
		FullBody = ELVoxelClips::Fall;
		FullBodyTime = In.AirAlpha;
	}
	const UAnimSequence* FullClip = FindClip(FullBody);
	if (FullClip)
	{
		LastFullBody = FullBody;
	}
	FullBodyWeight = FMath::Lerp(FullBodyWeight, FullClip ? 1.0f : 0.0f, FullBody == ELVoxelClips::Death || FullBody == ELVoxelClips::Mantle ? 1.0f : LayerAlpha);
	if (FullBodyWeight > 0.01f && FindClip(LastFullBody))
	{
		const UAnimSequence* Clip = FindClip(LastFullBody);
		const float Length = Clip->GetPlayLength();
		const float Time = FullBody != LastFullBody ? Length : (FullBodyTime < 0.0f ? FMath::Fmod(IdleTime, Length) : FullBodyTime * Length);
		TArray<FTransform> StatePose;
		SampleClip(Clip, Time, StatePose);

		// Falling keeps the arms of the current action (shooting while jumping).
		const bool bLegsOnly = (LastFullBody == ELVoxelClips::Fall || LastFullBody == ELVoxelClips::AirJump) && ActionWeight > 0.5f;
		if (bLegsOnly)
		{
			TArray<bool> LowerMask = UpperBodyMask;
			for (bool& Bit : LowerMask)
			{
				Bit = !Bit;
			}
			BlendInto(OutLocal, StatePose, FullBodyWeight, &LowerMask);
		}
		else
		{
			BlendInto(OutLocal, StatePose, FullBodyWeight);
		}
	}

	// ---------- Skill motion: a whole-body (or upper-body) clip over everything but death, soul, climbing and stun ----------
	const bool bMotionBlocked = FullBody == ELVoxelClips::Death || FullBody == ELVoxelClips::Soul || FullBody == ELVoxelClips::Mantle || FullBody == ELVoxelClips::Stunned;
	const UAnimSequence* MotionClip = FindClip(Motion);
	const bool bMotionPlaying = MotionDuration > 0.0f && MotionClip && !bMotionBlocked;
	MotionWeight = FMath::Lerp(MotionWeight, bMotionPlaying ? 1.0f : 0.0f, LayerAlpha);
	if (MotionWeight > 0.01f && MotionClip)
	{
		// A held stance plays at the clip's own speed and keeps its end pose; a one-shot is stretched over its duration.
		const float Length = MotionClip->GetPlayLength();
		const float Time = !bMotionPlaying ? Length : (bMotionHold ? FMath::Min(MotionElapsed, Length) : MotionElapsed / MotionDuration * Length);
		TArray<FTransform> MotionPose;
		SampleClip(MotionClip, Time, MotionPose);
		BlendInto(OutLocal, MotionPose, MotionWeight, ELVoxelPose::IsUpperBodyMotion(Motion) ? &UpperBodyMask : nullptr);
	}

	// ---------- Reactions, added on top: a flinch or stagger from a hit, a crouch after a landing ----------
	if (HitElapsed >= 0.0f && !bMotionBlocked)
	{
		AddClipDelta(FindClip(bHitHeavy ? ELVoxelClips::HitStagger : ELVoxelClips::HitReact), HitElapsed, 1.0f, bHitHeavy ? nullptr : &UpperBodyMask, OutLocal);
	}
	if (LandElapsed >= 0.0f && !bMotionBlocked && !In.bFalling)
	{
		AddClipDelta(FindClip(ELVoxelClips::Land), LandElapsed, LandStrength * (1.0f - MotionWeight), nullptr, OutLocal);
	}

	// ---------- Aim: the chest bends toward the camera's pitch (clips are baked looking straight ahead) ----------
	if ((In.bAiming || In.bDrawing) && Body)
	{
		const int32 Chest = Body->GetBoneIndex(ELVoxelPose::Bones::Spine02);
		if (Chest != INDEX_NONE)
		{
			const FVector LateralInChest = RefComponentRotations[Chest].Inverse().RotateVector(FVector(1.0f, 0.0f, 0.0f));
			const FQuat Bend(LateralInChest, FMath::DegreesToRadians(In.AimPitch * 0.8f));
			OutLocal[Chest].SetRotation((OutLocal[Chest].GetRotation() * Bend).GetNormalized());
		}
	}
}

void UELVoxelAnimator::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!bHasModel || !Body || Body->BoneSpaceTransforms.Num() != ReferencePose.Num() || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	FELVoxelPoseInput Input;
	GatherInput(DeltaTime, Input);

	TArray<FTransform> Target;
	if (UsesClips())
	{
		PoseFromClips(Input, Target);
	}
	else
	{
		FELVoxelPoseResult Pose;
		ELVoxelPose::Build(Input, Pose);
		ELVoxelPose::ToLocalTransforms(Body->GetSkinnedAsset()->GetRefSkeleton(), RefComponentRotations, Pose, Target);
	}

	const float Alpha = 1.0f - FMath::Exp(-BlendSpeed * DeltaTime);
	for (int32 Index = 0; Index < CurrentPose.Num(); ++Index)
	{
		CurrentPose[Index].SetRotation(FQuat::Slerp(CurrentPose[Index].GetRotation(), Target[Index].GetRotation(), Alpha).GetNormalized());
		CurrentPose[Index].SetTranslation(FMath::Lerp(CurrentPose[Index].GetTranslation(), Target[Index].GetTranslation(), Alpha));
		Body->BoneSpaceTransforms[Index] = CurrentPose[Index];
	}
	Body->MarkRefreshTransformDirty();
	Body->RefreshBoneTransforms();
	UpdateWeaponOrientation();
}

void UELVoxelAnimator::UpdateWeaponOrientation()
{
	// During a swing, and during a sword skill motion, the blade continues the arm.
	const float SwingWeight = FMath::Max(SwingDuration > 0.0f ? FMath::Sin(FMath::Clamp(SwingElapsed / SwingDuration, 0.0f, 1.0f) * UE_PI) : 0.0f,
		FindClip(Motion) ? MotionWeight : 0.0f);

	// Component-space rotation of every bone, straight from the pose just written.
	const FReferenceSkeleton& Skeleton = Body->GetSkinnedAsset()->GetRefSkeleton();
	TArray<FQuat> Component;
	Component.SetNum(CurrentPose.Num());
	for (int32 Index = 0; Index < CurrentPose.Num(); ++Index)
	{
		const int32 Parent = Skeleton.GetParentIndex(Index);
		Component[Index] = Parent == INDEX_NONE ? CurrentPose[Index].GetRotation() : (Component[Parent] * CurrentPose[Index].GetRotation()).GetNormalized();
	}
	// How much the whole body is turned away from its bind pose (falling down, for example).
	const FQuat RootRotation = Component.Num() > 0 ? Component[0] * RefComponentRotations[0].Inverse() : FQuat::Identity;

	for (int32 Index = 0; Index < WeaponComponents.Num(); ++Index)
	{
		UStaticMeshComponent* Weapon = WeaponComponents[Index];
		const FELWeaponModel& Model = WeaponModels[Index];
		const int32 BoneIndex = Body->GetBoneIndex(Model.Bone);
		if (!Weapon || BoneIndex == INDEX_NONE)
		{
			continue;
		}

		// Callisto's heavy blow: the halberd gives way to the rapier for the length of the swing.
		if (Model.Swap != EELWeaponSwap::Always)
		{
			const bool bHeavyNow = SwingDuration > 0.0f && bSwingHeavy;
			Weapon->SetVisibility(bWeaponsShown && bHeavyNow == (Model.Swap == EELWeaponSwap::OnlyInHeavy));
		}

		if (Model.bKeepUpright)
		{
			// Bone-relative rotation that cancels whatever the arm does.
			Weapon->SetRelativeRotation(Component[BoneIndex].Inverse() * RootRotation * Model.RestRotation.Quaternion() * ELVoxelAnimatorHelpers::AxisFix(Model.LongAxis));
		}
		else if (ELVoxelPose::HasHandWeapon(Style) && Model.Bone == ELVoxelPose::Bones::HandR)
		{
			// During a swing (or a thrust) the weapon lines up with the arm, at rest it sits the carry way.
			const FQuat Carry = (ELVoxelPose::CarryHand(Style) * RefComponentRotations[BoneIndex]).Inverse() * Model.RestRotation.Quaternion();
			Weapon->SetRelativeRotation(FQuat::Slerp(Carry, ELVoxelAnimatorHelpers::SwordAlongArm, SwingWeight) * ELVoxelAnimatorHelpers::AxisFix(Model.LongAxis));
		}
	}
}
