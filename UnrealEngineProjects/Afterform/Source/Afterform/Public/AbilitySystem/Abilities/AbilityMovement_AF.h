#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/GameplayAbility_AF.h"
#include "Characters/CharacterBase_AF.h"
#include "AbilityMovement_AF.generated.h"

/**
 * Jump (GDD 14.6). An ability so that death, stun and Soul Form can block it through tags.
 * Movement of 2026-11-02 (the Deadlock way, prototype): in the air it is a second jump for one stamina (once per flight);
 * during a dash it becomes a dash jump, a long low leap that keeps the dash's speed; during a slide it keeps the slide's speed.
 */
UCLASS()
class AFTERFORM_API UAbilityJump_AF : public UGameplayAbility_AF
{
	GENERATED_BODY()

public:
	UAbilityJump_AF();

	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr, FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	/** Upward speed of the second jump, cm/s (the first jump has 2050 at gravity x5). */
	static constexpr float AirJumpSpeed = 2000.0f;

	/** Horizontal speed a dash jump carries, cm/s. */
	static constexpr float DashJumpSpeed = 3400.0f;

	/** Upward speed of a dash jump: lower than a jump, so it flies long and flat. */
	static constexpr float DashJumpLift = 1500.0f;

protected:
	/** The second jump or the dash jump ends here. */
	UFUNCTION()
	void OnBoostFinished();
};

/**
 * Dash (Left Shift, the Deadlock way): a quick burst of speed in the direction the player steers, on the ground or in the
 * air, for one stamina. Unlike the dodge (E) it gives no invulnerability: it is for moving, the dodge is for surviving.
 * Holding Shift after it keeps the sprint pace. A jump during a dash turns it into a dash jump.
 */
UCLASS()
class AFTERFORM_API UAbilityDash_AF : public UGameplayAbility_AF
{
	GENERATED_BODY()

public:
	UAbilityDash_AF();

	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr, FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	/** Dash distance, cm (about 7 m of a person, the world is x3). */
	static constexpr float Distance = 2100.0f;

	/** Dash time, s. */
	static constexpr float Duration = 0.22f;

protected:
	/** The burst is over. */
	UFUNCTION()
	void OnDashFinished();
};

/**
 * Slide (Left Ctrl): from a run the hero drops low and slides on, keeping the speed for a moment and losing it slowly;
 * a jump out of a slide keeps that speed. Free, but needs a run: from a stand it does nothing.
 */
UCLASS()
class AFTERFORM_API UAbilitySlide_AF : public UGameplayAbility_AF
{
	GENERATED_BODY()

public:
	UAbilitySlide_AF();

	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr, FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	/** Slide time, s. */
	static constexpr float Duration = 0.75f;

	/** Speed at the start, as a share of the hero's run speed. */
	static constexpr float StartSpeedScale = 1.35f;

	/** Speed at the end, as a share of the hero's run speed. */
	static constexpr float EndSpeedScale = 0.8f;

	/** Seconds before the next slide. */
	static constexpr float Cooldown = 0.6f;

protected:
	/** The slide is over. */
	UFUNCTION()
	void OnSlideFinished();
};

/**
 * Climbing onto obstacles (boxes, ledges) and over thin ones (fences) on the jump input. Every hero has it.
 * Starts only when an obstacle taller than a step and lower than MaxClimbHeight is right in front
 * (then the plain jump does not start); moves the hero up and over with root motion while owning State.Mantling.
 */
UCLASS()
class AFTERFORM_API UAbilityMantle_AF : public UGameplayAbility_AF
{
	GENERATED_BODY()

public:
	UAbilityMantle_AF();

	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr, FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	/** Highest obstacle a hero can climb, in cm above the feet (heroes are ~580 cm tall). */
	static constexpr float MaxClimbHeight = 520.0f;

protected:
	/** First half done (up): move over to the destination. */
	UFUNCTION()
	void OnReachedApex();

	/** Second half done. */
	UFUNCTION()
	void OnClimbFinished();

	/** Total time of the climb in seconds (matches the Mantle animation). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Climb", meta = (ClampMin = "0.1"))
	float ClimbDuration = 0.65f;

private:
	/** Where the current climb goes. */
	FMantleTarget_AF Target;
};

/** How a hero dodges (the owner's decision of 2026-11-02, the Risk of Rain 2 way: every hero escapes in its own manner). */
UENUM(BlueprintType)
enum class EDodgeStyle_AF : uint8
{
	/** A heavy forward combat roll: the body turns over once. */
	Roll,

	/** A plain fast dash. */
	Dash,

	/** A backflip: up and back, the body turns over backwards; always away from where the hero looks. */
	Flip,

	/** A long vault forward and up (a pole vault on the spear). */
	Vault,

	/** A blink: the hero is gone and stands farther on at once. */
	Blink,

	/** Gone in smoke for a moment, back a few meters away. */
	Vanish,

	/** A step with a full turn on the spot (behind the shield). */
	Spin,

	/** A low roll to the side, the body turns around its length. */
	BarrelRoll,

	/** A slow, light glide with a little rise. */
	Glide,

	/** A heavy stride forward that shoves small enemies aside. */
	Stride,

	/** A jet burst: fast and far, in the air too, the height is kept. */
	Jet
};

/**
 * Dodge / dash (GDD 14.6): a short burst of movement in the input direction (backwards without input).
 * While it lasts the hero owns State.Dodging, which makes every hit miss (Event.DodgeEvaded is sent).
 * Cancels attack recovery and blocking, so a dodge is always the "get out" answer. Limited by a cooldown.
 */
UCLASS()
class AFTERFORM_API UAbilityDodge_AF : public UGameplayAbility_AF
{
	GENERATED_BODY()

public:
	UAbilityDodge_AF();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

protected:
	/** Ends the ability when the dash movement is over. */
	UFUNCTION()
	void OnDodgeFinished();

	/** The dodge is over: a hero's Return Tree may answer it. */
	virtual void OnDodgeDone() {}

public:
	/**
	 * Distortion: Direction turned by Degrees - to the right if there is ground where the dodge would end, else to the
	 * left, else not at all (a distorted dodge never throws the hero into a pit).
	 */
	FVector VeerDirection(const ACharacter* Character, const FVector& Direction, float Degrees) const;

	/** How this dodge moves the hero and how the body looks during it. */
	EDodgeStyle_AF GetDodgeStyle() const { return DodgeStyle; }

	/** Seconds the dodge lasts. */
	float GetDodgeDuration() const { return DodgeDuration; }

protected:
	/** Dodge distance in cm. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Dodge", meta = (ClampMin = "0"))
	float DodgeDistance = 1560.0f;

	/** Dodge duration in seconds. The whole duration is invulnerable. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Dodge", meta = (ClampMin = "0.05"))
	float DodgeDuration = 0.32f;

	/** How this hero dodges (Hans rolls). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Dodge")
	EDodgeStyle_AF DodgeStyle = EDodgeStyle_AF::Roll;

	/** Height of an arc dodge (flip, vault, glide), cm. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Dodge", meta = (ClampMin = "0"))
	float DodgeHeight = 0.0f;

	/** Where a blink or a vanish lands: the farthest standing place along Direction, up to DodgeDistance; false when none. */
	bool FindTeleportSpot(const ACharacter* Character, const FVector& Direction, FVector& OutSpot) const;

	/** A stride shoves aside the common enemies in its way (server). */
	void ShoveAlong(ACharacter* Character, const FVector& Direction) const;

	/** The facing to restore after a flip (the flip keeps the hero looking ahead while it goes back). */
	bool bRestoreOrient = false;
};
