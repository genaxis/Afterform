#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayAbilitySpecHandle.h"
#include "ActiveGameplayEffectHandle.h"
#include "GameplayTagContainer.h"
#include "AbilitySet_AF.generated.h"

class UAbilitySystemComponent_AF;
class UGameplayAbility_AF;
class UGameplayEffect;

/** One ability inside an ability set, with the input that triggers it. */
USTRUCT(BlueprintType)
struct AFTERFORM_API FAbilitySetAbility_AF
{
	GENERATED_BODY()

	/** Ability class to grant. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|AbilitySet")
	TSubclassOf<UGameplayAbility_AF> Ability;

	/** Level the ability is granted at. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|AbilitySet", meta = (ClampMin = "1"))
	int32 AbilityLevel = 1;

	/** Input that activates the ability (InputTag.*). Leave empty for passive / automatic abilities. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|AbilitySet", meta = (Categories = "InputTag"))
	FGameplayTag InputTag;
};

/** One gameplay effect applied permanently when the set is granted (passive bonuses, starting tags). */
USTRUCT(BlueprintType)
struct AFTERFORM_API FAbilitySetEffect_AF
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
struct AFTERFORM_API FAbilitySetGrantedHandles_AF
{
	GENERATED_BODY()

	/** Removes everything from the given ability system (server only). */
	void TakeFromAbilitySystem(UAbilitySystemComponent_AF* AbilitySystem);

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
class AFTERFORM_API UAbilitySet_AF : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Grants the whole set to the ability system (server only) and records what was granted. */
	void GiveToAbilitySystem(UAbilitySystemComponent_AF* AbilitySystem, FAbilitySetGrantedHandles_AF* OutGrantedHandles, UObject* SourceObject = nullptr) const;

	/** Abilities to grant. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|AbilitySet", meta = (TitleProperty = "Ability"))
	TArray<FAbilitySetAbility_AF> GrantedAbilities;

	/** Effects to apply. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|AbilitySet", meta = (TitleProperty = "Effect"))
	TArray<FAbilitySetEffect_AF> GrantedEffects;

	/** Tags the owner receives while the set is granted (for example ReturnTree.Hans.A01). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|AbilitySet")
	FGameplayTagContainer GrantedTags;
};
