#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "ActiveGameplayEffectHandle.h"
#include "AbilitySystem/ELAbilitySet.h"
#include "GameFramework/PlayerState.h"
#include "ELPlayerState.generated.h"

class UELAbilitySystemComponent;
class UELCombatSet;
class UELHealthSet;
class UELResourceSet;

/**
 * Per-player state that lives as long as the player is connected.
 * Owns the hero's ability system and attributes, so health, resource and granted abilities
 * survive pawn changes, Soul Form and the Return Protocol (GDD 17, 22).
 */
UCLASS()
class AFTERFORM_API AELPlayerState : public APlayerState, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	AELPlayerState();

	//~ IAbilitySystemInterface
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	/** Returns the Afterform ability system of this player. */
	UFUNCTION(BlueprintPure, Category = "Afterform|Player")
	UELAbilitySystemComponent* GetELAbilitySystem() const { return AbilitySystem; }

	/** True once the hero's abilities and starting attributes were set up (server only; prevents granting twice). */
	bool AreAbilitiesInitialized() const { return bAbilitiesInitialized; }

	/** Marks abilities as initialized (server only). */
	void MarkAbilitiesInitialized() { bAbilitiesInitialized = true; }

	/** Record of everything the current hero was granted (server only). */
	FELAbilitySetGrantedHandles& GetHeroKitHandles() { return HeroKitHandles; }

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

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	/** The hero's ability system. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Player")
	TObjectPtr<UELAbilitySystemComponent> AbilitySystem;

	/** Health and posture. */
	UPROPERTY()
	TObjectPtr<UELHealthSet> HealthSet;

	/** Combat multipliers. */
	UPROPERTY()
	TObjectPtr<UELCombatSet> CombatSet;

	/** Personal resource and ultimate charge. */
	UPROPERTY()
	TObjectPtr<UELResourceSet> ResourceSet;

	/** Replicated so the HUD can show whether the second chance is still available. */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Afterform|Player")
	bool bSecondChanceUsed = false;

private:
	/** Server-only flag: abilities already granted. */
	bool bAbilitiesInitialized = false;

	/** Server-only record of the current hero's granted abilities, effects and tags. */
	FELAbilitySetGrantedHandles HeroKitHandles;

	/** Server-only handle of the Return Protocol scar effect. */
	FActiveGameplayEffectHandle ReturnScarHandle;
};
