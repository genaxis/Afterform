#pragma once

#include "CoreMinimal.h"
#include "Characters/VoxelAnimator_AF.h"

struct FReferenceSkeleton;

/**
 * Everything a voxel character pose depends on. Filled from the live character at runtime,
 * or from a clip description when animations are baked into assets.
 */
struct AFTERFORM_API FVoxelPoseInput_AF
{
	/** How the character holds its weapons. */
	EVoxelPoseStyle_AF Style = EVoxelPoseStyle_AF::Unarmed;

	/** Running time in seconds (breathing, swaying). */
	float Time = 0.0f;

	/** Walking cycle phase in radians (0..2 pi = two steps). */
	float WalkPhase = 0.0f;

	/** How big the steps are: 0 = standing, 0.45 = walk, 1 = jog, 1.4 = sprint. */
	float Stride = 0.0f;

	/** Movement direction in the model's axes (X = left, Y = forward). */
	FVector MoveDirection = FVector(0.0f, 1.0f, 0.0f);

	/** True when moving backward (arms swing the other way). */
	bool bBackward = false;

	/** Body states. */
	bool bFalling = false;
	bool bStunned = false;
	bool bBlocking = false;
	bool bAiming = false;
	bool bDrawing = false;

	/** The hero's second mode (Nemo: the blaster Vex instead of the saber Spek). */
	bool bAltMode = false;

	/** Progress (0..1) of one-shot full-body motions; negative = not happening. */
	float DeathAlpha = -1.0f;
	float SoulAlpha = -1.0f;
	float DodgeAlpha = -1.0f;
	float MantleAlpha = -1.0f;

	/** Camera pitch in degrees (aiming up / down). */
	float AimPitch = 0.0f;

	/** Attack motion: progress 0..1 (negative = none), sweep width in degrees, heavy flag. Arc 0 with a bow = arrow release. */
	float SwingAlpha = -1.0f;
	float SwingArc = 0.0f;
	bool bSwingHeavy = false;

	/** Ping gesture progress 0..1 (negative = none). */
	float PingAlpha = -1.0f;

	/**
	 * Enemy attack windup 0..1 (negative = none): the readable "about to hit" pose held during the telegraph.
	 * bSwingHeavy picks the slam windup (both arms raised) instead of the punch windup (arm pulled back).
	 */
	float WindupAlpha = -1.0f;

	/** A named one-shot motion (a hero skill or the Awakening, see VoxelClips_AF) and its progress 0..1 (negative = none). */
	FName Motion;
	float MotionAlpha = -1.0f;

	/** Hit reaction progress 0..1 (negative = none); bHitHeavy = a stagger with a step back instead of a flinch. */
	float HitAlpha = -1.0f;
	bool bHitHeavy = false;

	/** Landing after a fall: progress 0..1 (negative = none). */
	float LandAlpha = -1.0f;

	/**
	 * Where in its flight an airborne body is, from its vertical speed: 0 = leaving the ground fast, 0.5 = the top of
	 * the jump, 1 = falling fast. The Fall clip is baked over this range and played at the matching time.
	 */
	float AirAlpha = 0.5f;

	/** The second jump in the air (a tuck with the legs cycling and an arm swing): progress 0..1 (negative = none). */
	float AirJumpAlpha = -1.0f;

	/**
	 * A long fall through the open air (owner, 2026-11-12): the body lies on the wind, belly down, arms and legs spread wide.
	 * The pose gives the limbs; the hero turns the whole body flat around its middle (AHeroCharacter_AF::UpdateBodyPose).
	 */
	bool bFreeFall = false;
};

/** A pose: target rotation of bones in the model's axes, plus root and pelvis offsets. */
struct AFTERFORM_API FVoxelPoseResult_AF
{
	/** Rotation added to the bind pose of each listed bone, in the model's axes. Unlisted bones follow their parent rigidly. */
	TMap<FName, FQuat> Rotations;

	/** Extra rotation and offset of the whole body (falling down, floating). */
	FQuat RootRotation = FQuat::Identity;
	FVector RootOffset = FVector::ZeroVector;

	/** Extra offset of the hips (bobbing steps, crouching). */
	FVector PelvisOffset = FVector::ZeroVector;
};

/**
 * Pose authoring for the rigid voxel characters. The same code feeds the baked animation assets
 * (Afterform.BakeAnimations) and the live fallback when a character has no baked clip.
 * Axes: X = the character's left, Y = forward, Z = up (the T-pose model faces +Y).
 */
namespace VoxelPose_AF
{
	/** Bone names of the voxel skeleton made by Utilities/VoxToGltf.py (Mannequin-like). */
	namespace Bones
	{
		AFTERFORM_API extern const FName Root;
		AFTERFORM_API extern const FName Pelvis;
		AFTERFORM_API extern const FName Spine01;
		AFTERFORM_API extern const FName Spine02;
		AFTERFORM_API extern const FName Neck;
		AFTERFORM_API extern const FName Head;
		AFTERFORM_API extern const FName UpperArmL;
		AFTERFORM_API extern const FName LowerArmL;
		AFTERFORM_API extern const FName HandL;
		AFTERFORM_API extern const FName UpperArmR;
		AFTERFORM_API extern const FName LowerArmR;
		AFTERFORM_API extern const FName HandR;
		AFTERFORM_API extern const FName ThighL;
		AFTERFORM_API extern const FName CalfL;
		AFTERFORM_API extern const FName FootL;
		AFTERFORM_API extern const FName ThighR;
		AFTERFORM_API extern const FName CalfR;
		AFTERFORM_API extern const FName FootR;
	}

	/** Lengths (seconds) of the reaction clips: a flinch, a stagger, a landing. The baker and the animator share them. */
	constexpr float HitReactLength = 0.3f;
	constexpr float HitStaggerLength = 0.55f;
	constexpr float LandLength = 0.32f;

	/** Length (seconds) of the second jump's motion. */
	constexpr float AirJumpLength = 0.42f;

	/** How far the hips come down when a character sits on a stone or kneels (cm, in the model's own size). */
	constexpr float SitDrop = 110.0f;
	constexpr float KneelDrop = 108.0f;

	/** Vertical speed (cm/s) that counts as "fast" for the arc of a jump: the jump's own launch speed, about. */
	constexpr float AirArcSpeed = 2000.0f;

	/** True for motions that move only the upper body (the legs keep walking). */
	AFTERFORM_API bool IsUpperBodyMotion(FName Motion);

	/** Builds the pose for the given input. */
	AFTERFORM_API void Build(const FVoxelPoseInput_AF& Input, FVoxelPoseResult_AF& Out);

	/**
	 * Turns a pose into parent-space bone transforms of the given skeleton (what animation assets and the poseable mesh store).
	 * RefComponentRotations are the bind-pose rotations of every bone in component space.
	 */
	AFTERFORM_API void ToLocalTransforms(const FReferenceSkeleton& Skeleton, const TArray<FQuat>& RefComponentRotations,
		const FVoxelPoseResult_AF& Pose, TArray<FTransform>& OutLocal);

	/** Bind-pose component-space rotation of every bone. */
	AFTERFORM_API void ComputeRefComponentRotations(const FReferenceSkeleton& Skeleton, TArray<FQuat>& OutRotations);

	/** Model-space rotation of the right hand in the sword carry pose (used to seat the sword in the hand). */
	AFTERFORM_API FQuat SwordCarryHand();

	/** Model-space rotation of the right hand in the spear carry pose (the spear held upright at the side). */
	AFTERFORM_API FQuat SpearCarryHand();

	/** True for styles whose right-hand weapon follows the arm in strikes (sword, spear). */
	AFTERFORM_API bool HasHandWeapon(EVoxelPoseStyle_AF Style);

	/** The carry rotation of the right hand for a style with a hand weapon (sword or spear). */
	AFTERFORM_API FQuat CarryHand(EVoxelPoseStyle_AF Style);
}
