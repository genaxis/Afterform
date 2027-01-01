#pragma once

#include "CoreMinimal.h"
#include "Characters/HeroCharacter_AF.h"
#include "ZartCharacter_AF.generated.h"

/** Zart, anomaly caretaker and support hero (GDD 12.10). */
UCLASS(Blueprintable)
class AFTERFORM_API AZartCharacter_AF : public AHeroCharacter_AF
{
	GENERATED_BODY()

public:
	AZartCharacter_AF();

	virtual TArray<FString> GetControlsHint() const override;
	virtual EResourcePip_AF GetResourcePip() const override { return EResourcePip_AF::Ring; }
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Charges available to hold-LMB anomalies. */
	int32 GetAnomalyCharges() const { return AnomalyCharges; }

	/** Server: spends one anomaly charge. */
	bool SpendAnomalyCharge();

	/** Server: restores every anomaly charge. */
	void RefillAnomalyCharges();

	/** Server: makes the next hold-LMB anomaly enhanced. */
	void PrepareEnhancedAnomaly();

	/** Server: takes the prepared enhanced anomaly, if there is one. */
	bool TakeEnhancedAnomaly();

	/** Local and server copies while the enhancement modifier is held. */
	void SetEnhanceHeld(bool bHeld) { bEnhanceHeld = bHeld; }
	bool IsEnhanceHeld() const { return bEnhanceHeld; }

protected:
	/** Three charges are available after spawning and after Charge Replenishment. */
	UPROPERTY(Replicated, VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Zart")
	int32 AnomalyCharges = 3;

	/** The next anomaly is the enlarged enhanced version. */
	UPROPERTY(Replicated, VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Zart")
	bool bEnhancedAnomalyPrepared = false;

private:
	/** Applies or removes the temporary jump and fall adjustment of Summon Anomalies. */
	void UpdateAnomalyBlessing();

	/** True while the player holds the enhancement modifier. */
	bool bEnhanceHeld = false;

	/** True after the awakening modifier was applied to movement. */
	bool bAnomalyBlessingApplied = false;
};
