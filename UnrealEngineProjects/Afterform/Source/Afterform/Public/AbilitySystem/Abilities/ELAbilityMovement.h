#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/ELGameplayAbility.h"
#include "Characters/ELCharacterBase.h"
#include "ELAbilityMovement.generated.h"

/** Jump (GDD 14.6). An ability so that death, stun and Soul Form can block it through tags. */
UCLASS()
class AFTERFORM_API UELAbilityJump : public UELGameplayAbility
{
	GENERATED_BODY()

public:
	UELAbilityJump();

	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr, FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
};

/**
 * Climbing onto obstacles (boxes, ledges) and over thin ones (fences) on the jump input. Every hero has it.
 * Starts only when an obstacle taller than a step and lower than MaxClimbHeight is right in front
 * (then the plain jump does not start); moves the hero up and over with root motion while owning State.Mantling.
 */
UCLASS()
class AFTERFORM_API UELAbilityMantle : public UELGameplayAbility
{
	GENERATED_BODY()

public:
	UELAbilityMantle();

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
	FELMantleTarget Target;
};

/**
 * Dodge / dash (GDD 14.6): a short burst of movement in the input direction (backwards without input).
 * While it lasts the hero owns State.Dodging, which makes every hit miss (Event.DodgeEvaded is sent).
 * Cancels attack recovery and blocking, so a dodge is always the "get out" answer. Limited by a cooldown.
 */
UCLASS()
class AFTERFORM_API UELAbilityDodge : public UELGameplayAbility
{
	GENERATED_BODY()

public:
	UELAbilityDodge();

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

protected:
	/** Dodge distance in cm. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Dodge", meta = (ClampMin = "0"))
	float DodgeDistance = 1560.0f;

	/** Dodge duration in seconds. The whole duration is invulnerable. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Dodge", meta = (ClampMin = "0.05"))
	float DodgeDuration = 0.32f;
};
