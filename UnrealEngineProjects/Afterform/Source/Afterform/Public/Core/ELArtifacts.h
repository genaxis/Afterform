#pragma once

#include "CoreMinimal.h"
#include "ELArtifacts.generated.h"

class AELEnemyCharacter;
class AELHeroCharacter;
class AELPlayerState;
class UAbilitySystemComponent;

/** The artifacts built so far, from the registry of GDD 16 (Afterform_GameData, sheet ARTIFACTS). */
UENUM(BlueprintType)
enum class EELArtifact : uint8
{
	/** No artifact. */
	None,

	/** Killing an elite releases a short damage wave. */
	ExecutionShard,

	/** The first lethal hit in a dimension leaves the hero at 1 health and causes a Return Shock. */
	BrokenHalo,

	/** The first dodge after entering a portal is free. */
	InterworldBoots,

	/** More damage against elites, but elites attack more often. */
	TornCrown,

	/** Finishing an enemy restores part of the hero's resource. */
	MarkOfFinalStrike,

	/** The first strike against a marked target deals additional posture damage. */
	WeakPointSeal,

	/** After the second chance the hero briefly cannot be stunned or interrupted. */
	AshOfFirstReturn
};

/** Rarity of a reward (GDD 16.1, 19.3). */
UENUM(BlueprintType)
enum class EELRarity : uint8
{
	Common,
	Uncommon,
	Rare,
	Epic,
	Legendary,
	Cursed
};

/** Currencies of one player (GDD 19.2). */
USTRUCT(BlueprintType)
struct FELWallet
{
	GENERATED_BODY()

	/** Soft currency of the run. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Economy")
	int32 Echoes = 0;

	/** Currency of goals and important decisions. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Economy")
	int32 Memories = 0;

	/** Rare currency of the run. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Economy")
	int32 Sparks = 0;

	/** Meta currency: it never goes with a defeat. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Economy")
	int32 Seals = 0;

	/** Adds another wallet. */
	FELWallet& operator+=(const FELWallet& Other)
	{
		Echoes += Other.Echoes;
		Memories += Other.Memories;
		Sparks += Other.Sparks;
		Seals += Other.Seals;
		return *this;
	}
};

/** What a shard gives (ECONOMY 19.10). */
UENUM(BlueprintType)
enum class EELOfferKind : uint8
{
	/** An artifact. */
	Artifact,

	/** Restores a quarter of the hero's health. */
	SmallHeal,

	/** Restores nearly half of the hero's health. */
	MediumHeal,

	/** Takes the buildup of negative effects away. */
	Cleanse,

	/** Restores part of the hero's resource. */
	Resource,

	/** Replaces the artifacts of the shop. */
	Reroll
};

/** One offer: a free reward or a shop's goods. */
USTRUCT(BlueprintType)
struct FELOffer
{
	GENERATED_BODY()

	/** What it gives. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Economy")
	EELOfferKind Kind = EELOfferKind::Artifact;

	/** The artifact of an artifact offer. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Economy")
	EELArtifact Artifact = EELArtifact::None;

	/** Price in Echoes; a free reward costs nothing. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Economy")
	int32 Echoes = 0;

	/** Price in Memories. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Economy")
	int32 Memories = 0;

	/** True for the free choice of a goal: one shard of the group per player (GDD 16.1: one of three). */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Economy")
	bool bFreeChoice = false;

	/** True for a place of a shop whose goods are gone. */
	UPROPERTY(BlueprintReadOnly, Category = "Afterform|Economy")
	bool bSold = false;
};

/** What the player sees and pays for one artifact. */
struct FELArtifactInfo
{
	/** Name on the card. */
	FText Name;

	/** Family of GDD 16.1. */
	FText Family;

	/** What it does, in one line. */
	FText Effect;

	/** Rarity. */
	EELRarity Rarity = EELRarity::Common;

	/** Price in a shop, Echoes (ECONOMY 19.11.2). */
	int32 Echoes = 0;

	/** Price in a shop, Memories. */
	int32 Memories = 0;
};

/** Numbers and rules of the artifacts and rewards. All values: Afterform_GameData, sheets ARTIFACTS and ECONOMY. */
namespace ELArtifacts
{
	/** Damage multiplier of the Torn Crown against elites. */
	inline constexpr float TornCrownDamage = 1.25f;

	/** Cooldown multiplier of elites while anyone wears the Torn Crown: the new window of danger. */
	inline constexpr float TornCrownEliteCooldown = 0.7f;

	/** Posture multiplier of the first strike under the Weak-Point Seal. */
	inline constexpr float SealPostureDamage = 1.5f;

	/** Share of maximum resource given back by the Mark of the Final Strike. */
	inline constexpr float FinalStrikeResource = 0.1f;

	/** Radius (cm) and damage of the wave of the Execution Shard. */
	inline constexpr float WaveRadius = 1800.0f;
	inline constexpr float WaveDamage = 30.0f;

	/** Seconds of the Ash of the First Return. */
	inline constexpr float AshSeconds = 6.0f;

	/** Share of the run's currencies that stays after a defeat (GDD 19.2). */
	inline constexpr float DefeatKeeps = 0.25f;

	/** Card of an artifact. */
	AFTERFORM_API const FELArtifactInfo& GetInfo(EELArtifact Artifact);

	/** Every artifact that exists. */
	AFTERFORM_API const TArray<EELArtifact>& GetAll();

	/** Name of a rarity. */
	AFTERFORM_API FText GetRarityName(EELRarity Rarity);

	/** Frame color of a rarity (ArtData PALETTES 5.11.3). */
	AFTERFORM_API FLinearColor GetRarityColor(EELRarity Rarity);

	/** True for the elites of the bestiary (their codes say so). */
	AFTERFORM_API bool IsElite(const AELEnemyCharacter* Enemy);

	/** The player state that owns a hero's ability system, if any. */
	AFTERFORM_API AELPlayerState* FindOwner(const UAbilitySystemComponent* AbilitySystem);

	/** True when a hero's player owns the artifact. */
	AFTERFORM_API bool HeroHas(const AELHeroCharacter* Hero, EELArtifact Artifact);

	/** Server: what any defeated enemy pays (ECONOMY 19.5, 19.9.7). */
	AFTERFORM_API FELWallet RollEnemyReward(const AELEnemyCharacter* Enemy);

	/** Server: what the goal of a dimension pays (ECONOMY 19.9.4). */
	AFTERFORM_API FELWallet RollGoalReward();

	/** Server: the Execution Shard's wave around Location, from Hero. */
	AFTERFORM_API void ReleaseExecutionWave(AELHeroCharacter* Hero, const FVector& Location);
}
