#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayAbilitySpecHandle.h"
#include "ActiveGameplayEffectHandle.h"
#include "GameplayTagContainer.h"
#include "ELAbilitySet.generated.h"

class UELAbilitySystemComponent;
class UELGameplayAbility;
class UGameplayEffect;

/** One ability inside an ability set, with the input that triggers it. */
USTRUCT(BlueprintType)
struct AFTERFORM_API FELAbilitySetAbility
{
	GENERATED_BODY()

	/** Ability class to grant. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|AbilitySet")
	TSubclassOf<UELGameplayAbility> Ability;

	/** Level the ability is granted at. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|AbilitySet", meta = (ClampMin = "1"))
	int32 AbilityLevel = 1;

	/** Input that activates the ability (InputTag.*). Leave empty for passive / automatic abilities. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|AbilitySet", meta = (Categories = "InputTag"))
	FGameplayTag InputTag;
};

/** One gameplay effect applied permanently when the set is granted (passive bonuses, starting tags). */
USTRUCT(BlueprintType)
struct AFTERFORM_API FELAbilitySetEffect
{
	GENERATED_BODY()

	/** Effect class to apply. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|AbilitySet")
	TSubclassOf<UGameplayEffect> Effect;

	/** Level the effect is applied at. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|AbilitySet")
	float EffectLevel = 1.0f;
};

/** Everything that was granted by one ability set, so it can be removed later (hero switch, Return Tree respec). */
USTRUCT(BlueprintType)
struct AFTERFORM_API FELAbilitySetGrantedHandles
{
	GENERATED_BODY()

	/** Removes everything from the given ability system (server only). */
	void TakeFromAbilitySystem(UELAbilitySystemComponent* AbilitySystem);

	/** Handles of granted abilities. */
	UPROPERTY()
	TArray<FGameplayAbilitySpecHandle> AbilitySpecHandles;

	/** Handles of applied effects. */
	UPROPERTY()
	TArray<FActiveGameplayEffectHandle> EffectHandles;

	/** Loose tags that were added. */
	UPROPERTY()
	FGameplayTagContainer GrantedTags;
};

/**
 * A reusable bundle of abilities, effects and tags.
 * A hero is built from several sets: "Shared Movement" (jump, dodge), "Hans Kit" (combo, heavy, block),
 * and later one small set per unlocked Return Tree node.
 */
UCLASS(BlueprintType, Const)
class AFTERFORM_API UELAbilitySet : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Grants the whole set to the ability system (server only) and records what was granted. */
	void GiveToAbilitySystem(UELAbilitySystemComponent* AbilitySystem, FELAbilitySetGrantedHandles* OutGrantedHandles, UObject* SourceObject = nullptr) const;

	/** Abilities to grant. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|AbilitySet", meta = (TitleProperty = "Ability"))
	TArray<FELAbilitySetAbility> GrantedAbilities;

	/** Effects to apply. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|AbilitySet", meta = (TitleProperty = "Effect"))
	TArray<FELAbilitySetEffect> GrantedEffects;

	/** Tags the owner receives while the set is granted (for example ReturnTree.Hans.A01). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|AbilitySet")
	FGameplayTagContainer GrantedTags;
};
