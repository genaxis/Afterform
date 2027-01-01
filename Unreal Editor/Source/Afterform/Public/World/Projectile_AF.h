#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayEffectTypes.h"
#include "Core/Types_AF.h"
#include "Projectile_AF.generated.h"

class ACharacterBase_AF;
class UMaterialInstanceDynamic;
class UProjectileMovementComponent;
class USphereComponent;
class UStaticMesh;
class UStaticMeshComponent;

/** How a projectile flies, looks and what it can do. Filled by the ability that fires it. */
USTRUCT(BlueprintType)
struct AFTERFORM_API FProjectileSettings_AF
{
	GENERATED_BODY()

	/** Flight speed in cm/s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Projectile", meta = (ClampMin = "100"))
	float Speed = 4200.0f;

	/** Collision radius in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Projectile", meta = (ClampMin = "1"))
	float Radius = 75.0f;

	/** Distance after which the projectile disappears, in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Projectile", meta = (ClampMin = "100"))
	float Range = 16800.0f;

	/** How many enemies it can hit before disappearing. More than 1 = the projectile pierces. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Projectile", meta = (ClampMin = "1"))
	int32 MaxTargets = 1;

	/** If true, hitting an enemy's weak point deals the weak point bonus (precise hero shots). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Projectile")
	bool bCanHitWeakPoints = false;

	/** Personal resource the shooter gains when this projectile hits a weak point (0 = none). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Projectile", meta = (ClampMin = "0"))
	float WeakPointResourceBonus = 0.0f;

	/** Negative effect built up on the characters it hits. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Projectile")
	EStatusEffect_AF StatusEffect = EStatusEffect_AF::None;

	/** Buildup per hit (0..300). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Projectile", meta = (ClampMin = "0"))
	float StatusBuildup = 0.0f;

	/** Seconds a hit character is Slowed (Gwil's Ebb arrow). 0 = none. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Projectile", meta = (ClampMin = "0"))
	float SlowSeconds = 0.0f;

	/** Seconds a hit character is Marked (Constellation Kasken's drawn shots). 0 = none. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Projectile", meta = (ClampMin = "0"))
	float MarkSeconds = 0.0f;

	/** Personal resource the shooter gains on every successful hit (0 = none). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Projectile", meta = (ClampMin = "0"))
	float ResourceOnHit = 0.0f;

	/** Damage returned as health when this projectile reaches its shooter (0 = it disappears normally). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Projectile", meta = (ClampMin = "0"))
	float ReturnHealingPerDamage = 0.0f;

	/** Seconds spent seeking before a returning projectile turns back (0 = it does not return). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Projectile", meta = (ClampMin = "0"))
	float ReturnAfterSeconds = 0.0f;

	/** Speed multiplier while returning to the shooter. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Projectile", meta = (ClampMin = "1"))
	float ReturnSpeedScale = 1.5f;

	/** Color of the visual. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Projectile")
	FLinearColor Color = FLinearColor(1.0f, 0.35f, 0.05f);

	/** Masked Eel: a hero hit wears a mask for this many seconds (no Awakening). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Projectile", meta = (ClampMin = "0"))
	float MaskSeconds = 0.0f;

	/** Glitch Archer: the shot jerks this many degrees left or right once, a quarter to a half of the way (0 = straight). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Projectile", meta = (ClampMin = "0"))
	float GlitchTurn = 0.0f;

	/** Length of the visual along the flight direction in cm. 0 = a ball as wide as the collision. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Projectile", meta = (ClampMin = "0"))
	float VisualLength = 0.0f;

	/** Voxel model shown instead of the colored ball (Gwil's arrow). Its own colors are used. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Projectile")
	TObjectPtr<UStaticMesh> VisualModel;

	/** Rotation of VisualModel so its tip points along the flight (+X). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Projectile")
	FRotator VisualModelRotation = FRotator::ZeroRotator;
};

/**
 * Straight projectile (enemy shots, Gwil's arrows). The server owns the hit: on overlap with a hostile character
 * it applies the damage effect prepared by the shooter's ability. It disappears after MaxTargets hits,
 * when it touches world geometry, or when it has flown its range.
 */
UCLASS()
class AFTERFORM_API AProjectile_AF : public AActor
{
	GENERATED_BODY()

public:
	AProjectile_AF();

	/**
	 * Prepares the projectile (server, before FinishSpawning).
	 * DamageSpec is the ready-to-apply damage effect; Shooter decides who is hostile.
	 */
	void Configure(ACharacterBase_AF* InShooter, const FGameplayEffectSpecHandle& InDamageSpec, const FProjectileSettings_AF& InSettings);

	/** Server, before FinishSpawning: the projectile curves toward Target (Dexo's living arrows fly at the weak point). */
	void SetHomingTarget(USceneComponent* Target, float Acceleration);

	/** Settings this projectile was fired with. */
	const FProjectileSettings_AF& GetSettings() const { return Settings; }

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Server: the glitch - the shot turns once (Glitch Archer). */
	void Glitch();

	/** Timer of the glitch turn. */
	FTimerHandle GlitchTimer;

	/** Server: a character entered the sphere. */
	UFUNCTION()
	void OnSphereOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	/** Server: the sphere hit blocking geometry. */
	UFUNCTION()
	void OnSphereHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

	/** Collision sphere (root). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Projectile")
	TObjectPtr<USphereComponent> CollisionSphere;

	/** Visual: a ball, or a stretched streak for arrows. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Projectile")
	TObjectPtr<UStaticMeshComponent> VisualMesh;

	/** Straight movement. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Projectile")
	TObjectPtr<UProjectileMovementComponent> Movement;

	/** Replicated once so clients size and color the visual correctly. */
	UPROPERTY(Replicated)
	FProjectileSettings_AF Settings;

	/** Who fired the projectile (server). */
	TWeakObjectPtr<ACharacterBase_AF> Shooter;

	/** Damage to apply on hit (server). */
	FGameplayEffectSpecHandle DamageSpec;

	/** Characters already hit, so a piercing projectile never hits the same one twice (server). */
	TArray<TWeakObjectPtr<AActor>> HitActors;

	/** Server: switches a small anomaly to its return flight. */
	void BeginReturn();

	/** Server: heals the shooter after the anomaly reaches them. */
	void FinishReturn();

	/** True after a small anomaly stops seeking and flies back. */
	bool bReturning = false;

	/** Damage dealt before returning, used for the proportional healing. */
	float DamageDealt = 0.0f;

	/** Timer that makes a returning projectile turn back after its target dies or remains out of reach. */
	FTimerHandle ReturnTimer;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
};
