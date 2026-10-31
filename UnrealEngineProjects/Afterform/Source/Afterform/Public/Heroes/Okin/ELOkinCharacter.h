#pragma once

#include "CoreMinimal.h"
#include "Characters/ELHeroCharacter.h"
#include "ELOkinCharacter.generated.h"

class AELOkinField;

/**
 * Okin, the leader (GDD 12.4, 13.26, 18.27). Same hero rules as every hero; differs by his one arm, the mechanical arm Toria
 * (it strikes, grabs and guards alone: there is no right arm under the cloak), and by his resource Authority (0-100), earned
 * mostly by hits on the one enemy he marks, whoever deals them. A HeroData asset (DA_ELHeroOkin) gives him model and numbers.
 */
UCLASS(Blueprintable)
class AFTERFORM_API AELOkinCharacter : public AELHeroCharacter
{
	GENERATED_BODY()

public:
	AELOkinCharacter();

	virtual TArray<FString> GetControlsHint() const override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Authority is shown as fists. */
	virtual EELResourcePip GetResourcePip() const override { return EELResourcePip::Fist; }

	/** The living enemy he marked with Toria now, or null. */
	AActor* GetMark() const;

	/** Server: marks Enemy for Seconds (the old mark is released: only one enemy carries it). */
	void SetMark(AActor* Enemy, float Seconds);

	/** Server: the mark is gone. */
	void ClearMark();

	/** Server: Attacker's hit took HealthRemoved off Target: every Okin who marked it earns Authority, Rift Command gathers. */
	static void NoteHitOnMark(AActor* Target, AActor* Attacker, float HealthRemoved);

	/** Server: Rift Command begins: the zone follows him for Seconds and the shared strike starts empty. */
	void StartRiftCommand(float Seconds);

	/** Server: Rift Command ends: Toria strikes the mark with what was gathered. */
	void ReleaseRiftStrike();

	/** Damage gathered for the shared strike (server; tests read it). */
	float GetStoredStrike() const { return StoredStrike; }

private:
	/** The enemy he marked (every machine knows it: Rift Palm reaches for it). */
	UPROPERTY(Replicated)
	TObjectPtr<AActor> Mark;

	/** Damage gathered for the shared strike of Rift Command (server). */
	float StoredStrike = 0.0f;

	/** The zone of Rift Command while it lasts (server). */
	TWeakObjectPtr<AELOkinField> RiftField;
};
