#pragma once

#include "CoreMinimal.h"
#include "Characters/HeroCharacter_AF.h"
#include "CallistoCharacter_AF.generated.h"

/** The three forms of Callisto's orders (GDD 18.4, RT_CALISTO_E02). */
UENUM()
enum class ECallistoOrder_AF : uint8
{
	None,
	Target,
	Assault,
	Shield
};

/** An order of Callisto kept for Archive of War: its form and, for Target, its enemy. */
struct FCallistoOrderRecord_AF
{
	/** The form of the order. */
	ECallistoOrder_AF Form = ECallistoOrder_AF::None;

	/** The enemy named by an order Target. */
	TWeakObjectPtr<AActor> Victim;
};

/**
 * Callisto, the commander (GDD 12.4, 13.3, 18.4). Same hero rules as every hero; differs by his kit (the halberd Lasta, the
 * rapier Jata, the shield Dirp, the banner Morf, the sphere Firo) and his resource Command (0-5 charges), earned by hits
 * on the Command Target, the one enemy he names. A HeroData asset (DA_HeroCallisto) gives him his model and numbers.
 */
UCLASS(Blueprintable)
class AFTERFORM_API ACallistoCharacter_AF : public AHeroCharacter_AF
{
	GENERATED_BODY()

public:
	ACallistoCharacter_AF();

	virtual TArray<FString> GetControlsHint() const override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Command is shown as seals. */
	virtual EResourcePip_AF GetResourcePip() const override { return EResourcePip_AF::Seal; }

	/** The living enemy that is the Command Target now, or null. */
	AActor* GetCommandTarget() const;

	/** Server: names Enemy the Command Target for Seconds (the old one is released). */
	void SetCommandTarget(AActor* Enemy, float Seconds);

	/** Server: a hit landed on Target, whoever dealt it: every Callisto who named it counts it. */
	static void NoteHitOnTarget(AActor* Target);

	/** True when the next order of this form is free (Firo keeps the last order). Works on every machine. */
	bool IsOrderFree(ECallistoOrder_AF Form) const { return Form != ECallistoOrder_AF::None && StoredOrder == Form; }

	/** Server: an order was given: Firo stores it (a free repeat empties Firo) and the Archive remembers it. */
	void NoteOrder(ECallistoOrder_AF Form, AActor* Victim);

	/** Server: the last orders, oldest first (at most 3). */
	const TArray<FCallistoOrderRecord_AF>& GetRecentOrders() const { return RecentOrders; }

private:
	/** The enemy he named (every machine knows it: Jata rushes at it). */
	UPROPERTY(Replicated)
	TObjectPtr<AActor> CommandTarget;

	/** The order Firo keeps (every machine knows it: the free order is checked on the client too). */
	UPROPERTY(Replicated)
	ECallistoOrder_AF StoredOrder = ECallistoOrder_AF::None;

	/** Hits on the Command Target toward the next charge (server). */
	int32 HitsOnTarget = 0;

	/** The last orders given (server). */
	TArray<FCallistoOrderRecord_AF> RecentOrders;
};
