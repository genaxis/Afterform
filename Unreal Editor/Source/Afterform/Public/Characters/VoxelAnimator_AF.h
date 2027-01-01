#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VoxelAnimator_AF.generated.h"

class ACharacterBase_AF;
class UAnimSequence;
class UPoseableMeshComponent;
class USkeletalMesh;
class UStaticMesh;
class UStaticMeshComponent;
struct FVoxelPoseInput_AF;

/** How a voxel character holds its weapons; decides the poses used for attacks, guard and aiming. */
UENUM(BlueprintType)
enum class EVoxelPoseStyle_AF : uint8
{
	/** No weapon: punches and two-handed slams (enemies). */
	Unarmed UMETA(DisplayName = "Unarmed"),

	/** Two-handed sword in the right hand (Hans). */
	Sword UMETA(DisplayName = "Sword"),

	/** Bow in the left hand, the right hand draws (Gwil). */
	Bow UMETA(DisplayName = "Bow"),

	/** Spear in the right hand, the left guides it: thrusts instead of sweeps (Lancer). */
	Spear UMETA(DisplayName = "Spear"),

	/** Saber in the right hand, a blaster in the left, two modes (Nemo): one-handed sweeps or aimed shots. */
	Hybrid UMETA(DisplayName = "Hybrid"),

	/** A pistol in each hand (Rice): both aimed forward, shots from alternating hands. */
	Akimbo UMETA(DisplayName = "Akimbo"),

	/** A thrower with a grenade in the right hand and a bag at the hip (Spite): overhand throws, a big lob. */
	Thrower UMETA(DisplayName = "Thrower"),

	/** A long rifle in both hands (Umas): carried low, shouldered to aim, kneels when settled. */
	Rifle UMETA(DisplayName = "Rifle"),

	/** A halberd in the right hand, a shield in the left (Callisto): thrusts, a wide sweep, the rapier for the heavy blow. */
	Commander UMETA(DisplayName = "Commander"),

	/** A long pole in both hands (Zart): thrusts like a spear, a heavy slam on the ground. */
	Staff UMETA(DisplayName = "Staff"),

	/** One great mechanical left arm and no right arm (Okin): it punches, grabs and guards alone. */
	MechArm UMETA(DisplayName = "Mech Arm"),

	/** A censer on a chain in the right hand, a small bell in the left (Frida). */
	Censer UMETA(DisplayName = "Censer")
};

/** When a weapon shows: some swap during the heavy blow (Callisto's halberd gives way to the rapier). */
UENUM(BlueprintType)
enum class EWeaponSwap_AF : uint8
{
	/** It is always there. */
	Always UMETA(DisplayName = "Always"),

	/** It disappears during a heavy swing. */
	HiddenInHeavy UMETA(DisplayName = "Hidden In Heavy"),

	/** It shows only during a heavy swing. */
	OnlyInHeavy UMETA(DisplayName = "Only In Heavy")
};

/** Which axis of a weapon mesh runs along its length (the blade, the barrel). */
UENUM(BlueprintType)
enum class EWeaponAxis_AF : uint8
{
	/** Mesh +Z (Nesk, Trion, Raito, the bow). */
	PlusZ UMETA(DisplayName = "+Z"),

	/** Mesh +X (the saber Spek, the blaster Vex). */
	PlusX UMETA(DisplayName = "+X"),

	/** Mesh -Y (Rice's pistols: the barrel points to -Y). */
	MinusY UMETA(DisplayName = "-Y")
};

/** One weapon or item model carried by a voxel character. */
USTRUCT(BlueprintType)
struct AFTERFORM_API FWeaponModel_AF
{
	GENERATED_BODY()

	/** Static mesh of the weapon (its origin is the grip). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Weapon")
	TObjectPtr<UStaticMesh> Mesh;

	/** Bone the weapon is attached to (hand_r, hand_l, spine_02...). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Weapon")
	FName Bone;

	/** Grip position relative to the bone joint, in the model's axes (X = left, Y = forward, Z = up), in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Weapon")
	FVector Offset = FVector::ZeroVector;

	/**
	 * Orientation of the weapon in the model's axes while the character stands at rest.
	 * Example: a sword whose blade is the mesh's +Z, carried pointing forward and up = Roll 60.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Weapon")
	FRotator RestRotation = FRotator::ZeroRotator;

	/** If true, the weapon keeps RestRotation whatever the arm does (a bow stays upright); otherwise it moves rigidly with the bone. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Weapon")
	bool bKeepUpright = false;

	/**
	 * If true, the weapon continues the arm (mesh +Z = out of the fist): a hammer hangs down with a hanging arm and
	 * rises over the head with a raised one. RestRotation then only spins it around its own length.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Weapon")
	bool bAlongArm = false;

	/**
	 * The axis of the mesh that runs along the weapon. Every rule above treats the weapon as if its length were +Z; a
	 * weapon modelled along another axis is first turned so its length lies on +Z.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Weapon")
	EWeaponAxis_AF LongAxis = EWeaponAxis_AF::PlusZ;

	/** When the weapon shows. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Weapon")
	EWeaponSwap_AF Swap = EWeaponSwap_AF::Always;
};

/** Names of the animation clips a voxel character can have (keys of the hero / enemy data Animations map). */
namespace VoxelClips_AF
{
	AFTERFORM_API extern const FName Idle;
	AFTERFORM_API extern const FName Walk;
	AFTERFORM_API extern const FName Jog;
	AFTERFORM_API extern const FName Run;
	AFTERFORM_API extern const FName Fall;
	AFTERFORM_API extern const FName AirJump;
	/**
	 * How a hero rests in the Interworld while nobody is inside (owner, 2026-11-12: no pedestals, the heroes sit and stand
	 * about): sitting on a stone, kneeling on one knee, leaning with the arms crossed, standing watch with a hand over the eyes.
	 * Held poses: the clip ends in the pose and the animator keeps it.
	 */
	AFTERFORM_API extern const FName HubSit;
	AFTERFORM_API extern const FName HubKneel;
	AFTERFORM_API extern const FName HubLean;
	AFTERFORM_API extern const FName HubWatch;
	/** A long fall through the open air: spread flat on the wind (2026-11-12). */
	AFTERFORM_API extern const FName FreeFall;
	AFTERFORM_API extern const FName Dodge;
	AFTERFORM_API extern const FName Mantle;
	AFTERFORM_API extern const FName Stunned;
	AFTERFORM_API extern const FName Death;
	AFTERFORM_API extern const FName Soul;
	AFTERFORM_API extern const FName AttackLight1;
	AFTERFORM_API extern const FName AttackLight2;
	AFTERFORM_API extern const FName AttackLight3;
	AFTERFORM_API extern const FName AttackHeavy;
	AFTERFORM_API extern const FName Guard;
	AFTERFORM_API extern const FName Aim;
	AFTERFORM_API extern const FName Draw;
	AFTERFORM_API extern const FName Release;
	AFTERFORM_API extern const FName Kick;
	AFTERFORM_API extern const FName Punch;
	AFTERFORM_API extern const FName Slam;
	AFTERFORM_API extern const FName Ping;
	AFTERFORM_API extern const FName WindupSlam;
	AFTERFORM_API extern const FName WindupPunch;

	/** Hero skill motions. Sword (Hans): Anvil Strike, Stand on the Bridge, Sundering. Bow (Gwil): Ebb, Dexo Volley, Coral Snare. */
	AFTERFORM_API extern const FName SkillAnvil;
	AFTERFORM_API extern const FName SkillBridge;
	AFTERFORM_API extern const FName SkillSunder;

	/** Executioner (Gark, sword style with Trion): Grim Stride, the Mask of the Condemned, the Last Sentence (his own Awakening). */
	AFTERFORM_API extern const FName SkillStep;
	AFTERFORM_API extern const FName SkillMask;
	AFTERFORM_API extern const FName AwakenSentence;

	/** Nemo's protocol switch: the saber and the blaster trade places across the chest. */
	AFTERFORM_API extern const FName SkillSwitch;
	AFTERFORM_API extern const FName SkillEbb;
	AFTERFORM_API extern const FName SkillDexo;
	AFTERFORM_API extern const FName SkillSnare;

	/** Spear (Lancer): Ash Lunge, Hold the Line (the spear planted), Thrown Raito. */
	AFTERFORM_API extern const FName SkillLunge;
	AFTERFORM_API extern const FName SkillPlant;
	AFTERFORM_API extern const FName SkillThrow;

	/** Hybrid (Nemo): Servo Step, True Line (the scan). Akimbo (Rice): Sessil's jet, Crossfire, Amber Burst. */
	AFTERFORM_API extern const FName SkillServo;
	AFTERFORM_API extern const FName SkillScan;
	AFTERFORM_API extern const FName SkillJet;
	AFTERFORM_API extern const FName SkillFan;
	AFTERFORM_API extern const FName SkillBurst;

	/** Thrower (Spite): the jack-in-the-box jump, the doll's toss, the false sign. Rifle (Umas): the slide, the kit, the drone. */
	AFTERFORM_API extern const FName SkillSpring;
	AFTERFORM_API extern const FName SkillGift;
	AFTERFORM_API extern const FName SkillTarget;
	AFTERFORM_API extern const FName SkillSlide;
	AFTERFORM_API extern const FName SkillDeploy;
	AFTERFORM_API extern const FName SkillDrone;

	/** Commander (Callisto): pointing out the target, planting the banner, giving an order. Staff (Zart): former prototype motions and the new refill and small anomalies. */
	AFTERFORM_API extern const FName SkillPoint;
	AFTERFORM_API extern const FName SkillBanner;
	AFTERFORM_API extern const FName SkillOrder;
	AFTERFORM_API extern const FName SkillUnroll;
	AFTERFORM_API extern const FName SkillSeal;
	AFTERFORM_API extern const FName SkillCancel;
	AFTERFORM_API extern const FName SkillRefill;
	AFTERFORM_API extern const FName SkillSmallAnomalies;

	/** Mech arm (Okin): the dash, the arm raised, Rift Palm. Censer (Frida): the toll of the bell, the veil, taking in the effects. */
	AFTERFORM_API extern const FName SkillCharge;
	AFTERFORM_API extern const FName SkillRaise;
	AFTERFORM_API extern const FName SkillPalm;
	AFTERFORM_API extern const FName SkillToll;
	AFTERFORM_API extern const FName SkillVeil;
	AFTERFORM_API extern const FName SkillFilter;

	/** The Awakening (ultimate): the hero raises the weapon to the sky (the pose depends on the weapon style). */
	AFTERFORM_API extern const FName Awaken;

	/** Reactions every character has: a flinch from a hit, a stagger from a heavy hit, a landing after a fall. */
	AFTERFORM_API extern const FName HitReact;
	AFTERFORM_API extern const FName HitStagger;
	AFTERFORM_API extern const FName Land;
}

/**
 * Animation of a rigid voxel character (every body part follows one bone).
 * - With animation clips (baked by the console command Afterform.BakeAnimations, editable in the editor):
 *   locomotion clips are blended by speed, actions play on the upper body, big states (death, climbing, dodge...)
 *   on the whole body, and the chest bends toward the camera while aiming.
 * - Without clips the same poses are built live from code (VoxelPose_AF).
 * Runs on every machine from replicated movement and gameplay tags, so everybody sees the same motion.
 */
UCLASS(ClassGroup = (Afterform), meta = (BlueprintSpawnableComponent))
class AFTERFORM_API UVoxelAnimator_AF : public UActorComponent
{
	GENERATED_BODY()

public:
	UVoxelAnimator_AF();

	/**
	 * Connects the animator to the body mesh, gives it the model, its clips and creates the weapon meshes.
	 * JogSpeed is the character's normal running speed (cm/s): it decides when walk, jog or sprint clips play.
	 */
	void Setup(UPoseableMeshComponent* InBody, USkeletalMesh* Model, EVoxelPoseStyle_AF InStyle, const TArray<FWeaponModel_AF>& Weapons,
		const TMap<FName, TObjectPtr<UAnimSequence>>& InClips, float InJogSpeed);

	/**
	 * The static-mesh body (owner, 2026-11-08): the model is shown rigid in its rest pose, as a child of InBody (so turns
	 * of the whole body still show), and the weapons sit on its sockets. Returns the new mesh component, or null.
	 */
	UStaticMeshComponent* SetupStatic(UPoseableMeshComponent* InBody, UStaticMesh* Model, EVoxelPoseStyle_AF InStyle, const TArray<FWeaponModel_AF>& Weapons);

	/** The static-mesh body, or null. */
	UStaticMeshComponent* GetStaticBody() const { return StaticBody; }

	/** True once a model is set up. */
	bool HasModel() const { return bHasModel || StaticBody != nullptr; }

	/** True when baked clips drive the body (false = live poses from code). */
	bool UsesClips() const { return Clips.Num() > 0; }

	/** Starts an attack motion (Duration in seconds, sweep width, heavy flag; with a bow, Arc 0 = arrow release). */
	void PlaySwing(float Duration, float ArcDegrees, bool bHeavy);

	/** Starts the pointing gesture of a ping. */
	void PlayPing();

	/**
	 * Plays a named one-shot motion (a skill, the Awakening; see VoxelClips_AF) over Duration seconds. With bHoldLastFrame
	 * the clip plays at its own speed and its end pose is held until Duration ends (a held stance). Names without a clip
	 * for this character do nothing.
	 */
	void PlayMotion(FName Clip, float Duration, bool bHoldLastFrame = false);

	/** Seconds the current motion has played (0 when none plays): a held pose is reached once this passes the clip's length. */
	float GetMotionTime() const { return MotionDuration > 0.0f ? MotionElapsed : 0.0f; }

	/** True when a model is set up and some bone is turned away from the model's rest pose (the T-pose): the body is posed. */
	bool IsPosed() const;

	/** What the animator is doing, in one line (for tests and logs). */
	FString Describe() const;

	/**
	 * A hit landed on this character: a flinch of the upper body, or a stagger with a step back when bHeavy. Added on top
	 * of whatever the body does. Never during an enemy's attack windup (the telegraph must stay readable) or a skill motion.
	 */
	void PlayHitReaction(bool bHeavy);

	/** Enemies: true = the attack is a two-handed slam (windup raises both arms), false = a punch / thrust. */
	void SetHeavyAttacks(bool bHeavy) { bHeavyAttacks = bHeavy; }

	/** Shows or hides the carried weapons (Soul Form has no weapon). */
	void SetWeaponsVisible(bool bVisible);

	/** Weapon mesh components created by Setup, in the same order as the weapon list. */
	const TArray<TObjectPtr<UStaticMeshComponent>>& GetWeaponComponents() const { return WeaponComponents; }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	/** Reads what the character is doing (speed, states, attack progress). */
	void GatherInput(float DeltaTime, FVoxelPoseInput_AF& OutInput);

	/** Pose from the baked clips. */
	void PoseFromClips(const FVoxelPoseInput_AF& Input, TArray<FTransform>& OutLocal);

	/** Samples one clip at Time (seconds) into parent-space transforms of every mesh bone. */
	void SampleClip(const UAnimSequence* Clip, float Time, TArray<FTransform>& OutLocal) const;

	/** Returns the clip with this name, or null. */
	const UAnimSequence* FindClip(FName Name) const;

	/** Keeps upright weapons upright and lines the sword up with the arm during swings. */
	void UpdateWeaponOrientation();

	/**
	 * Adds the change a clip makes between its first frame and Time onto InOut, scaled by Weight (only where Mask is true).
	 * Used for reactions, so a flinch works over walking, attacking or standing alike.
	 */
	void AddClipDelta(const UAnimSequence* Clip, float Time, float Weight, const TArray<bool>* Mask, TArray<FTransform>& InOut) const;

	/** Adds breathing and a slow look around to a held resting pose of the Interworld (HubSit, HubKneel, HubLean, HubWatch). */
	void AddRestingLife(TArray<FTransform>& OutLocal) const;

	/** Falls faster than this (cm/s, downward) end with a landing crouch. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Animation", meta = (ClampMin = "0"))
	float LandSpeed = 1100.0f;

	/** How fast the final pose follows its target (higher = snappier). Softens switches between clips. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Animation", meta = (ClampMin = "1"))
	float BlendSpeed = 22.0f;

	/** How fast layers (attacks, states) fade in and out. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Animation", meta = (ClampMin = "1"))
	float LayerBlendSpeed = 14.0f;

	/** Distance (cm) covered by one walking cycle (two steps) at jog speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Animation", meta = (ClampMin = "10"))
	float StrideLength = 750.0f;

	/** Durations used to play one-shot clips at the right speed (they match the abilities). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Animation", meta = (ClampMin = "0.05"))
	float DodgeDuration = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Animation", meta = (ClampMin = "0.05"))
	float MantleDuration = 0.65f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Animation", meta = (ClampMin = "0.05"))
	float DeathDuration = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Animation", meta = (ClampMin = "0.05"))
	float PingDuration = 0.8f;

	/** Seconds an enemy takes to reach its full windup pose once the telegraph starts (then it holds it). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Animation", meta = (ClampMin = "0.05"))
	float WindupRaiseTime = 0.45f;

private:
	/** The posed body mesh. */
	UPROPERTY(Transient)
	TObjectPtr<UPoseableMeshComponent> Body;

	/** Weapon meshes attached to the body. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> WeaponComponents;

	/** The static-mesh body, when the model is one (no bones are posed then). */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> StaticBody;

	/** Baked clips by name. */
	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UAnimSequence>> Clips;

	/** Weapon descriptions matching WeaponComponents. */
	TArray<FWeaponModel_AF> WeaponModels;

	/** How the character holds its weapons. */
	EVoxelPoseStyle_AF Style = EVoxelPoseStyle_AF::Unarmed;

	/** True once Setup succeeded. */
	bool bHasModel = false;

	/** Normal running speed of the character (cm/s). */
	float JogSpeed = 1800.0f;

	/** Bind pose (parent space) and its component-space rotations. */
	TArray<FTransform> ReferencePose;
	TArray<FQuat> RefComponentRotations;

	/** Skeleton bone index of every mesh bone (for sampling clips). */
	TArray<int32> MeshToSkeleton;

	/** True for bones of the upper body (spine and everything above it): actions only move these. */
	TArray<bool> UpperBodyMask;

	/** Current smoothed pose (parent space). */
	TArray<FTransform> CurrentPose;

	/** Layer weights, smoothed. */
	float ActionWeight = 0.0f;
	float FullBodyWeight = 0.0f;
	FName LastAction;
	FName LastFullBody;

	/** Walking cycle phase in radians. */
	float WalkPhase = 0.0f;

	/** Running time for idle breathing and soul floating. */
	float IdleTime = 0.0f;

	/** Attack motion. */
	float SwingElapsed = 0.0f;
	float SwingDuration = 0.0f;
	float SwingArc = 0.0f;
	bool bSwingHeavy = false;

	/** The character's weapons are shown at all (false in Soul Form). */
	bool bWeaponsShown = true;

	/** The light of the swing (created at the first swing on machines that draw; null on a dedicated server). */
	UPROPERTY(Transient)
	TObjectPtr<class UWeaponTrail_AF> Trail;

	/** True while the swing running now leaves a trail (a melee blow; shots and pings do not). */
	bool bTrailing = false;

	/** Feeds the trail the real blade of this frame (owner, 2026-11-09: the trail follows the weapon in any animation). */
	void UpdateTrail();

	/** Ping gesture progress (negative = none). */
	float PingElapsed = -1.0f;

	/** Time spent in one-shot states (negative = not in the state). */
	float DeathTime = -1.0f;
	float MantleTime = -1.0f;
	float DodgeTime = -1.0f;
	float WindupTime = -1.0f;

	/** Enemies: the attack is a slam (true) or a punch (false). */
	bool bHeavyAttacks = false;

	/** The skill motion playing (or the last one, while it fades out), its timer, length and hold mode. */
	FName Motion;
	float MotionElapsed = 0.0f;
	float MotionDuration = 0.0f;
	bool bMotionHold = false;

	/** Weight of the skill motion layer, smoothed. */
	float MotionWeight = 0.0f;

	/** Time since the last hit reaction started (negative = none) and whether it is a stagger. */
	float HitElapsed = -1.0f;
	bool bHitHeavy = false;

	/** Time since landing (negative = none), how hard the landing was (0..1), and the fall speed seen last frame. */
	float LandElapsed = -1.0f;
	float LandStrength = 0.0f;
	float LastFallSpeed = 0.0f;

	/** Seconds since the second jump in the air started (negative = none). */
	float AirJumpElapsed = -1.0f;

	/** Vertical speed of the last frame (cm/s): a sudden rise in the air is the second jump. */
	float LastVerticalSpeed = 0.0f;
	bool bWasFalling = false;

	/** Seconds the body has been falling, and how far it lies flat on the wind now (0..1). */
	float FallElapsed = 0.0f;
	float FreeFallWeight = 0.0f;

public:
	/** How far the body lies flat in a long fall, 0..1: the owner turns the whole model by it. */
	float GetFreeFallWeight() const { return FreeFallWeight; }

	/** A fall becomes a free fall after this many seconds, at this speed down (cm/s), with this much air under the feet (cm). */
	static constexpr float FreeFallAfter = 0.9f;
	static constexpr float FreeFallSpeed = 2200.0f;
	static constexpr float FreeFallRoom = 2600.0f;
};
