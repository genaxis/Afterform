#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LancerLine_AF.generated.h"

class ACharacterBase_AF;
class UStaticMeshComponent;

/** What a line of Lancer does. */
UENUM(BlueprintType)
enum class ELancerLineMode_AF : uint8
{
	/** Hold the Line: enemies that step on it are thrown back to the far side and slowed. */
	Barrier,

	/** Sky Pierce: a trail of light left by a thrust; enemies on it take damage. */
	Trail,

	/** Only a flash on the ground (Nemo's energy arc: the ability itself deals the damage). */
	Flash
};

/**
 * A straight glowing line on the ground left by Lancer (GDD 13.7: he held the line of the chain span, GDD 18.8). It runs
 * from the actor along its forward axis for Length cm, Width cm to each side, and fades after Duration.
 * - Barrier (Hold the Line, X): an enemy that steps on it is thrown back to the side away from Lancer and slowed for a
 *   moment; bosses are only slowed.
 * - Trail (Sky Pierce, Z): every enemy on it takes Lancer's damage every DamagePeriod seconds.
 * The server decides who is touched; every machine draws it.
 */
UCLASS()
class AFTERFORM_API ALancerLine_AF : public AActor
{
	GENERATED_BODY()

public:
	ALancerLine_AF();

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** True if a point (feet) is on the line, with Extra cm of tolerance to the sides. */
	bool IsOnLine(const FVector& Location, float Extra = 0.0f) const;

	/**
	 * Server: Lancer's damage from Hero to Target outside an ability (trails, the dragon): built from the hero's own ability
	 * system, so it goes through the same damage rules and hit feel as his blows.
	 */
	static void DealHeroDamage(ACharacterBase_AF* Hero, AActor* Target, float Damage, float PostureDamage);

	/** Server: spawns a line from Start along Yaw (on the ground under Start), Length long, Width to each side. */
	static ALancerLine_AF* SpawnLine(ACharacterBase_AF* Hero, const FVector& Start, float Yaw, ELancerLineMode_AF InMode, float InLength, float InWidth, float InDuration);

	/** Barrier or trail. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category = "Afterform|Line")
	ELancerLineMode_AF Mode = ELancerLineMode_AF::Barrier;

	/** Length along the forward axis and half width (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category = "Afterform|Line", meta = (ClampMin = "10"))
	float Length = 1400.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category = "Afterform|Line", meta = (ClampMin = "5"))
	float Width = 60.0f;

	/** Seconds the line stays. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category = "Afterform|Line", meta = (ClampMin = "0.1"))
	float Duration = 5.0f;

	/** Barrier: how hard an enemy is thrown back (cm/s) and for how long it is slowed (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Line", meta = (ClampMin = "0"))
	float PushSpeed = 1800.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Line", meta = (ClampMin = "0"))
	float SlowSeconds = 2.0f;

	/** Trail: damage and posture damage per touch, and how often the same enemy can be touched (s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Line", meta = (ClampMin = "0"))
	float Damage = 5.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Line", meta = (ClampMin = "0"))
	float PostureDamage = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Line", meta = (ClampMin = "0.05"))
	float DamagePeriod = 0.5f;

protected:
	virtual void BeginPlay() override;

	/** The glowing strip and its brighter core. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Line")
	TObjectPtr<UStaticMeshComponent> StripMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Line")
	TObjectPtr<UStaticMeshComponent> CoreMesh;

private:
	/** When each enemy was last touched (server), so one enemy is not touched every frame. */
	TMap<TWeakObjectPtr<AActor>, float> LastTouch;

	/** Seconds since the line appeared (the strip fades in its last half second). */
	float Elapsed = 0.0f;
};
