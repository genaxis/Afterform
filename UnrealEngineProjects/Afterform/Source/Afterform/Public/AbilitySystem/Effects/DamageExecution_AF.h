#pragma once

#include "CoreMinimal.h"
#include "GameplayEffectExecutionCalculation.h"
#include "DamageExecution_AF.generated.h"

/**
 * The single place where a hit becomes final damage. Runs only on the server (GDD 14.19).
 *
 * Order of checks:
 * 1. Dead or invulnerable target -> nothing happens. A dodging target reports Event.DodgeEvaded.
 * 2. Base damage (Data.Damage) and posture damage (Data.Posture) are multiplied by the attacker's AttackPower / PosturePower.
 * 3. A hit on a weak point (Damage.WeakPoint) deals double damage and +50% posture damage.
 * 4. An Open target (broken posture) takes +50% health damage.
 * 5. A target blocking towards the attacker: perfect block cancels everything (Event.PerfectBlock),
 *    normal block removes BlockReduction of the damage (Event.BlockedHit). Damage.Type.Unblockable skips this.
 *    Hans's "Stand on the Bridge" (State.AllRoundGuard) blocks from every side.
 * 6. A target Fortified by an Anchor Acolyte (State.Fortified) takes FortifiedDamageMultiplier of a hit; a hero sheltered
 *    behind Hans (State.Sheltered) takes ShelteredDamageMultiplier; a target with Carapace Crack (State.CarapaceCrack,
 *    Hans's Fracture) takes CarapaceCrackMultiplier of health and posture damage.
 * 7. The target's DamageReduction is applied last.
 * The result goes into the Damage and PostureDamage meta attributes of UHealthSet_AF.
 */
UCLASS()
class AFTERFORM_API UDamageExecution_AF : public UGameplayEffectExecutionCalculation
{
	GENERATED_BODY()

public:
	UDamageExecution_AF();

	virtual void Execute_Implementation(const FGameplayEffectCustomExecutionParameters& ExecutionParams, FGameplayEffectCustomExecutionOutput& OutExecutionOutput) const override;

	/** Bonus multiplier for health damage against Open targets. */
	static constexpr float OpenDamageMultiplier = 1.5f;

	/** Health damage multiplier of a hit on a weak point. */
	static constexpr float WeakPointDamageMultiplier = 2.0f;

	/** Posture damage multiplier of a hit on a weak point. */
	static constexpr float WeakPointPostureMultiplier = 1.5f;

	/** Health damage multiplier of a hit on a Fortified target (chained to an Anchor Acolyte). */
	static constexpr float FortifiedDamageMultiplier = 0.7f;

	/** Health damage multiplier for a hero sheltered behind Hans's "Stand on the Bridge". */
	static constexpr float ShelteredDamageMultiplier = 0.7f;

	/** Health and posture damage multiplier against a target with Carapace Crack (3 stacks of Hans's Fracture). */
	static constexpr float CarapaceCrackMultiplier = 1.25f;

	/** Health damage multiplier against a target computed by Nemo's True Line (State.Computed). */
	static constexpr float ComputedDamageMultiplier = 1.3f;

	/** Damage and posture multiplier of Nemo's hits while he carries the protocol bonus (State.ProtocolSurge). */
	static constexpr float ProtocolSurgeMultiplier = 1.5f;

	/** Health damage multiplier against a target in the window of Jata (State.CommandWindow). */
	static constexpr float CommandWindowMultiplier = 1.3f;

	/** Bonus of Callisto's order Assault, of his order Shield, and the multiplier of the seal of Closed Protocol. */
	static constexpr float OrderAssaultBonus = 0.25f;
	static constexpr float OrderShieldReduction = 0.3f;
	static constexpr float ClosedProtocolMultiplier = 0.8f;

	/** Damage multiplier under Okin's raised arm (State.ArmCover). */
	static constexpr float ArmCoverMultiplier = 0.8f;

	/** Posture damage multipliers: on the enemy Toria marked, on an enemy inside the Sanctuary of the Last Bell. */
	static constexpr float ToriaMarkPostureMultiplier = 1.2f;
	static constexpr float SanctuaryPostureMultiplier = 1.4f;

	/** An order repeated by Archive of War is this many times as strong. */
	static constexpr float OrderEmpoweredScale = 1.5f;

	/** Damage multiplier of Zart's Step Between Errors (State.ErrorStep). */
	static constexpr float ErrorStepMultiplier = 0.7f;

	/** Minimum dot product between the defender's facing and the direction to the attacker for a block to count (about 75 degrees each side). */
	static constexpr float BlockFacingDot = 0.25f;
};
