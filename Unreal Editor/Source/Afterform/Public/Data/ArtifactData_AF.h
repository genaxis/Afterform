#pragma once

#include "CoreMinimal.h"
#include "Core/Artifacts_AF.h"
#include "Engine/DataAsset.h"
#include "ArtifactData_AF.generated.h"

/**
 * The artifacts of the game (GDD 16; the document of the numbers is Afterform_GameData, sheet ARTIFACTS).
 * Data layer: one asset, /Game/Afterform/Data/DA_Artifacts, made by Utilities/CreateGameConfigs.py and edited in the editor.
 * The game logic (Artifacts_AF and the hooks of each artifact) only reads it: a new price, name or number needs no code.
 * A new artifact still needs its place in EArtifact_AF and its hook in the logic; its card and price are a row here.
 * The text of a card names its numbers in words ("+25% damage"): when a number below changes, change the card's text too.
 */
UCLASS(BlueprintType, Const)
class AFTERFORM_API UArtifactData_AF : public UDataAsset
{
	GENERATED_BODY()

public:
	UArtifactData_AF();

	/** The cards of the artifacts: name, family, text, rarity and shop price. Rewards and shops offer only what is listed here. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Artifacts")
	TArray<FArtifactInfo_AF> Artifacts;

	/** Torn Crown: damage multiplier against elites. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Artifacts|Numbers", meta = (ClampMin = "1.0"))
	float TornCrownDamage = 1.25f;

	/** Torn Crown: cooldown multiplier of elites while anyone wears it (below 1 = they attack more often). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Artifacts|Numbers", meta = (ClampMin = "0.1", ClampMax = "1.0"))
	float TornCrownEliteCooldown = 0.7f;

	/** Weak-Point Seal: posture multiplier of the first strike on a marked target. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Artifacts|Numbers", meta = (ClampMin = "1.0"))
	float SealPostureDamage = 1.5f;

	/** Mark of the Final Strike: share of the maximum resource a finishing blow gives back. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Artifacts|Numbers", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FinalStrikeResource = 0.1f;

	/** Execution Shard: radius of the wave (cm). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Artifacts|Numbers", meta = (ClampMin = "0.0"))
	float WaveRadius = 1800.0f;

	/** Execution Shard: damage of the wave. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Artifacts|Numbers", meta = (ClampMin = "0.0"))
	float WaveDamage = 30.0f;

	/** Vessel of Echoes: Awakening charge (of 100) for one full bar of resource gained over the maximum. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Artifacts|Numbers", meta = (ClampMin = "0.0"))
	float OverflowChargePerBar = 25.0f;

	/** Ash of the First Return: seconds without stun or interruption after the second chance. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Artifacts|Numbers", meta = (ClampMin = "0.0"))
	float AshSeconds = 6.0f;

	/** The card of one artifact (an empty card when the list has none). */
	const FArtifactInfo_AF& Find(EArtifact_AF Artifact) const;
};
