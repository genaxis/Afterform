#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "ActiveGameplayEffectHandle.h"
#include "AbilitySystem/AbilitySet_AF.h"
#include "Core/Artifacts_AF.h"
#include "GameFramework/PlayerState.h"
#include "PlayerState_AF.generated.h"

class UAbilitySystemComponent_AF;
class UCombatSet_AF;
class UHealthSet_AF;
class UResourceSet_AF;

/**
 * Per-player state that lives as long as the player is connected.
 * Owns the hero's ability system and attributes, so health, resource and granted abilities
 * survive pawn changes, Soul Form and the Return Protocol (GDD 17, 22).
 */
UCLASS()
class AFTERFORM_API APlayerState_AF : public APlayerState, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	APlayerState_AF();

	//~ IAbilitySystemInterface
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	/** Returns the Afterform ability system of this player. */
	UFUNCTION(BlueprintPure, Category = "Afterform|Player")
	UAbilitySystemComponent_AF* GetELAbilitySystem() const { return AbilitySystem; }

	/** True once the hero's abilities and starting attributes were set up (server only; prevents granting twice). */
	bool AreAbilitiesInitialized() const { return bAbilitiesInitialized; }

	/** Marks abilities as initialized (server only). */
	void MarkAbilitiesInitialized() { bAbilitiesInitialized = true; }

	/** Record of everything the current hero was granted (server only). */
	FAbilitySetGrantedHandles_AF& GetHeroKitHandles() { return HeroKitHandles; }

	/**
	 * Removes the current hero's kit before switching to another hero (server only):
	 * cancels and removes its abilities, Return Tree tags and running cooldowns.
	 * The Return Protocol state (scar, weakness, second chance) stays.
	 */
	void ResetHeroKit();

	/** True if the solo second chance was already spent in the current dimension (GDD 14.16). */
	UFUNCTION(BlueprintPure, Category = "Afterform|Player")
	bool IsSecondChanceUsed() const { return bSecondChanceUsed; }

	/** Spends the second chance and remembers the scar effect so it can be removed when the dimension ends (server only). */
	void ConsumeSecondChance(FActiveGameplayEffectHandle ScarHandle);

	/** Restores the second chance and removes the scar (server only). Called when the hero enters a new dimension (GDD 17.2). */
	void ResetSecondChance();

	/** Currencies of this attempt (a copy of the run's record, for the HUD on every machine). */
	const FWallet_AF& GetWallet() const { return Wallet; }

	/** Artifacts of this attempt. */
	const TArray<EArtifact_AF>& GetArtifacts() const { return Artifacts; }

	/** True when this player owns the artifact. */
	bool HasArtifact(EArtifact_AF Artifact) const { return Artifacts.Contains(Artifact); }

	/** Server: copies the run's record of this player. */
	void SetRunRecord(const FWallet_AF& InWallet, const TArray<EArtifact_AF>& InArtifacts);

	/** Server: true once per map: the Broken Halo saves the hero. */
	bool TakeHaloSave();

	/** Server: the Halo has already saved the hero on this map, before a crash. */
	void MarkHaloUsed() { bHaloUsed = true; }

	/** Server: the Return Tree nodes this player has returned; their tags go on the ability system (each hero checks its own). */
	void SetTreeNodes(const TArray<FString>& Nodes);

	/** Server: true when this is a new target for the Weak-Point Seal. */
	bool TakeSealStrike(const AActor* Target);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	/** The hero's ability system. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Player")
	TObjectPtr<UAbilitySystemComponent_AF> AbilitySystem;

	/** Health and posture. */
	UPROPERTY()
	TObjectPtr<UHealthSet_AF> HealthSet;

	/** Combat multipliers. */
	UPROPERTY()
	TObjectPtr<UCombatSet_AF> CombatSet;

	/** Personal resource and ultimate charge. */
	UPROPERTY()
	TObjectPtr<UResourceSet_AF> ResourceSet;

	/** Replicated so the HUD can show whether the second chance is still available. */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Afterform|Player")
	bool bSecondChanceUsed = false;

	/** Currencies of this attempt. */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Afterform|Player")
	FWallet_AF Wallet;

	/** Artifacts of this attempt. */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Afterform|Player")
	TArray<EArtifact_AF> Artifacts;

private:
	/** Server-only flag: abilities already granted. */
	bool bAbilitiesInitialized = false;

	/** Server-only record of the current hero's granted abilities, effects and tags. */
	FAbilitySetGrantedHandles_AF HeroKitHandles;

	/** Server-only handle of the Return Protocol scar effect. */
	FActiveGameplayEffectHandle ReturnScarHandle;

	/** Server: the Halo's save of this map is spent. */
	bool bHaloUsed = false;

	/** Server: the last target of the Weak-Point Seal. */
	TWeakObjectPtr<const AActor> LastSealTarget;
};
