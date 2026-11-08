#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SpiteTricks_AF.generated.h"

class ACharacterBase_AF;
class AEnemyCharacter_AF;
class UPoseableMeshComponent;
class UProjectileMovementComponent;
class USphereComponent;
class UStaticMeshComponent;

/**
 * Spite's tricks in the world (GDD 13.9, 18.10): his decoys that enemies fall for, the bouncing grenade Kumo, the
 * jack-in-the-box spring, and the small chaotic effects all of them can burst into.
 */
namespace SpiteRules_AF
{
	/** The chaotic effects a trick can burst into (RT_SPITE_A01: a pop, smoke, a shard...). */
	enum ETrick : int32
	{
		/** A pop: a little damage and every enemy around is thrown back. */
		Pop,
		/** Smoke: enemies around are slowed. */
		Smoke,
		/** A shard: Bleeding builds up. */
		Shard,
		/** A spark: Shock builds up. */
		Spark,
		/** A sour joke: Weakening builds up. */
		Sour,
		/** How many there are. */
		TrickCount
	};

	/** Charges of Trick Spite can hold. */
	constexpr int32 MaxTrick = 5;

	/** A random one of the tricks. */
	AFTERFORM_API int32 RandomTrick();

	/** Color of a trick's burst (the HUD and the voxel sparks use it). */
	AFTERFORM_API FLinearColor TrickColor(int32 Trick);

	/**
	 * Server: Trick bursts at Location on every enemy within Radius (cm), Strength times as strong (1 = a trick of the
	 * bag). Every machine sees voxel sparks of its color.
	 */
	AFTERFORM_API void ChaosBurst(ACharacterBase_AF* Spite, const FVector& Location, float Radius, float Strength, int32 Trick);

	/** Server: tells Spite that an enemy fell for a trick (bSilhouette: it was his false silhouette). */
	AFTERFORM_API void NotifyFooled(AActor* Spite, bool bSilhouette);

	/** True during Final Joke (Spite's Awakening). */
	AFTERFORM_API bool IsJoking(const AActor* Spite);

	/** Server: every decoy and spring of Spite's bursts at once (Final Joke). */
	AFTERFORM_API void DetonateAll(AActor* Spite, float Strength);
}

/** Cosmetic voxel sparks of a trick, seen on every machine (replicates once, spawns the sparks, goes away). */
UCLASS(NotPlaceable)
class AFTERFORM_API ASpiteBurst_AF : public AActor
{
	GENERATED_BODY()

public:
	ASpiteBurst_AF();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Color and size (cm) of the burst, set before FinishSpawning. */
	UPROPERTY(Replicated)
	FLinearColor Color = FLinearColor::White;

	UPROPERTY(Replicated)
	float Size = 400.0f;

protected:
	virtual void BeginPlay() override;
};

/** What a decoy of Spite is. */
UENUM()
enum class ESpiteDecoyKind_AF : uint8
{
	/** His false silhouette left by a dodge (Crooked Bow): one blow breaks it. */
	Silhouette,
	/** The jester doll of Wrong Gift: draws elites too, three blows break it, it bursts at the end. */
	Puppet,
	/** A small doll out of the bag (a trick of Moka): two seconds. */
	Mini
};

/**
 * A false Spite (GDD 13.9: any system can be beaten by making it believe in the wrong target): a copy of his body that
 * common enemies near it take for him (AEnemyAIController_AF asks FindLureFor first). Every attack an enemy starts on it
 * counts as a blow; when it breaks Spite gets Trick. Server-driven; every machine copies the body.
 */
UCLASS(NotPlaceable)
class AFTERFORM_API ASpiteDecoy_AF : public AActor
{
	GENERATED_BODY()

public:
	ASpiteDecoy_AF();

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server: spawns a decoy of Kind for Spite at Location (the capsule center of where the copy stands), facing Yaw. */
	static ASpiteDecoy_AF* SpawnDecoy(ACharacterBase_AF* Spite, const FVector& Location, float Yaw, ESpiteDecoyKind_AF Kind);

	/** The decoy an enemy is drawn to now (the nearest that reaches it), or null. Bosses and Guardians never fall for one. */
	static ASpiteDecoy_AF* FindLureFor(const AEnemyCharacter_AF* Enemy);

	/** Server: Enemy started an attack on this decoy. */
	void NoteAttacked(AEnemyCharacter_AF* By);

	/** Server: the decoy bursts into a trick and goes away. */
	void Detonate(float Strength);

	/** The Spite this decoy belongs to. */
	ACharacterBase_AF* GetSpite() const { return Source; }

	/** What it is. */
	ESpiteDecoyKind_AF GetKind() const { return Kind; }

	/** The copied hero (set before FinishSpawning). */
	UPROPERTY(Replicated)
	TObjectPtr<ACharacterBase_AF> Source;

	/** What it is (set before FinishSpawning). */
	UPROPERTY(Replicated)
	ESpiteDecoyKind_AF Kind = ESpiteDecoyKind_AF::Silhouette;

protected:
	virtual void BeginPlay() override;

	/** The copied body. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Spite")
	TObjectPtr<UPoseableMeshComponent> Body;

private:
	/** Seconds it stays, how far it draws enemies (cm), blows left before it breaks. */
	float Lifetime = 1.5f;
	float LureRadius = 1200.0f;
	int32 HitsLeft = 1;

	/** Seconds since it appeared. */
	float Elapsed = 0.0f;

	/** Enemies that already fell for it (each gives Trick once). */
	TArray<TWeakObjectPtr<AActor>> Fooled;

	/** It already burst. */
	bool bDone = false;
};

/**
 * Kumo, Spite's grenade (RT_SPITE_A02 "Grenade's Laugh"): it flies in an arc, bounces once and explodes on the second
 * touch (or on an enemy, or after its fuse). The blast hurts and slows (the disorientation); an extra trick may join it.
 */
UCLASS(NotPlaceable)
class AFTERFORM_API ASpiteGrenade_AF : public AActor
{
	GENERATED_BODY()

public:
	ASpiteGrenade_AF();

	virtual void Tick(float DeltaSeconds) override;

	/** Server, before FinishSpawning: who threw it, its velocity and blast. BonusTrick < 0 = no extra trick. */
	void Configure(ACharacterBase_AF* InSpite, const FVector& Velocity, float InDamage, float InRadius, int32 InBonusTrick);

protected:
	virtual void BeginPlay() override;

	/** It touched the ground or a wall. */
	UFUNCTION()
	void OnBounce(const FHitResult& ImpactResult, const FVector& ImpactVelocity);

	/** It touched a character. */
	UFUNCTION()
	void OnTouch(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	/** Server: the blast. */
	void Explode();

	UPROPERTY(VisibleAnywhere, Category = "Afterform|Spite")
	TObjectPtr<USphereComponent> Collision;

	UPROPERTY(VisibleAnywhere, Category = "Afterform|Spite")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, Category = "Afterform|Spite")
	TObjectPtr<UProjectileMovementComponent> Movement;

private:
	/** Who threw it. */
	TWeakObjectPtr<ACharacterBase_AF> Spite;

	/** Blast damage, radius (cm), the extra trick (-1 none), touches so far, seconds in flight. */
	float Damage = 20.0f;
	float Radius = 450.0f;
	int32 BonusTrick = -1;
	int32 Bounces = 0;
	float Age = 0.0f;
	bool bExploded = false;
};

/**
 * The jack-in-the-box of Spite (Q): a spring left on the ground. The first enemy that steps on it is thrown up and
 * stunned; Spite gets Trick.
 */
UCLASS(NotPlaceable)
class AFTERFORM_API ASpiteSpring_AF : public AActor
{
	GENERATED_BODY()

public:
	ASpiteSpring_AF();

	virtual void Tick(float DeltaSeconds) override;

	/** Server: the spring jumps on everything near it now (an enemy stepped on it, or Final Joke). */
	void Spring(float Strength);

	/** Who set it (set before FinishSpawning). */
	TWeakObjectPtr<ACharacterBase_AF> Spite;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Afterform|Spite")
	TObjectPtr<UStaticMeshComponent> BoxMesh;

private:
	/** Seconds it stays, seconds before it is armed, the reach (cm), seconds so far. */
	float Lifetime = 10.0f;
	float ArmTime = 0.3f;
	float Reach = 230.0f;
	float Age = 0.0f;
	bool bSprung = false;
};
