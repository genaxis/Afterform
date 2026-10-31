#pragma once

#include "CoreMinimal.h"
#include "Characters/ELHeroCharacter.h"
#include "ELCallistoCharacter.generated.h"

/** The three forms of Callisto's orders (GDD 18.4, RT_CALISTO_E02). */
UENUM()
enum class EELCallistoOrder : uint8
{
	None,
	Target,
	Assault,
	Shield
};

/** An order of Callisto kept for Archive of War: its form and, for Target, its enemy. */
struct FELCallistoOrderRecord
{
	/** The form of the order. */
	EELCallistoOrder Form = EELCallistoOrder::None;

	/** The enemy named by an order Target. */
	TWeakObjectPtr<AActor> Victim;
};

/**
 * Callisto, the commander (GDD 12.4, 13.3, 18.4). Same hero rules as every hero; differs by his kit (the halberd Lasta, the
 * rapier Jata, the shield Dirp, the banner Morf, the sphere Firo) and his resource Command (0-5 charges), earned by hits
 * on the Command Target, the one enemy he names. A HeroData asset (DA_ELHeroCallisto) gives him his model and numbers.
 */
UCLASS(Blueprintable)
class AFTERFORM_API AELCallistoCharacter : public AELHeroCharacter
{
	GENERATED_BODY()

public:
	AELCallistoCharacter();

	virtual TArray<FString> GetControlsHint() const override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Command is shown as seals. */
	virtual EELResourcePip GetResourcePip() const override { return EELResourcePip::Seal; }

	/** The living enemy that is the Command Target now, or null. */
	AActor* GetCommandTarget() const;

	/** Server: names Enemy the Command Target for Seconds (the old one is released). */
	void SetCommandTarget(AActor* Enemy, float Seconds);

	/** Server: a hit landed on Target, whoever dealt it: every Callisto who named it counts it. */
	static void NoteHitOnTarget(AActor* Target);

	/** True when the next order of this form is free (Firo keeps the last order). Works on every machine. */
	bool IsOrderFree(EELCallistoOrder Form) const { return Form != EELCallistoOrder::None && StoredOrder == Form; }

	/** Server: an order was given: Firo stores it (a free repeat empties Firo) and the Archive remembers it. */
	void NoteOrder(EELCallistoOrder Form, AActor* Victim);

	/** Server: the last orders, oldest first (at most 3). */
	const TArray<FELCallistoOrderRecord>& GetRecentOrders() const { return RecentOrders; }

private:
	/** The enemy he named (every machine knows it: Jata rushes at it). */
	UPROPERTY(Replicated)
	TObjectPtr<AActor> CommandTarget;

	/** The order Firo keeps (every machine knows it: the free order is checked on the client too). */
	UPROPERTY(Replicated)
	EELCallistoOrder StoredOrder = EELCallistoOrder::None;

	/** Hits on the Command Target toward the next charge (server). */
	int32 HitsOnTarget = 0;

	/** The last orders given (server). */
	TArray<FELCallistoOrderRecord> RecentOrders;
};
