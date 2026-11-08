#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ObeliskShard_AF.generated.h"

class UMaterialInstanceDynamic;
class UStaticMeshComponent;

/**
 * A shard of the Obelisk of Return (Heart of the Rift, phase Interworld - GDD 26.6: defending the chosen outcome at the
 * Obelisk). It charges while a hero stands beside it and slowly fades when nobody does; when every shard of the phase is
 * charged, the Heart is exposed for a moment. The heroes have to split up and hold the shards under the Heart's attacks.
 */
UCLASS()
class AFTERFORM_API AObeliskShard_AF : public AActor
{
	GENERATED_BODY()

public:
	AObeliskShard_AF();

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Charge 0..1. */
	float GetCharge() const { return Charge; }

	/** True when full. */
	bool IsCharged() const { return Charge >= 1.0f; }

	/** Server: back to empty (after the Heart's exposure). */
	void ResetCharge() { Charge = 0.0f; }

	/** Server, tests: full at once. */
	void FillCharge() { Charge = 1.0f; }

	/** Server: sets how long a hero has to stand beside it. */
	void SetChargeTime(float Seconds) { ChargeTime = FMath::Max(Seconds, 0.5f); }

	/** How near a hero must stand (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Finale", meta = (ClampMin = "100"))
	float Radius = 900.0f;

protected:
	virtual void BeginPlay() override;

private:
	/** The shard: a tall stone of the Obelisk. */
	UPROPERTY(VisibleAnywhere, Category = "Afterform|Finale")
	TObjectPtr<UStaticMeshComponent> Stone;

	/** The circle to stand in. */
	UPROPERTY(VisibleAnywhere, Category = "Afterform|Finale")
	TObjectPtr<UStaticMeshComponent> Circle;

	/** Glow that follows the charge. */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Glow;

	/** Charge 0..1 (replicated: everybody sees which shard needs a hero). */
	UPROPERTY(Replicated)
	float Charge = 0.0f;

	/** Seconds of standing beside it that fill it. */
	float ChargeTime = 6.0f;
};
