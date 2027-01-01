#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "GameplayAbility_AF.generated.h"

class ACharacterBase_AF;
class UAbilitySystemComponent_AF;

/** When an ability starts in response to its input. */
UENUM(BlueprintType)
enum class EAbilityActivationPolicy_AF : uint8
{
	/** Starts once when the input is pressed (attacks, dodge). */
	OnInputTriggered UMETA(DisplayName = "On Input Triggered"),

	/** Keeps trying to start while the input is held (useful for auto-repeating actions). */
	WhileInputActive UMETA(DisplayName = "While Input Active"),

	/** Starts by itself as soon as it is granted (passives, Return Tree listeners). */
	OnSpawn UMETA(DisplayName = "On Spawn")
};

/** Parameters of one hit that an ability wants to deliver. */
USTRUCT(BlueprintType)
struct AFTERFORM_API FHitParameters_AF
{
	GENERATED_BODY()

	/** Base health damage before multipliers. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Afterform|Hit")
	float Damage = 10.0f;

	/** Base posture damage before multipliers. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Afterform|Hit")
	float PostureDamage = 10.0f;

	/** Damage category (Damage.Type.*). Unblockable hits can only be dodged. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Afterform|Hit", meta = (Categories = "Damage.Type"))
	FGameplayTag DamageType;
};

/**
 * Base class of every Afterform ability.
 * Adds simple numeric cost and cooldown (no separate effect assets needed),
 * the activation policy, and helpers for dealing damage the server-authoritative way.
 */
UCLASS(Abstract)
class AFTERFORM_API UGameplayAbility_AF : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UGameplayAbility_AF();

	/** Returns the activation policy of this ability. */
	EAbilityActivationPolicy_AF GetActivationPolicy() const { return ActivationPolicy; }

	/** Returns the cooldown tag of this ability (may be empty). Used by the HUD. */
	const FGameplayTag& GetCooldownTag() const { return CooldownTag; }

	/** Returns the personal resource cost of this ability. Used by the HUD. */
	float GetResourceCost() const { return ResourceCost; }

	/** Returns the full cooldown length in seconds (the HUD shows how much of it is left). */
	float GetCooldownDuration() const { return CooldownDuration; }

	/** Short name shown in the HUD. */
	const FText& GetDisplayName() const { return DisplayName; }

	/**
	 * True when this ability belongs to the owner's current mode (Nemo: the Vex abilities with State.VexMode, the Spek ones
	 * without it): all its ActivationRequiredTags are present and none of HiddenInModes. The HUD shows these on the slot.
	 */
	bool IsShownFor(const UAbilitySystemComponent* AbilitySystem) const;

	/** What the HUD says when a press started the ability but it found nothing to do (no target...). */
	virtual FText GetFailureHint() const { return NSLOCTEXT("Afterform", "AbilityNotNow", "Can't use that now"); }

	/** The states that keep this ability from starting (the HUD names the one that holds it back). */
	const FGameplayTagContainer& GetActivationBlockedTagsForHint() const { return ActivationBlockedTags; }

	/** Name of the HUD icon (texture /Game/Afterform/UI/Icons/T_Icon_<HudIcon>). */
	FName GetHudIcon() const { return HudIcon; }

	/** Starts OnSpawn abilities right after they are granted. */
	void TryActivateOnSpawn(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec) const;

	/** Also refuses while the ability's key is locked by an Amber Domain short-out (Aspect of Lumar). */
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr, FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

	virtual bool CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	virtual void ApplyCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const override;
	virtual const FGameplayTagContainer* GetCooldownTags() const override;
	virtual void ApplyCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const override;

	/**
	 * Hostile living characters on a straight path: from Start along Direction (on the ground plane) for Length cm,
	 * Width cm to each side (their body counts), at most 6 m above or below. Nearest along the path first.
	 */
	TArray<AActor*> FindTargetsAlongLine(const FVector& Start, const FVector& Direction, float Length, float Width, int32 MaxTargets) const;

	/** Server: Hit on every enemy of FindTargetsAlongLine (an energy arc, a dive). Returns how many were hit. */
	int32 StrikeAlongLine(const FVector& Start, const FVector& Direction, float Length, float Width, int32 MaxTargets, const FHitParameters_AF& Hit) const;

protected:
	virtual void OnGiveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec) override;
	virtual void OnAvatarSet(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec) override;

	/** Returns the Afterform character performing this ability. */
	UFUNCTION(BlueprintPure, Category = "Afterform|Ability")
	ACharacterBase_AF* GetELCharacter() const;

	/** Camera position and direction of the controlling player (server: the last camera the client reported). */
	bool GetAimViewPoint(FVector& OutLocation, FRotator& OutRotation) const;

	/** Returns the Afterform ability system component that owns this ability. */
	UFUNCTION(BlueprintPure, Category = "Afterform|Ability")
	UAbilitySystemComponent_AF* GetELAbilitySystem() const;

	/** Returns true if the owner has the given tag (for example a Return Tree node). */
	UFUNCTION(BlueprintPure, Category = "Afterform|Ability")
	bool OwnerHasTag(FGameplayTag Tag) const;

	/**
	 * Applies a damage effect from the owner to Target. Server only: does nothing on clients,
	 * so a client can never decide damage by itself (GDD 14.19).
	 * Returns true if the effect was applied.
	 */
	UFUNCTION(BlueprintCallable, Category = "Afterform|Ability")
	bool ApplyHitToTarget(AActor* Target, const FHitParameters_AF& Hit) const;

	/**
	 * Finds hostile living characters inside a sphere placed Range units in front of the owner.
	 * Results are sorted from closest to farthest. Usable on server and client.
	 */
	UFUNCTION(BlueprintCallable, Category = "Afterform|Ability")
	TArray<AActor*> FindTargetsInFront(float Range, float Radius, int32 MaxTargets) const;

	/** Plays the weapon swing on the controlling machine at once and on every other machine through the server. */
	void PlaySwingEverywhere(float Duration, float ArcDegrees, bool bHeavy) const;

	/**
	 * Plays a named motion clip of the hero (a skill pose, see VoxelClips_AF) on the controlling machine at once and on every
	 * other machine through the server. bHoldLastFrame keeps the end pose until Duration ends (a held stance).
	 */
	void PlayMotionEverywhere(FName Clip, float Duration, bool bHoldLastFrame = false) const;

	/** Hostile living characters within Radius around the owner (2D distance), closest first. */
	UFUNCTION(BlueprintCallable, Category = "Afterform|Ability")
	TArray<AActor*> FindTargetsAround(float Radius, int32 MaxTargets) const;

	/**
	 * Hostile living characters inside a sector in front of the owner (the arc a weapon sweeps): their capsule reaches
	 * within Range, they lie within ArcDegrees / 2 of the facing turned by CenterYaw, and they are no more than
	 * HeightReach above or below the owner's middle. Closest first, at most MaxTargets, skipping Exclude.
	 */
	TArray<AActor*> FindTargetsInArc(float Range, float ArcDegrees, float CenterYaw, float HeightReach, int32 MaxTargets, const TArray<AActor*>& Exclude = TArray<AActor*>()) const;

	/**
	 * Soft targeting: turns the owner toward the best hostile within Range and MaxAngle of where it faces (the closest
	 * to the line of the attack). Does nothing when there is none, so the player's own aim always wins otherwise.
	 */
	void TurnTowardBestTarget(float Range, float MaxAngle) const;

	/** Debug: draws a hit sector (the arc of a swing) when the hero attack areas switch is on. */
	void DrawAttackArcForDebug(float Range, float ArcDegrees, float CenterYaw) const;

	/** Debug: draws the area a hero's hit is checked in (a sphere, or a ring at the feet) when the debug switch is on. */
	void DrawAttackAreaForDebug(const FVector& Center, float Radius, bool bFlatCircle) const;

	/** Debug: true when the owner is a hero and the "no cooldowns, no costs" switch is on. */
	static bool IsFreeForDebug(const FGameplayAbilityActorInfo* ActorInfo);

	/** When the ability starts in response to input. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Activation")
	EAbilityActivationPolicy_AF ActivationPolicy = EAbilityActivationPolicy_AF::OnInputTriggered;

	/** Short name shown in the HUD next to the input key. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Display")
	FText DisplayName;

	/** Pixel icon drawn in the ability slot (see Utilities/MakeUIArt.py for the list). None = the name is shown instead. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Display")
	FName HudIcon;

	/** Personal resource spent when the ability is committed. 0 = free. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Cost", meta = (ClampMin = "0"))
	float ResourceCost = 0.0f;

	/** Cooldown in seconds started when the ability is committed. 0 = no cooldown. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Cooldown", meta = (ClampMin = "0"))
	float CooldownDuration = 0.0f;

	/** Mode tags under which this ability is not shown (and, through ActivationBlockedTags, not used). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Display")
	FGameplayTagContainer HiddenInModes;

	/** Tag that marks this ability's cooldown (Cooldown.*). Required when CooldownDuration > 0. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Cooldown", meta = (Categories = "Cooldown"))
	FGameplayTag CooldownTag;

private:
	/** Container wrapper around CooldownTag returned by GetCooldownTags(). Filled on demand. */
	mutable FGameplayTagContainer CooldownTagContainer;
};
