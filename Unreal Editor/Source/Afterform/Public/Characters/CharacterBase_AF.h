#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "GameFramework/Character.h"
#include "GameplayTagContainer.h"
#include "AbilitySystem/AbilitySet_AF.h"
#include "Core/Types_AF.h"
#include "CharacterBase_AF.generated.h"

class UAbilitySystemComponent_AF;
class UCombatSet_AF;
class UHealthSet_AF;
class UResourceSet_AF;
class UStatusEffectsComponent_AF;
class UVoxelAnimator_AF;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;
struct FGameplayEffectSpec;

/** Where a climb goes: first up to Apex, then over to Destination (both are capsule-center positions). */
struct AFTERFORM_API FMantleTarget_AF
{
	/** Point straight above the start (or above a fence) reached first. */
	FVector Apex = FVector::ZeroVector;

	/** Final capsule position on top of the obstacle (or behind a fence). */
	FVector Destination = FVector::ZeroVector;

	/** Height of the obstacle top above the feet, in cm. */
	float Height = 0.0f;

	/** True when the obstacle is too thin to stand on and the character goes over it (fence). */
	bool bVault = false;
};

/**
 * Common parent of heroes and enemies.
 * Knows its team, reacts to health and posture events, and draws a placeholder body
 * (a colored cylinder with a "nose" showing the facing) until voxel models are imported.
 */
UCLASS(Abstract)
class AFTERFORM_API ACharacterBase_AF : public ACharacter, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	ACharacterBase_AF();

	//~ IAbilitySystemInterface
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	/** Returns the Afterform ability system (may be null before initialization on clients). */
	UFUNCTION(BlueprintPure, Category = "Afterform|Character")
	UAbilitySystemComponent_AF* GetELAbilitySystem() const { return AbilitySystem; }

	/** Returns the health / posture attribute set. */
	const UHealthSet_AF* GetHealthSet() const { return HealthSet; }

	/** Returns the combat multipliers attribute set. */
	const UCombatSet_AF* GetCombatSet() const { return CombatSet; }

	/** Returns the personal resource attribute set (heroes only, null for enemies). */
	const UResourceSet_AF* GetResourceSet() const { return ResourceSet; }

	/** Negative effects of this character: Burning, Poison, Weakening (GDD 14.12). */
	UFUNCTION(BlueprintPure, Category = "Afterform|Character")
	UStatusEffectsComponent_AF* GetStatusEffects() const { return StatusEffects; }

	/** Team this character fights for. */
	UFUNCTION(BlueprintPure, Category = "Afterform|Character")
	ETeam_AF GetTeam() const { return Team; }

	/** True if Other is a character of a different, non-neutral team. */
	UFUNCTION(BlueprintPure, Category = "Afterform|Character")
	bool IsHostileTo(const AActor* Other) const;

	/** True while the character has health and is not dead or in Soul Form. */
	UFUNCTION(BlueprintPure, Category = "Afterform|Character")
	bool IsAlive() const;

	/** True if the ability system currently has Tag. */
	UFUNCTION(BlueprintPure, Category = "Afterform|Character")
	bool HasGameplayTag(FGameplayTag Tag) const;

	/** Current health (0 if not initialized). */
	UFUNCTION(BlueprintPure, Category = "Afterform|Character")
	float GetHealth() const;

	/** Maximum health. */
	UFUNCTION(BlueprintPure, Category = "Afterform|Character")
	float GetMaxHealth() const;

	/** Current posture. */
	UFUNCTION(BlueprintPure, Category = "Afterform|Character")
	float GetPosture() const;

	/** Maximum posture. */
	UFUNCTION(BlueprintPure, Category = "Afterform|Character")
	float GetMaxPosture() const;

	/** Name shown above the character / in the HUD. */
	UFUNCTION(BlueprintPure, Category = "Afterform|Character")
	virtual FText GetDisplayName() const;

	/** Turns the character toward its movement input, or toward the camera if there is no input. Used when an action starts. */
	void FaceActionDirection();

	/** Instantly turns the character to look at a world location (yaw only). */
	void FaceLocation(const FVector& WorldLocation);

	/**
	 * Looks for an obstacle in front (a box, a fence, a ledge) the character can climb: taller than a step,
	 * at most MaxHeight cm above the feet, with room on top (or behind it, for a thin fence). Works on the ground and in the air.
	 */
	bool FindMantleTarget(float MaxHeight, FMantleTarget_AF& OutTarget) const;

	/** Sets the placeholder body color. */
	void SetBodyColor(const FLinearColor& NewColor);

	/** Plays a short cosmetic weapon swing on this machine (arc in degrees, duration in seconds). */
	virtual void PlayWeaponSwing(float Duration, float ArcDegrees, bool bHeavy) {}

	/** Plays the swing on every other machine (the owner already played it locally). */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastPlayWeaponSwing(float Duration, float ArcDegrees, bool bHeavy);

	/** The mesh that shows the character's body (the voxel model when there is one), for hit flashes and afterimages. */
	virtual UMeshComponent* GetBodyMeshForEffects() const;

	/** The voxel animator of this character, if it has one (heroes and the voxel enemies). */
	virtual UVoxelAnimator_AF* GetVoxelAnimator() const { return nullptr; }

	/** Plays a named motion clip (a skill, the Awakening; see VoxelClips_AF) on this machine. */
	void PlayMotion(FName Clip, float Duration, bool bHoldLastFrame);

	/**
	 * Plays the motion on every machine. bOwnerPlayedIt = the owning player already played it (its ability ran there too);
	 * false for server-only abilities, whose owner learns of the motion only from this call.
	 */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastPlayMotion(FName Clip, float Duration, bool bHoldLastFrame, bool bOwnerPlayedIt);

	/** The body's answer to a landed hit of this weight: a flinch, or a stagger after a heavy one. */
	virtual void PlayHitReaction(EImpactWeight_AF Weight);

	/**
	 * Server -> everyone: this character was hit (GDD 22.8: the server confirms, every machine plays the feel).
	 * Point is where the blow landed, Direction the way it went; Attacker may be null (a zone, a lane).
	 */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastHitImpact(FVector_NetQuantize Point, FVector_NetQuantizeNormal Direction, EImpactWeight_AF Weight, bool bWeakPoint, ACharacterBase_AF* Attacker);

	/**
	 * The feel of a hit on this machine: freeze frames on the target (and on a melee attacker), a flash of the body,
	 * voxel sparks, a camera kick for the local player who struck or was struck.
	 */
	void PlayHitImpact(const FVector& Point, const FVector& Direction, EImpactWeight_AF Weight, bool bWeakPoint, ACharacterBase_AF* Attacker);

	/**
	 * Freeze frames (a "hit stop"): the character's animation and movement almost stop for Seconds of real time.
	 * A longer stop already running is kept.
	 */
	void BeginHitStop(float Seconds);

	/** True during freeze frames. */
	bool IsInHitStop() const { return CustomTimeDilation < 0.5f; }

	/** Seconds of freeze frames for a hit of this weight (0 for none). */
	static float GetHitStopSeconds(EImpactWeight_AF Weight);

	/** World time of the last hit flash on this character (cosmetic; tests read it). */
	float GetLastHitFlashTime() const { return LastHitFlashTime; }

	virtual void Tick(float DeltaSeconds) override;

	/**
	 * Server: the character fell into the abyss (AFallZone_AF). A hero loses FallDamageFraction of its maximum health
	 * (never the last point: the fall itself does not kill) and comes back to the last ground it stood on, briefly
	 * invulnerable. An enemy dies.
	 */
	void HandleFallIntoAbyss(bool bHarmless = false);

	/**
	 * Server: adds stacks of Hans's Fracture (GDD 18.2). At FractureForCrack stacks the character gets Carapace Crack
	 * (State.CarapaceCrack: hits deal +25% health and posture damage) for CarapaceCrackDuration and the stacks reset.
	 * Stacks fade after FractureFadeTime seconds without a new one.
	 */
	void AddFracture(int32 Stacks);

	/** Current Fracture stacks (server). */
	int32 GetFractureStacks() const { return FractureStacks; }

	/** Fracture stacks that split the armor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Fracture", meta = (ClampMin = "1"))
	int32 FractureForCrack = 3;

	/** Seconds Carapace Crack lasts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Fracture", meta = (ClampMin = "0.1"))
	float CarapaceCrackDuration = 5.0f;

	/** Seconds without a new stack after which Fracture fades. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Fracture", meta = (ClampMin = "0.1"))
	float FractureFadeTime = 8.0f;

	/** Last place the character stood on the ground (server; where a fall returns it). */
	FVector GetLastSafeLocation() const { return LastSafeLocation; }

	/** Part of the maximum health a hero loses when it falls off a platform. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Fall", meta = (ClampMin = "0", ClampMax = "1"))
	float FallDamageFraction = 0.15f;

	/** Seconds of invulnerability after coming back from a fall (time to see where you are). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Fall", meta = (ClampMin = "0"))
	float FallReturnProtection = 1.5f;

	/**
	 * Fastest turn of the model, degrees a second (owner, 2026-11-12: a blow struck the other way must not snap the body round
	 * in one frame). The character itself turns at once, as before (blows, lunges and shots go where they are aimed); only the
	 * model lags and catches up. 180 degrees take about a third of a second.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Look", meta = (ClampMin = "90"))
	float ModelTurnSpeed = 560.0f;

	/** How far the model still is from the character's facing, in degrees (0 = it looks where the character does). */
	float GetModelTurnLag() const { return ModelTurnLag; }

protected:
	/** Every frame on a machine that draws: takes in the character's turn of this frame, lets the model catch up, returns the lag. */
	float UpdateModelTurn(float DeltaSeconds);

	/** Last ground position (server), updated every tick while walking. */
	FVector LastSafeLocation = FVector::ZeroVector;

	/** True once LastSafeLocation holds a real ground position. */
	bool bHasSafeLocation = false;

	/** The model's turn still to be made (degrees), and the character's yaw seen last frame. */
	float ModelTurnLag = 0.0f;
	float LastSeenYaw = 0.0f;
	bool bSeenYaw = false;

	/** Fracture stacks (server) and when the last one was added. */
	int32 FractureStacks = 0;
	float LastFractureTime = -100.0f;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/**
	 * Connects the character to an ability system: caches attribute sets, binds health and posture events,
	 * and listens to state tags. OwnerActor is the PlayerState for heroes, the character itself for enemies.
	 */
	void InitializeAbilitySystem(UAbilitySystemComponent_AF* InAbilitySystem, AActor* OwnerActor);

	/** Writes starting attribute values (server only). */
	void ApplyAttributeDefaults(const FAttributeDefaults_AF& Defaults);

	/**
	 * Grants ability sets plus the inline default abilities (server only).
	 * When OutGrantedHandles is given, everything granted is recorded there so it can be taken away later (hero switch).
	 */
	void GrantAbilities(const TArray<UAbilitySet_AF*>& AbilitySets, FAbilitySetGrantedHandles_AF* OutGrantedHandles = nullptr);

	/** Abilities every character of a kind has besides its own kit (heroes: dash and slide); granted with DefaultAbilities. */
	virtual TArray<FAbilitySetAbility_AF> GetSharedAbilities() const { return {}; }

	/** Called on the server when health reaches zero. */
	virtual void HandleOutOfHealth(AActor* DamageInstigator, AActor* DamageCauser, const FGameplayEffectSpec* DamageSpec, float DamageMagnitude);

	/** Called on the server when posture reaches zero. Default: the character becomes Open and stunned. */
	virtual void HandlePostureBroken(AActor* DamageInstigator, AActor* DamageCauser, const FGameplayEffectSpec* DamageSpec, float DamageMagnitude);

	/** Called on the server whenever health decreased. */
	virtual void HandleDamageTaken(AActor* DamageInstigator, AActor* DamageCauser, const FGameplayEffectSpec* DamageSpec, float DamageMagnitude);

	/** Called on every machine when State.Dead is added or removed. Updates collision and visuals. */
	virtual void OnDeadTagChanged(const FGameplayTag Tag, int32 NewCount);

	/** Called on every machine when State.Open is added or removed. Flashes the body. */
	virtual void OnOpenTagChanged(const FGameplayTag Tag, int32 NewCount);

	/** Re-applies the body color, taking states (Open, dead, Soul) into account. */
	virtual void RefreshBodyColor();

	/** Shows the strongest negative effect as a glow over the body, or removes the glow. Cosmetic: runs on every machine. */
	void UpdateStatusOverlay();


	/** Ends the freeze frames and the hit flash (timers). */
	void EndHitStop();
	void EndHitFlash();

	/** Timers of the freeze frames and of the hit flash, and when the freeze frames end (real time). */
	FTimerHandle HitStopTimer;
	FTimerHandle HitFlashTimer;
	double HitStopEndTime = 0.0;

	/** World time of the last hit flash. */
	float LastHitFlashTime = -100.0f;

	/** Burning, Poison and Weakening of this character (buildup, tiers, damage over time). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Character")
	TObjectPtr<UStatusEffectsComponent_AF> StatusEffects;

	/** Placeholder body. Replace with the voxel model later. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Visual")
	TObjectPtr<UStaticMeshComponent> BodyMesh;

	/** Small block on the front of the body that shows where the character is facing. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Visual")
	TObjectPtr<UStaticMeshComponent> FacingMesh;

	/** Base color of the placeholder body. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Visual")
	FLinearColor BodyColor = FLinearColor(0.5f, 0.5f, 0.5f);

	/** Team of this character. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Character")
	ETeam_AF Team = ETeam_AF::Neutral;

	/** Starting attributes used when no data asset overrides them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Character")
	FAttributeDefaults_AF DefaultAttributes;

	/** Abilities granted on spawn in addition to data asset ability sets. Lets a character work without any assets. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Character", meta = (TitleProperty = "Ability"))
	TArray<FAbilitySetAbility_AF> DefaultAbilities;

	/** How long (seconds) a broken posture keeps the character Open. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Posture", meta = (ClampMin = "0"))
	float OpenDuration = 2.0f;

	/** How long (seconds) the character is stunned when its posture breaks. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Posture", meta = (ClampMin = "0"))
	float PostureBreakStunDuration = 1.5f;

	/** Seconds without posture damage before posture starts to recover. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Posture", meta = (ClampMin = "0"))
	float PostureRegenDelay = 2.5f;

	/** Posture recovered per second once recovery starts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Posture", meta = (ClampMin = "0"))
	float PostureRegenPerSecond = 20.0f;

	/** Weight of the Chain (State.ChainWeight): posture recovery speed is multiplied by this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Posture", meta = (ClampMin = "0", ClampMax = "1"))
	float ChainWeightRegenScale = 0.35f;

	/** Weight of the Chain (State.ChainWeight): the calm time before posture recovers is multiplied by this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Posture", meta = (ClampMin = "1"))
	float ChainWeightDelayScale = 2.0f;

	/** Cached ability system (owned by the PlayerState for heroes, by this actor for enemies). */
	UPROPERTY(Transient)
	TObjectPtr<UAbilitySystemComponent_AF> AbilitySystem;

	/** Cached attribute sets. */
	UPROPERTY(Transient)
	TObjectPtr<const UHealthSet_AF> HealthSet;

	UPROPERTY(Transient)
	TObjectPtr<const UCombatSet_AF> CombatSet;

	UPROPERTY(Transient)
	TObjectPtr<const UResourceSet_AF> ResourceSet;

	/** Dynamic material of the body, used to change its color. */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BodyMaterial;

	/** Glow over the body while a negative effect is active (GDD 5.9); made when first needed. */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> StatusOverlayMaterial;

	/** Game time of the next check of the status glow. */
	float NextStatusOverlayTime = 0.0f;

	/** Server time of the last posture damage, for posture recovery. */
	float LastPostureDamageTime = -100.0f;

	/** Last known posture value, used to detect new posture damage. */
	float LastPostureValue = -1.0f;

private:
	/** Delegate handles to unbind attribute events on EndPlay. */
	FDelegateHandle OutOfHealthHandle;
	FDelegateHandle PostureBrokenHandle;
	FDelegateHandle DamageTakenHandle;
	FDelegateHandle DeadTagHandle;
	FDelegateHandle OpenTagHandle;
};
