#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemComponent_AF.generated.h"

/**
 * Afterform ability system component.
 * Heroes keep it on their PlayerState (so it survives death, Soul Form and respawn),
 * enemies keep it on themselves.
 *
 * Input flow: Enhanced Input -> hero character -> AbilityInputTagPressed/Released(InputTag)
 * -> the ability granted with that input tag is activated in ProcessAbilityInput (called by the player controller every frame).
 */
class ACharacterBase_AF;
enum class EImpactWeight_AF : uint8;

UCLASS(ClassGroup = (Afterform), meta = (BlueprintSpawnableComponent))
class AFTERFORM_API UAbilitySystemComponent_AF : public UAbilitySystemComponent
{
	GENERATED_BODY()

public:
	UAbilitySystemComponent_AF();

	/** Remembers that the input bound to InputTag was pressed this frame. */
	void AbilityInputTagPressed(const FGameplayTag& InputTag);

	/** Remembers that the input bound to InputTag was released this frame. */
	void AbilityInputTagReleased(const FGameplayTag& InputTag);

	/** Activates / notifies abilities according to the inputs collected this frame. Called by APlayerController_AF. */
	void ProcessAbilityInput(float DeltaTime, bool bGamePaused);

	/** Forgets all pressed / held inputs (used on death, menus, possession change). */
	void ClearAbilityInput();

	/**
	 * Grants the given tags for Duration seconds through a replicated timed effect (server only).
	 * Example: ApplyTimedTags(State.Open, 2.0) makes an enemy Open for two seconds.
	 * bRefreshExisting = true first removes earlier timed effects granting the same tags, so the timer restarts instead of stacking.
	 */
	UFUNCTION(BlueprintCallable, Category = "Afterform|Abilities")
	FActiveGameplayEffectHandle ApplyTimedTags(const FGameplayTagContainer& Tags, float Duration, bool bRefreshExisting = false);

	/**
	 * Applies a ready damage effect from this ability system to Target (server only) and reports the result:
	 * sends Event.HitConfirmed (and Event.WeakPointHit for weak point hits) to this ability system
	 * and shows a hit marker to the attacking player. Returns the health actually removed.
	 */
	float ApplyHitSpecToTarget(const FGameplayEffectSpec& DamageSpec, UAbilitySystemComponent* TargetAbilitySystem, bool bWeakPoint);

	/** How hard a landed hit feels: by health removed, heavy damage type, a broken guard, a block or a dodge. */
	static EImpactWeight_AF ClassifyImpact(const FGameplayEffectSpec& DamageSpec, const UAbilitySystemComponent* TargetAbilitySystem, float HealthRemoved, bool bBrokeGuard);

	/** Server: pushes an enemy back along Direction by the weight of the hit (never heroes, bosses or stationary enemies). */
	static void ApplyKnockback(ACharacterBase_AF* Target, const FVector& Direction, EImpactWeight_AF Weight, const ACharacterBase_AF* Source);

	/** True while the owner's Awakening (ultimate) is active: it gains no ultimate charge meanwhile. */
	bool IsAwakened() const;

	/**
	 * Constellation Kasken (server): deals Damage to every other living marked character near FromTarget, unblockable and
	 * tagged Damage.Linked so it does not carry on further.
	 */
	void CarryLinkedDamage(UAbilitySystemComponent* FromTarget, float Damage);

	/** Adds (positive) or spends (negative) personal resource and ultimate charge (server only). */
	UFUNCTION(BlueprintCallable, Category = "Afterform|Abilities")
	void ChangeResource(float ResourceDelta, float UltimateDelta = 0.0f);

	/** Heals the owner by Amount (server only). */
	UFUNCTION(BlueprintCallable, Category = "Afterform|Abilities")
	void Heal(float Amount);

	/** Returns how many seconds are left on the longest effect granting CooldownTag, or 0 if none. Works on clients too. */
	UFUNCTION(BlueprintPure, Category = "Afterform|Abilities")
	float GetCooldownRemaining(const FGameplayTag& CooldownTag) const;

	/** Returns the ability spec granted with InputTag, or nullptr. Useful for UI. */
	const FGameplayAbilitySpec* FindAbilitySpecByInputTag(const FGameplayTag& InputTag) const;

protected:
	virtual void AbilitySpecInputPressed(FGameplayAbilitySpec& Spec) override;
	virtual void AbilitySpecInputReleased(FGameplayAbilitySpec& Spec) override;

private:
	/** Abilities whose input was pressed this frame. */
	TArray<FGameplayAbilitySpecHandle> InputPressedSpecHandles;

	/** Abilities whose input was released this frame. */
	TArray<FGameplayAbilitySpecHandle> InputReleasedSpecHandles;

	/** Abilities whose input is currently held down. */
	TArray<FGameplayAbilitySpecHandle> InputHeldSpecHandles;

	/** An ability press waiting out Distortion's delay: which ability and how many seconds are left. */
	struct FDelayedActivation_AF
	{
		FGameplayAbilitySpecHandle Handle;
		float TimeLeft = 0.0f;
	};

	/** Presses delayed by Distortion II+ (started in ProcessAbilityInput when their wait is over). */
	TArray<FDelayedActivation_AF> DelayedActivations;

public:
	/** True while an ability press waits out Distortion's delay (HUD, tests). */
	bool HasDelayedActivation() const { return DelayedActivations.Num() > 0; }

	/**
	 * What the last press of an ability key (E, Q, X, C, Z) did, for the HUD (GDD 21.5, 21.26): the ability's name when
	 * it started, or the in-world reason when it did not ("ready in 3 s", "Not enough Resolve"). Local player only.
	 */
	struct FAbilityFeedback_AF
	{
		/** The key's input tag (which slot the HUD marks). */
		FGameplayTag InputTag;

		/** The name of the ability or the reason it did not start. */
		FText Text;

		/** True when the press was refused. */
		bool bRefused = false;

		/** World time of the press (negative = no press yet). */
		float Time = -100.0f;
	};

	/** The last ability key press and what came of it. */
	const FAbilityFeedback_AF& GetLastAbilityFeedback() const { return LastAbilityFeedback; }

private:
	/** Fills LastAbilityFeedback for a pressed ability that tried to start (bStarted = TryActivateAbility succeeded). */
	void NoteAbilityPress(const FGameplayAbilitySpec& Spec, bool bStarted, const FText& RefusalBefore);

	/** Why this ability cannot start right now (cooldown, Awakening charge, resource), or empty if nothing stops it. */
	FText FindRefusalReason(const FGameplayAbilitySpec& Spec) const;

	/** The last ability key press and what came of it. */
	FAbilityFeedback_AF LastAbilityFeedback;
};
