#pragma once

#include "CoreMinimal.h"
#include "Characters/CharacterBase_AF.h"
#include "HeroCharacter_AF.generated.h"

class AEnemyCharacter_AF;
class APlayerState_AF;
class UCameraComponent;
class UHeroData_AF;
class UInputConfig_AF;
class UVoxelAnimator_AF;
class UPoseableMeshComponent;
class USceneComponent;
class AAbyssPortal_AF;
class USpringArmComponent;
struct FInputActionValue;

/**
 * Playable hero. Third-person camera (GDD 4.2), Enhanced Input routed to abilities through input tags,
 * hero data (name, resource, abilities), Soul Form and the safe point used by the Return Protocol.
 *
 * Without a HeroData asset the class plays as Hans with the abilities listed in DefaultAbilities.
 */
UCLASS(Blueprintable)
class AFTERFORM_API AHeroCharacter_AF : public ACharacterBase_AF
{
	GENERATED_BODY()

public:
	AHeroCharacter_AF();

	/** Hero description asset. Optional: when empty the C++ defaults (Hans) are used. */
	UFUNCTION(BlueprintPure, Category = "Afterform|Hero")
	const UHeroData_AF* GetHeroData() const { return HeroData; }

	/** Name of the personal resource for the HUD (Resolve, Focus...). */
	UFUNCTION(BlueprintPure, Category = "Afterform|Hero")
	FText GetResourceName() const;

	/** Color of the personal resource bar. */
	UFUNCTION(BlueprintPure, Category = "Afterform|Hero")
	FLinearColor GetResourceColor() const;

	virtual FText GetDisplayName() const override;

	/** Current personal resource value. */
	UFUNCTION(BlueprintPure, Category = "Afterform|Hero")
	float GetResource() const;

	/** Maximum personal resource value. */
	UFUNCTION(BlueprintPure, Category = "Afterform|Hero")
	float GetMaxResource() const;

	/** Current ultimate (Awakening) charge. */
	UFUNCTION(BlueprintPure, Category = "Afterform|Hero")
	float GetUltimateCharge() const;

	/** Charge needed for the Awakening. */
	UFUNCTION(BlueprintPure, Category = "Afterform|Hero")
	float GetMaxUltimateCharge() const;

	/** Current shield: it takes hits before health does. */
	UFUNCTION(BlueprintPure, Category = "Afterform|Hero")
	float GetShield() const;

	/** Server: adds Amount to the shield (never above MaxShield) and makes it last Seconds from now. */
	void AddShield(float Amount, float Seconds, float MaxShield);

	/** Server: this hero struck an enemy under the Ashen Mark: a small shield, not more often than every 2 s. */
	void TakeAshenShield();

	/** True while the hero runs (faster than walking), sprints or dashes: what the red signal punishes. */
	bool IsRunningUnderSignal() const;

	/** True while the hero is in Soul Form. */
	UFUNCTION(BlueprintPure, Category = "Afterform|Hero")
	bool IsInSoulForm() const;

	/** True while the player holds the Interact input (server-side value, used to restore fallen allies). */
	bool IsInteractHeld() const { return bInteractHeld; }

	/** Last place where the hero stood safely on the ground away from enemies. Used by the Return Protocol. */
	FVector GetLastSafeLocation() const { return LastSafeLocation; }

	/**
	 * Brings the hero back to life at Location with HealthFraction of maximum health (server only).
	 * Used by the solo Return Protocol and by co-op restoration.
	 */
	void ReviveAt(const FVector& Location, float HealthFraction);

	/** Switches the hero into Soul Form after a death in co-op (server only). */
	void EnterSoulForm();

	/** True if a living enemy is closer than Distance (cm). */
	bool IsEnemyNearby(float Distance) const;

	/** True while the hero sprints (sprint key held, moving, not aiming, guarding or walking). */
	UFUNCTION(BlueprintPure, Category = "Afterform|Hero")
	bool IsSprinting() const;

	/** True while the walk mode is on (toggled with N). */
	UFUNCTION(BlueprintPure, Category = "Afterform|Hero")
	bool IsWalkMode() const { return bWalkMode; }

	/** Plays the pointing gesture of a ping (cosmetic, every machine). */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastPlayPing();

	/** Sprint key pressed / released (public so tests and other input sources can use them). */
	void InputSprintPressed();
	void InputSprintReleased();

	/** Walk key: toggles the walk mode. */
	void InputWalkToggle();

	/** Ping key: marks the spot or enemy under the crosshair for the team. */
	void InputPing();

	/** Walking speed of this hero outside special stances (from hero data). */
	float GetBaseMoveSpeed() const;

	/** True if the HUD should draw a full aiming crosshair (ranged heroes) instead of a small dot. */
	virtual bool UsesAimReticle() const { return false; }

	/**
	 * Controls reminder shown by the HUD after the hero spawns. One entry per row, written as "Key|What it does":
	 * the HUD draws the key in a small key cap and the text next to it.
	 */
	virtual TArray<FString> GetControlsHint() const;

	/** The input layout this hero listens to (created with its player input; null on machines that do not control it). */
	const UInputConfig_AF* GetInputConfig() const { return InputConfig; }

	virtual void PlayWeaponSwing(float Duration, float ArcDegrees, bool bHeavy) override;

	/** Shape of this hero's resource pips in the HUD (Hans: diamonds of Resolve). */
	virtual EResourcePip_AF GetResourcePip() const { return EResourcePip_AF::Diamond; }

	/** Share of health (0..1) under which this hero can execute Target (Gark); 0 = this hero has no executions. */
	virtual float GetExecutionThreshold(const ACharacterBase_AF* Target) const { return 0.0f; }

	/** Animator of the voxel model (null for the placeholder body). */
	virtual UVoxelAnimator_AF* GetVoxelAnimator() const override;

	/** Keys whose actions can overload in the Amber Domain: LMB, HOLD, RMB, V, E, Q, X, C, Z. */
	static constexpr int32 OverloadSlotCount = 9;

	/** Overload slot of an input tag, or INDEX_NONE (passives and unknown keys never overload). */
	static int32 GetOverloadSlot(const FGameplayTag& InputTag);

	/** Name of an overload slot's key (LMB, HOLD, E...). */
	static const TCHAR* GetOverloadSlotKey(int32 Slot);

	/** Overload of a key, 0..100 (replicated for the HUD). */
	float GetSlotOverload(int32 Slot) const { return SlotOverload.IsValidIndex(Slot) ? SlotOverload[Slot] : 0.0f; }

	/** What this hero did last (a strike, a shot, a dash, a guard) and when: the Borrowed Executioner copies it. */
	ECopyKind_AF GetLastActionKind() const { return LastActionKind; }
	float GetLastActionTime() const { return LastActionTime; }

	/** Seconds a shorted-out key stays locked (0 = usable). */
	float GetSlotLockTime(int32 Slot) const { return SlotLock.IsValidIndex(Slot) ? SlotLock[Slot] : 0.0f; }

	/** True while a key is locked by an overload short-out: its ability cannot start. */
	bool IsSlotLocked(int32 Slot) const { return GetSlotLockTime(Slot) > 0.0f; }

	/** Stamina now, 0..MaxStamina (whole charges spend; parts refill). Dash and the second jump pay with it. */
	float GetStamina() const { return Stamina; }

	/** The hero's own dodge (its style and length), from the ability on the dodge key; null when it has none. */
	const class UAbilityDodge_AF* GetOwnDodge() const;

	/** Stamina charges of a hero. */
	static constexpr float MaxStamina = 3.0f;

	/** Seconds one charge of stamina takes to come back. */
	static constexpr float StaminaRefillSeconds = 2.4f;

	/** Takes Amount of stamina; false (and nothing taken) when there is not enough. Runs on the owner and the server alike. */
	bool SpendStamina(float Amount);

	/** True when the hero is in the air, has not used its second jump yet in this flight and has a stamina charge. */
	bool CanAirJump() const { return !bAirJumpUsed && Stamina >= 1.0f; }

	/** The second jump of this flight is spent (one stamina); landing gives it back. */
	void SpendAirJump();

	/** How built up the run is, 0..1: a hero running on in one direction speeds up a little. */
	float GetRunMomentum() const { return RunMomentum; }

	/** Pace of a run that has just started, as a share of the jog (the hero speeds up from it). */
	static constexpr float MomentumStartScale = 0.8f;

	/** Pace of a fully built-up run, as a share of the jog (what the sprint key gave before 2026-11-02). */
	static constexpr float MomentumTopScale = 1.45f;

	/** Seconds of running on until the run is fully built up. */
	static constexpr float MomentumBuildSeconds = 1.2f;

	virtual TArray<FAbilitySetAbility_AF> GetSharedAbilities() const override;
	virtual void Landed(const FHitResult& Hit) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void PossessedBy(AController* NewController) override;
	virtual void OnRep_PlayerState() override;
	virtual void NotifyControllerChanged() override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	/** World time of the last shield from an Ashen Mark (server). */
	float LastAshenShieldTime = -100.0f;

	virtual void BeginPlay() override;
	virtual void HandleOutOfHealth(AActor* DamageInstigator, AActor* DamageCauser, const FGameplayEffectSpec* DamageSpec, float DamageMagnitude) override;
	virtual void RefreshBodyColor() override;

	/** Connects the hero to the ability system stored on its player state; grants abilities on the first spawn. */
	void InitializeFromPlayerState();

	/** Called on every machine when State.Soul changes. */
	void OnSoulTagChanged(const FGameplayTag Tag, int32 NewCount);

	/** Movement input handler. */
	void InputMove(const FInputActionValue& Value);

	/** Camera input handler. */
	void InputLook(const FInputActionValue& Value);

	/** Right stick: turns the camera at a speed (degrees per second), with the dead zone, curve and settings of PadInput_AF. */
	void InputLookPad(const FInputActionValue& Value);

	/** Ability input pressed: forwards the tag to the ability system. */
	void InputAbilityPressed(FGameplayTag InputTag);

	/** Ability input released: forwards the tag to the ability system. */
	void InputAbilityReleased(FGameplayTag InputTag);

	/** Tells the server whether Interact is held. */
	UFUNCTION(Server, Reliable)
	void ServerSetInteractHeld(bool bHeld);

	/** Updates LastSafeLocation when the hero is grounded, alive and no enemy is close (server only). */
	void UpdateSafeLocation();

	/**
	 * Movement speed and facing, recomputed every frame on every machine from replicated state and tags:
	 * walk / jog / sprint (GDD: jog by default, sprint while held, walk toggled), slower strafing facing the crosshair
	 * while aiming, drawing or guarding. The local camera also moves closer while aiming.
	 */
	void UpdateMovementStance(float DeltaSeconds);

	/** Tells the server whether the sprint key is held. */
	UFUNCTION(Server, Reliable)
	void ServerSetSprintHeld(bool bHeld);

	/** Stamina now (owner and server keep their own copy, both spend in the same predicted abilities). */
	float Stamina = MaxStamina;

	/** What this hero did last and when (the Borrowed Executioner copies it). */
	ECopyKind_AF LastActionKind = ECopyKind_AF::None;
	float LastActionTime = -100.0f;

	/** Heavy gravity (Entropy Engine): gravity x1.6, jump speed x0.75. */
	static constexpr float HeavyGravityScale = 1.6f;
	static constexpr float HeavyGravityJump = 0.75f;

	/** True while the rule of heavy gravity has changed this hero's gravity and jump (Entropy Engine). */
	bool bHeavyGravityApplied = false;

	/** Puts on or takes off the heavy gravity of the Entropy Engine as the State.HeavyGravity tag comes and goes. */
	void UpdateHeavyGravity();

	/** True once the second jump of this flight is used. */
	bool bAirJumpUsed = false;

	/** How built up the run is, 0..1. */
	float RunMomentum = 0.0f;

	/** Direction of the run last frame (the momentum breaks on a sharp turn). */
	FVector LastRunDirection = FVector::ZeroVector;

	/**
	 * The whole body's turn on top of the animation (every machine, from replicated tags): the slide leans back, and each
	 * hero's dodge rolls, flips, spins, leans or vanishes in its own way. The model turns around the middle of the capsule.
	 */
	void UpdateBodyPose(float DeltaSeconds);

	/**
	 * Voxel effects of movement on every machine (2026-11-02): a puff when a dodge or a dash starts (smoke for a blink or a
	 * vanish, flame for a jet), a trail while it lasts, dust under a slide and under a fast run, a ring under the second jump.
	 */
	void UpdateMovementFx(float DeltaSeconds);

	/** World time the last trail bit was dropped. */
	float LastTrailTime = -1.0f;

	/** Vertical speed last frame (a sudden rise in the air is the second jump). */
	float LastVerticalSpeed = 0.0f;

	/** True while a dodge or a dash was running last frame. */
	bool bWasBursting = false;

	/** Where the model stands in the capsule without any turn (its feet at the capsule's bottom). */
	FVector BodyBaseLocation = FVector::ZeroVector;

	/** World time the current dodge started (negative = none running). */
	float DodgeStartTime = -1.0f;

	/** The smoothed lean of the body, degrees (back is negative). */
	float BodyLean = 0.0f;

	/** Tells the server whether the walk mode is on. */
	UFUNCTION(Server, Reliable)
	void ServerSetWalkMode(bool bWalk);

	/** Server: places this player's ping marker (replaces the previous one). */
	UFUNCTION(Server, Reliable)
	void ServerPing(FVector_NetQuantize Location, AActor* Target);

	/** Server: puts or takes away this player's team mark on a portal of the Abyss. */
	UFUNCTION(Server, Reliable)
	void ServerMarkPortal(AAbyssPortal_AF* Portal, bool bMarked);

public:
	/**
	 * The ping aimed at a portal (owner, 2026-11-09: players mark portals themselves, for the team or only for themselves): each
	 * press steps the mark on, none -> for the team -> only for me -> none. Returns false when the view does not point at a portal.
	 */
	bool TryMarkPortal(const FVector& ViewLocation, const FVector& ViewDirection, float WorldHitDistance);

protected:

	/** Camera boom placing the camera behind and slightly above the right shoulder. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Camera")
	TObjectPtr<USpringArmComponent> CameraBoom;

	/** Player camera. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Camera")
	TObjectPtr<UCameraComponent> FollowCamera;

	/** Pivot the placeholder weapon rotates around during swings. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Visual")
	TObjectPtr<USceneComponent> WeaponPivot;

	/** Placeholder weapon, used only when the hero data has no voxel model. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Visual")
	TObjectPtr<UStaticMeshComponent> WeaponMesh;

	/** Voxel model of the hero, posed by VoxelAnimator. Hidden while there is no model. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Visual")
	TObjectPtr<UPoseableMeshComponent> VoxelBody;

	/** Procedural animation of the voxel model and its weapons. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Visual")
	TObjectPtr<UVoxelAnimator_AF> VoxelAnimator;

	/** Dynamic material of the voxel model, used to tint it (Open, dead, Soul Form). */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> VoxelMaterial;

	/** Puts the hero data's voxel model and weapons on the character, or keeps the placeholder if there is none. */
	void SetupVoxelModel();

	/** The voxel model (when shown) takes the hit flashes. */
	virtual UMeshComponent* GetBodyMeshForEffects() const override;

	/** Camera shake "trauma" 0..1: hits add to it, it fades; the shake grows with its square. */
	float CameraTrauma = 0.0f;

	/** Local player: moves and turns the camera a little by the current trauma (world time, not the hero's). */
	void UpdateCameraShake(float DeltaSeconds);

public:
	/** Kicks this hero's camera (local player only; 0.1 = a light hit, 0.7 = a crushing one). Scaled by Afterform.CameraShake. */
	void AddCameraTrauma(float Amount);

	/** Current camera trauma (tests, HUD). */
	float GetCameraTrauma() const { return CameraTrauma; }

protected:

	/** True when the voxel model is shown instead of the placeholder. */
	bool HasVoxelModel() const;

	/** Hero description asset. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Hero")
	TObjectPtr<UHeroData_AF> HeroData;

	/** Resource name used when HeroData is empty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Hero")
	FText DefaultResourceName;

	/** Hero name used when HeroData is empty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Hero")
	FText DefaultHeroName;

	/** Resource bar color used when HeroData is empty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Hero")
	FLinearColor DefaultResourceColor = FLinearColor(1.0f, 0.55f, 0.15f);

	/** Enemies closer than this make the current spot unsafe for the Return Protocol. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Return")
	float SafeLocationEnemyDistance = 2700.0f;

	/** Walking speed multiplier while aiming or drawing a bow. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Aim", meta = (ClampMin = "0.1", ClampMax = "1"))
	float AimMoveSpeedMultiplier = 0.6f;

	/** Speed multiplier of the walk mode (the normal pace is a jog). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Movement", meta = (ClampMin = "0.1", ClampMax = "1"))
	float WalkSpeedMultiplier = 0.42f;

	/** Speed multiplier while sprinting. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Movement", meta = (ClampMin = "1"))
	float SprintSpeedMultiplier = 1.45f;

	/** Speed multiplier while guarding. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Movement", meta = (ClampMin = "0.1", ClampMax = "1"))
	float GuardSpeedMultiplier = 0.42f;

	/** Amber Domain: seconds a shorted-out key stays locked, its load after the short-out, the backlash. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Amber", meta = (ClampMin = "0"))
	float OverloadLockSeconds = 3.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Amber", meta = (ClampMin = "0", ClampMax = "99"))
	float OverloadAfterShortOut = 30.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Amber", meta = (ClampMin = "0"))
	float OverloadBacklashDamage = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Amber", meta = (ClampMin = "0"))
	float OverloadBacklashShock = 50.0f;

	/** Amber Domain: a key's load starts fading after it rests this long, at this rate per second. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Amber", meta = (ClampMin = "0"))
	float OverloadRestDelay = 1.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Amber", meta = (ClampMin = "0"))
	float OverloadFadePerSecond = 15.0f;

	/** Speed multiplier under the green signal of the Mother Traffic Core (State.GreenWave). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Movement", meta = (ClampMin = "1"))
	float GreenWaveSpeedMultiplier = 1.3f;

	/** Speed multiplier of a quick moment: Spite's Wrong Exit, Callisto's Assault, Zart's carpet. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Movement", meta = (ClampMin = "1"))
	float QuickenedSpeedMultiplier = 1.25f;

	/** Farthest distance a ping can mark (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Ping", meta = (ClampMin = "100"))
	float PingRange = 30000.0f;

	/** Camera distance while aiming (normal distance is the camera boom's arm length). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Aim", meta = (ClampMin = "50"))
	float AimArmLength = 700.0f;

	/** Camera field of view while aiming (degrees). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Aim", meta = (ClampMin = "20", ClampMax = "120"))
	float AimFieldOfView = 70.0f;

	/** How fast the camera moves into and out of the aiming position. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Aim", meta = (ClampMin = "0.1"))
	float AimCameraSpeed = 12.0f;

	/** Default input layout created at runtime. */
	UPROPERTY(Transient)
	TObjectPtr<UInputConfig_AF> InputConfig;

private:
	/** Server-side state of the Interact input. Replicated so allies' HUDs can show who is restoring. */
	UPROPERTY(Replicated)
	bool bInteractHeld = false;

	/** Last safe ground position (server only). */
	FVector LastSafeLocation = FVector::ZeroVector;

	/** Time accumulator for safe location sampling. */
	float SafeLocationTimer = 0.0f;

	/** Cosmetic swing state. */
	float SwingElapsed = 0.0f;
	float SwingDuration = 0.0f;
	float SwingArc = 0.0f;
	bool bSwingHeavy = false;

	/** Handle of the State.Soul tag listener. */
	FDelegateHandle SoulTagHandle;

	/** Amber Domain: overload (0..100) and lock seconds of every key (replicated for the HUD). */
	UPROPERTY(Replicated)
	TArray<float> SlotOverload;

	UPROPERTY(Replicated)
	TArray<float> SlotLock;

	/** Server: seconds since each key was last used (the load fades only on resting keys). */
	TArray<float> SlotIdle;

	/** Server: an ability of this hero started - in the Amber Domain it loads its key. */
	void OnAbilityActivated(UGameplayAbility* Ability);

	/** Server: the load of resting keys fades, locks run out, the domain drains the personal resource. */
	void UpdateOverload(float DeltaSeconds);

	/** Server: a fully loaded key shorts out - a backlash of damage and Shock, and the key locks for a while. */
	void ShortOut(int32 Slot);

	/** True while the strafe stance (facing the crosshair) is applied. */
	bool bInStrafeStance = false;

	/** Sprint key held (replicated so the server moves the hero at the same speed). */
	UPROPERTY(Replicated)
	bool bSprintHeld = false;

	/** Walk mode on (replicated so the server moves the hero at the same speed). */
	UPROPERTY(Replicated)
	bool bWalkMode = false;

	/** Server: this player's current ping marker (a new ping replaces it). */
	TWeakObjectPtr<AActor> CurrentPing;

	/** Server: time of the last ping (anti-spam). */
	float LastPingTime = -100.0f;

	/** Camera distance, field of view and boom socket offset outside aiming, captured at BeginPlay. */
	float DefaultArmLength = 0.0f;
	float DefaultFieldOfView = 90.0f;
	FVector DefaultSocketOffset = FVector::ZeroVector;

	/** Local player: distance, height and field of view of the camera for the moment (aim, boss arena, sprint, Awakening). */
	void UpdateCameraFraming(float DeltaSeconds);

	/** The player's own view: the outline setting, and the dithering of what stands between the camera and the hero. */
	void UpdateCameraLook(float DeltaSeconds);

	/** The collection the world's materials read for the dithering (MPC_Camera). */
	UPROPERTY(Transient)
	TObjectPtr<class UMaterialParameterCollection> CameraCollection;

	/** Strength of the dithering now, 0..1 (it comes and goes softly). */
	float DitherAlpha = 0.0f;

	/** The boss whose arena holds the hero (the camera frames it), or null. */
	const AEnemyCharacter_AF* FindFramedBoss() const;

	/** How much farther the camera is now than its normal distance (1 = normal; the boss framing). */
	float FramingScale = 1.0f;

	/** World time the last Awakening started (the camera widens for a moment), and whether it was on last frame. */
	float AwakeningPulseTime = -100.0f;
	bool bWasAwakened = false;

public:
	/** The camera boom (tests, HUD). */
	const USpringArmComponent* GetCameraBoom() const { return CameraBoom; }

	/** The camera (tests, HUD). */
	const UCameraComponent* GetFollowCamera() const { return FollowCamera; }

	/** Normal camera distance (without aiming or framing). */
	float GetDefaultArmLength() const { return DefaultArmLength; }

	/** Boss framing (GDD 4.2: large enemies and bosses fit in the frame): the camera pulls back this much in a boss's
	 *  arena, more for a Dimension Guardian, and rises by BossCameraLift. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Camera", meta = (ClampMin = "1"))
	float BossArmScale = 1.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Camera", meta = (ClampMin = "1"))
	float GuardianArmScale = 1.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Camera", meta = (ClampMin = "0"))
	float BossCameraLift = 180.0f;

	/** Degrees the field of view widens while sprinting (a sense of speed) and at the start of an Awakening. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Camera", meta = (ClampMin = "0"))
	float SprintFieldOfView = 6.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Camera", meta = (ClampMin = "0"))
	float AwakeningFieldOfView = 12.0f;

	/** How fast the boss framing comes and goes (slower than the aim zoom: the player should not feel it jump). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Camera", meta = (ClampMin = "0.1"))
	float FramingSpeed = 2.5f;
};
