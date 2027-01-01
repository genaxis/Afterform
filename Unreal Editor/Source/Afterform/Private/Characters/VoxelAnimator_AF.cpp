#include "Characters/VoxelAnimator_AF.h"

#include "Engine/StaticMeshSocket.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Characters/CharacterBase_AF.h"
#include "Characters/VoxelPose_AF.h"
#include "Characters/WeaponTrail_AF.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/GameplayTags_AF.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace VoxelClips_AF
{
	const FName Idle(TEXT("Idle"));
	const FName Walk(TEXT("Walk"));
	const FName Jog(TEXT("Jog"));
	const FName Run(TEXT("Run"));
	const FName Fall(TEXT("Fall"));
	const FName AirJump(TEXT("AirJump"));
	const FName FreeFall(TEXT("FreeFall"));
	const FName HubSit(TEXT("HubSit"));
	const FName HubKneel(TEXT("HubKneel"));
	const FName HubLean(TEXT("HubLean"));
	const FName HubWatch(TEXT("HubWatch"));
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
	const FName SkillStep(TEXT("SkillStep"));
	const FName SkillMask(TEXT("SkillMask"));
	const FName AwakenSentence(TEXT("AwakenSentence"));
	const FName SkillSwitch(TEXT("SkillSwitch"));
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
	const FName SkillRefill(TEXT("SkillRefill"));
	const FName SkillSmallAnomalies(TEXT("SkillSmallAnomalies"));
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

namespace VoxelAnimatorHelpers_AF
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

	/**
	 * Which way a weapon's length runs in its own mesh, from the grip (the origin) to the far end: found from the mesh itself
	 * (owner, 2026-11-12: gear sat across the hand where the axis written in the data was not the one the model has).
	 * A thing without a length to speak of, or marked as standing upright (+Z in the data), keeps +Z.
	 */
	static FVector LongDirection(const FWeaponModel_AF& Model)
	{
		if (Model.LongAxis == EWeaponAxis_AF::PlusZ || !Model.Mesh)
		{
			return FVector::UpVector;
		}
		const FBox Bounds = Model.Mesh->GetBoundingBox();
		const FVector Size = Bounds.GetSize();
		const int32 Axis = Size.X >= Size.Y && Size.X >= Size.Z ? 0 : Size.Y >= Size.Z ? 1 : 2;
		FVector Direction = FVector::ZeroVector;
		Direction[Axis] = FMath::Abs(Bounds.Max[Axis]) >= FMath::Abs(Bounds.Min[Axis]) ? 1.0f : -1.0f;
		return Direction;
	}

	/** Turns a weapon mesh so its length lies on +Z (every weapon rule treats weapons as +Z-long). */
	static FQuat AxisFix(const FWeaponModel_AF& Model)
	{
		const FVector Long = LongDirection(Model);
		// A length that already runs down the upright is turned over a side axis (the shortest way is not defined).
		return Long.Z < -0.5f ? FQuat(FVector::ForwardVector, PI) : FQuat::FindBetweenNormals(Long, FVector::UpVector);
	}
}

UVoxelAnimator_AF::UVoxelAnimator_AF()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UVoxelAnimator_AF::Setup(UPoseableMeshComponent* InBody, USkeletalMesh* Model, EVoxelPoseStyle_AF InStyle, const TArray<FWeaponModel_AF>& Weapons,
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
	VoxelPose_AF::ComputeRefComponentRotations(Skeleton, RefComponentRotations);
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
			if (Skeleton.GetBoneName(Bone) == VoxelPose_AF::Bones::Spine01)
			{
				bUpper = true;
				break;
			}
		}
		UpperBodyMask[Index] = bUpper;
	}

	for (const FWeaponModel_AF& WeaponModel : Weapons)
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
		if (VoxelPose_AF::HasHandWeapon(Style) && WeaponModel.Bone == VoxelPose_AF::Bones::HandR)
		{
			RestBone = VoxelPose_AF::CarryHand(Style) * BoneRest;
		}
		Weapon->SetRelativeRotation((WeaponModel.bAlongArm
			? VoxelAnimatorHelpers_AF::SwordAlongArm * WeaponModel.RestRotation.Quaternion()
			: RestBone.Inverse() * WeaponModel.RestRotation.Quaternion()) * VoxelAnimatorHelpers_AF::AxisFix(WeaponModel));

		WeaponComponents.Add(Weapon);
		WeaponModels.Add(WeaponModel);
	}
}

UStaticMeshComponent* UVoxelAnimator_AF::SetupStatic(UPoseableMeshComponent* InBody, UStaticMesh* Model, EVoxelPoseStyle_AF InStyle, const TArray<FWeaponModel_AF>& Weapons)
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
	if (StaticBody)
	{
		StaticBody->DestroyComponent();
		StaticBody = nullptr;
	}
	bHasModel = false;
	Body = InBody;
	Style = InStyle;
	if (!InBody || !Model)
	{
		return nullptr;
	}

	// The body component keeps the old skeletal facing (turned -90 degrees); the static mesh faces +X, so it turns back.
	StaticBody = NewObject<UStaticMeshComponent>(GetOwner());
	StaticBody->SetStaticMesh(Model);
	StaticBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	StaticBody->SetCanEverAffectNavigation(false);
	StaticBody->SetupAttachment(InBody);
	StaticBody->SetRelativeRotation(FRotator(0.0f, 90.0f, 0.0f));
	StaticBody->RegisterComponent();

	// A weapon keeps the transform it had on its bone: the socket is that bone's rest frame in the static mesh's axes,
	// and values authored in the old skeletal axes are turned by the same -90 degrees first.
	const FQuat ToStatic(FVector::UpVector, FMath::DegreesToRadians(-90.0f));
	for (const FWeaponModel_AF& WeaponModel : Weapons)
	{
		const UStaticMeshSocket* Socket = WeaponModel.Mesh ? Model->FindSocket(WeaponModel.Bone) : nullptr;
		if (!Socket)
		{
			continue;
		}
		UStaticMeshComponent* Weapon = NewObject<UStaticMeshComponent>(GetOwner());
		Weapon->SetStaticMesh(WeaponModel.Mesh);
		Weapon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Weapon->SetCanEverAffectNavigation(false);
		Weapon->SetupAttachment(StaticBody, WeaponModel.Bone);
		Weapon->RegisterComponent();

		const FQuat SocketRest = Socket->RelativeRotation.Quaternion();
		Weapon->SetRelativeLocation(SocketRest.Inverse().RotateVector(ToStatic.RotateVector(WeaponModel.Offset)));
		FQuat RestBone = SocketRest;
		if (VoxelPose_AF::HasHandWeapon(Style) && WeaponModel.Bone == VoxelPose_AF::Bones::HandR)
		{
			RestBone = ToStatic * VoxelPose_AF::CarryHand(Style) * ToStatic.Inverse() * SocketRest;
		}
		Weapon->SetRelativeRotation((WeaponModel.bAlongArm
			? VoxelAnimatorHelpers_AF::SwordAlongArm * WeaponModel.RestRotation.Quaternion()
			: RestBone.Inverse() * (ToStatic * WeaponModel.RestRotation.Quaternion())) * VoxelAnimatorHelpers_AF::AxisFix(WeaponModel));
		WeaponComponents.Add(Weapon);
		WeaponModels.Add(WeaponModel);
	}
	return StaticBody;
}

void UVoxelAnimator_AF::PlaySwing(float Duration, float ArcDegrees, bool bHeavy)
{
	SwingDuration = FMath::Max(Duration, 0.05f);
	SwingElapsed = 0.0f;

	// After an enemy windup the arms are already up: the slam starts right at its downswing (the hit lands now).
	if (bHeavy && LastAction == VoxelClips_AF::WindupSlam && ActionWeight > 0.3f)
	{
		SwingElapsed = SwingDuration * 0.52f;
	}
	SwingArc = ArcDegrees;
	bSwingHeavy = bHeavy;

	// A melee blow leaves the light of its blade; a shot (no arc, not heavy) does not.
	bTrailing = (ArcDegrees > 1.0f || bHeavy) && GetNetMode() != NM_DedicatedServer && GetOwner();
	if (bTrailing)
	{
		if (!Trail)
		{
			Trail = NewObject<UWeaponTrail_AF>(GetOwner(), TEXT("WeaponTrail"));
			Trail->RegisterComponent();
			GetOwner()->AddInstanceComponent(Trail);
		}
		// Pale steel for a plain blow, gold for a heavy one (the colors of the old trail).
		Trail->Begin(bHeavy ? FLinearColor(1.0f, 0.78f, 0.38f) : FLinearColor(0.8f, 0.88f, 1.0f));
	}
}

void UVoxelAnimator_AF::UpdateTrail()
{
	if (!Trail)
	{
		return;
	}
	if (!bTrailing || SwingDuration <= 0.0f || SwingElapsed > SwingDuration)
	{
		bTrailing = false;
		Trail->End();
		return;
	}
	// The weapons in the hands: from 40% of the way out to the far end of the mesh along its length.
	bool bAny = false;
	for (int32 Index = 0; Index < WeaponComponents.Num() && Index < WeaponModels.Num(); ++Index)
	{
		const UStaticMeshComponent* Weapon = WeaponComponents[Index];
		if (!Weapon || !Weapon->IsVisible() || !Weapon->GetStaticMesh() || !WeaponModels[Index].Bone.ToString().StartsWith(TEXT("hand")))
		{
			continue;
		}
		const FBox Bounds = Weapon->GetStaticMesh()->GetBoundingBox();
		const FVector Direction = VoxelAnimatorHelpers_AF::LongDirection(WeaponModels[Index]);
		// The far end is the side of the mesh farther from the grip (the origin) along its length.
		const float High = FVector::DotProduct(Bounds.Max, Direction.GetAbs());
		const float Low = FVector::DotProduct(Bounds.Min, Direction.GetAbs());
		const float Reach = FMath::Abs(High) >= FMath::Abs(Low) ? High : Low;
		const FVector Out = Direction.GetAbs() * Reach;
		const FTransform& Place = Weapon->GetComponentTransform();
		Trail->AddSample(Place.TransformPosition(Out * 0.4f), Place.TransformPosition(Out));
		bAny = true;
		// One trail per character: the first weapon in a hand is the one that strikes.
		break;
	}
	if (!bAny && Body)
	{
		// No weapon: the fist and the forearm leave it (claws, punches, slams of the unarmed).
		const FName Hand(TEXT("hand_r"));
		const FName Forearm(TEXT("lowerarm_r"));
		if (Body->GetBoneIndex(Hand) != INDEX_NONE && Body->GetBoneIndex(Forearm) != INDEX_NONE)
		{
			const FVector HandAt = Body->GetBoneLocation(Hand);
			const FVector ForearmAt = Body->GetBoneLocation(Forearm);
			Trail->AddSample(FMath::Lerp(ForearmAt, HandAt, 0.5f), HandAt + (HandAt - ForearmAt) * 0.45f);
		}
	}
}

void UVoxelAnimator_AF::PlayPing()
{
	PingElapsed = 0.0f;
}

void UVoxelAnimator_AF::PlayMotion(FName Clip, float Duration, bool bHoldLastFrame)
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

bool UVoxelAnimator_AF::IsPosed() const
{
	for (int32 Index = 0; bHasModel && Index < CurrentPose.Num() && Index < ReferencePose.Num(); ++Index)
	{
		if (CurrentPose[Index].GetRotation().AngularDistance(ReferencePose[Index].GetRotation()) > FMath::DegreesToRadians(3.0f))
		{
			return true;
		}
	}
	return false;
}

FString UVoxelAnimator_AF::Describe() const
{
	// How far (degrees) a few telling bones are turned from the rest pose of the model.
	const auto Turned = [this](const TCHAR* Bone)
	{
		const int32 Index = Body ? Body->GetBoneIndex(FName(Bone)) : INDEX_NONE;
		return CurrentPose.IsValidIndex(Index) ? FMath::RadiansToDegrees(CurrentPose[Index].GetRotation().AngularDistance(ReferencePose[Index].GetRotation())) : -1.0f;
	};
	return FString::Printf(TEXT("model %d, bones %d of %d, clips %d, motion %s at %.2f s (clip %d, weight %.2f), arms %.0f %.0f, thighs %.0f %.0f"), bHasModel ? 1 : 0,
		Body ? Body->BoneSpaceTransforms.Num() : 0, ReferencePose.Num(), Clips.Num(), *Motion.ToString(), MotionElapsed, FindClip(Motion) ? 1 : 0, MotionWeight,
		Turned(TEXT("upperarm_l")), Turned(TEXT("upperarm_r")), Turned(TEXT("thigh_l")), Turned(TEXT("thigh_r")));
}

void UVoxelAnimator_AF::PlayHitReaction(bool bHeavy)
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

void UVoxelAnimator_AF::SetWeaponsVisible(bool bVisible)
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

const UAnimSequence* UVoxelAnimator_AF::FindClip(FName Name) const
{
	const TObjectPtr<UAnimSequence>* Found = Clips.Find(Name);
	return Found ? Found->Get() : nullptr;
}

void UVoxelAnimator_AF::GatherInput(float DeltaTime, FVoxelPoseInput_AF& In)
{
	const ACharacterBase_AF* Character = Cast<ACharacterBase_AF>(GetOwner());
	In.Style = Style;
	IdleTime += DeltaTime;
	In.Time = IdleTime;

	// One-shot timers. They run for every owner: a resident of the Interworld is not a character, and while its motion
	// timer stood still it stayed in the first frame of its resting clip, upright with the arms out (owner, 2026-11-14).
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
		if (HitElapsed >= (bHitHeavy ? VoxelPose_AF::HitStaggerLength : VoxelPose_AF::HitReactLength))
		{
			HitElapsed = -1.0f;
		}
	}
	if (LandElapsed >= 0.0f)
	{
		LandElapsed += DeltaTime;
		if (LandElapsed >= VoxelPose_AF::LandLength)
		{
			LandElapsed = -1.0f;
		}
	}
	if (!Character)
	{
		return;
	}
	auto Track = [DeltaTime](bool bActive, float& Timer)
	{
		Timer = bActive ? (Timer < 0.0f ? 0.0f : Timer + DeltaTime) : -1.0f;
	};
	Track(Character->HasGameplayTag(GameplayTags_AF::StateDead), DeathTime);
	Track(Character->HasGameplayTag(GameplayTags_AF::StateMantling), MantleTime);
	Track(Character->HasGameplayTag(GameplayTags_AF::StateDodging), DodgeTime);
	Track(Character->HasGameplayTag(GameplayTags_AF::StateTelegraphing), WindupTime);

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
	In.AirAlpha = FMath::Clamp(0.5f - Velocity.Z / (2.0f * VoxelPose_AF::AirArcSpeed), 0.0f, 1.0f);
	if (In.bFalling && bWasFalling && Velocity.Z - LastVerticalSpeed > 900.0f)
	{
		AirJumpElapsed = 0.0f;
	}
	else if (AirJumpElapsed >= 0.0f)
	{
		AirJumpElapsed += DeltaTime;
		if (AirJumpElapsed >= VoxelPose_AF::AirJumpLength || !In.bFalling)
		{
			AirJumpElapsed = -1.0f;
		}
	}
	LastVerticalSpeed = Velocity.Z;
	In.AirJumpAlpha = AirJumpElapsed >= 0.0f ? AirJumpElapsed / VoxelPose_AF::AirJumpLength : -1.0f;

	// A long fall with open air below: the body lies flat on the wind (owner, 2026-11-12), and stands up again before the
	// ground, so the landing is made on the feet.
	FallElapsed = In.bFalling ? FallElapsed + DeltaTime : 0.0f;
	bool bFreeFall = In.bFalling && FallElapsed > FreeFallAfter && Velocity.Z < -FreeFallSpeed && In.AirJumpAlpha < 0.0f;
	if (bFreeFall)
	{
		FHitResult Ground;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(FreeFallRoom_AF), false, Character);
		const FVector Feet = Character->GetActorLocation();
		bFreeFall = !Character->GetWorld()->LineTraceSingleByChannel(Ground, Feet, Feet - FVector(0.0f, 0.0f, FreeFallRoom), ECC_Visibility, Query);
	}
	In.bFreeFall = bFreeFall;
	FreeFallWeight = FMath::FInterpConstantTo(FreeFallWeight, bFreeFall ? 1.0f : 0.0f, DeltaTime, bFreeFall ? 2.5f : 5.0f);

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
	In.bStunned = Character->HasGameplayTag(GameplayTags_AF::StateStunned);
	In.bBlocking = Character->HasGameplayTag(GameplayTags_AF::StateBlocking);
	In.bAiming = Character->HasGameplayTag(GameplayTags_AF::StateAiming);
	In.bDrawing = Character->HasGameplayTag(GameplayTags_AF::StateDrawing);
	// The second mode of a style: Nemo's Vex protocol, Umas settled by his positioning kit (he kneels to aim).
	In.bAltMode = Character->HasGameplayTag(GameplayTags_AF::StateVexMode) || Character->HasGameplayTag(GameplayTags_AF::StatePositioned);
	In.DeathAlpha = DeathTime >= 0.0f ? FMath::Clamp(DeathTime / DeathDuration, 0.0f, 1.0f) : -1.0f;
	In.SoulAlpha = Character->HasGameplayTag(GameplayTags_AF::StateSoul) ? 0.0f : -1.0f;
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
	In.HitAlpha = HitElapsed >= 0.0f ? HitElapsed / (bHitHeavy ? VoxelPose_AF::HitStaggerLength : VoxelPose_AF::HitReactLength) : -1.0f;
	In.bHitHeavy = bHitHeavy;
	In.LandAlpha = LandElapsed >= 0.0f ? LandElapsed / VoxelPose_AF::LandLength : -1.0f;
}

void UVoxelAnimator_AF::AddClipDelta(const UAnimSequence* Clip, float Time, float Weight, const TArray<bool>* Mask, TArray<FTransform>& InOut) const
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

void UVoxelAnimator_AF::SampleClip(const UAnimSequence* Clip, float Time, TArray<FTransform>& OutLocal) const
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

void UVoxelAnimator_AF::PoseFromClips(const FVoxelPoseInput_AF& In, TArray<FTransform>& OutLocal)
{
	using namespace VoxelAnimatorHelpers_AF;
	const float Cycle = In.WalkPhase / (2.0f * UE_PI);

	// ---------- Locomotion: idle / walk / jog / run blended by speed (all cycles are phase-aligned) ----------
	struct FLocoKey
	{
		FName Clip;
		float Stride;
	};
	static const FLocoKey Keys[] = { { VoxelClips_AF::Idle, 0.0f }, { VoxelClips_AF::Walk, 0.45f }, { VoxelClips_AF::Jog, 1.0f }, { VoxelClips_AF::Run, 1.45f } };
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
		const float Time = Name == VoxelClips_AF::Idle ? FMath::Fmod(IdleTime, Length) : Cycle * Length;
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
		if (Style == EVoxelPoseStyle_AF::Staff && !In.bSwingHeavy && FMath::Abs(In.SwingArc) >= 25.0f)
		{
			// Zart's third staff strike has a distinct finishing pose; its narrow gameplay arc stays unchanged.
			Action = VoxelClips_AF::AttackLight3;
		}
		else if (Style == EVoxelPoseStyle_AF::Hybrid && FMath::IsNearlyZero(In.SwingArc) && !In.bSwingHeavy)
		{
			Action = VoxelClips_AF::Release;
		}
		else if (VoxelPose_AF::HasHandWeapon(Style))
		{
			Action = In.bSwingHeavy ? VoxelClips_AF::AttackHeavy
				: (FMath::Abs(In.SwingArc) >= 150.0f ? VoxelClips_AF::AttackLight3 : (In.SwingArc < 0.0f ? VoxelClips_AF::AttackLight2 : VoxelClips_AF::AttackLight1));
		}
		else if (Style == EVoxelPoseStyle_AF::Akimbo)
		{
			// Rice: the right pistol, the left one (negative arc), or both (heavy).
			Action = In.bSwingHeavy ? VoxelClips_AF::AttackHeavy : (In.SwingArc < 0.0f ? VoxelClips_AF::AttackLight2 : VoxelClips_AF::AttackLight1);
		}
		else if (Style == EVoxelPoseStyle_AF::Thrower)
		{
			// Spite: an overhand throw, a sidearm flick (negative arc), a spinning third throw, the big lob (heavy).
			Action = In.bSwingHeavy ? VoxelClips_AF::AttackHeavy
				: (FMath::Abs(In.SwingArc) >= 150.0f ? VoxelClips_AF::AttackLight3 : (In.SwingArc < 0.0f ? VoxelClips_AF::AttackLight2 : VoxelClips_AF::AttackLight1));
		}
		else if (Style == EVoxelPoseStyle_AF::Rifle)
		{
			// Umas: a shot's recoil, a precision shot's bigger one (heavy), the rifle butt (an arc).
			Action = !FMath::IsNearlyZero(In.SwingArc) ? VoxelClips_AF::Kick : (In.bSwingHeavy ? VoxelClips_AF::AttackHeavy : VoxelClips_AF::Release);
		}
		else if (Style == EVoxelPoseStyle_AF::Bow)
		{
			Action = FMath::IsNearlyZero(In.SwingArc) ? VoxelClips_AF::Release : VoxelClips_AF::Kick;
		}
		else
		{
			Action = In.bSwingHeavy ? VoxelClips_AF::Slam : VoxelClips_AF::Punch;
		}
		const UAnimSequence* Clip = FindClip(Action);
		ActionTime = Clip ? In.SwingAlpha * Clip->GetPlayLength() : 0.0f;
	}
	else if (In.PingAlpha >= 0.0f)
	{
		Action = VoxelClips_AF::Ping;
		const UAnimSequence* Clip = FindClip(Action);
		ActionTime = Clip ? In.PingAlpha * Clip->GetPlayLength() : 0.0f;
	}
	else if (In.WindupAlpha >= 0.0f)
	{
		// Enemy telegraph: raise into the windup pose, then hold it until the hit.
		Action = bHeavyAttacks ? VoxelClips_AF::WindupSlam : VoxelClips_AF::WindupPunch;
		const UAnimSequence* Clip = FindClip(Action);
		ActionTime = Clip ? In.WindupAlpha * Clip->GetPlayLength() : 0.0f;
	}
	else if (In.bDrawing)
	{
		// Nemo charging Vex holds the blaster aimed (his style has no draw of its own).
		Action = Style == EVoxelPoseStyle_AF::Hybrid ? VoxelClips_AF::Aim : VoxelClips_AF::Draw;
	}
	else if (In.bAiming && Style == EVoxelPoseStyle_AF::Rifle && In.bAltMode)
	{
		// Umas settled by his kit aims on one knee (baked as his Draw clip).
		Action = VoxelClips_AF::Draw;
	}
	else if (In.bAiming || (Style == EVoxelPoseStyle_AF::Hybrid && In.bAltMode && !In.bBlocking))
	{
		// Nemo in Vex mode keeps the blaster raised.
		Action = VoxelClips_AF::Aim;
	}
	else if (In.bBlocking)
	{
		Action = VoxelClips_AF::Guard;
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
		const bool bFullBodyAction = LastAction == VoxelClips_AF::Kick || LastAction == VoxelClips_AF::Slam || LastAction == VoxelClips_AF::WindupSlam;
		BlendInto(OutLocal, ActionPose, ActionWeight, bFullBodyAction ? nullptr : &UpperBodyMask);
	}

	// ---------- Whole-body states ----------
	FName FullBody = NAME_None;
	float FullBodyTime = 0.0f;
	if (In.DeathAlpha >= 0.0f)
	{
		FullBody = VoxelClips_AF::Death;
		FullBodyTime = In.DeathAlpha;
	}
	else if (In.SoulAlpha >= 0.0f)
	{
		FullBody = VoxelClips_AF::Soul;
		FullBodyTime = -1.0f;
	}
	else if (In.MantleAlpha >= 0.0f)
	{
		FullBody = VoxelClips_AF::Mantle;
		FullBodyTime = In.MantleAlpha;
	}
	else if (In.bStunned)
	{
		FullBody = VoxelClips_AF::Stunned;
		FullBodyTime = -1.0f;
	}
	else if (In.DodgeAlpha >= 0.0f)
	{
		FullBody = VoxelClips_AF::Dodge;
		FullBodyTime = In.DodgeAlpha;
	}
	else if (In.AirJumpAlpha >= 0.0f && FindClip(VoxelClips_AF::AirJump))
	{
		FullBody = VoxelClips_AF::AirJump;
		FullBodyTime = In.AirJumpAlpha;
	}
	else if (In.bFreeFall && FindClip(VoxelClips_AF::FreeFall))
	{
		// Spread on the wind: the clip loops.
		FullBody = VoxelClips_AF::FreeFall;
		FullBodyTime = -1.0f;
	}
	else if (In.bFalling)
	{
		// The jump's arc: the clip is played at the point of the flight the vertical speed gives.
		FullBody = VoxelClips_AF::Fall;
		FullBodyTime = In.AirAlpha;
	}
	const UAnimSequence* FullClip = FindClip(FullBody);
	if (FullClip)
	{
		LastFullBody = FullBody;
	}
	FullBodyWeight = FMath::Lerp(FullBodyWeight, FullClip ? 1.0f : 0.0f, FullBody == VoxelClips_AF::Death || FullBody == VoxelClips_AF::Mantle ? 1.0f : LayerAlpha);
	if (FullBodyWeight > 0.01f && FindClip(LastFullBody))
	{
		const UAnimSequence* Clip = FindClip(LastFullBody);
		const float Length = Clip->GetPlayLength();
		const float Time = FullBody != LastFullBody ? Length : (FullBodyTime < 0.0f ? FMath::Fmod(IdleTime, Length) : FullBodyTime * Length);
		TArray<FTransform> StatePose;
		SampleClip(Clip, Time, StatePose);

		// Falling keeps the arms of the current action (shooting while jumping).
		const bool bLegsOnly = (LastFullBody == VoxelClips_AF::Fall || LastFullBody == VoxelClips_AF::AirJump) && ActionWeight > 0.5f;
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
	const bool bMotionBlocked = FullBody == VoxelClips_AF::Death || FullBody == VoxelClips_AF::Soul || FullBody == VoxelClips_AF::Mantle || FullBody == VoxelClips_AF::Stunned;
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
		BlendInto(OutLocal, MotionPose, MotionWeight, VoxelPose_AF::IsUpperBodyMotion(Motion) ? &UpperBodyMask : nullptr);

		// A hero resting in the Interworld is alive in its pose (2026-11-15): it breathes and now and then looks around.
		const bool bResting = Motion == VoxelClips_AF::HubSit || Motion == VoxelClips_AF::HubKneel || Motion == VoxelClips_AF::HubLean || Motion == VoxelClips_AF::HubWatch;
		if (bResting && bMotionPlaying && MotionElapsed >= Length && Body)
		{
			AddRestingLife(OutLocal);
		}
	}

	// ---------- Reactions, added on top: a flinch or stagger from a hit, a crouch after a landing ----------
	if (HitElapsed >= 0.0f && !bMotionBlocked)
	{
		AddClipDelta(FindClip(bHitHeavy ? VoxelClips_AF::HitStagger : VoxelClips_AF::HitReact), HitElapsed, 1.0f, bHitHeavy ? nullptr : &UpperBodyMask, OutLocal);
	}
	if (LandElapsed >= 0.0f && !bMotionBlocked && !In.bFalling)
	{
		AddClipDelta(FindClip(VoxelClips_AF::Land), LandElapsed, LandStrength * (1.0f - MotionWeight), nullptr, OutLocal);
	}

	// ---------- Aim: the chest bends toward the camera's pitch (clips are baked looking straight ahead) ----------
	if ((In.bAiming || In.bDrawing) && Body)
	{
		const int32 Chest = Body->GetBoneIndex(VoxelPose_AF::Bones::Spine02);
		if (Chest != INDEX_NONE)
		{
			const FVector LateralInChest = RefComponentRotations[Chest].Inverse().RotateVector(FVector(1.0f, 0.0f, 0.0f));
			const FQuat Bend(LateralInChest, FMath::DegreesToRadians(In.AimPitch * 0.8f));
			OutLocal[Chest].SetRotation((OutLocal[Chest].GetRotation() * Bend).GetNormalized());
		}
	}
}

namespace RestingLife_AF
{
	/** One breath (seconds) and how far it lifts the chest and the shoulders line (degrees). */
	static constexpr float BreathTime = 4.4f;
	static constexpr float BreathChest = 2.2f;
	static constexpr float BreathBelly = 1.1f;

	/** The head: how far it turns and nods on its slow look around (degrees), and the two rhythms of the look (seconds). */
	static constexpr float LookTurn = 13.0f;
	static constexpr float LookNod = 4.0f;
	static constexpr float LookSlow = 17.0f;
	static constexpr float LookFast = 7.3f;
}

void UVoxelAnimator_AF::AddRestingLife(TArray<FTransform>& OutLocal) const
{
	// Every resident has a rhythm of its own, so the hub never breathes in step.
	const float Shift = GetOwner() ? float(GetOwner()->GetUniqueID() % 977) * 0.61f : 0.0f;
	const float Time = (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f) + Shift;
	const float Breath = FMath::Sin(Time * UE_TWO_PI / RestingLife_AF::BreathTime);
	// Two slow waves of different lengths: the head rests on one side for a while, then drifts to the other.
	const float Look = FMath::Sin(Time * UE_TWO_PI / RestingLife_AF::LookSlow) * 0.7f + FMath::Sin(Time * UE_TWO_PI / RestingLife_AF::LookFast + 1.3f) * 0.3f;
	const float Nod = FMath::Sin(Time * UE_TWO_PI / (RestingLife_AF::LookSlow * 0.61f) + 0.6f);

	// A turn about an axis of the model (X left, Z up), added to a bone in the bone's own space.
	const auto AddTurn = [this, &OutLocal](FName Bone, const FVector& ModelAxis, float Degrees)
	{
		const int32 Index = Body->GetBoneIndex(Bone);
		if (Index != INDEX_NONE && OutLocal.IsValidIndex(Index))
		{
			const FVector AxisInBone = RefComponentRotations[Index].Inverse().RotateVector(ModelAxis);
			OutLocal[Index].SetRotation((OutLocal[Index].GetRotation() * FQuat(AxisInBone, FMath::DegreesToRadians(Degrees))).GetNormalized());
		}
	};
	const FVector Left(1.0f, 0.0f, 0.0f);
	const FVector Up(0.0f, 0.0f, 1.0f);
	AddTurn(VoxelPose_AF::Bones::Spine01, Left, Breath * RestingLife_AF::BreathBelly);
	AddTurn(VoxelPose_AF::Bones::Spine02, Left, Breath * RestingLife_AF::BreathChest);
	// The head stays level while the chest rises, and looks around on its own.
	AddTurn(VoxelPose_AF::Bones::Head, Left, -Breath * (RestingLife_AF::BreathBelly + RestingLife_AF::BreathChest) + Nod * RestingLife_AF::LookNod);
	AddTurn(VoxelPose_AF::Bones::Head, Up, Look * RestingLife_AF::LookTurn);
}

void UVoxelAnimator_AF::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!bHasModel || !Body || Body->BoneSpaceTransforms.Num() != ReferencePose.Num() || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	FVoxelPoseInput_AF Input;
	GatherInput(DeltaTime, Input);

	TArray<FTransform> Target;
	if (UsesClips())
	{
		PoseFromClips(Input, Target);
	}
	else
	{
		FVoxelPoseResult_AF Pose;
		VoxelPose_AF::Build(Input, Pose);
		VoxelPose_AF::ToLocalTransforms(Body->GetSkinnedAsset()->GetRefSkeleton(), RefComponentRotations, Pose, Target);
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
	UpdateTrail();
}

void UVoxelAnimator_AF::UpdateWeaponOrientation()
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
		const FWeaponModel_AF& Model = WeaponModels[Index];
		const int32 BoneIndex = Body->GetBoneIndex(Model.Bone);
		if (!Weapon || BoneIndex == INDEX_NONE)
		{
			continue;
		}

		// Callisto's heavy blow: the halberd gives way to the rapier for the length of the swing.
		if (Model.Swap != EWeaponSwap_AF::Always)
		{
			const bool bHeavyNow = SwingDuration > 0.0f && bSwingHeavy;
			Weapon->SetVisibility(bWeaponsShown && bHeavyNow == (Model.Swap == EWeaponSwap_AF::OnlyInHeavy));
		}

		if (Model.bKeepUpright)
		{
			// Bone-relative rotation that cancels whatever the arm does.
			Weapon->SetRelativeRotation(Component[BoneIndex].Inverse() * RootRotation * Model.RestRotation.Quaternion() * VoxelAnimatorHelpers_AF::AxisFix(Model));
		}
		else if (VoxelPose_AF::HasHandWeapon(Style) && Model.Bone == VoxelPose_AF::Bones::HandR)
		{
			// During a swing (or a thrust) the weapon lines up with the arm, at rest it sits the carry way.
			const FQuat Carry = (VoxelPose_AF::CarryHand(Style) * RefComponentRotations[BoneIndex]).Inverse() * Model.RestRotation.Quaternion();
			Weapon->SetRelativeRotation(FQuat::Slerp(Carry, VoxelAnimatorHelpers_AF::SwordAlongArm, SwingWeight) * VoxelAnimatorHelpers_AF::AxisFix(Model));
		}
	}
}
