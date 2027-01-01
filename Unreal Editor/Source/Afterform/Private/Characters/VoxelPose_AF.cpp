#include "Characters/VoxelPose_AF.h"

#include "ReferenceSkeleton.h"

namespace VoxelPose_AF
{
	namespace Bones
	{
		const FName Root(TEXT("root"));
		const FName Pelvis(TEXT("pelvis"));
		const FName Spine01(TEXT("spine_01"));
		const FName Spine02(TEXT("spine_02"));
		const FName Neck(TEXT("neck_01"));
		const FName Head(TEXT("head"));
		const FName UpperArmL(TEXT("upperarm_l"));
		const FName LowerArmL(TEXT("lowerarm_l"));
		const FName HandL(TEXT("hand_l"));
		const FName UpperArmR(TEXT("upperarm_r"));
		const FName LowerArmR(TEXT("lowerarm_r"));
		const FName HandR(TEXT("hand_r"));
		const FName ThighL(TEXT("thigh_l"));
		const FName CalfL(TEXT("calf_l"));
		const FName FootL(TEXT("foot_l"));
		const FName ThighR(TEXT("thigh_r"));
		const FName CalfR(TEXT("calf_r"));
		const FName FootR(TEXT("foot_r"));
	}

	namespace
	{
		/** Model axes: X = the character's left, Y = forward, Z = up. */
		const FVector LeftAxis(1.0f, 0.0f, 0.0f);
		const FVector ForwardAxis(0.0f, 1.0f, 0.0f);
		const FVector UpAxis(0.0f, 0.0f, 1.0f);

		/** Angle of relaxed arms below the shoulder line (the model is authored in a T-pose). */
		constexpr float RelaxedArmAngle = 72.0f;

		/** Sword carry pose of the right arm. */
		constexpr float SwordCarryHang = 60.0f;
		constexpr float SwordCarrySwing = 25.0f;
		constexpr float SwordCarryElbow = 55.0f;

		/** Spear carry pose of the right arm: the hand at the hip, the forearm forward, the spear upright at the side. */
		constexpr float SpearCarryHang = 74.0f;
		constexpr float SpearCarrySwing = 8.0f;
		constexpr float SpearCarryElbow = 80.0f;

		/** Rotation of Degrees around Axis (right-hand rule on the model axes). */
		FQuat Turn(const FVector& Axis, float Degrees)
		{
			return FQuat(Axis, FMath::DegreesToRadians(Degrees));
		}

		/** Arm hanging Angle below the shoulder line, then swung forward (positive) or back. The T-pose left arm points +X. */
		FQuat HangingArm(bool bLeft, float Angle, float Swing)
		{
			return Turn(LeftAxis, Swing) * Turn(ForwardAxis, bLeft ? Angle : -Angle);
		}

		/** Arm pointing straight forward (from the T-pose), then pitched up (positive) or down. */
		FQuat ForwardArm(bool bLeft, float Pitch)
		{
			return Turn(LeftAxis, Pitch) * Turn(UpAxis, bLeft ? 90.0f : -90.0f);
		}

		/** Shield carry (Callisto): the left forearm across the front of the body. */
		FQuat ShieldCarry(float Swing = 0.0f)
		{
			return Turn(UpAxis, 20.0f) * HangingArm(true, 60.0f, 35.0f + Swing);
		}

		/** Rifle carry (Umas): Lefo continues the right forearm, forward and low across the body; the left hand under it. */
		FQuat RifleCarryRight(float Swing = 0.0f)
		{
			return Turn(UpAxis, -15.0f) * ForwardArm(false, -55.0f + Swing);
		}

		FQuat RifleCarryLeft(float Swing = 0.0f)
		{
			return Turn(UpAxis, 28.0f) * ForwardArm(true, -48.0f + Swing);
		}

		/** Elbows of the rifle carry. */
		constexpr float RifleCarryElbowRight = 35.0f;
		constexpr float RifleCarryElbowLeft = 30.0f;

		/** Smooth 0..1 ramp between Edge0 and Edge1. */
		float Ramp(float Edge0, float Edge1, float Value)
		{
			return FMath::SmoothStep(Edge0, Edge1, Value);
		}

		/**
		 * The timing of a blow over its progress 0..1: a short pull back (anticipation, below 0), a fast strike that
		 * overshoots a little (above 1) and settles. A heavy blow waits longer before it falls and lands harder.
		 */
		float StrikeCurve(float Alpha, bool bHeavy)
		{
			const float A = FMath::Clamp(Alpha, 0.0f, 1.0f);
			const float WindEnd = bHeavy ? 0.34f : 0.2f;
			const float HitEnd = WindEnd + (bHeavy ? 0.18f : 0.2f);
			const float Back = bHeavy ? 0.16f : 0.1f;
			const float Over = bHeavy ? 0.1f : 0.07f;
			if (A < WindEnd)
			{
				return -Back * Ramp(0.0f, WindEnd, A);
			}
			if (A < HitEnd)
			{
				const float T = (A - WindEnd) / (HitEnd - WindEnd);
				return FMath::Lerp(-Back, 1.0f + Over, 1.0f - FMath::Pow(1.0f - T, 3.0f));
			}
			return FMath::Lerp(1.0f + Over, 1.0f, Ramp(HitEnd, FMath::Min(HitEnd + 0.25f, 1.0f), A));
		}

		/** Sets both bones of an arm (forearm bent forward by Elbow degrees). */
		void SetArm(FVoxelPoseResult_AF& Out, bool bLeft, const FQuat& Upper, float Elbow = 0.0f)
		{
			Out.Rotations.Add(bLeft ? Bones::UpperArmL : Bones::UpperArmR, Upper);
			Out.Rotations.Add(bLeft ? Bones::LowerArmL : Bones::LowerArmR, Turn(LeftAxis, Elbow) * Upper);
		}

		/** Sets both bones of a leg: thigh swing and knee bend (positive = knee bends back). */
		void SetLeg(FVoxelPoseResult_AF& Out, bool bLeft, const FQuat& Thigh, float Knee)
		{
			Out.Rotations.Add(bLeft ? Bones::ThighL : Bones::ThighR, Thigh);
			Out.Rotations.Add(bLeft ? Bones::CalfL : Bones::CalfR, Turn(LeftAxis, -Knee) * Thigh);
		}

		/**
		 * Curls the fingers of one hand by Grip degrees (0 = open, 90 = fist). The curl is defined in the T-pose
		 * and then carried by the forearm, so the fingers follow the arm. bPointIndex keeps the index finger straight.
		 */
		void SetGrip(FVoxelPoseResult_AF& Out, bool bLeft, float Grip, bool bPointIndex = false)
		{
			const TCHAR* Side = bLeft ? TEXT("l") : TEXT("r");
			const FQuat Forearm = Out.Rotations.FindRef(bLeft ? Bones::LowerArmL : Bones::LowerArmR);
			const float Sign = bLeft ? 1.0f : -1.0f;

			static const TCHAR* Fingers[] = { TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky") };
			for (const TCHAR* Finger : Fingers)
			{
				const float Curl = (bPointIndex && FCString::Strcmp(Finger, TEXT("index")) == 0) ? 0.0f : Grip;
				Out.Rotations.Add(FName(FString::Printf(TEXT("%s_01_%s"), Finger, Side)), Forearm * Turn(ForwardAxis, Sign * Curl));
				Out.Rotations.Add(FName(FString::Printf(TEXT("%s_02_%s"), Finger, Side)), Forearm * Turn(ForwardAxis, Sign * Curl * 1.8f));
			}

			// The thumb points forward in the T-pose and folds down over the palm.
			Out.Rotations.Add(FName(FString::Printf(TEXT("thumb_01_%s"), Side)), Forearm * Turn(LeftAxis, -Grip * 0.5f));
			Out.Rotations.Add(FName(FString::Printf(TEXT("thumb_02_%s"), Side)), Forearm * Turn(LeftAxis, -Grip * 0.9f));
		}

		/** The rotation already set for a bone, or none (identity). */
		FQuat Existing(const FVoxelPoseResult_AF& Out, FName Bone)
		{
			const FQuat* Found = Out.Rotations.Find(Bone);
			return Found ? *Found : FQuat::Identity;
		}

		/** Adds Extra (in the model's axes) on top of a bone's current rotation. */
		void AddTurn(FVoxelPoseResult_AF& Out, FName Bone, const FQuat& Extra)
		{
			Out.Rotations.Add(Bone, Extra * Existing(Out, Bone));
		}

		/** Rises from 0 to 1 over [Rise0, Rise1] and falls back to 0 over [Fall0, Fall1]. */
		float Envelope(float Value, float Rise0, float Rise1, float Fall0, float Fall1)
		{
			return Ramp(Rise0, Rise1, Value) * (1.0f - Ramp(Fall0, Fall1, Value));
		}

		/** A quick dip at the start of a motion (the knees bend before a big move): 0 -> 1 -> 0 over [0, End]. */
		float StartDip(float Alpha, float End)
		{
			return FMath::Sin(FMath::Clamp(Alpha / End, 0.0f, 1.0f) * UE_PI);
		}

		/**
		 * Hero skill motions (GDD 18.2 / 18.3): each skill has a pose of its own that reads from far away. The sword blade
		 * follows the arm during these motions (UVoxelAnimator_AF::UpdateWeaponOrientation), the bow stays upright.
		 */
		void BuildMotion(const FVoxelPoseInput_AF& In, FVoxelPoseResult_AF& Out, float& GripLeft, float& GripRight, bool& bPointRight)
		{
			using namespace Bones;
			const float A = FMath::Clamp(In.MotionAlpha, 0.0f, 1.0f);
			const FName& Motion = In.Motion;

			// Resting in the Interworld (owner, 2026-11-12): the same four poses for every weapon style.
			if (Motion == VoxelClips_AF::HubSit)
			{
				// On a stone: the thighs level, the shins down, the hands on the knees, the back a little bent.
				const float Sit = Ramp(0.0f, 1.0f, A);
				SetLeg(Out, true, Turn(ForwardAxis, 7.0f * Sit) * Turn(LeftAxis, 86.0f * Sit), 86.0f * Sit);
				SetLeg(Out, false, Turn(ForwardAxis, -7.0f * Sit) * Turn(LeftAxis, 86.0f * Sit), 86.0f * Sit);
				// The angle is counted down from the shoulder line: 10 left the arms spread like the rest pose (owner, 2026-11-14).
				SetArm(Out, true, HangingArm(true, 68.0f, 34.0f * Sit), 46.0f * Sit);
				SetArm(Out, false, HangingArm(false, 68.0f, 34.0f * Sit), 46.0f * Sit);
				Out.Rotations.Add(Spine01, Turn(LeftAxis, -9.0f * Sit));
				Out.Rotations.Add(Spine02, Turn(LeftAxis, -7.0f * Sit));
				Out.Rotations.Add(Head, Turn(LeftAxis, -6.0f * Sit));
				Out.PelvisOffset = FVector(0.0f, 0.0f, -VoxelPose_AF::SitDrop * Sit);
				return;
			}
			if (Motion == VoxelClips_AF::HubKneel)
			{
				// On the right knee, the left foot ahead, the head bowed, the left forearm on the raised knee.
				const float Kneel = Ramp(0.0f, 1.0f, A);
				SetLeg(Out, true, Turn(LeftAxis, 84.0f * Kneel), 88.0f * Kneel);
				SetLeg(Out, false, Turn(LeftAxis, -4.0f * Kneel), 92.0f * Kneel);
				SetArm(Out, true, HangingArm(true, 62.0f, 46.0f * Kneel), 62.0f * Kneel);
				SetArm(Out, false, HangingArm(false, 80.0f, 6.0f * Kneel), 12.0f * Kneel);
				Out.Rotations.Add(Spine01, Turn(LeftAxis, -10.0f * Kneel));
				Out.Rotations.Add(Spine02, Turn(LeftAxis, -8.0f * Kneel));
				Out.Rotations.Add(Head, Turn(LeftAxis, -20.0f * Kneel));
				Out.PelvisOffset = FVector(0.0f, 0.0f, -VoxelPose_AF::KneelDrop * Kneel);
				return;
			}
			if (Motion == VoxelClips_AF::HubLean)
			{
				// The weight on one leg, the other crossed over it, the arms folded on the chest, the head turned aside.
				const float Lean = Ramp(0.0f, 1.0f, A);
				SetLeg(Out, true, Turn(ForwardAxis, -9.0f * Lean) * Turn(LeftAxis, 10.0f * Lean), 14.0f * Lean);
				SetLeg(Out, false, Turn(ForwardAxis, -3.0f * Lean), 0.0f);
				SetArm(Out, true, Turn(UpAxis, -52.0f * Lean) * ForwardArm(true, -34.0f), 96.0f * Lean);
				SetArm(Out, false, Turn(UpAxis, 52.0f * Lean) * ForwardArm(false, -40.0f), 96.0f * Lean);
				Out.Rotations.Add(Spine01, Turn(ForwardAxis, 4.0f * Lean) * Turn(LeftAxis, 5.0f * Lean));
				Out.Rotations.Add(Head, Turn(UpAxis, 28.0f * Lean) * Turn(LeftAxis, -4.0f * Lean));
				return;
			}
			if (Motion == VoxelClips_AF::HubWatch)
			{
				// Standing watch: the feet apart, the left hand over the eyes, the look far ahead and up.
				const float Watch = Ramp(0.0f, 1.0f, A);
				SetLeg(Out, true, Turn(ForwardAxis, 8.0f * Watch), 0.0f);
				SetLeg(Out, false, Turn(ForwardAxis, -8.0f * Watch), 0.0f);
				SetArm(Out, true, Turn(UpAxis, -30.0f * Watch) * ForwardArm(true, 62.0f * Watch), 118.0f * Watch);
				Out.Rotations.Add(Spine02, Turn(LeftAxis, 5.0f * Watch));
				Out.Rotations.Add(Head, Turn(LeftAxis, 12.0f * Watch));
				return;
			}

			if (In.Style == EVoxelPoseStyle_AF::Sword)
			{
				GripLeft = GripRight = 85.0f;
				if (Motion == VoxelClips_AF::SkillAnvil)
				{
					// Anvil Strike: crouch and lift Nesk over the head with both hands, leap with the knees tucked,
					// land in a lunge as the blade comes down along the line.
					const float Load = StartDip(A, 0.3f);
					const float Raise = Ramp(0.0f, 0.35f, A);
					const float Slam = Ramp(0.55f, 0.7f, A);
					const float Tuck = FMath::Sin(FMath::Clamp((A - 0.25f) / 0.45f, 0.0f, 1.0f) * UE_PI) * (1.0f - Slam);
					const float Pitch = FMath::Lerp(FMath::Lerp(-20.0f, 130.0f, Raise), -50.0f, Slam);
					SetArm(Out, false, ForwardArm(false, Pitch), 10.0f);
					SetArm(Out, true, Turn(UpAxis, 25.0f) * ForwardArm(true, Pitch), 25.0f);
					Out.Rotations.Add(Spine01, Turn(LeftAxis, FMath::Lerp(12.0f * Raise, -32.0f, Slam)));
					Out.Rotations.Add(Spine02, Turn(LeftAxis, FMath::Lerp(6.0f * Raise, -14.0f, Slam)));
					Out.Rotations.Add(Head, Turn(LeftAxis, 5.0f));
					SetLeg(Out, true, Turn(LeftAxis, 25.0f * Load + 35.0f * Tuck + 38.0f * Slam), 50.0f * Load + 60.0f * Tuck + 35.0f * Slam);
					SetLeg(Out, false, Turn(LeftAxis, 25.0f * Load + 20.0f * Tuck - 28.0f * Slam), 50.0f * Load + 60.0f * Tuck + 20.0f * Slam);
					Out.PelvisOffset = FVector(0.0f, 0.0f, -30.0f * Load - 45.0f * Slam);
					Out.RootOffset = FVector(0.0f, 0.0f, 70.0f * Tuck);
				}
				else if (Motion == VoxelClips_AF::SkillBridge)
				{
					// Stand on the Bridge: Nesk is planted point-down in front, both hands on the hilt, feet wide.
					const float Set = Ramp(0.0f, 0.7f, A);
					const float Plant = FMath::Sin(FMath::Clamp((A - 0.45f) / 0.55f, 0.0f, 1.0f) * UE_PI);
					SetArm(Out, false, FQuat::Slerp(HangingArm(false, SwordCarryHang, SwordCarrySwing), Turn(UpAxis, -12.0f) * ForwardArm(false, -58.0f), Set), 8.0f * Set);
					SetArm(Out, true, FQuat::Slerp(HangingArm(true, RelaxedArmAngle, 0.0f), Turn(UpAxis, 28.0f) * ForwardArm(true, -48.0f), Set), 25.0f * Set);
					SetLeg(Out, true, Turn(ForwardAxis, -14.0f * Set) * Turn(LeftAxis, 8.0f * Set), 22.0f * Set);
					SetLeg(Out, false, Turn(ForwardAxis, 14.0f * Set) * Turn(LeftAxis, -6.0f * Set), 22.0f * Set);
					Out.Rotations.Add(Spine01, Turn(LeftAxis, 4.0f * Set));
					Out.Rotations.Add(Spine02, Turn(LeftAxis, 6.0f * Set));
					Out.Rotations.Add(Head, Turn(LeftAxis, -6.0f * Set));
					Out.PelvisOffset = FVector(0.0f, 0.0f, -30.0f * Set - 15.0f * Plant);
				}
				else if (Motion == VoxelClips_AF::SkillSunder)
				{
					// Sundering: rise onto the toes with Nesk straight up, then drive it down into the ground in a deep squat.
					const float Rise = Ramp(0.0f, 0.45f, A);
					const float Drive = Ramp(0.5f, 0.64f, A);
					const float Pitch = FMath::Lerp(FMath::Lerp(-20.0f, 100.0f, Rise), -88.0f, Drive);
					SetArm(Out, false, Turn(UpAxis, -6.0f) * ForwardArm(false, Pitch), 6.0f);
					SetArm(Out, true, Turn(UpAxis, 22.0f) * ForwardArm(true, Pitch), 22.0f);
					Out.Rotations.Add(Spine01, Turn(LeftAxis, FMath::Lerp(10.0f * Rise, -34.0f, Drive)));
					Out.Rotations.Add(Spine02, Turn(LeftAxis, FMath::Lerp(8.0f * Rise, -18.0f, Drive)));
					Out.Rotations.Add(Head, Turn(LeftAxis, FMath::Lerp(15.0f * Rise, -10.0f, Drive)));
					SetLeg(Out, true, Turn(ForwardAxis, -12.0f * Drive) * Turn(LeftAxis, 42.0f * Drive), 78.0f * Drive);
					SetLeg(Out, false, Turn(ForwardAxis, 12.0f * Drive) * Turn(LeftAxis, 30.0f * Drive), 78.0f * Drive);
					Out.PelvisOffset = FVector(0.0f, 0.0f, -60.0f * Drive);
					Out.RootOffset = FVector(0.0f, 0.0f, 30.0f * Rise * (1.0f - Drive));
				}
				else if (Motion == VoxelClips_AF::Awaken)
				{
					// Grace of the Fall: a short dip, then Nesk raised to the sky in the right hand, the left fist at the chest.
					const float Dip = StartDip(A, 0.3f);
					const float Raise = Ramp(0.2f, 0.55f, A);
					SetArm(Out, false, FQuat::Slerp(HangingArm(false, SwordCarryHang, SwordCarrySwing), Turn(UpAxis, -8.0f) * ForwardArm(false, 95.0f), Raise), 0.0f);
					SetArm(Out, true, FQuat::Slerp(HangingArm(true, RelaxedArmAngle, 0.0f), Turn(UpAxis, 70.0f) * ForwardArm(true, -10.0f), Raise), 110.0f * Raise);
					Out.Rotations.Add(Spine01, Turn(LeftAxis, 10.0f * Raise));
					Out.Rotations.Add(Spine02, Turn(LeftAxis, 8.0f * Raise));
					Out.Rotations.Add(Head, Turn(LeftAxis, 25.0f * Raise));
					SetLeg(Out, true, Turn(ForwardAxis, -10.0f), 30.0f * Dip);
					SetLeg(Out, false, Turn(ForwardAxis, 10.0f), 30.0f * Dip);
					Out.PelvisOffset = FVector(0.0f, 0.0f, -30.0f * Dip);
					GripLeft = 95.0f;
				}
				else if (Motion == VoxelClips_AF::SkillStep)
				{
					// Grim Stride (Gark): he glides low with Trion trailing behind, whips it up over the shoulder and
					// brings it down at ~62% (the blow), then rises with the blade still in the ground.
					const float Glide = Ramp(0.0f, 0.2f, A) * (1.0f - Ramp(0.6f, 0.8f, A));
					const float Lift = Ramp(0.32f, 0.5f, A);
					const float Chop = Ramp(0.5f, 0.62f, A);
					const float Settle = Ramp(0.78f, 1.0f, A);
					FQuat Right = FQuat::Slerp(HangingArm(false, 38.0f, -60.0f), Turn(UpAxis, -10.0f) * ForwardArm(false, 135.0f), Lift);
					Right = FQuat::Slerp(Right, Turn(UpAxis, -6.0f) * ForwardArm(false, -48.0f), Chop);
					SetArm(Out, false, FQuat::Slerp(Right, HangingArm(false, SwordCarryHang, SwordCarrySwing), Settle), 12.0f);
					const FQuat LeftOnShaft = Turn(UpAxis, 26.0f) * ForwardArm(true, FMath::Lerp(130.0f, -48.0f, Chop));
					SetArm(Out, true, FQuat::Slerp(HangingArm(true, 55.0f, 30.0f * Glide), LeftOnShaft, Lift * (1.0f - Settle)), 25.0f);
					Out.Rotations.Add(Spine01, Turn(LeftAxis, -24.0f * Glide + FMath::Lerp(10.0f * Lift, -30.0f, Chop) * (1.0f - Settle)));
					Out.Rotations.Add(Spine02, Turn(UpAxis, -18.0f * Glide) * Turn(LeftAxis, -10.0f * Glide - 12.0f * Chop * (1.0f - Settle)));
					Out.Rotations.Add(Head, Turn(LeftAxis, 14.0f * Glide));
					SetLeg(Out, true, Turn(LeftAxis, 48.0f * Glide + 30.0f * Chop * (1.0f - Settle)), 55.0f * Glide + 30.0f * Chop * (1.0f - Settle));
					SetLeg(Out, false, Turn(LeftAxis, -38.0f * Glide - 20.0f * Chop * (1.0f - Settle)), 18.0f * Glide);
					Out.PelvisOffset = FVector(0.0f, 0.0f, -45.0f * Glide - 35.0f * Chop * (1.0f - Settle));
				}
				else if (Motion == VoxelClips_AF::SkillMask)
				{
					// The Mask of the Condemned (Gark): the free hand sweeps over his face like a mask, the head bows, then the
					// hand points at the condemned while Trion stays upright at his side.
					const float Cover = Envelope(A, 0.0f, 0.3f, 0.45f, 0.6f);
					const float Point = Ramp(0.45f, 0.62f, A) * (1.0f - Ramp(0.88f, 1.0f, A));
					const FQuat ToFace = Turn(UpAxis, -42.0f) * ForwardArm(true, 62.0f);
					const FQuat AtTarget = Turn(UpAxis, 8.0f) * ForwardArm(true, 8.0f);
					SetArm(Out, true, FQuat::Slerp(FQuat::Slerp(HangingArm(true, RelaxedArmAngle, 0.0f), ToFace, Cover), AtTarget, Point), 125.0f * Cover);
					SetArm(Out, false, HangingArm(false, SwordCarryHang, SwordCarrySwing - 10.0f), 20.0f);
					Out.Rotations.Add(Head, Turn(LeftAxis, -18.0f * Cover + 6.0f * Point));
					Out.Rotations.Add(Spine02, Turn(UpAxis, 10.0f * Point) * Turn(LeftAxis, -6.0f * Cover));
					SetLeg(Out, true, Turn(LeftAxis, 12.0f * Point), 10.0f * Point);
					SetLeg(Out, false, Turn(LeftAxis, -6.0f * Point), 4.0f);
					GripLeft = Cover > 0.4f ? 20.0f : 85.0f;
					bPointRight = false;
				}
				else if (Motion == VoxelClips_AF::AwakenSentence)
				{
					// The Last Sentence (Gark): Trion lifted level over the head in both hands like a law read aloud,
					// held, then lowered at arm's length to point at the condemned; the stance widens and sinks.
					const float Lift = Ramp(0.05f, 0.35f, A);
					const float Lower = Ramp(0.62f, 0.8f, A);
					const float Wide = Ramp(0.0f, 0.4f, A);
					const float Pitch = FMath::Lerp(FMath::Lerp(-20.0f, 108.0f, Lift), 5.0f, Lower);
					SetArm(Out, false, Turn(UpAxis, FMath::Lerp(-35.0f, -6.0f, Lower)) * ForwardArm(false, Pitch), FMath::Lerp(45.0f, 5.0f, Lower));
					SetArm(Out, true, Turn(UpAxis, FMath::Lerp(35.0f, 22.0f, Lower)) * ForwardArm(true, Pitch), FMath::Lerp(45.0f, 25.0f, Lower));
					Out.Rotations.Add(Spine01, Turn(LeftAxis, 8.0f * Lift * (1.0f - Lower) - 10.0f * Lower));
					Out.Rotations.Add(Spine02, Turn(LeftAxis, 10.0f * Lift * (1.0f - Lower)));
					Out.Rotations.Add(Head, Turn(LeftAxis, 20.0f * Lift * (1.0f - Lower) - 6.0f * Lower));
					SetLeg(Out, true, Turn(ForwardAxis, -14.0f * Wide) * Turn(LeftAxis, 10.0f * Lower), 26.0f * Wide);
					SetLeg(Out, false, Turn(ForwardAxis, 14.0f * Wide) * Turn(LeftAxis, -8.0f * Lower), 26.0f * Wide);
					Out.PelvisOffset = FVector(0.0f, 0.0f, -28.0f * Wide);
				}
				return;
			}

			if (In.Style == EVoxelPoseStyle_AF::Spear)
			{
				GripLeft = GripRight = 85.0f;
				if (Motion == VoxelClips_AF::SkillLunge)
				{
					// Ash Lunge: a short crouch, then a long low lunge with the spear driven straight ahead.
					const float Crouch = StartDip(A, 0.3f);
					const float Lunge = Ramp(0.15f, 0.35f, A) * (1.0f - Ramp(0.8f, 1.0f, A));
					SetArm(Out, false, Turn(UpAxis, -8.0f) * ForwardArm(false, -5.0f), 0.0f);
					SetArm(Out, true, Turn(UpAxis, 25.0f) * ForwardArm(true, -10.0f), 25.0f);
					SetLeg(Out, true, Turn(LeftAxis, 20.0f * Crouch + 55.0f * Lunge), 40.0f * Crouch + 55.0f * Lunge);
					SetLeg(Out, false, Turn(LeftAxis, 15.0f * Crouch - 40.0f * Lunge), 40.0f * Crouch + 5.0f * Lunge);
					Out.Rotations.Add(Spine01, Turn(LeftAxis, -22.0f * Lunge));
					Out.Rotations.Add(Spine02, Turn(LeftAxis, -10.0f * Lunge));
					Out.Rotations.Add(Head, Turn(LeftAxis, 10.0f * Lunge));
					Out.PelvisOffset = FVector(0.0f, 0.0f, -25.0f * Crouch - 55.0f * Lunge);
				}
				else if (Motion == VoxelClips_AF::SkillPlant)
				{
					// Hold the Line: Raito driven point-down into the ground ahead, both hands on the shaft, feet wide.
					const float Set = Ramp(0.0f, 0.6f, A);
					const float Bite = FMath::Sin(FMath::Clamp((A - 0.4f) / 0.6f, 0.0f, 1.0f) * UE_PI);
					SetArm(Out, false, FQuat::Slerp(HangingArm(false, SpearCarryHang, SpearCarrySwing), Turn(UpAxis, -5.0f) * ForwardArm(false, -35.0f), Set), 10.0f * Set);
					SetArm(Out, true, FQuat::Slerp(HangingArm(true, RelaxedArmAngle, 0.0f), Turn(UpAxis, 25.0f) * ForwardArm(true, -25.0f), Set), 35.0f * Set);
					SetLeg(Out, true, Turn(ForwardAxis, -12.0f * Set) * Turn(LeftAxis, 10.0f * Set), 20.0f * Set);
					SetLeg(Out, false, Turn(ForwardAxis, 12.0f * Set) * Turn(LeftAxis, -8.0f * Set), 20.0f * Set);
					Out.Rotations.Add(Spine01, Turn(LeftAxis, -6.0f * Set));
					Out.Rotations.Add(Spine02, Turn(LeftAxis, 4.0f * Set));
					Out.PelvisOffset = FVector(0.0f, 0.0f, -25.0f * Set - 15.0f * Bite);
				}
				else if (Motion == VoxelClips_AF::SkillThrow)
				{
					// Thrown Raito: the arm goes far back over the shoulder while the other points at the target, then the
					// spear leaves the hand (~45%) with a step forward; the hand opens.
					const float Back = Ramp(0.0f, 0.35f, A) * (1.0f - Ramp(0.38f, 0.48f, A));
					const float Throw = Ramp(0.38f, 0.48f, A) * (1.0f - Ramp(0.85f, 1.0f, A));
					FQuat Upper = FQuat::Slerp(HangingArm(false, SpearCarryHang, SpearCarrySwing), Turn(UpAxis, -20.0f) * ForwardArm(false, 115.0f), Back);
					Upper = FQuat::Slerp(Upper, Turn(UpAxis, -5.0f) * ForwardArm(false, 15.0f), Throw);
					SetArm(Out, false, Upper, 70.0f * Back);
					SetArm(Out, true, FQuat::Slerp(HangingArm(true, RelaxedArmAngle, 0.0f), Turn(UpAxis, 15.0f) * ForwardArm(true, 10.0f), FMath::Max(Back, Throw)), 10.0f);
					Out.Rotations.Add(Spine02, Turn(UpAxis, -25.0f * Back + 15.0f * Throw) * Turn(LeftAxis, 6.0f * Back - 10.0f * Throw));
					SetLeg(Out, true, Turn(LeftAxis, 25.0f * Throw), 15.0f * Throw);
					SetLeg(Out, false, Turn(LeftAxis, -15.0f * Throw), 5.0f * Throw);
					GripRight = A > 0.45f ? 10.0f : 85.0f;
				}
				else if (Motion == VoxelClips_AF::Awaken)
				{
					// Sky Pierce (2026-11-09, his own): a deep crouch, then he springs up with Raito held overhead in both
					// hands, point to the sky, one knee drawn up, the back arched; he lands back on both feet.
					const float Crouch = StartDip(A, 0.32f);
					const float Rise = Ramp(0.25f, 0.45f, A) * (1.0f - Ramp(0.8f, 1.0f, A));
					const float Reach = Ramp(0.22f, 0.42f, A);
					SetArm(Out, false, FQuat::Slerp(HangingArm(false, SpearCarryHang, SpearCarrySwing), Turn(UpAxis, -10.0f) * ForwardArm(false, 100.0f), Reach), 12.0f * Reach);
					SetArm(Out, true, FQuat::Slerp(HangingArm(true, RelaxedArmAngle, 0.0f), Turn(UpAxis, 14.0f) * ForwardArm(true, 100.0f), Reach), 25.0f * Reach);
					Out.Rotations.Add(Spine01, Turn(LeftAxis, 14.0f * Rise - 10.0f * Crouch));
					Out.Rotations.Add(Spine02, Turn(LeftAxis, 12.0f * Rise));
					Out.Rotations.Add(Head, Turn(LeftAxis, 32.0f * Reach));
					SetLeg(Out, true, Turn(LeftAxis, 30.0f * Crouch + 55.0f * Rise), 55.0f * Crouch + 80.0f * Rise);
					SetLeg(Out, false, Turn(LeftAxis, 25.0f * Crouch - 10.0f * Rise), 55.0f * Crouch + 10.0f * Rise);
					Out.PelvisOffset = FVector(0.0f, 0.0f, -50.0f * Crouch);
					Out.RootOffset = FVector(0.0f, 0.0f, 90.0f * Rise);
				}
				return;
			}

			if (In.Style == EVoxelPoseStyle_AF::Hybrid)
			{
				GripLeft = GripRight = 85.0f;
				if (Motion == VoxelClips_AF::SkillServo)
				{
					// Servo Step: low and fast, the saber trailing behind, the blaster arm forward.
					const float Lean = Ramp(0.0f, 0.25f, A) * (1.0f - Ramp(0.75f, 1.0f, A));
					SetArm(Out, false, HangingArm(false, 40.0f, -50.0f * Lean), 20.0f);
					SetArm(Out, true, Turn(UpAxis, 6.0f) * ForwardArm(true, -15.0f), 30.0f);
					Out.Rotations.Add(Spine01, Turn(LeftAxis, -28.0f * Lean));
					Out.Rotations.Add(Spine02, Turn(LeftAxis, -12.0f * Lean));
					Out.Rotations.Add(Head, Turn(LeftAxis, 18.0f * Lean));
					SetLeg(Out, true, Turn(LeftAxis, 45.0f * Lean), 70.0f * Lean);
					SetLeg(Out, false, Turn(LeftAxis, -35.0f * Lean), 30.0f * Lean);
					Out.PelvisOffset = FVector(0.0f, 0.0f, -45.0f * Lean);
				}
				else if (Motion == VoxelClips_AF::SkillScan)
				{
					// True Line: the left hand to the head (the cells compute), then a sweep across the front.
					const float Compute = Ramp(0.0f, 0.3f, A) * (1.0f - Ramp(0.4f, 0.55f, A));
					const float Sweep = Ramp(0.45f, 0.9f, A);
					const FQuat ToHead = Turn(UpAxis, -40.0f) * ForwardArm(true, 55.0f);
					const FQuat Across = Turn(UpAxis, FMath::Lerp(40.0f, -35.0f, Sweep)) * ForwardArm(true, 10.0f);
					SetArm(Out, true, FQuat::Slerp(FQuat::Slerp(HangingArm(true, 68.0f, 15.0f), ToHead, Compute), Across, Ramp(0.4f, 0.55f, A)), 130.0f * Compute);
					SetArm(Out, false, HangingArm(false, SwordCarryHang, SwordCarrySwing), SwordCarryElbow);
					Out.Rotations.Add(Head, Turn(UpAxis, FMath::Lerp(25.0f, -20.0f, Sweep) * Ramp(0.4f, 0.55f, A)) * Turn(LeftAxis, -8.0f * Compute));
					Out.Rotations.Add(Spine02, Turn(UpAxis, FMath::Lerp(15.0f, -12.0f, Sweep) * Ramp(0.4f, 0.55f, A)));
					GripLeft = Compute > 0.5f ? 30.0f : 85.0f;
				}
				else if (Motion == VoxelClips_AF::Awaken)
				{
					// Shell Overload (2026-11-09, his own): he curls in over the core, then bursts open: both arms thrown
					// wide and back, the chest pushed out, the head back, the knees bent as the shell vents.
					const float Curl = Envelope(A, 0.0f, 0.22f, 0.3f, 0.4f);
					const float Burst = Ramp(0.32f, 0.45f, A);
					const float Shake = FMath::Sin(A * 60.0f) * 2.0f * Burst * (1.0f - Ramp(0.85f, 1.0f, A));
					SetArm(Out, false, FQuat::Slerp(Turn(UpAxis, 50.0f) * ForwardArm(false, 10.0f), HangingArm(false, -15.0f, -30.0f), Burst), 100.0f * Curl);
					SetArm(Out, true, FQuat::Slerp(Turn(UpAxis, -50.0f) * ForwardArm(true, 10.0f), HangingArm(true, -15.0f, -30.0f), Burst), 100.0f * Curl);
					Out.Rotations.Add(Spine01, Turn(LeftAxis, -18.0f * Curl + 12.0f * Burst + Shake));
					Out.Rotations.Add(Spine02, Turn(LeftAxis, -14.0f * Curl + 10.0f * Burst));
					Out.Rotations.Add(Head, Turn(LeftAxis, -15.0f * Curl + 28.0f * Burst));
					SetLeg(Out, true, Turn(ForwardAxis, -12.0f * Burst) * Turn(LeftAxis, 18.0f * Curl), 40.0f * Curl + 30.0f * Burst);
					SetLeg(Out, false, Turn(ForwardAxis, 12.0f * Burst) * Turn(LeftAxis, 18.0f * Curl), 40.0f * Curl + 30.0f * Burst);
					Out.PelvisOffset = FVector(0.0f, 0.0f, -35.0f * Curl - 25.0f * Burst);
					GripLeft = GripRight = FMath::Lerp(85.0f, 40.0f, Burst);
				}
				else if (Motion == VoxelClips_AF::SkillSwitch)
				{
					// The protocol switch: the saber arm crosses the chest while the blaster arm swings out and back, a sharp
					// twist of the shoulders, then both settle into the other mode's carry.
					const float Cross = Envelope(A, 0.0f, 0.35f, 0.55f, 0.9f);
					SetArm(Out, false, FQuat::Slerp(HangingArm(false, SwordCarryHang, SwordCarrySwing), Turn(UpAxis, 62.0f) * ForwardArm(false, 25.0f), Cross), 95.0f * Cross + SwordCarryElbow * (1.0f - Cross));
					SetArm(Out, true, FQuat::Slerp(HangingArm(true, 68.0f, 15.0f), HangingArm(true, 85.0f, -35.0f), Cross), 30.0f);
					Out.Rotations.Add(Spine02, Turn(UpAxis, 22.0f * Cross));
					Out.Rotations.Add(Head, Turn(UpAxis, -12.0f * Cross));
					SetLeg(Out, true, Turn(LeftAxis, 6.0f * Cross), 12.0f * Cross);
					SetLeg(Out, false, Turn(LeftAxis, -4.0f * Cross), 12.0f * Cross);
					Out.PelvisOffset = FVector(0.0f, 0.0f, -12.0f * Cross);
				}
				return;
			}

			if (In.Style == EVoxelPoseStyle_AF::Akimbo)
			{
				GripLeft = GripRight = 85.0f;
				if (Motion == VoxelClips_AF::SkillJet)
				{
					// Sessil's jet: knees tucked, the arms out to the sides for balance, pistols still in hand.
					const float Tuck = FMath::Sin(A * UE_PI);
					SetLeg(Out, true, Turn(LeftAxis, 50.0f * Tuck), 80.0f * Tuck);
					SetLeg(Out, false, Turn(LeftAxis, 35.0f * Tuck), 90.0f * Tuck);
					SetArm(Out, true, HangingArm(true, FMath::Lerp(62.0f, 25.0f, Tuck), 10.0f), 20.0f);
					SetArm(Out, false, HangingArm(false, FMath::Lerp(62.0f, 25.0f, Tuck), 10.0f), 20.0f);
					Out.Rotations.Add(Spine01, Turn(LeftAxis, 8.0f * Tuck));
				}
				else if (Motion == VoxelClips_AF::SkillFan)
				{
					// Crossfire: the pistols start crossed in front and sweep wide apart, firing all the way.
					const float Spread = Ramp(0.1f, 0.6f, A) * (1.0f - Ramp(0.85f, 1.0f, A));
					const float Kick = FMath::Abs(FMath::Sin(A * 30.0f)) * 8.0f * Spread;
					SetArm(Out, true, Turn(UpAxis, FMath::Lerp(-25.0f, 50.0f, Spread)) * ForwardArm(true, Kick), 8.0f);
					SetArm(Out, false, Turn(UpAxis, FMath::Lerp(25.0f, -50.0f, Spread)) * ForwardArm(false, Kick), 8.0f);
					Out.Rotations.Add(Spine02, Turn(LeftAxis, 6.0f * Spread));
					SetLeg(Out, true, Turn(ForwardAxis, -12.0f * Spread), 20.0f * Spread);
					SetLeg(Out, false, Turn(ForwardAxis, 12.0f * Spread), 20.0f * Spread);
					Out.PelvisOffset = FVector(0.0f, 0.0f, -20.0f * Spread);
				}
				else if (Motion == VoxelClips_AF::SkillBurst)
				{
					// Amber Burst: both arms locked forward, a rapid hammering recoil, the body braced back.
					const float Hold = Ramp(0.0f, 0.15f, A) * (1.0f - Ramp(0.9f, 1.0f, A));
					const float Recoil = FMath::Abs(FMath::Sin(A * 40.0f)) * 10.0f * Hold;
					SetArm(Out, true, Turn(UpAxis, 6.0f) * ForwardArm(true, Recoil), 5.0f);
					SetArm(Out, false, Turn(UpAxis, -6.0f) * ForwardArm(false, Recoil), 5.0f);
					Out.Rotations.Add(Spine02, Turn(LeftAxis, 6.0f * Hold + Recoil * 0.3f));
					SetLeg(Out, true, Turn(LeftAxis, 18.0f * Hold), 20.0f * Hold);
					SetLeg(Out, false, Turn(LeftAxis, -15.0f * Hold), 10.0f * Hold);
					Out.PelvisOffset = FVector(0.0f, 0.0f, -20.0f * Hold);
				}
				else if (Motion == VoxelClips_AF::Awaken)
				{
					// Amber Rain: a crouch, then the arms spread up in a V, pistols to the sky, the knees drawn up.
					const float Dip = StartDip(A, 0.3f);
					const float Rise = Ramp(0.25f, 0.6f, A);
					SetArm(Out, true, Turn(UpAxis, -35.0f * Rise) * ForwardArm(true, 60.0f * Rise), 10.0f);
					SetArm(Out, false, Turn(UpAxis, 35.0f * Rise) * ForwardArm(false, 60.0f * Rise), 10.0f);
					Out.Rotations.Add(Head, Turn(LeftAxis, 25.0f * Rise));
					SetLeg(Out, true, Turn(LeftAxis, 40.0f * Rise), 30.0f * Dip + 70.0f * Rise);
					SetLeg(Out, false, Turn(LeftAxis, 20.0f * Rise), 30.0f * Dip + 80.0f * Rise);
					Out.PelvisOffset = FVector(0.0f, 0.0f, -30.0f * Dip);
				}
				return;
			}

			if (In.Style == EVoxelPoseStyle_AF::Thrower)
			{
				GripRight = 85.0f;
				GripLeft = 40.0f;
				if (Motion == VoxelClips_AF::SkillSpring)
				{
					// Jack-in-the-box: a crouch on the box, then thrown up and back with the knees tucked, arms flung up.
					const float Load = StartDip(A, 0.25f);
					const float Tuck = FMath::Sin(FMath::Clamp((A - 0.2f) / 0.7f, 0.0f, 1.0f) * UE_PI);
					SetArm(Out, true, HangingArm(true, FMath::Lerp(72.0f, 5.0f, Tuck), -25.0f * Tuck), 20.0f);
					SetArm(Out, false, HangingArm(false, FMath::Lerp(72.0f, 5.0f, Tuck), -25.0f * Tuck), 20.0f);
					SetLeg(Out, true, Turn(LeftAxis, 30.0f * Load + 60.0f * Tuck), 60.0f * Load + 90.0f * Tuck);
					SetLeg(Out, false, Turn(LeftAxis, 30.0f * Load + 45.0f * Tuck), 60.0f * Load + 100.0f * Tuck);
					Out.Rotations.Add(Spine01, Turn(LeftAxis, 18.0f * Tuck));
					Out.Rotations.Add(Head, Turn(LeftAxis, 20.0f * Tuck));
					Out.PelvisOffset = FVector(0.0f, 0.0f, -50.0f * Load);
					Out.RootOffset = FVector(0.0f, 0.0f, 60.0f * Tuck);
				}
				else if (Motion == VoxelClips_AF::SkillGift)
				{
					// Wrong Gift: an underhand toss of the doll, then a mocking bow, the left hand across the chest.
					const float Toss = Ramp(0.1f, 0.4f, A);
					const float Bow = Ramp(0.5f, 0.75f, A) * (1.0f - Ramp(0.9f, 1.0f, A));
					SetArm(Out, false, FQuat::Slerp(HangingArm(false, 72.0f, -40.0f), Turn(UpAxis, -5.0f) * ForwardArm(false, 35.0f), Toss), 10.0f);
					SetArm(Out, true, Turn(UpAxis, 60.0f * Bow) * HangingArm(true, FMath::Lerp(80.0f, 60.0f, Bow), 40.0f * Bow), 100.0f * Bow);
					Out.Rotations.Add(Spine01, Turn(LeftAxis, -30.0f * Bow));
					Out.Rotations.Add(Head, Turn(LeftAxis, -15.0f * Bow));
					SetLeg(Out, false, Turn(LeftAxis, -20.0f * Bow), 10.0f * Bow);
					GripRight = A > 0.3f ? 10.0f : 85.0f;
				}
				else if (Motion == VoxelClips_AF::SkillTarget)
				{
					// Target Error: a theatrical point at the victim, the other fist on the hip, a lean into it.
					const float Point = Ramp(0.1f, 0.35f, A) * (1.0f - Ramp(0.85f, 1.0f, A));
					SetArm(Out, false, FQuat::Slerp(HangingArm(false, 55.0f, 30.0f), Turn(UpAxis, -4.0f) * ForwardArm(false, 25.0f), Point), 0.0f);
					SetArm(Out, true, HangingArm(true, FMath::Lerp(80.0f, 45.0f, Point), -30.0f * Point), 110.0f * Point);
					Out.Rotations.Add(Spine02, Turn(UpAxis, 12.0f * Point) * Turn(LeftAxis, -8.0f * Point));
					Out.Rotations.Add(Head, Turn(UpAxis, 8.0f * Point));
					SetLeg(Out, false, Turn(LeftAxis, 20.0f * Point), 15.0f * Point);
					GripRight = 85.0f;
					bPointRight = Point > 0.3f;
				}
				else if (Motion == VoxelClips_AF::Awaken)
				{
					// Final Joke: a deep jester's bow, then the arms thrown wide to the sky, the head back.
					const float Bow = Envelope(A, 0.0f, 0.3f, 0.4f, 0.6f);
					const float Rise = Ramp(0.5f, 0.8f, A);
					SetArm(Out, true, HangingArm(true, FMath::Lerp(FMath::Lerp(80.0f, 85.0f, Bow), 10.0f, Rise), 30.0f * Bow + 15.0f * Rise), 10.0f);
					SetArm(Out, false, HangingArm(false, FMath::Lerp(FMath::Lerp(55.0f, 85.0f, Bow), 10.0f, Rise), 30.0f * Bow + 15.0f * Rise), 10.0f);
					Out.Rotations.Add(Spine01, Turn(LeftAxis, -40.0f * Bow + 10.0f * Rise));
					Out.Rotations.Add(Head, Turn(LeftAxis, -15.0f * Bow + 25.0f * Rise));
					SetLeg(Out, false, Turn(LeftAxis, -20.0f * Bow), 15.0f * Bow);
				}
				return;
			}

			if (In.Style == EVoxelPoseStyle_AF::Commander)
			{
				GripLeft = GripRight = 85.0f;
				const FQuat Carry = HangingArm(false, SpearCarryHang, SpearCarrySwing);
				if (Motion == VoxelClips_AF::SkillPoint)
				{
					// Order Target: the halberd levelled at the enemy, the head turned to the team.
					const float Point = Ramp(0.05f, 0.3f, A) * (1.0f - Ramp(0.85f, 1.0f, A));
					SetArm(Out, false, FQuat::Slerp(Carry, Turn(UpAxis, -5.0f) * ForwardArm(false, 8.0f), Point), SpearCarryElbow * (1.0f - Point));
					SetArm(Out, true, ShieldCarry(), 85.0f);
					Out.Rotations.Add(Spine02, Turn(UpAxis, 10.0f * Point) * Turn(LeftAxis, 6.0f * Point));
					Out.Rotations.Add(Head, Turn(UpAxis, -18.0f * Point));
					SetLeg(Out, true, Turn(LeftAxis, 14.0f * Point), 8.0f * Point);
				}
				else if (Motion == VoxelClips_AF::SkillBanner)
				{
					// Morf: pulled from the back with the right hand, then driven down into the ground in front.
					const float Reach = Ramp(0.0f, 0.3f, A) * (1.0f - Ramp(0.35f, 0.5f, A));
					const float Drive = Ramp(0.4f, 0.6f, A) * (1.0f - Ramp(0.9f, 1.0f, A));
					FQuat Upper = FQuat::Slerp(Carry, Turn(UpAxis, 10.0f) * ForwardArm(false, 150.0f), Reach);
					Upper = FQuat::Slerp(Upper, Turn(UpAxis, -5.0f) * ForwardArm(false, -40.0f), Drive);
					SetArm(Out, false, Upper, 60.0f * Reach);
					SetArm(Out, true, ShieldCarry(), 85.0f);
					Out.Rotations.Add(Spine01, Turn(LeftAxis, 10.0f * Reach - 24.0f * Drive));
					SetLeg(Out, true, Turn(LeftAxis, 30.0f * Drive), 40.0f * Drive);
					SetLeg(Out, false, Turn(LeftAxis, -10.0f * Drive), 30.0f * Drive);
					Out.PelvisOffset = FVector(0.0f, 0.0f, -40.0f * Drive);
				}
				else if (Motion == VoxelClips_AF::SkillOrder)
				{
					// An order: the shield arm flung up and forward, the chest open, the halberd grounded.
					const float Call = Ramp(0.05f, 0.3f, A) * (1.0f - Ramp(0.85f, 1.0f, A));
					SetArm(Out, true, FQuat::Slerp(ShieldCarry(), Turn(UpAxis, -8.0f) * ForwardArm(true, 65.0f), Call), 85.0f * (1.0f - Call));
					SetArm(Out, false, Carry, SpearCarryElbow);
					Out.Rotations.Add(Spine02, Turn(LeftAxis, 10.0f * Call));
					Out.Rotations.Add(Head, Turn(LeftAxis, 14.0f * Call));
				}
				else if (Motion == VoxelClips_AF::Awaken)
				{
					// Archive of War: a dip, then the halberd raised high, the shield out to the side.
					const float Dip = StartDip(A, 0.3f);
					const float Raise = Ramp(0.2f, 0.55f, A);
					SetArm(Out, false, FQuat::Slerp(Carry, Turn(UpAxis, -8.0f) * ForwardArm(false, 95.0f), Raise), 0.0f);
					SetArm(Out, true, FQuat::Slerp(ShieldCarry(), HangingArm(true, 25.0f, 15.0f), Raise), 20.0f);
					Out.Rotations.Add(Spine01, Turn(LeftAxis, 10.0f * Raise));
					Out.Rotations.Add(Head, Turn(LeftAxis, 22.0f * Raise));
					SetLeg(Out, true, Turn(ForwardAxis, -10.0f), 30.0f * Dip);
					SetLeg(Out, false, Turn(ForwardAxis, 10.0f), 30.0f * Dip);
					Out.PelvisOffset = FVector(0.0f, 0.0f, -30.0f * Dip);
				}
				return;
			}

			if (In.Style == EVoxelPoseStyle_AF::Staff)
			{
				GripLeft = GripRight = 85.0f;
				const FQuat Carry = HangingArm(false, SpearCarryHang, SpearCarrySwing);
				const FQuat Free = HangingArm(true, RelaxedArmAngle, 0.0f);
				if (Motion == VoxelClips_AF::SkillUnroll)
				{
					// The carpet: the free hand reaches back to the pack, then sweeps forward, a step behind it.
					const float Reach = Ramp(0.0f, 0.3f, A) * (1.0f - Ramp(0.35f, 0.5f, A));
					const float Sweep = Ramp(0.4f, 0.6f, A) * (1.0f - Ramp(0.9f, 1.0f, A));
					FQuat Upper = FQuat::Slerp(Free, Turn(UpAxis, 10.0f) * HangingArm(true, 45.0f, -50.0f), Reach);
					Upper = FQuat::Slerp(Upper, Turn(UpAxis, 4.0f) * ForwardArm(true, -25.0f), Sweep);
					SetArm(Out, true, Upper, 40.0f * Reach);
					SetArm(Out, false, Carry, SpearCarryElbow);
					Out.Rotations.Add(Spine01, Turn(LeftAxis, -16.0f * Sweep));
					SetLeg(Out, true, Turn(LeftAxis, 26.0f * Sweep), 26.0f * Sweep);
					Out.PelvisOffset = FVector(0.0f, 0.0f, -30.0f * Sweep);
					GripLeft = 15.0f;
				}
				else if (Motion == VoxelClips_AF::SkillSeal)
				{
					// The seal: Nori lifted, then set down upright on the ground before him with both hands.
					const float Lift = Ramp(0.0f, 0.3f, A) * (1.0f - Ramp(0.35f, 0.5f, A));
					const float Set = Ramp(0.4f, 0.6f, A) * (1.0f - Ramp(0.9f, 1.0f, A));
					SetArm(Out, false, FQuat::Slerp(FQuat::Slerp(Carry, Turn(UpAxis, -6.0f) * ForwardArm(false, 45.0f), Lift), Turn(UpAxis, -5.0f) * ForwardArm(false, -35.0f), Set), 10.0f);
					SetArm(Out, true, FQuat::Slerp(Free, Turn(UpAxis, 25.0f) * ForwardArm(true, -25.0f), FMath::Max(Lift, Set)), 35.0f);
					Out.Rotations.Add(Spine01, Turn(LeftAxis, 6.0f * Lift - 8.0f * Set));
					SetLeg(Out, true, Turn(ForwardAxis, -12.0f * Set) * Turn(LeftAxis, 10.0f * Set), 20.0f * Set);
					SetLeg(Out, false, Turn(ForwardAxis, 12.0f * Set) * Turn(LeftAxis, -8.0f * Set), 20.0f * Set);
					Out.PelvisOffset = FVector(0.0f, 0.0f, -30.0f * Set);
				}
				else if (Motion == VoxelClips_AF::SkillCancel)
				{
					// The cancel: the free palm thrust forward, as if stopping a hand in the air.
					const float Stop = Ramp(0.05f, 0.25f, A) * (1.0f - Ramp(0.85f, 1.0f, A));
					SetArm(Out, true, FQuat::Slerp(Free, Turn(UpAxis, 8.0f) * ForwardArm(true, 18.0f), Stop), 0.0f);
					SetArm(Out, false, Carry, SpearCarryElbow);
					Out.Rotations.Add(Spine02, Turn(UpAxis, -10.0f * Stop));
					SetLeg(Out, true, Turn(LeftAxis, 12.0f * Stop), 8.0f * Stop);
					GripLeft = 5.0f;
				}
				else if (Motion == VoxelClips_AF::SkillRefill)
				{
					const float Drink = Envelope(A, 0.15f, 0.35f, 0.55f, 0.8f);
					SetArm(Out, true, FQuat::Slerp(Free, Turn(UpAxis, -18.0f) * ForwardArm(true, 58.0f), Drink), 92.0f * Drink);
					SetArm(Out, false, Carry, SpearCarryElbow);
					Out.Rotations.Add(Head, Turn(LeftAxis, -14.0f * Drink));
					Out.Rotations.Add(Spine02, Turn(LeftAxis, -6.0f * Drink));
					GripLeft = 55.0f;
				}
				else if (Motion == VoxelClips_AF::SkillSmallAnomalies)
				{
					const float Gather = Ramp(0.0f, 0.3f, A) * (1.0f - Ramp(0.35f, 0.5f, A));
					const float Send = Ramp(0.45f, 0.65f, A) * (1.0f - Ramp(0.88f, 1.0f, A));
					SetArm(Out, true, FQuat::Slerp(FQuat::Slerp(Free, Turn(UpAxis, 28.0f) * ForwardArm(true, 15.0f), Gather), Turn(UpAxis, 32.0f) * ForwardArm(true, 12.0f), Send), 15.0f);
					SetArm(Out, false, FQuat::Slerp(FQuat::Slerp(Carry, Turn(UpAxis, -24.0f) * ForwardArm(false, 18.0f), Gather), Turn(UpAxis, -30.0f) * ForwardArm(false, 12.0f), Send), 15.0f);
					Out.Rotations.Add(Spine02, Turn(LeftAxis, 8.0f * Gather - 10.0f * Send));
					SetLeg(Out, true, Turn(ForwardAxis, -8.0f * Send) * Turn(LeftAxis, 12.0f * Send), 18.0f * Send);
					SetLeg(Out, false, Turn(ForwardAxis, 8.0f * Send) * Turn(LeftAxis, -8.0f * Send), 14.0f * Send);
					GripLeft = GripRight = 20.0f;
				}
				else if (Motion == VoxelClips_AF::Awaken)
				{
					const float Dip = StartDip(A, 0.3f);
					const float Send = Ramp(0.2f, 0.55f, A);
					SetArm(Out, false, FQuat::Slerp(Carry, Turn(UpAxis, -38.0f) * ForwardArm(false, 48.0f), Send), 20.0f);
					SetArm(Out, true, FQuat::Slerp(Free, Turn(UpAxis, 38.0f) * ForwardArm(true, 48.0f), Send), 20.0f);
					Out.Rotations.Add(Spine01, Turn(LeftAxis, 10.0f * Send));
					Out.Rotations.Add(Head, Turn(LeftAxis, 22.0f * Send));
					SetLeg(Out, true, Turn(ForwardAxis, -10.0f), 30.0f * Dip);
					SetLeg(Out, false, Turn(ForwardAxis, 10.0f), 30.0f * Dip);
					Out.PelvisOffset = FVector(0.0f, 0.0f, -30.0f * Dip);
					GripLeft = GripRight = 18.0f;
				}
				return;
			}

			if (In.Style == EVoxelPoseStyle_AF::MechArm)
			{
				GripLeft = 85.0f;
				const FQuat Carry = HangingArm(true, 62.0f, 18.0f);
				if (Motion == VoxelClips_AF::SkillCharge)
				{
					// Command Dash: the body low behind the great fist, driven straight ahead.
					const float Lean = Ramp(0.0f, 0.25f, A) * (1.0f - Ramp(0.75f, 1.0f, A));
					SetArm(Out, true, FQuat::Slerp(Carry, Turn(UpAxis, 6.0f) * ForwardArm(true, -4.0f), Lean), 15.0f * (1.0f - Lean));
					Out.Rotations.Add(Spine01, Turn(LeftAxis, -26.0f * Lean));
					Out.Rotations.Add(Spine02, Turn(LeftAxis, -12.0f * Lean));
					Out.Rotations.Add(Head, Turn(LeftAxis, 16.0f * Lean));
					SetLeg(Out, true, Turn(LeftAxis, 42.0f * Lean), 60.0f * Lean);
					SetLeg(Out, false, Turn(LeftAxis, -34.0f * Lean), 26.0f * Lean);
					Out.PelvisOffset = FVector(0.0f, 0.0f, -50.0f * Lean);
				}
				else if (Motion == VoxelClips_AF::SkillRaise)
				{
					// The Pointing Arm: Toria raised straight up, one finger out, the feet planted (it stays until he lowers it).
					const float Raise = Ramp(0.0f, 0.8f, A);
					SetArm(Out, true, FQuat::Slerp(Carry, Turn(UpAxis, 4.0f) * ForwardArm(true, 105.0f), Raise), 0.0f);
					Out.Rotations.Add(Spine01, Turn(LeftAxis, 6.0f * Raise));
					Out.Rotations.Add(Head, Turn(LeftAxis, 18.0f * Raise));
					GripLeft = FMath::Lerp(85.0f, 55.0f, Raise);
				}
				else if (Motion == VoxelClips_AF::SkillPalm)
				{
					// Rift Palm: the hand drawn far back and up, then the open palm driven down and ahead in a deep lunge.
					const float Back = Ramp(0.0f, 0.4f, A) * (1.0f - Ramp(0.42f, 0.52f, A));
					const float Drive = Ramp(0.42f, 0.54f, A) * (1.0f - Ramp(0.85f, 1.0f, A));
					FQuat Upper = FQuat::Slerp(Carry, Turn(UpAxis, -25.0f) * ForwardArm(true, 125.0f), Back);
					Upper = FQuat::Slerp(Upper, Turn(UpAxis, 6.0f) * ForwardArm(true, -32.0f), Drive);
					SetArm(Out, true, Upper, 60.0f * Back);
					Out.Rotations.Add(Spine01, Turn(LeftAxis, 8.0f * Back - 28.0f * Drive));
					Out.Rotations.Add(Spine02, Turn(UpAxis, 22.0f * Back - 10.0f * Drive) * Turn(LeftAxis, -10.0f * Drive));
					SetLeg(Out, true, Turn(LeftAxis, 36.0f * Drive), 48.0f * Drive);
					SetLeg(Out, false, Turn(LeftAxis, -22.0f * Drive), 14.0f * Drive);
					Out.PelvisOffset = FVector(0.0f, 0.0f, -55.0f * Drive);
					GripLeft = 8.0f;
				}
				else if (Motion == VoxelClips_AF::Awaken)
				{
					// Rift Command: a dip, then Toria driven into the ground beside him, the head up.
					const float Dip = StartDip(A, 0.3f);
					const float Drive = Ramp(0.25f, 0.5f, A);
					SetArm(Out, true, FQuat::Slerp(Turn(UpAxis, -10.0f) * ForwardArm(true, 95.0f), HangingArm(true, 72.0f, 25.0f), Drive), 0.0f);
					Out.Rotations.Add(Spine01, Turn(LeftAxis, -14.0f * Drive) * Turn(ForwardAxis, 10.0f * Drive));
					Out.Rotations.Add(Head, Turn(LeftAxis, 20.0f * Drive));
					SetLeg(Out, true, Turn(ForwardAxis, -12.0f), 30.0f * Dip + 25.0f * Drive);
					SetLeg(Out, false, Turn(ForwardAxis, 12.0f), 30.0f * Dip + 25.0f * Drive);
					Out.PelvisOffset = FVector(0.0f, 0.0f, -30.0f * Dip - 30.0f * Drive);
				}
				return;
			}

			if (In.Style == EVoxelPoseStyle_AF::Censer)
			{
				GripLeft = GripRight = 80.0f;
				const FQuat CarryRight = HangingArm(false, 55.0f, 25.0f);
				const FQuat CarryLeft = HangingArm(true, 65.0f, 15.0f);
				if (Motion == VoxelClips_AF::SkillToll)
				{
					// Ashen Toll: the bell lifted high and shaken, the head bowed.
					const float Lift = Ramp(0.05f, 0.3f, A) * (1.0f - Ramp(0.85f, 1.0f, A));
					const float Shake = FMath::Sin(A * 34.0f) * 9.0f * Lift;
					SetArm(Out, true, FQuat::Slerp(CarryLeft, Turn(UpAxis, 8.0f + Shake) * ForwardArm(true, 80.0f), Lift), 12.0f);
					SetArm(Out, false, CarryRight, 35.0f);
					Out.Rotations.Add(Head, Turn(LeftAxis, -14.0f * Lift));
					Out.Rotations.Add(Spine02, Turn(LeftAxis, 4.0f * Lift));
				}
				else if (Motion == VoxelClips_AF::SkillVeil)
				{
					// Prayer Veil: both hands sweep forward and apart, as if laying cloth over someone.
					const float Sweep = Ramp(0.1f, 0.5f, A) * (1.0f - Ramp(0.85f, 1.0f, A));
					const float Open = 45.0f * Ramp(0.3f, 0.7f, A);
					SetArm(Out, true, FQuat::Slerp(CarryLeft, Turn(UpAxis, 25.0f - Open) * ForwardArm(true, 25.0f), Sweep), 15.0f);
					SetArm(Out, false, FQuat::Slerp(CarryRight, Turn(UpAxis, -25.0f + Open) * ForwardArm(false, 25.0f), Sweep), 15.0f);
					Out.Rotations.Add(Spine01, Turn(LeftAxis, -10.0f * Sweep));
					GripLeft = GripRight = 40.0f;
				}
				else if (Motion == VoxelClips_AF::SkillFilter)
				{
					// Living Filter: the arms open wide, the chest forward, the head back: she lets it all in.
					const float Open = Ramp(0.0f, 0.5f, A);
					SetArm(Out, true, FQuat::Slerp(CarryLeft, HangingArm(true, 18.0f, 8.0f), Open), 8.0f);
					SetArm(Out, false, FQuat::Slerp(CarryRight, HangingArm(false, 18.0f, 8.0f), Open), 8.0f);
					Out.Rotations.Add(Spine02, Turn(LeftAxis, 12.0f * Open));
					Out.Rotations.Add(Head, Turn(LeftAxis, 22.0f * Open));
					Out.PelvisOffset = FVector(0.0f, 0.0f, 12.0f * Open);
					GripLeft = GripRight = 30.0f;
				}
				else if (Motion == VoxelClips_AF::Awaken)
				{
					// Sanctuary of the Last Bell: a dip, then the bell raised in both hands over her head.
					const float Dip = StartDip(A, 0.3f);
					const float Raise = Ramp(0.2f, 0.55f, A);
					SetArm(Out, true, FQuat::Slerp(CarryLeft, Turn(UpAxis, 15.0f) * ForwardArm(true, 108.0f), Raise), 15.0f);
					SetArm(Out, false, FQuat::Slerp(CarryRight, Turn(UpAxis, -15.0f) * ForwardArm(false, 108.0f), Raise), 15.0f);
					Out.Rotations.Add(Spine01, Turn(LeftAxis, 8.0f * Raise));
					Out.Rotations.Add(Head, Turn(LeftAxis, 22.0f * Raise));
					SetLeg(Out, true, Turn(ForwardAxis, -8.0f), 30.0f * Dip);
					SetLeg(Out, false, Turn(ForwardAxis, 8.0f), 30.0f * Dip);
					Out.PelvisOffset = FVector(0.0f, 0.0f, -30.0f * Dip);
				}
				return;
			}

			if (In.Style == EVoxelPoseStyle_AF::Rifle)
			{
				GripLeft = 70.0f;
				GripRight = 85.0f;
				if (Motion == VoxelClips_AF::SkillSlide)
				{
					// Relocate Cover: a low slide on one hip, the front leg straight, the rifle held up out of the dust.
					const float Slide = Ramp(0.0f, 0.2f, A) * (1.0f - Ramp(0.75f, 1.0f, A));
					SetLeg(Out, true, Turn(LeftAxis, 70.0f * Slide), 10.0f);
					SetLeg(Out, false, Turn(LeftAxis, 15.0f * Slide), 100.0f * Slide);
					SetArm(Out, false, HangingArm(false, FMath::Lerp(60.0f, 40.0f, Slide), 30.0f), 70.0f);
					SetArm(Out, true, HangingArm(true, FMath::Lerp(55.0f, 40.0f, Slide), -40.0f * Slide), 20.0f);
					Out.Rotations.Add(Spine01, Turn(LeftAxis, 22.0f * Slide));
					Out.Rotations.Add(Head, Turn(LeftAxis, -12.0f * Slide));
					Out.PelvisOffset = FVector(0.0f, 0.0f, -160.0f * Slide);
				}
				else if (Motion == VoxelClips_AF::SkillDeploy)
				{
					// Gibson: down on one knee, the left hand sets the kit on the ground in front.
					const float Down = Ramp(0.0f, 0.35f, A) * (1.0f - Ramp(0.85f, 1.0f, A));
					const float Place = Ramp(0.25f, 0.5f, A) * (1.0f - Ramp(0.8f, 1.0f, A));
					SetLeg(Out, true, Turn(LeftAxis, 75.0f * Down), 85.0f * Down);
					SetLeg(Out, false, Turn(LeftAxis, -15.0f * Down), 110.0f * Down);
					Out.Rotations.Add(Spine01, Turn(LeftAxis, -25.0f * Down));
					SetArm(Out, true, FQuat::Slerp(RifleCarryLeft(), Turn(UpAxis, 10.0f) * ForwardArm(true, -60.0f), Place), 10.0f);
					SetArm(Out, false, RifleCarryRight(), RifleCarryElbowRight);
					Out.PelvisOffset = FVector(0.0f, 0.0f, -120.0f * Down);
					GripLeft = FMath::Lerp(70.0f, 10.0f, Place);
				}
				else if (Motion == VoxelClips_AF::SkillDrone)
				{
					// Exima: the left hand sends the drone up from the back, then points where it should fly.
					const float Send = Ramp(0.0f, 0.35f, A) * (1.0f - Ramp(0.45f, 0.6f, A));
					const float Point = Ramp(0.45f, 0.65f, A);
					FQuat Upper = FQuat::Slerp(RifleCarryLeft(), Turn(UpAxis, -10.0f) * ForwardArm(true, 140.0f), Send);
					Upper = FQuat::Slerp(Upper, Turn(UpAxis, 8.0f) * ForwardArm(true, 20.0f), Point);
					SetArm(Out, true, Upper, 20.0f * Send);
					SetArm(Out, false, RifleCarryRight(), RifleCarryElbowRight);
					Out.Rotations.Add(Head, Turn(LeftAxis, 20.0f * Send));
					GripLeft = 10.0f;
				}
				else if (Motion == VoxelClips_AF::Awaken)
				{
					// One Line: a dip, then down on one knee with the rifle level and dead still.
					const float Dip = StartDip(A, 0.25f);
					const float Set = Ramp(0.25f, 0.55f, A);
					SetLeg(Out, true, Turn(LeftAxis, 70.0f * Set), 30.0f * Dip + 85.0f * Set);
					SetLeg(Out, false, Turn(LeftAxis, -15.0f * Set), 30.0f * Dip + 110.0f * Set);
					SetArm(Out, false, FQuat::Slerp(RifleCarryRight(), Turn(UpAxis, -6.0f) * ForwardArm(false, 0.0f), Set), 10.0f);
					SetArm(Out, true, FQuat::Slerp(RifleCarryLeft(), Turn(UpAxis, 24.0f) * ForwardArm(true, -4.0f), Set), 5.0f);
					Out.Rotations.Add(Spine02, Turn(UpAxis, -10.0f * Set));
					Out.Rotations.Add(Head, Turn(LeftAxis, -6.0f * Set));
					Out.PelvisOffset = FVector(0.0f, 0.0f, -30.0f * Dip - 120.0f * Set);
					GripLeft = 80.0f;
				}
				return;
			}

			if (In.Style == EVoxelPoseStyle_AF::Bow)
			{
				GripLeft = 85.0f;
				if (Motion == VoxelClips_AF::SkillEbb)
				{
					// Ebb: knees tucked in the backward leap, the bow forward; draw, release in the air, the hand flies back.
					const float Tuck = FMath::Sin(A * UE_PI);
					const float Release = Ramp(0.24f, 0.32f, A);
					SetLeg(Out, true, Turn(LeftAxis, 60.0f * Tuck), 85.0f * Tuck);
					SetLeg(Out, false, Turn(LeftAxis, 35.0f * Tuck), 95.0f * Tuck);
					Out.Rotations.Add(Spine01, Turn(LeftAxis, 8.0f * Tuck));
					Out.Rotations.Add(Spine02, Turn(UpAxis, -12.0f) * Turn(LeftAxis, -4.0f));
					SetArm(Out, true, ForwardArm(true, 4.0f));
					const FQuat DrawUpper = Turn(LeftAxis, 4.0f) * Turn(UpAxis, -20.0f);
					const FQuat DrawLower = Turn(LeftAxis, 4.0f) * Turn(UpAxis, -150.0f);
					Out.Rotations.Add(UpperArmR, FQuat::Slerp(DrawUpper, Turn(LeftAxis, 4.0f) * Turn(UpAxis, 10.0f), Release));
					Out.Rotations.Add(LowerArmR, FQuat::Slerp(DrawLower, Turn(LeftAxis, 4.0f), Release));
					GripRight = Release > 0.5f ? 10.0f : 55.0f;
				}
				else if (Motion == VoxelClips_AF::SkillDexo)
				{
					// Dexo Volley: the right hand reaches over the shoulder to wake the quiver, then points at the target.
					const float Reach = Ramp(0.0f, 0.3f, A) * (1.0f - Ramp(0.35f, 0.55f, A));
					const float Point = Ramp(0.4f, 0.6f, A);
					FQuat Upper = FQuat::Slerp(HangingArm(false, RelaxedArmAngle, 0.0f), Turn(UpAxis, 10.0f) * ForwardArm(false, 150.0f), Reach);
					Upper = FQuat::Slerp(Upper, Turn(UpAxis, 8.0f) * ForwardArm(false, 18.0f), Point);
					SetArm(Out, false, Upper, 120.0f * Reach);
					Out.Rotations.Add(Spine02, Turn(UpAxis, 14.0f * Reach - 8.0f * Point));
					Out.Rotations.Add(Head, Turn(UpAxis, 18.0f * Reach));
					GripRight = Point > 0.5f ? 85.0f : 60.0f;
					bPointRight = Point > 0.5f;
				}
				else if (Motion == VoxelClips_AF::SkillSnare)
				{
					// Coral Snare: down on one knee, the right hand sets the coral ring on the ground in front.
					const float Down = Ramp(0.0f, 0.35f, A) * (1.0f - Ramp(0.8f, 1.0f, A));
					const float Place = Ramp(0.25f, 0.5f, A) * (1.0f - Ramp(0.8f, 1.0f, A));
					SetLeg(Out, true, Turn(LeftAxis, 75.0f * Down), 85.0f * Down);
					SetLeg(Out, false, Turn(LeftAxis, -15.0f * Down), 110.0f * Down);
					Out.Rotations.Add(Spine01, Turn(LeftAxis, -25.0f * Down));
					Out.Rotations.Add(Spine02, Turn(LeftAxis, -12.0f * Down));
					SetArm(Out, false, FQuat::Slerp(HangingArm(false, RelaxedArmAngle, 0.0f), Turn(UpAxis, -10.0f) * ForwardArm(false, -55.0f), Place), 10.0f);
					SetArm(Out, true, HangingArm(true, FMath::Lerp(68.0f, 45.0f, Down), 20.0f), 25.0f);
					Out.PelvisOffset = FVector(0.0f, 0.0f, -120.0f * Down);
					GripRight = FMath::Lerp(18.0f, 5.0f, Place);
				}
				else if (Motion == VoxelClips_AF::Awaken)
				{
					// Constellation Kasken: a short dip, then the bow raised over the head, the free hand open to the side.
					const float Dip = StartDip(A, 0.3f);
					const float Raise = Ramp(0.2f, 0.55f, A);
					SetArm(Out, true, FQuat::Slerp(HangingArm(true, 68.0f, 12.0f), Turn(UpAxis, 8.0f) * ForwardArm(true, 95.0f), Raise));
					SetArm(Out, false, FQuat::Slerp(HangingArm(false, RelaxedArmAngle, 0.0f), HangingArm(false, 15.0f, 10.0f), Raise), 10.0f);
					Out.Rotations.Add(Spine01, Turn(LeftAxis, 10.0f * Raise));
					Out.Rotations.Add(Spine02, Turn(LeftAxis, 8.0f * Raise));
					Out.Rotations.Add(Head, Turn(LeftAxis, 25.0f * Raise));
					SetLeg(Out, true, Turn(ForwardAxis, -10.0f), 30.0f * Dip);
					SetLeg(Out, false, Turn(ForwardAxis, 10.0f), 30.0f * Dip);
					Out.PelvisOffset = FVector(0.0f, 0.0f, -30.0f * Dip);
					GripRight = 5.0f;
				}
			}
		}

		/**
		 * Reactions laid over any pose: a flinch (or a stagger) after a hit and a crouch after a landing. They start and end
		 * at zero, so the animator can add just their change on top of walking, attacking or standing.
		 */
		void BuildReactions(const FVoxelPoseInput_AF& In, FVoxelPoseResult_AF& Out)
		{
			using namespace Bones;
			if (In.HitAlpha >= 0.0f)
			{
				// The chest snaps back, away from the blow, and settles; a heavy hit also takes a step back.
				const float Hit = Envelope(In.HitAlpha, 0.0f, 0.2f, 0.28f, 1.0f);
				const float Scale = In.bHitHeavy ? 1.5f : 1.0f;
				AddTurn(Out, Spine01, Turn(LeftAxis, 10.0f * Scale * Hit));
				AddTurn(Out, Spine02, Turn(UpAxis, 6.0f * Hit) * Turn(LeftAxis, 8.0f * Scale * Hit));
				AddTurn(Out, Head, Turn(LeftAxis, 14.0f * Scale * Hit));
				if (In.bHitHeavy)
				{
					SetLeg(Out, false, Turn(LeftAxis, -24.0f * Hit) * Existing(Out, ThighR), 26.0f * Hit);
					SetLeg(Out, true, Existing(Out, ThighL), 18.0f * Hit);
					Out.PelvisOffset += FVector(0.0f, 0.0f, -30.0f * Hit);
				}
			}
			if (In.LandAlpha >= 0.0f)
			{
				// The knees take the weight, the body sinks and leans in, the arms come forward to catch the balance, then
				// everything straightens with a small overshoot.
				const float Land = Envelope(In.LandAlpha, 0.0f, 0.15f, 0.22f, 1.0f);
				const float Rebound = FMath::Sin(Ramp(0.45f, 1.0f, In.LandAlpha) * UE_PI) * 0.15f;
				SetLeg(Out, true, Turn(LeftAxis, 36.0f * Land) * Existing(Out, ThighL), 68.0f * Land);
				SetLeg(Out, false, Turn(LeftAxis, 30.0f * Land) * Existing(Out, ThighR), 68.0f * Land);
				AddTurn(Out, Spine01, Turn(LeftAxis, -16.0f * Land + 4.0f * Rebound));
				AddTurn(Out, Spine02, Turn(LeftAxis, -6.0f * Land));
				AddTurn(Out, UpperArmL, Turn(LeftAxis, 25.0f * Land));
				AddTurn(Out, UpperArmR, Turn(LeftAxis, 25.0f * Land));
				AddTurn(Out, LowerArmL, Turn(LeftAxis, 40.0f * Land));
				AddTurn(Out, LowerArmR, Turn(LeftAxis, 40.0f * Land));
				Out.PelvisOffset += FVector(0.0f, 0.0f, -70.0f * Land + 12.0f * Rebound);
			}
		}
	}

	bool IsUpperBodyMotion(FName Motion)
	{
		return Motion == VoxelClips_AF::SkillDexo;
	}

	FQuat SwordCarryHand()
	{
		return Turn(LeftAxis, SwordCarryElbow) * HangingArm(false, SwordCarryHang, SwordCarrySwing);
	}

	FQuat SpearCarryHand()
	{
		return Turn(LeftAxis, SpearCarryElbow) * HangingArm(false, SpearCarryHang, SpearCarrySwing);
	}

	bool HasHandWeapon(EVoxelPoseStyle_AF Style)
	{
		return Style == EVoxelPoseStyle_AF::Sword || Style == EVoxelPoseStyle_AF::Spear || Style == EVoxelPoseStyle_AF::Hybrid
			|| Style == EVoxelPoseStyle_AF::Commander || Style == EVoxelPoseStyle_AF::Staff
			|| Style == EVoxelPoseStyle_AF::MechArm || Style == EVoxelPoseStyle_AF::Censer;
	}

	FQuat CarryHand(EVoxelPoseStyle_AF Style)
	{
		const bool bPole = Style == EVoxelPoseStyle_AF::Spear || Style == EVoxelPoseStyle_AF::Commander || Style == EVoxelPoseStyle_AF::Staff;
		return bPole ? SpearCarryHand() : SwordCarryHand();
	}

	/**
	 * How a hero carries itself (2026-11-09): every weapon style walks and stands its own way. Multipliers of the shared gait
	 * (stride, knee lift, hip twist, bounce, weight shift), plus a lean of the body (degrees, minus = forward), a wider or
	 * narrower stance (degrees of splay) and a crouch (cm).
	 */
	struct FGaitStyle
	{
		float Leg = 1.0f;
		float Knee = 1.0f;
		float Twist = 1.0f;
		float Bounce = 1.0f;
		float Roll = 1.0f;
		float Lean = 0.0f;
		float Splay = 0.0f;
		float Crouch = 0.0f;
	};

	FGaitStyle GetGaitStyle(EVoxelPoseStyle_AF Style)
	{
		switch (Style)
		{
		case EVoxelPoseStyle_AF::Sword:     return { 0.9f, 1.0f, 0.7f, 1.3f, 1.4f, -3.0f, 3.0f, 6.0f };    // heavy two-handed blade: wide, planted
		case EVoxelPoseStyle_AF::Bow:       return { 1.1f, 1.15f, 1.2f, 0.7f, 1.0f, -1.0f, -1.0f, 0.0f };  // light, quick and narrow
		case EVoxelPoseStyle_AF::Spear:     return { 1.2f, 0.9f, 0.8f, 0.9f, 0.8f, -4.0f, 1.0f, 3.0f };    // long reaching strides
		case EVoxelPoseStyle_AF::Hybrid:    return { 1.0f, 0.85f, 0.5f, 0.5f, 0.3f, -2.0f, 0.0f, 0.0f };   // precise, machine-even
		case EVoxelPoseStyle_AF::Akimbo:    return { 1.05f, 1.1f, 1.5f, 1.1f, 1.6f, 2.0f, 1.0f, 0.0f };    // a swagger, chest up
		case EVoxelPoseStyle_AF::Thrower:   return { 1.0f, 1.3f, 1.3f, 1.8f, 1.2f, -1.0f, 0.0f, 0.0f };    // springy, bouncing
		case EVoxelPoseStyle_AF::Rifle:     return { 0.9f, 1.2f, 0.4f, 0.6f, 0.5f, -7.0f, 2.0f, 12.0f };   // low and hunched, quiet
		case EVoxelPoseStyle_AF::Commander: return { 0.95f, 0.8f, 0.6f, 0.7f, 0.6f, 3.0f, 1.5f, 0.0f };    // upright, measured
		case EVoxelPoseStyle_AF::Staff:     return { 0.9f, 0.9f, 0.7f, 0.8f, 0.8f, -2.0f, 0.5f, 0.0f };    // calm, even steps
		case EVoxelPoseStyle_AF::MechArm:   return { 0.85f, 0.9f, 1.0f, 1.5f, 1.6f, -5.0f, 4.0f, 8.0f };   // heavy, lopsided
		case EVoxelPoseStyle_AF::Censer:    return { 0.8f, 0.7f, 0.5f, 0.3f, 0.5f, 1.0f, -1.0f, 0.0f };    // a gliding walk
		default:                            return FGaitStyle();
		}
	}

	void Build(const FVoxelPoseInput_AF& In, FVoxelPoseResult_AF& Out)
	{
		using namespace Bones;
		Out = FVoxelPoseResult_AF();

		// ---------- Locomotion ----------
		// A gait in four beats per step: contact (legs apart, body lowest), passing (the swinging leg folds under the body,
		// body highest), and back. The swinging leg bends most while it travels forward; the hips turn with the leg in
		// front and the shoulders against them; at a walk the weight shifts over the standing foot; a run pumps the arms.
		const float Step = FMath::Sin(In.WalkPhase);
		const float Travel = FMath::Cos(In.WalkPhase);
		const float Stride = FMath::Clamp(In.Stride, 0.0f, 1.5f);
		const float RunShare = Ramp(0.5f, 1.4f, Stride);
		const float WalkShare = Stride > 0.05f ? 1.0f - Ramp(0.45f, 1.0f, Stride) : 0.0f;
		const FGaitStyle Gait = GetGaitStyle(In.Style);
		const float LegAmplitude = (28.0f + 8.0f * RunShare) * Stride * Gait.Leg;
		const FVector Direction = In.MoveDirection.IsNearlyZero() ? ForwardAxis : In.MoveDirection.GetSafeNormal2D();

		// A leg swings toward the movement direction: the swing axis is perpendicular to it.
		const FVector LegAxis(Direction.Y, -Direction.X, 0.0f);
		const FQuat LegLeft(LegAxis, FMath::DegreesToRadians(LegAmplitude * Step));
		const FQuat LegRight(LegAxis, FMath::DegreesToRadians(-LegAmplitude * Step));
		// The left leg travels forward while Travel > 0, the right one while Travel < 0; a standing leg stays a little soft.
		const float SwingBend = (40.0f + 45.0f * RunShare) * Stride * Gait.Knee;
		// A crouched style keeps its knees bent even standing.
		const float CrouchKnee = Gait.Crouch * 1.6f;
		const float KneeLeft = CrouchKnee + 6.0f * Stride + SwingBend * FMath::Max(0.0f, Travel) * (0.6f + 0.4f * FMath::Max(0.0f, -Step));
		const float KneeRight = CrouchKnee + 6.0f * Stride + SwingBend * FMath::Max(0.0f, -Travel) * (0.6f + 0.4f * FMath::Max(0.0f, Step));
		const float ArmSwing = -(0.55f + 0.25f * RunShare) * LegAmplitude * Step * (In.bBackward ? -1.0f : 1.0f);
		const float Elbow = 15.0f + 10.0f * Stride + 55.0f * RunShare;
		const float Lean = Gait.Lean - 6.0f * Stride - (Stride > 1.1f ? 8.0f * (Stride - 1.1f) / 0.4f : 0.0f);
		const float Breath = 1.5f * FMath::Sin(In.Time * 1.6f);

		// Hips toward the leg in front, shoulders against them (the counter-twist that makes a gait read from far away).
		const float HipTwist = 7.0f * Stride * Step * (In.bBackward ? -1.0f : 1.0f) * Gait.Twist;
		const float ShoulderTwist = -1.6f * HipTwist;
		// The weight over the standing foot at a walk (the body rolls a little toward it).
		const float WeightRoll = 3.0f * WalkShare * Step * Gait.Roll;

		// Standing: the weight moves slowly from foot to foot, the head looks around a little (two breaths per loop).
		const float IdleShare = Stride <= 0.05f ? 1.0f : 0.0f;
		const float IdleShift = IdleShare * FMath::Sin(In.Time * 0.8f);
		const float IdleLook = IdleShare * 5.0f * FMath::Sin(In.Time * 0.8f + 1.3f);

		Out.Rotations.Add(Spine01, Turn(UpAxis, HipTwist) * Turn(ForwardAxis, WeightRoll + 1.5f * IdleShift) * Turn(LeftAxis, Lean));
		Out.Rotations.Add(Spine02, Turn(UpAxis, HipTwist + ShoulderTwist) * Turn(ForwardAxis, -0.5f * WeightRoll) * Turn(LeftAxis, Lean + Breath));
		Out.Rotations.Add(Head, Turn(UpAxis, IdleLook - 0.6f * (HipTwist + ShoulderTwist)) * Turn(LeftAxis, In.AimPitch * 0.35f - 0.4f * Lean));
		const FQuat Shoulders = Turn(UpAxis, HipTwist + ShoulderTwist);
		SetArm(Out, true, Shoulders * HangingArm(true, RelaxedArmAngle - 4.0f * RunShare + 1.5f * Breath, ArmSwing), Elbow + 12.0f * RunShare * FMath::Max(0.0f, Step));
		SetArm(Out, false, Shoulders * HangingArm(false, RelaxedArmAngle - 4.0f * RunShare + 1.5f * Breath, -ArmSwing), Elbow + 12.0f * RunShare * FMath::Max(0.0f, -Step));
		// The stance: wider or narrower feet.
		SetLeg(Out, true, Turn(ForwardAxis, -Gait.Splay) * LegLeft, KneeLeft);
		SetLeg(Out, false, Turn(ForwardAxis, Gait.Splay) * LegRight, KneeRight);

		// Feet stay level with the ground (a voxel foot reads best flat): the heel lands, the toes push off behind.
		Out.Rotations.Add(FootL, Turn(LeftAxis, -14.0f * Stride * FMath::Max(0.0f, -Step) + 6.0f * Stride * FMath::Max(0.0f, Step) * FMath::Max(0.0f, -Travel)));
		Out.Rotations.Add(FootR, Turn(LeftAxis, -14.0f * Stride * FMath::Max(0.0f, Step) + 6.0f * Stride * FMath::Max(0.0f, -Step) * FMath::Max(0.0f, Travel)));
		// Lowest at contact, highest at passing; a run has a short flight in the middle of each step.
		Out.PelvisOffset = FVector(5.0f * WalkShare * Step * Gait.Roll + 6.0f * IdleShift, 0.0f,
			-Gait.Crouch + Gait.Bounce * (-(15.0f + 10.0f * RunShare) * Stride * FMath::Abs(Step) + 8.0f * RunShare * (1.0f - FMath::Abs(Step))));

		float GripLeft = 18.0f;
		float GripRight = 18.0f;
		bool bPointRight = false;

		// ---------- Full-body states (they replace everything else) ----------
		if (In.DeathAlpha >= 0.0f)
		{
			// Falls on the back with the arms thrown out.
			const float Fall = Ramp(0.0f, 1.0f, In.DeathAlpha);
			Out.RootRotation = FQuat::Slerp(FQuat::Identity, Turn(LeftAxis, 88.0f), Fall);
			SetArm(Out, true, HangingArm(true, FMath::Lerp(RelaxedArmAngle, 30.0f, Fall), 0.0f));
			SetArm(Out, false, HangingArm(false, FMath::Lerp(RelaxedArmAngle, 30.0f, Fall), 0.0f));
			SetLeg(Out, true, Turn(ForwardAxis, 8.0f * Fall), 0.0f);
			SetLeg(Out, false, Turn(ForwardAxis, -8.0f * Fall), 0.0f);
			Out.Rotations.Add(Spine01, FQuat::Identity);
			Out.Rotations.Add(Spine02, FQuat::Identity);
			Out.Rotations.Add(Head, Turn(ForwardAxis, 15.0f * Fall));
			Out.PelvisOffset = FVector::ZeroVector;
			SetGrip(Out, true, 10.0f);
			SetGrip(Out, false, 10.0f);
			return;
		}

		if (In.SoulAlpha >= 0.0f)
		{
			// Floats above the ground, arms open, legs loose (GDD 4.10: lighter than the body).
			Out.RootOffset = FVector(0.0f, 0.0f, 150.0f + 40.0f * FMath::Sin(In.Time * 2.0f));
			SetArm(Out, true, HangingArm(true, 45.0f, 10.0f + 5.0f * FMath::Sin(In.Time * 1.3f)), 10.0f);
			SetArm(Out, false, HangingArm(false, 45.0f, 10.0f + 5.0f * FMath::Sin(In.Time * 1.3f + 1.0f)), 10.0f);
			SetLeg(Out, true, Turn(LeftAxis, 10.0f), 25.0f);
			SetLeg(Out, false, Turn(LeftAxis, -5.0f), 35.0f);
			Out.PelvisOffset = FVector::ZeroVector;
			SetGrip(Out, true, 10.0f);
			SetGrip(Out, false, 10.0f);
			return;
		}

		bool bBodyBusy = false;
		if (In.bStunned)
		{
			// Staggered: leaning back, arms hanging, swaying.
			const float Sway = 6.0f * FMath::Sin(In.Time * 5.0f);
			Out.Rotations.Add(Spine01, Turn(ForwardAxis, Sway) * Turn(LeftAxis, 12.0f));
			Out.Rotations.Add(Spine02, Turn(ForwardAxis, Sway) * Turn(LeftAxis, 12.0f));
			Out.Rotations.Add(Head, Turn(LeftAxis, -20.0f));
			SetArm(Out, true, HangingArm(true, 85.0f, -10.0f));
			SetArm(Out, false, HangingArm(false, 85.0f, -10.0f));
			bBodyBusy = true;
		}
		else if (In.MantleAlpha >= 0.0f)
		{
			// Climbing onto a ledge: reach up, pull, push down on the top and bring the legs over.
			const float Alpha = FMath::Clamp(In.MantleAlpha, 0.0f, 1.0f);
			const float Reach = Ramp(0.0f, 0.4f, Alpha);
			const float Push = Ramp(0.35f, 0.85f, Alpha);
			const float ArmPitch = FMath::Lerp(FMath::Lerp(-10.0f, 75.0f, Reach), -55.0f, Push);
			SetArm(Out, true, Turn(UpAxis, -15.0f) * ForwardArm(true, ArmPitch), 20.0f);
			SetArm(Out, false, Turn(UpAxis, 15.0f) * ForwardArm(false, ArmPitch), 20.0f);
			Out.Rotations.Add(Spine01, Turn(LeftAxis, -10.0f - 25.0f * Push));
			Out.Rotations.Add(Spine02, Turn(LeftAxis, -10.0f - 15.0f * Push));
			Out.Rotations.Add(Head, Turn(LeftAxis, 20.0f * (1.0f - Push)));
			const float LegLift = FMath::Sin(Alpha * UE_PI);
			SetLeg(Out, true, Turn(LeftAxis, 85.0f * LegLift), 100.0f * LegLift);
			SetLeg(Out, false, Turn(LeftAxis, 40.0f * FMath::Sin(FMath::Clamp(Alpha * 1.3f - 0.3f, 0.0f, 1.0f) * UE_PI)), 70.0f * LegLift);
			Out.PelvisOffset = FVector(0.0f, 0.0f, -40.0f * LegLift);
			GripLeft = GripRight = 55.0f;
			bBodyBusy = true;
		}
		else if (In.DodgeAlpha >= 0.0f)
		{
			// Low, compact dash.
			const float Crouch = FMath::Sin(FMath::Clamp(In.DodgeAlpha, 0.0f, 1.0f) * UE_PI);
			Out.Rotations.Add(Spine01, Turn(LeftAxis, -28.0f * Crouch));
			Out.Rotations.Add(Spine02, Turn(LeftAxis, -28.0f * Crouch));
			SetLeg(Out, true, Turn(LeftAxis, 40.0f * Crouch), 60.0f * Crouch);
			SetLeg(Out, false, Turn(LeftAxis, 10.0f * Crouch), 50.0f * Crouch);
			SetArm(Out, true, HangingArm(true, 60.0f, 20.0f * Crouch), 40.0f);
			SetArm(Out, false, HangingArm(false, 60.0f, 20.0f * Crouch), 40.0f);
			Out.PelvisOffset = FVector(0.0f, 0.0f, -75.0f * Crouch);
		}
		else if (In.AirJumpAlpha >= 0.0f)
		{
			// The second jump: the legs cycle once (a scissor kick off the air), the arms swing from low to high and the
			// body tucks around the push, then opens for the new arc.
			const float T = FMath::Clamp(In.AirJumpAlpha, 0.0f, 1.0f);
			const float Cycle = 2.0f * UE_PI * T;
			const float Tuck = FMath::Sin(T * UE_PI);
			SetLeg(Out, true, Turn(LeftAxis, 25.0f + 50.0f * FMath::Sin(Cycle)), 55.0f + 35.0f * FMath::Cos(Cycle) + 20.0f * Tuck);
			SetLeg(Out, false, Turn(LeftAxis, 25.0f + 50.0f * FMath::Sin(Cycle + UE_PI)), 55.0f + 35.0f * FMath::Cos(Cycle + UE_PI) + 20.0f * Tuck);
			const float Swing = T < 0.45f ? FMath::Lerp(-35.0f, 115.0f, Ramp(0.0f, 0.45f, T)) : FMath::Lerp(115.0f, 35.0f, Ramp(0.45f, 1.0f, T));
			SetArm(Out, true, Turn(UpAxis, -12.0f) * ForwardArm(true, Swing), 25.0f + 20.0f * Tuck);
			SetArm(Out, false, Turn(UpAxis, 12.0f) * ForwardArm(false, Swing), 25.0f + 20.0f * Tuck);
			Out.Rotations.Add(Spine01, Turn(LeftAxis, -14.0f * Tuck));
			Out.Rotations.Add(Spine02, Turn(LeftAxis, -10.0f * Tuck));
			Out.Rotations.Add(Head, Turn(LeftAxis, 8.0f * Tuck));
			Out.PelvisOffset = FVector(0.0f, 0.0f, 25.0f * Tuck);
		}
		else if (In.bFreeFall)
		{
			// Free fall: spread on the wind (the hero lays the whole body flat, belly down). The upper arms out to the sides and
			// a little toward the back, the forearms turned toward the head; the legs apart and trailing, the shins lifted; the
			// back arched and the head raised to look where the fall goes. The wind shakes every limb a little, each at its own pace.
			const float Wind = In.Time * 11.0f;
			const float ArmL = 92.0f + 5.0f * FMath::Sin(Wind);
			const float ArmR = 92.0f + 5.0f * FMath::Sin(Wind + 2.1f);
			const float BendL = 58.0f + 6.0f * FMath::Sin(Wind * 0.7f + 1.0f);
			const float BendR = 58.0f + 6.0f * FMath::Sin(Wind * 0.8f + 2.0f);
			SetArm(Out, true, Turn(UpAxis, -12.0f) * HangingArm(true, ArmL, 0.0f));
			SetArm(Out, false, Turn(UpAxis, 12.0f) * HangingArm(false, ArmR, 0.0f));
			// The forearm of a raised arm bends toward the head (the elbow of SetArm bends a hanging arm forward).
			Out.Rotations.Add(LowerArmL, Turn(UpAxis, -12.0f) * HangingArm(true, ArmL + BendL, 0.0f));
			Out.Rotations.Add(LowerArmR, Turn(UpAxis, 12.0f) * HangingArm(false, ArmR + BendR, 0.0f));
			SetLeg(Out, true, Turn(ForwardAxis, 24.0f) * Turn(LeftAxis, -14.0f + 3.0f * FMath::Sin(Wind * 0.6f)), 52.0f + 7.0f * FMath::Sin(Wind * 0.9f + 0.5f));
			SetLeg(Out, false, Turn(ForwardAxis, -24.0f) * Turn(LeftAxis, -14.0f + 3.0f * FMath::Sin(Wind * 0.6f + 1.7f)), 52.0f + 7.0f * FMath::Sin(Wind * 0.9f + 2.6f));
			Out.Rotations.Add(Spine01, Turn(LeftAxis, 9.0f));
			Out.Rotations.Add(Spine02, Turn(LeftAxis, 11.0f));
			Out.Rotations.Add(Head, Turn(LeftAxis, 30.0f));
			Out.PelvisOffset = FVector::ZeroVector;
			// Both arms belong to the wind: no weapon carry over them.
			bBodyBusy = true;
		}
		else if (In.bFalling)
		{
			// The arc of a jump in three key poses blended by the vertical speed: the push (a knee driven up, the other
			// leg trailing, the arms thrown up), the top (gathered, arms opening), the drop (legs reaching for the ground,
			// arms wide for balance, the eyes down).
			const float A = FMath::Clamp(In.AirAlpha, 0.0f, 1.0f);
			const float Up = 1.0f - Ramp(0.0f, 0.5f, A);
			const float Down = Ramp(0.5f, 1.0f, A);
			const float Top = 1.0f - Up - Down;
			const float ThighFront = 58.0f * Up + 38.0f * Top + 14.0f * Down;
			const float ThighBack = 12.0f * Up + 30.0f * Top - 6.0f * Down;
			const float KneeFront = 85.0f * Up + 62.0f * Top + 18.0f * Down;
			const float KneeBack = 40.0f * Up + 58.0f * Top + 30.0f * Down;
			SetLeg(Out, true, Turn(LeftAxis, ThighFront), KneeFront);
			SetLeg(Out, false, Turn(LeftAxis, ThighBack), KneeBack);
			const float ArmPitch = 45.0f * Up + 5.0f * Top - 10.0f * Down;
			const FQuat ArmLeftUp = Turn(UpAxis, -10.0f) * ForwardArm(true, ArmPitch);
			const FQuat ArmRightUp = Turn(UpAxis, 10.0f) * ForwardArm(false, ArmPitch);
			const FQuat ArmLeftWide = HangingArm(true, 18.0f, 15.0f);
			const FQuat ArmRightWide = HangingArm(false, 18.0f, 15.0f);
			const float Wide = Ramp(0.3f, 0.9f, A);
			SetArm(Out, true, FQuat::Slerp(ArmLeftUp, ArmLeftWide, Wide), 30.0f - 10.0f * Down);
			SetArm(Out, false, FQuat::Slerp(ArmRightUp, ArmRightWide, Wide), 30.0f - 10.0f * Down);
			// A small flutter of the arms on a long fall keeps the body alive.
			AddTurn(Out, UpperArmL, Turn(ForwardAxis, 4.0f * Down * FMath::Sin(In.Time * 9.0f)));
			AddTurn(Out, UpperArmR, Turn(ForwardAxis, -4.0f * Down * FMath::Sin(In.Time * 9.0f + 1.0f)));
			Out.Rotations.Add(Spine01, Turn(LeftAxis, -8.0f * Up + 6.0f * Down));
			Out.Rotations.Add(Spine02, Turn(LeftAxis, -6.0f * Up + 4.0f * Down));
			Out.Rotations.Add(Head, Turn(LeftAxis, 6.0f * Up - 14.0f * Down));
			Out.PelvisOffset = FVector::ZeroVector;
		}

		const bool bSwinging = In.SwingAlpha >= 0.0f;
		const float SwingEased = bSwinging ? StrikeCurve(In.SwingAlpha, In.bSwingHeavy) : 0.0f;

		// ---------- Weapon styles ----------
		if (!bBodyBusy && In.Style == EVoxelPoseStyle_AF::Sword)
		{
			// Carry: the greatsword rests forward and up in the right hand.
			const FQuat CarryUpper = HangingArm(false, SwordCarryHang, SwordCarrySwing + ArmSwing * 0.3f);
			SetArm(Out, false, CarryUpper, SwordCarryElbow);
			GripRight = 85.0f;

			if (In.bBlocking)
			{
				// Guard: both hands raise the blade across the body.
				SetArm(Out, false, Turn(UpAxis, 25.0f) * ForwardArm(false, -15.0f), 50.0f);
				SetArm(Out, true, Turn(UpAxis, -35.0f) * ForwardArm(true, -25.0f), 50.0f);
				Out.Rotations.Add(Spine01, Turn(LeftAxis, -10.0f));
				GripLeft = 70.0f;
			}

			if (bSwinging && In.bSwingHeavy)
			{
				// Overhead chop with both hands.
				const float Pitch = FMath::Lerp(100.0f, -35.0f, SwingEased);
				SetArm(Out, false, ForwardArm(false, Pitch));
				Out.Rotations.Add(UpperArmL, Turn(UpAxis, -20.0f) * ForwardArm(true, Pitch));
				Out.Rotations.Add(LowerArmL, Turn(UpAxis, -40.0f) * ForwardArm(true, Pitch));
				Out.Rotations.Add(Spine01, Turn(LeftAxis, FMath::Lerp(8.0f, -20.0f, SwingEased)));
				GripLeft = 85.0f;
			}
			else if (bSwinging)
			{
				// Horizontal sweep from one side to the other; the chest turns with it.
				const float Sweep = FMath::Lerp(In.SwingArc * 0.5f, -In.SwingArc * 0.5f, SwingEased);
				SetArm(Out, false, Turn(UpAxis, Sweep) * ForwardArm(false, -10.0f));
				Out.Rotations.Add(Spine02, Turn(UpAxis, Sweep * 0.25f) * Turn(LeftAxis, -6.0f));
			}
		}
		else if (!bBodyBusy && In.Style == EVoxelPoseStyle_AF::Commander)
		{
			// Carry: the halberd Lasta upright at the right side, the shield Dirp on the left arm in front of the body.
			SetArm(Out, false, HangingArm(false, SpearCarryHang, SpearCarrySwing + ArmSwing * 0.3f), SpearCarryElbow);
			SetArm(Out, true, ShieldCarry(ArmSwing * 0.2f), 85.0f);
			GripLeft = GripRight = 85.0f;

			if (In.bBlocking)
			{
				// Guard: the shield raised before the chest, the body behind it.
				SetArm(Out, true, Turn(UpAxis, 30.0f) * ForwardArm(true, 5.0f), 60.0f);
				Out.Rotations.Add(Spine01, Turn(LeftAxis, -8.0f));
				Out.PelvisOffset += FVector(0.0f, 0.0f, -15.0f);
			}
			if (bSwinging)
			{
				const float A = FMath::Clamp(In.SwingAlpha, 0.0f, 1.0f);
				const float Pull = Ramp(0.0f, 0.3f, A) * (1.0f - Ramp(0.3f, 0.45f, A));
				const float Extend = Ramp(0.3f, 0.48f, A) * (1.0f - Ramp(0.78f, 1.0f, A));
				if (!In.bSwingHeavy && FMath::Abs(In.SwingArc) >= 150.0f)
				{
					// The wide sweep of the halberd; the chest turns with it.
					const float Sweep = FMath::Lerp(In.SwingArc * 0.5f, -In.SwingArc * 0.5f, SwingEased);
					SetArm(Out, false, Turn(UpAxis, Sweep) * ForwardArm(false, -10.0f));
					Out.Rotations.Add(Spine02, Turn(UpAxis, Sweep * 0.25f) * Turn(LeftAxis, -6.0f));
				}
				else
				{
					// A one-handed thrust of the halberd; the heavy blow is the lunge of the rapier, deep and low.
					const float Weight = In.bSwingHeavy ? 1.8f : 1.0f;
					const float Aim = FMath::Sign(In.SwingArc) * 6.0f;
					const FQuat Thrust = Turn(UpAxis, -6.0f + Aim) * ForwardArm(false, -4.0f);
					const FQuat Drawn = HangingArm(false, 55.0f, -35.0f);
					SetArm(Out, false, FQuat::Slerp(FQuat::Slerp(HangingArm(false, SpearCarryHang, SpearCarrySwing), Drawn, Pull), Thrust, Extend),
						FMath::Lerp(SpearCarryElbow, 0.0f, Extend) + 30.0f * Pull);
					Out.Rotations.Add(Spine02, Turn(UpAxis, -15.0f * Pull + 14.0f * Extend) * Turn(LeftAxis, -6.0f * Extend * Weight));
					Out.Rotations.Add(Spine01, Turn(LeftAxis, -8.0f * Extend * Weight));
					SetLeg(Out, true, Turn(LeftAxis, 18.0f * Extend * Weight), 18.0f * Extend * Weight);
					SetLeg(Out, false, Turn(LeftAxis, -12.0f * Extend * Weight), 6.0f * Extend);
					Out.PelvisOffset += FVector(0.0f, 0.0f, -25.0f * Extend * (Weight - 0.6f));
				}
			}
		}
		else if (!bBodyBusy && (In.Style == EVoxelPoseStyle_AF::Spear || In.Style == EVoxelPoseStyle_AF::Staff))
		{
			// Carry: Raito upright at the right side, the hand at the hip.
			SetArm(Out, false, HangingArm(false, SpearCarryHang, SpearCarrySwing + ArmSwing * 0.3f), SpearCarryElbow);
			GripRight = 85.0f;

			if (In.bBlocking)
			{
				// Brace: the shaft held across the front with both hands, knees bent.
				SetArm(Out, false, Turn(UpAxis, 25.0f) * ForwardArm(false, 15.0f), 70.0f);
				SetArm(Out, true, Turn(UpAxis, -30.0f) * ForwardArm(true, 20.0f), 60.0f);
				Out.Rotations.Add(Spine01, Turn(LeftAxis, -8.0f));
				Out.PelvisOffset += FVector(0.0f, 0.0f, -15.0f);
				GripLeft = 80.0f;
			}

			if (bSwinging)
			{
				// A thrust: the spear is drawn back to the chest, then driven straight out with both hands; the front foot
				// steps in. The heavy thrust puts the whole body behind it in a deep lunge. The swing's side (sign of the
				// arc) aims the thrust a little left or right, so a chain of thrusts does not look mechanical.
				const float A = FMath::Clamp(In.SwingAlpha, 0.0f, 1.0f);
				const float Pull = Ramp(0.0f, 0.3f, A) * (1.0f - Ramp(0.3f, 0.45f, A));
				const float Extend = Ramp(0.3f, 0.48f, A) * (1.0f - Ramp(0.78f, 1.0f, A));
				const float Aim = FMath::Sign(In.SwingArc) * 6.0f;
				const float Weight = In.bSwingHeavy ? 1.6f : 1.0f;
				const FQuat Thrust = Turn(UpAxis, -8.0f + Aim) * ForwardArm(false, -6.0f);
				const FQuat Drawn = HangingArm(false, 55.0f, -35.0f);
				SetArm(Out, false, FQuat::Slerp(FQuat::Slerp(HangingArm(false, SpearCarryHang, SpearCarrySwing), Drawn, Pull), Thrust, Extend),
					FMath::Lerp(SpearCarryElbow, 0.0f, Extend) + 30.0f * Pull);
				SetArm(Out, true, Turn(UpAxis, 25.0f + Aim) * ForwardArm(true, -12.0f), 30.0f + 40.0f * (1.0f - Extend));
				Out.Rotations.Add(Spine02, Turn(UpAxis, -15.0f * Pull + 12.0f * Extend) * Turn(LeftAxis, -6.0f * Extend * Weight));
				Out.Rotations.Add(Spine01, Turn(LeftAxis, -8.0f * Extend * Weight));
				SetLeg(Out, true, Turn(LeftAxis, 18.0f * Extend * Weight), 18.0f * Extend * Weight);
				SetLeg(Out, false, Turn(LeftAxis, -12.0f * Extend * Weight), 6.0f * Extend);
				Out.PelvisOffset += FVector(0.0f, 0.0f, -25.0f * Extend * (Weight - 0.6f));
				GripLeft = 80.0f;

				if (In.Style == EVoxelPoseStyle_AF::Staff && !In.bSwingHeavy && FMath::Abs(In.SwingArc) >= 25.0f)
				{
					// Zart completes the combo with a measured turning thrust: prepare, drive the staff, then recover to a controlled stance.
					const float Draw = Ramp(0.0f, 0.26f, A) * (1.0f - Ramp(0.26f, 0.38f, A));
					const float Drive = Ramp(0.30f, 0.46f, A) * (1.0f - Ramp(0.68f, 0.88f, A));
					const float Settle = Ramp(0.78f, 1.0f, A);
					FQuat Right = FQuat::Slerp(HangingArm(false, SpearCarryHang, SpearCarrySwing), HangingArm(false, 48.0f, -48.0f), Draw);
					Right = FQuat::Slerp(Right, Turn(UpAxis, -4.0f) * ForwardArm(false, -12.0f), Drive);
					SetArm(Out, false, FQuat::Slerp(Right, HangingArm(false, SpearCarryHang, SpearCarrySwing), Settle), 22.0f * Draw);
					FQuat Left = FQuat::Slerp(HangingArm(true, RelaxedArmAngle, 0.0f), Turn(UpAxis, 22.0f) * ForwardArm(true, -12.0f), Drive);
					SetArm(Out, true, FQuat::Slerp(Left, HangingArm(true, RelaxedArmAngle, 0.0f), Settle), 34.0f * Drive);
					Out.Rotations.Add(Spine01, Turn(UpAxis, -20.0f * Draw + 16.0f * Drive) * Turn(LeftAxis, -9.0f * Drive));
					Out.Rotations.Add(Spine02, Turn(UpAxis, -26.0f * Draw + 18.0f * Drive) * Turn(LeftAxis, -5.0f * Drive));
					SetLeg(Out, true, Turn(LeftAxis, 28.0f * Drive), 32.0f * Drive);
					SetLeg(Out, false, Turn(LeftAxis, -14.0f * Drive), 12.0f * Drive);
					Out.PelvisOffset = FVector(0.0f, 0.0f, -32.0f * Drive);
					GripLeft = 80.0f;
				}
				else if (In.Style == EVoxelPoseStyle_AF::Staff && In.bSwingHeavy)
				{
					// Zart loads the staff before the slam, hits with the knees and chest, then settles instead of snapping back.
					const float Load = StartDip(A, 0.30f);
					const float Raise = Ramp(0.08f, 0.38f, A);
					const float Slam = Ramp(0.48f, 0.64f, A) * (1.0f - Ramp(0.78f, 0.96f, A));
					const float Settle = Ramp(0.78f, 1.0f, A);
					FQuat Right = FQuat::Slerp(HangingArm(false, SpearCarryHang, SpearCarrySwing), Turn(UpAxis, -8.0f) * ForwardArm(false, 112.0f), Raise);
					Right = FQuat::Slerp(Right, Turn(UpAxis, -8.0f) * ForwardArm(false, -52.0f), Slam);
					SetArm(Out, false, FQuat::Slerp(Right, HangingArm(false, SpearCarryHang, SpearCarrySwing), Settle), 10.0f);
					FQuat Left = FQuat::Slerp(HangingArm(true, RelaxedArmAngle, 0.0f), Turn(UpAxis, 20.0f) * ForwardArm(true, 112.0f), Raise);
					Left = FQuat::Slerp(Left, Turn(UpAxis, 20.0f) * ForwardArm(true, -52.0f), Slam);
					SetArm(Out, true, FQuat::Slerp(Left, HangingArm(true, RelaxedArmAngle, 0.0f), Settle), 20.0f);
					Out.Rotations.Add(Spine01, Turn(LeftAxis, 10.0f * Raise - 28.0f * Slam));
					Out.Rotations.Add(Spine02, Turn(LeftAxis, 6.0f * Raise - 12.0f * Slam));
					SetLeg(Out, true, Turn(LeftAxis, 18.0f * Load + 32.0f * Slam), 30.0f * Load + 48.0f * Slam);
					SetLeg(Out, false, Turn(LeftAxis, 14.0f * Load + 16.0f * Slam), 30.0f * Load + 48.0f * Slam);
					Out.PelvisOffset = FVector(0.0f, 0.0f, -20.0f * Load - 52.0f * Slam);
				}
			}
		}
		else if (!bBodyBusy && In.Style == EVoxelPoseStyle_AF::Hybrid)
		{
			// Carry: the saber Spek forward and up in the right hand (like Nesk), the blaster Vex low in the left.
			SetArm(Out, false, HangingArm(false, SwordCarryHang, SwordCarrySwing + ArmSwing * 0.3f), SwordCarryElbow);
			SetArm(Out, true, HangingArm(true, 68.0f, 15.0f + ArmSwing * 0.5f), 30.0f);
			GripLeft = GripRight = 85.0f;

			// Vex mode (or a shot): the left arm raised and aimed at the camera's pitch; a shot kicks it up.
			const bool bShot = bSwinging && FMath::IsNearlyZero(In.SwingArc) && !In.bSwingHeavy;
			if (In.bAltMode || In.bAiming || In.bDrawing || bShot)
			{
				const float Kick = bShot ? FMath::Sin(SwingEased * UE_PI) * 18.0f : 0.0f;
				SetArm(Out, true, Turn(UpAxis, 6.0f) * ForwardArm(true, In.AimPitch + Kick), 10.0f + Kick);
				Out.Rotations.Add(Spine02, Turn(UpAxis, 12.0f) * Turn(LeftAxis, -3.0f));
			}
			if (In.bBlocking)
			{
				// Parry: the saber raised across the front in one hand.
				SetArm(Out, false, Turn(UpAxis, 25.0f) * ForwardArm(false, -5.0f), 60.0f);
				Out.Rotations.Add(Spine01, Turn(LeftAxis, -8.0f));
			}
			if (bSwinging && In.bSwingHeavy)
			{
				// One-handed overhead cut.
				const float Pitch = FMath::Lerp(100.0f, -35.0f, SwingEased);
				SetArm(Out, false, ForwardArm(false, Pitch));
				Out.Rotations.Add(Spine01, Turn(LeftAxis, FMath::Lerp(8.0f, -20.0f, SwingEased)));
			}
			else if (bSwinging && !bShot)
			{
				// A quick one-handed sweep; the chest turns with it.
				const float Sweep = FMath::Lerp(In.SwingArc * 0.5f, -In.SwingArc * 0.5f, SwingEased);
				SetArm(Out, false, Turn(UpAxis, Sweep) * ForwardArm(false, -10.0f));
				Out.Rotations.Add(Spine02, Turn(UpAxis, Sweep * 0.3f) * Turn(LeftAxis, -6.0f));
			}
		}
		else if (!bBodyBusy && In.Style == EVoxelPoseStyle_AF::Akimbo)
		{
			// Carry: both pistols held low and forward, elbows bent.
			SetArm(Out, true, HangingArm(true, 62.0f, 18.0f + ArmSwing * 0.4f), 75.0f);
			SetArm(Out, false, HangingArm(false, 62.0f, 18.0f - ArmSwing * 0.4f), 75.0f);
			GripLeft = GripRight = 85.0f;
			if (bSwinging || In.bAiming)
			{
				// Both arms forward at the camera's pitch, a little inward; a shot kicks one hand (or both) up.
				const float Kick = bSwinging ? FMath::Sin(SwingEased * UE_PI) * 20.0f : 0.0f;
				const float KickLeft = In.bSwingHeavy || In.SwingArc < 0.0f ? Kick : 0.0f;
				const float KickRight = In.bSwingHeavy || In.SwingArc >= 0.0f ? Kick : 0.0f;
				SetArm(Out, true, Turn(UpAxis, 8.0f) * ForwardArm(true, In.AimPitch + KickLeft), 8.0f + KickLeft * 0.5f);
				SetArm(Out, false, Turn(UpAxis, -8.0f) * ForwardArm(false, In.AimPitch + KickRight), 8.0f + KickRight * 0.5f);
				Out.Rotations.Add(Spine02, Turn(LeftAxis, -4.0f + (In.bSwingHeavy ? Kick * 0.2f : 0.0f)));
			}
		}
		else if (!bBodyBusy && In.Style == EVoxelPoseStyle_AF::Thrower)
		{
			// Carry: Kumo held at the chest in the right hand, the left hand resting on the bag Moka at the hip.
			const FQuat Carry = HangingArm(false, 55.0f, 30.0f + ArmSwing * 0.3f);
			SetArm(Out, false, Carry, 80.0f);
			SetArm(Out, true, HangingArm(true, 80.0f, -8.0f - ArmSwing * 0.3f), 15.0f);
			GripRight = 85.0f;
			GripLeft = 40.0f;

			if (In.bAiming && !bSwinging)
			{
				// Aiming a throw: the left hand points at the spot, the right one cocked back over the shoulder.
				SetArm(Out, true, Turn(UpAxis, 10.0f) * ForwardArm(true, In.AimPitch + 5.0f), 5.0f);
				SetArm(Out, false, Turn(UpAxis, -30.0f) * ForwardArm(false, 120.0f), 90.0f);
				Out.Rotations.Add(Spine02, Turn(UpAxis, -18.0f));
				bPointRight = false;
				GripLeft = 70.0f;
			}
			if (bSwinging)
			{
				const float A = FMath::Clamp(In.SwingAlpha, 0.0f, 1.0f);
				if (In.bSwingHeavy)
				{
					// The big lob of Kumo: a dip, the arm far back and low, then up and forward in a high underhand toss.
					const float Load = Ramp(0.0f, 0.4f, A) * (1.0f - Ramp(0.4f, 0.55f, A));
					const float Toss = Ramp(0.4f, 0.55f, A) * (1.0f - Ramp(0.85f, 1.0f, A));
					FQuat Upper = FQuat::Slerp(Carry, HangingArm(false, 30.0f, -60.0f), Load);
					Upper = FQuat::Slerp(Upper, Turn(UpAxis, -5.0f) * ForwardArm(false, 70.0f), Toss);
					SetArm(Out, false, Upper, 20.0f * Load);
					SetArm(Out, true, Turn(UpAxis, 10.0f) * ForwardArm(true, 25.0f * Load), 15.0f);
					Out.Rotations.Add(Spine01, Turn(LeftAxis, -18.0f * Load + 12.0f * Toss));
					SetLeg(Out, true, Turn(LeftAxis, 25.0f * Load + 20.0f * Toss), 45.0f * Load + 10.0f * Toss);
					SetLeg(Out, false, Turn(LeftAxis, 10.0f * Load - 15.0f * Toss), 45.0f * Load);
					Out.PelvisOffset += FVector(0.0f, 0.0f, -45.0f * Load);
					GripRight = A > 0.5f ? 10.0f : 85.0f;
				}
				else if (In.SwingArc < 0.0f)
				{
					// A sidearm flick: the arm out behind the side, then a quick sweep across the front.
					const float Sweep = Ramp(0.15f, 0.55f, A);
					SetArm(Out, false, Turn(UpAxis, FMath::Lerp(-70.0f, 25.0f, Sweep)) * ForwardArm(false, -5.0f), 40.0f * (1.0f - Sweep));
					Out.Rotations.Add(Spine02, Turn(UpAxis, FMath::Lerp(-20.0f, 15.0f, Sweep)));
					GripRight = A > 0.45f ? 10.0f : 85.0f;
				}
				else
				{
					// An overhand throw: the arm goes back over the shoulder, then whips forward with a step; the third
					// throw of the chain spins the whole body around first.
					const float Back = Ramp(0.0f, 0.35f, A) * (1.0f - Ramp(0.35f, 0.5f, A));
					const float Throw = Ramp(0.35f, 0.5f, A) * (1.0f - Ramp(0.8f, 1.0f, A));
					FQuat Upper = FQuat::Slerp(Carry, Turn(UpAxis, -25.0f) * ForwardArm(false, 125.0f), Back);
					Upper = FQuat::Slerp(Upper, Turn(UpAxis, -5.0f) * ForwardArm(false, 10.0f), Throw);
					SetArm(Out, false, Upper, 90.0f * Back);
					SetArm(Out, true, FQuat::Slerp(HangingArm(true, 80.0f, -8.0f), Turn(UpAxis, 15.0f) * ForwardArm(true, 10.0f), FMath::Max(Back, Throw)), 10.0f);
					Out.Rotations.Add(Spine02, Turn(UpAxis, -25.0f * Back + 20.0f * Throw) * Turn(LeftAxis, 6.0f * Back - 10.0f * Throw));
					SetLeg(Out, true, Turn(LeftAxis, 22.0f * Throw), 15.0f * Throw);
					SetLeg(Out, false, Turn(LeftAxis, -12.0f * Throw), 5.0f * Throw);
					if (FMath::Abs(In.SwingArc) >= 150.0f)
					{
						Out.RootRotation = Turn(UpAxis, 360.0f * Ramp(0.0f, 0.4f, A));
					}
					GripRight = A > 0.45f ? 10.0f : 85.0f;
				}
			}
		}
		else if (!bBodyBusy && In.Style == EVoxelPoseStyle_AF::Rifle)
		{
			// Carry: Lefo along the right forearm, pointing forward and down; the left hand under the barrel.
			SetArm(Out, false, RifleCarryRight(ArmSwing * 0.2f), RifleCarryElbowRight);
			SetArm(Out, true, RifleCarryLeft(-ArmSwing * 0.2f), RifleCarryElbowLeft);
			GripLeft = 70.0f;
			GripRight = 85.0f;

			const bool bShot = bSwinging && FMath::IsNearlyZero(In.SwingArc);
			if (In.bAiming || bShot)
			{
				// Shouldered: both arms forward at the camera's pitch, the left one reaching across under the barrel; a shot
				// kicks the rifle up and the chest back (a precision shot much more).
				const float Kick = bShot ? FMath::Sin(SwingEased * UE_PI) * (In.bSwingHeavy ? 24.0f : 12.0f) : 0.0f;
				SetArm(Out, false, Turn(UpAxis, -6.0f) * ForwardArm(false, In.AimPitch + Kick), 10.0f);
				SetArm(Out, true, Turn(UpAxis, 24.0f) * ForwardArm(true, In.AimPitch - 4.0f + Kick), 5.0f);
				Out.Rotations.Add(Spine02, Turn(UpAxis, -10.0f) * Turn(LeftAxis, Kick * 0.35f));
				GripLeft = 80.0f;
				if (In.bAltMode)
				{
					// Settled by the kit: down on one knee.
					SetLeg(Out, true, Turn(LeftAxis, 70.0f), 85.0f);
					SetLeg(Out, false, Turn(LeftAxis, -15.0f), 110.0f);
					Out.Rotations.Add(Spine01, Turn(LeftAxis, -10.0f));
					Out.PelvisOffset = FVector(0.0f, 0.0f, -120.0f);
				}
			}
			else if (bSwinging)
			{
				// The rifle butt: a short jab forward with both arms and a step in.
				const float Jab = FMath::Sin(SwingEased * UE_PI);
				SetArm(Out, false, Turn(UpAxis, -6.0f) * ForwardArm(false, -20.0f + 45.0f * Jab), 60.0f * (1.0f - Jab));
				SetArm(Out, true, Turn(UpAxis, 24.0f) * ForwardArm(true, -25.0f + 45.0f * Jab), 40.0f * (1.0f - Jab));
				Out.Rotations.Add(Spine01, Turn(LeftAxis, -12.0f * Jab));
				SetLeg(Out, true, Turn(LeftAxis, 25.0f * Jab), 20.0f * Jab);
			}
		}
		else if (!bBodyBusy && In.Style == EVoxelPoseStyle_AF::MechArm)
		{
			// Carry: Toria hangs a little forward, the great fist half closed. There is no right arm under the cloak.
			const FQuat Carry = HangingArm(true, 62.0f, 18.0f + ArmSwing * 0.4f);
			SetArm(Out, true, Carry, 25.0f);
			GripLeft = 70.0f;
			Out.Rotations.Add(Spine02, Existing(Out, Spine02) * Turn(UpAxis, -6.0f));

			if (In.bBlocking)
			{
				// Guard: the forearm across the chest, the fist closed, the body behind it.
				SetArm(Out, true, Turn(UpAxis, -30.0f) * ForwardArm(true, 12.0f), 70.0f);
				Out.Rotations.Add(Spine01, Turn(LeftAxis, -8.0f));
				Out.PelvisOffset += FVector(0.0f, 0.0f, -18.0f);
				GripLeft = 90.0f;
			}
			if (bSwinging)
			{
				const float A = FMath::Clamp(In.SwingAlpha, 0.0f, 1.0f);
				if (In.bSwingHeavy)
				{
					// Leader's Grip: the arm flung out along the crosshair, the open hand closes on what it reached.
					const float Reach = Ramp(0.05f, 0.3f, A) * (1.0f - Ramp(0.75f, 1.0f, A));
					SetArm(Out, true, FQuat::Slerp(Carry, Turn(UpAxis, 5.0f) * ForwardArm(true, In.AimPitch), Reach), 0.0f);
					Out.Rotations.Add(Spine02, Turn(UpAxis, 14.0f * Reach) * Turn(LeftAxis, -6.0f * Reach));
					SetLeg(Out, true, Turn(LeftAxis, 16.0f * Reach), 14.0f * Reach);
					GripLeft = A < 0.42f ? 5.0f : 92.0f;
				}
				else if (FMath::Abs(In.SwingArc) >= 150.0f)
				{
					// The third blow: the open palm comes down from above with the whole body behind it.
					const float Down = Ramp(0.4f, 0.62f, A);
					const float Slam = Down * (1.0f - Ramp(0.85f, 1.0f, A));
					SetArm(Out, true, Turn(UpAxis, 6.0f) * ForwardArm(true, FMath::Lerp(105.0f, -28.0f, Down)), 15.0f * (1.0f - Down));
					Out.Rotations.Add(Spine01, Turn(LeftAxis, FMath::Lerp(10.0f, -22.0f, Down)));
					SetLeg(Out, true, Turn(LeftAxis, 26.0f * Slam), 32.0f * Slam);
					Out.PelvisOffset += FVector(0.0f, 0.0f, -35.0f * Slam);
					GripLeft = 10.0f;
				}
				else
				{
					// A straight punch: the fist drawn back, then driven out; the chest turns behind it.
					const float Pull = Ramp(0.0f, 0.34f, A) * (1.0f - Ramp(0.34f, 0.48f, A));
					const float Extend = Ramp(0.34f, 0.5f, A) * (1.0f - Ramp(0.78f, 1.0f, A));
					const float Aim = FMath::Sign(In.SwingArc) * 6.0f;
					SetArm(Out, true, FQuat::Slerp(FQuat::Slerp(Carry, HangingArm(true, 52.0f, -38.0f), Pull), Turn(UpAxis, 6.0f + Aim) * ForwardArm(true, -4.0f), Extend),
						FMath::Lerp(25.0f, 0.0f, Extend) + 45.0f * Pull);
					Out.Rotations.Add(Spine02, Turn(UpAxis, 16.0f * Pull - 14.0f * Extend) * Turn(LeftAxis, -6.0f * Extend));
					SetLeg(Out, true, Turn(LeftAxis, 16.0f * Extend), 16.0f * Extend);
					SetLeg(Out, false, Turn(LeftAxis, -10.0f * Extend), 6.0f * Extend);
					GripLeft = 92.0f;
				}
			}
		}
		else if (!bBodyBusy && In.Style == EVoxelPoseStyle_AF::Censer)
		{
			// Carry: Oriss hangs on its chain from the raised right hand, Ashel low in the left.
			SetArm(Out, false, HangingArm(false, 55.0f, 25.0f + ArmSwing * 0.3f), 35.0f);
			SetArm(Out, true, HangingArm(true, 65.0f, 15.0f - ArmSwing * 0.3f), 30.0f);
			GripLeft = GripRight = 80.0f;

			if (In.bBlocking)
			{
				// Guard: Vela drawn across the body by both hands.
				SetArm(Out, false, Turn(UpAxis, 30.0f) * ForwardArm(false, 25.0f), 80.0f);
				SetArm(Out, true, Turn(UpAxis, -30.0f) * ForwardArm(true, 25.0f), 80.0f);
				Out.Rotations.Add(Spine01, Turn(LeftAxis, -6.0f));
				Out.PelvisOffset += FVector(0.0f, 0.0f, -12.0f);
			}
			if (bSwinging && In.bSwingHeavy)
			{
				// The heavy swing of the censer: up over the head and down, the chain following.
				const float Pitch = FMath::Lerp(115.0f, -30.0f, SwingEased);
				SetArm(Out, false, ForwardArm(false, Pitch), 10.0f);
				Out.Rotations.Add(Spine01, Turn(LeftAxis, FMath::Lerp(8.0f, -18.0f, SwingEased)));
			}
			else if (bSwinging)
			{
				// A wide swing of the censer on its chain; the chest turns with it.
				const float Sweep = FMath::Lerp(In.SwingArc * 0.5f, -In.SwingArc * 0.5f, SwingEased);
				SetArm(Out, false, Turn(UpAxis, Sweep) * ForwardArm(false, -8.0f), 10.0f);
				Out.Rotations.Add(Spine02, Turn(UpAxis, Sweep * 0.25f) * Turn(LeftAxis, -5.0f));
			}
		}
		else if (!bBodyBusy && In.Style == EVoxelPoseStyle_AF::Bow)
		{
			const bool bReleasing = bSwinging && FMath::IsNearlyZero(In.SwingArc);
			GripLeft = 85.0f;

			if (In.bDrawing || In.bAiming || bReleasing)
			{
				// The bow arm points where the camera looks; the draw hand pulls the string to the chest.
				SetArm(Out, true, ForwardArm(true, In.AimPitch));
				const FQuat DrawUpper = Turn(LeftAxis, In.AimPitch) * Turn(UpAxis, In.bDrawing ? -20.0f : -45.0f);
				const FQuat DrawLower = Turn(LeftAxis, In.AimPitch) * Turn(UpAxis, In.bDrawing ? -150.0f : -120.0f);
				FQuat Upper = DrawUpper;
				FQuat Lower = DrawLower;
				if (bReleasing)
				{
					// After the release the draw hand flies back and opens.
					const float Recoil = 1.0f - SwingEased;
					Upper = FQuat::Slerp(DrawUpper, Turn(LeftAxis, In.AimPitch) * Turn(UpAxis, 10.0f), Recoil);
					Lower = FQuat::Slerp(DrawLower, Turn(LeftAxis, In.AimPitch), Recoil);
				}
				Out.Rotations.Add(UpperArmR, Upper);
				Out.Rotations.Add(LowerArmR, Lower);
				Out.Rotations.Add(Spine02, Turn(UpAxis, -12.0f) * Turn(LeftAxis, -4.0f));
				GripRight = bReleasing ? 10.0f : 55.0f;
			}
			else
			{
				// Relaxed: the bow hangs in the left hand, slightly forward.
				SetArm(Out, true, HangingArm(true, 68.0f, 12.0f + ArmSwing * 0.5f), 25.0f);
			}

			if (bSwinging && !FMath::IsNearlyZero(In.SwingArc))
			{
				// Kick: the right leg snaps forward and back.
				const float Kick = FMath::Sin(SwingEased * UE_PI) * 75.0f;
				SetLeg(Out, false, Turn(LeftAxis, Kick), -Kick * 0.8f + Kick);
				Out.Rotations.Add(Spine01, Turn(LeftAxis, 10.0f));
			}
		}
		else if (!bBodyBusy && bSwinging)
		{
			if (In.bSwingHeavy)
			{
				// Two-handed slam: both arms rise over the head and come down.
				const float Pitch = FMath::Lerp(120.0f, -40.0f, Ramp(0.55f, 0.8f, In.SwingAlpha));
				SetArm(Out, true, ForwardArm(true, Pitch));
				SetArm(Out, false, ForwardArm(false, Pitch));
				Out.Rotations.Add(Spine01, Turn(LeftAxis, FMath::Lerp(12.0f, -25.0f, Ramp(0.55f, 0.8f, In.SwingAlpha))));
				GripLeft = GripRight = 90.0f;
			}
			else
			{
				// Punch with the right arm.
				const float Reach = FMath::Sin(SwingEased * UE_PI);
				Out.Rotations.Add(UpperArmR, FQuat::Slerp(Out.Rotations.FindRef(UpperArmR), ForwardArm(false, 0.0f), Reach));
				Out.Rotations.Add(LowerArmR, FQuat::Slerp(Out.Rotations.FindRef(LowerArmR), ForwardArm(false, 0.0f), Reach));
				GripRight = 90.0f;
			}
		}
		else if (!bBodyBusy && In.WindupAlpha >= 0.0f && In.Style == EVoxelPoseStyle_AF::Unarmed)
		{
			// Enemy windup: a big, readable pose the player learns to dodge on (GDD 15: telegraphs).
			const float Raise = FMath::InterpEaseOut(0.0f, 1.0f, FMath::Clamp(In.WindupAlpha, 0.0f, 1.0f), 2.0f);
			const float Tremble = FMath::Sin(In.Time * 30.0f) * 2.0f * Raise;
			if (In.bSwingHeavy)
			{
				// Both arms rise over the head, the back arches.
				const float Pitch = 120.0f * Raise + Tremble;
				SetArm(Out, true, FQuat::Slerp(Out.Rotations.FindRef(UpperArmL), ForwardArm(true, Pitch), Raise));
				SetArm(Out, false, FQuat::Slerp(Out.Rotations.FindRef(UpperArmR), ForwardArm(false, Pitch), Raise));
				Out.Rotations.Add(Spine01, Turn(LeftAxis, 14.0f * Raise));
			}
			else
			{
				// The right arm is pulled far back, the chest twists away from the target.
				const FQuat Back = Turn(UpAxis, -35.0f) * ForwardArm(false, -50.0f + Tremble);
				SetArm(Out, false, FQuat::Slerp(Out.Rotations.FindRef(UpperArmR), Back, Raise), 100.0f * Raise);
				Out.Rotations.Add(Spine02, Turn(UpAxis, -25.0f * Raise));
			}
			GripLeft = GripRight = 90.0f;
		}

		// ---------- Hero skill motions (they replace the weapon pose) ----------
		if (!bBodyBusy && In.MotionAlpha >= 0.0f)
		{
			BuildMotion(In, Out, GripLeft, GripRight, bPointRight);
		}

		// ---------- The body behind a blow: the hips drop, the chest drives into it, the front foot steps ----------
		if (!bBodyBusy && bSwinging && In.MotionAlpha < 0.0f)
		{
			const float A = FMath::Clamp(In.SwingAlpha, 0.0f, 1.0f);
			const float Weight = In.bSwingHeavy ? 1.6f : 1.0f;
			const float Coil = Ramp(0.0f, In.bSwingHeavy ? 0.34f : 0.2f, A) * (1.0f - Ramp(0.2f, 0.45f, A));
			const float Drive = Ramp(In.bSwingHeavy ? 0.32f : 0.18f, In.bSwingHeavy ? 0.5f : 0.4f, A) * (1.0f - Ramp(0.65f, 1.0f, A));
			AddTurn(Out, Spine01, Turn(LeftAxis, (4.0f * Coil - 7.0f * Drive) * Weight));
			AddTurn(Out, ThighL, Turn(LeftAxis, 10.0f * Drive * Weight));
			AddTurn(Out, ThighR, Turn(LeftAxis, -6.0f * Drive * Weight));
			Out.PelvisOffset += FVector(0.0f, 0.0f, (6.0f * Coil - 18.0f * Drive) * Weight);
		}

		// ---------- Reactions on top of everything ----------
		BuildReactions(In, Out);

		// ---------- Cloth: a skirt or a mantle hangs between the thighs, a cloak streams back with speed ----------
		{
			const FQuat Between = FQuat::Slerp(Existing(Out, ThighL), Existing(Out, ThighR), 0.5f);
			const float Flutter = FMath::Sin(In.Time * 6.0f + In.WalkPhase) * 2.0f * Stride;
			const FQuat Lag = Turn(LeftAxis, -(4.0f + 5.0f * RunShare) * Stride + (In.bFalling ? 10.0f : 0.0f) + Flutter);
			Out.Rotations.Add(TEXT("skirt"), Lag * FQuat::Slerp(FQuat::Identity, Between, 0.45f));
			Out.Rotations.Add(TEXT("cloak"), Turn(LeftAxis, -(6.0f + 10.0f * RunShare) * Stride - (In.bFalling ? 18.0f : 0.0f) + Flutter) * Existing(Out, Spine02));
		}

		// ---------- Ping: point at the spot with the free hand ----------
		if (!bBodyBusy && In.PingAlpha >= 0.0f)
		{
			const float Point = FMath::Sin(FMath::Clamp(In.PingAlpha, 0.0f, 1.0f) * UE_PI);
			const bool bLeftHand = HasHandWeapon(In.Style);
			const FName Upper = bLeftHand ? UpperArmL : UpperArmR;
			const FName Lower = bLeftHand ? LowerArmL : LowerArmR;
			const FQuat Pointing = Turn(UpAxis, bLeftHand ? -10.0f : 10.0f) * ForwardArm(bLeftHand, 25.0f + In.AimPitch * 0.5f);
			Out.Rotations.Add(Upper, FQuat::Slerp(Out.Rotations.FindRef(Upper), Pointing, Point));
			Out.Rotations.Add(Lower, FQuat::Slerp(Out.Rotations.FindRef(Lower), Pointing, Point));
			if (bLeftHand)
			{
				GripLeft = 85.0f;
			}
			else
			{
				GripRight = 85.0f;
				bPointRight = true;
			}
		}

		SetGrip(Out, true, GripLeft, !bPointRight && In.PingAlpha >= 0.0f && HasHandWeapon(In.Style));
		SetGrip(Out, false, GripRight, bPointRight);
	}

	void ComputeRefComponentRotations(const FReferenceSkeleton& Skeleton, TArray<FQuat>& OutRotations)
	{
		const TArray<FTransform>& RefLocal = Skeleton.GetRefBonePose();
		OutRotations.SetNum(RefLocal.Num());
		for (int32 Index = 0; Index < RefLocal.Num(); ++Index)
		{
			const int32 Parent = Skeleton.GetParentIndex(Index);
			OutRotations[Index] = Parent == INDEX_NONE ? RefLocal[Index].GetRotation() : (OutRotations[Parent] * RefLocal[Index].GetRotation()).GetNormalized();
		}
	}

	void ToLocalTransforms(const FReferenceSkeleton& Skeleton, const TArray<FQuat>& RefComponentRotations,
		const FVoxelPoseResult_AF& Pose, TArray<FTransform>& OutLocal)
	{
		const TArray<FTransform>& RefLocal = Skeleton.GetRefBonePose();
		const int32 Count = RefLocal.Num();
		TArray<FQuat> Component;
		Component.SetNum(Count);
		OutLocal.SetNum(Count);

		for (int32 Index = 0; Index < Count; ++Index)
		{
			const int32 Parent = Skeleton.GetParentIndex(Index);
			const FName Name = Skeleton.GetBoneName(Index);

			// Listed bones: the authored model-space rotation on top of the bind pose. Others follow the parent rigidly.
			if (const FQuat* Delta = Pose.Rotations.Find(Name))
			{
				Component[Index] = (Pose.RootRotation * *Delta * RefComponentRotations[Index]).GetNormalized();
			}
			else if (Parent == INDEX_NONE)
			{
				Component[Index] = (Pose.RootRotation * RefComponentRotations[Index]).GetNormalized();
			}
			else
			{
				Component[Index] = (Component[Parent] * RefLocal[Index].GetRotation()).GetNormalized();
			}

			FTransform Local = RefLocal[Index];
			Local.SetRotation(Parent == INDEX_NONE ? Component[Index] : (Component[Parent].Inverse() * Component[Index]).GetNormalized());
			if (Parent == INDEX_NONE)
			{
				Local.AddToTranslation(Pose.RootOffset);
			}
			else if (Name == Bones::Pelvis)
			{
				Local.AddToTranslation(Component[Parent].Inverse().RotateVector(Pose.PelvisOffset));
			}
			OutLocal[Index] = Local;
		}
	}
}
