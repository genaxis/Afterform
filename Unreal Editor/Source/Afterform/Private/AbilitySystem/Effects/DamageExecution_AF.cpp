#include "AbilitySystem/Effects/DamageExecution_AF.h"

#include "Data/ArtifactData_AF.h"
#include "Data/EconomyData_AF.h"
#include "Data/GameData_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/Attributes/CombatSet_AF.h"
#include "AbilitySystem/Attributes/HealthSet_AF.h"
#include "Characters/EnemyCharacter_AF.h"
#include "Characters/StatusEffectsComponent_AF.h"
#include "Core/Artifacts_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Core/PlayerState_AF.h"
#include "Engine/World.h"
#include "TimerManager.h"

namespace DamageStatics_AF
{
	/** Attributes the calculation needs to read, and from whom. Not snapshotted: current values at the moment of the hit. */
	static const FGameplayEffectAttributeCaptureDefinition& AttackPowerDef()
	{
		static const FGameplayEffectAttributeCaptureDefinition Definition(UCombatSet_AF::GetAttackPowerAttribute(), EGameplayEffectAttributeCaptureSource::Source, false);
		return Definition;
	}

	static const FGameplayEffectAttributeCaptureDefinition& PosturePowerDef()
	{
		static const FGameplayEffectAttributeCaptureDefinition Definition(UCombatSet_AF::GetPosturePowerAttribute(), EGameplayEffectAttributeCaptureSource::Source, false);
		return Definition;
	}

	static const FGameplayEffectAttributeCaptureDefinition& DamageReductionDef()
	{
		static const FGameplayEffectAttributeCaptureDefinition Definition(UCombatSet_AF::GetDamageReductionAttribute(), EGameplayEffectAttributeCaptureSource::Target, false);
		return Definition;
	}

	static const FGameplayEffectAttributeCaptureDefinition& BlockReductionDef()
	{
		static const FGameplayEffectAttributeCaptureDefinition Definition(UCombatSet_AF::GetBlockReductionAttribute(), EGameplayEffectAttributeCaptureSource::Target, false);
		return Definition;
	}

	/**
	 * Sends a gameplay event to an ability system on the next frame.
	 * Deferring avoids starting new effects while the current damage effect is still being applied.
	 */
	static void SendEventNextTick(UAbilitySystemComponent* Receiver, const FGameplayTag& EventTag, AActor* OtherActor, float Magnitude)
	{
		if (!Receiver || !Receiver->GetWorld())
		{
			return;
		}

		TWeakObjectPtr<UAbilitySystemComponent> WeakReceiver(Receiver);
		TWeakObjectPtr<AActor> WeakOther(OtherActor);
		Receiver->GetWorld()->GetTimerManager().SetTimerForNextTick([WeakReceiver, WeakOther, EventTag, Magnitude]()
		{
			if (UAbilitySystemComponent* ValidReceiver = WeakReceiver.Get())
			{
				FGameplayEventData Payload;
				Payload.EventTag = EventTag;
				Payload.Instigator = WeakOther.Get();
				Payload.Target = ValidReceiver->GetAvatarActor();
				Payload.EventMagnitude = Magnitude;
				ValidReceiver->HandleGameplayEvent(EventTag, &Payload);
			}
		});
	}
}

UDamageExecution_AF::UDamageExecution_AF()
{
	RelevantAttributesToCapture.Add(DamageStatics_AF::AttackPowerDef());
	RelevantAttributesToCapture.Add(DamageStatics_AF::PosturePowerDef());
	RelevantAttributesToCapture.Add(DamageStatics_AF::DamageReductionDef());
	RelevantAttributesToCapture.Add(DamageStatics_AF::BlockReductionDef());
}

void UDamageExecution_AF::Execute_Implementation(const FGameplayEffectCustomExecutionParameters& ExecutionParams, FGameplayEffectCustomExecutionOutput& OutExecutionOutput) const
{
	const FGameplayEffectSpec& Spec = ExecutionParams.GetOwningSpec();
	UAbilitySystemComponent* SourceAbilitySystem = ExecutionParams.GetSourceAbilitySystemComponent();
	UAbilitySystemComponent* TargetAbilitySystem = ExecutionParams.GetTargetAbilitySystemComponent();
	AActor* SourceActor = SourceAbilitySystem ? SourceAbilitySystem->GetAvatarActor() : nullptr;
	AActor* TargetActor = TargetAbilitySystem ? TargetAbilitySystem->GetAvatarActor() : nullptr;
	if (!TargetAbilitySystem || !TargetActor)
	{
		return;
	}

	// 1. Targets that cannot be hurt right now.
	if (TargetAbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateDead))
	{
		return;
	}

	const FGameplayTagContainer& HitTags = Spec.GetDynamicAssetTags();
	const bool bFire = HitTags.HasTag(GameplayTags_AF::DamageTypeFire);

	// Damage over time of a negative effect (GDD 14.12): no dodge, block, weak point or attack power,
	// only protection, vulnerability (Weakening) and the target's own damage reduction.
	if (HitTags.HasTag(GameplayTags_AF::DamageTypeStatus))
	{
		if (TargetAbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateInvulnerable)
			|| TargetAbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateReturnProtection))
		{
			return;
		}
		float StatusReduction = 0.0f;
		FAggregatorEvaluateParameters StatusParameters;
		ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(DamageStatics_AF::DamageReductionDef(), StatusParameters, StatusReduction);
		const float StatusDamage = FMath::Max(Spec.GetSetByCallerMagnitude(GameplayTags_AF::DataDamage, false, 0.0f), 0.0f)
			* UStatusEffectsComponent_AF::GetIncomingDamageMultiplier(TargetAbilitySystem, bFire)
			* (1.0f - FMath::Clamp(StatusReduction, 0.0f, 0.9f));
		if (StatusDamage > 0.0f)
		{
			OutExecutionOutput.AddOutputModifier(FGameplayModifierEvaluatedData(UHealthSet_AF::GetDamageAttribute(), EGameplayModOp::AddBase, StatusDamage));
		}
		return;
	}

	if (TargetAbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateDodging))
	{
		DamageStatics_AF::SendEventNextTick(TargetAbilitySystem, GameplayTags_AF::EventDodgeEvaded, SourceActor, 0.0f);
		return;
	}

	if (TargetAbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateInvulnerable)
		|| TargetAbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateReturnProtection))
	{
		return;
	}

	FAggregatorEvaluateParameters EvaluateParameters;
	EvaluateParameters.SourceTags = Spec.CapturedSourceTags.GetAggregatedTags();
	EvaluateParameters.TargetTags = Spec.CapturedTargetTags.GetAggregatedTags();

	float AttackPower = 1.0f;
	float PosturePower = 1.0f;
	float DamageReduction = 0.0f;
	float BlockReduction = 0.0f;
	ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(DamageStatics_AF::AttackPowerDef(), EvaluateParameters, AttackPower);
	ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(DamageStatics_AF::PosturePowerDef(), EvaluateParameters, PosturePower);
	ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(DamageStatics_AF::DamageReductionDef(), EvaluateParameters, DamageReduction);
	ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(DamageStatics_AF::BlockReductionDef(), EvaluateParameters, BlockReduction);

	// 2. Base values scaled by the attacker.
	float FinalDamage = FMath::Max(Spec.GetSetByCallerMagnitude(GameplayTags_AF::DataDamage, false, 0.0f), 0.0f) * FMath::Max(AttackPower, 0.0f);
	float FinalPostureDamage = FMath::Max(Spec.GetSetByCallerMagnitude(GameplayTags_AF::DataPosture, false, 0.0f), 0.0f) * FMath::Max(PosturePower, 0.0f);

	// Weakening (GDD 14.12): a weakened attacker hits softer, a weakened defender takes more.
	FinalDamage *= UStatusEffectsComponent_AF::GetOutgoingDamageMultiplier(SourceAbilitySystem)
		* UStatusEffectsComponent_AF::GetIncomingDamageMultiplier(TargetAbilitySystem, bFire);

	// A debt seal (Contract Bailiff): the hero pays 30% more for every enemy blow while it lasts.
	if (TargetAbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateIndebted) && Cast<AEnemyCharacter_AF>(SourceActor))
	{
		FinalDamage *= 1.3f;
	}

	// Portals with meaning: the empowered enemies of an Elite portal (and a Face Thief with its loot) strike harder; the
	// Blood Debt of a Cursed portal makes the heroes' blows harder too.
	if (SourceAbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateEmpowered))
	{
		FinalDamage *= 1.25f;
	}
	if (SourceAbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateBloodDebt))
	{
		FinalDamage *= 1.2f;
	}
	// River of Captured Faces: a copied guard; the masks of the Toll Collector; the Duelist's fair duel.
	if (TargetAbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateCopiedGuard))
	{
		FinalDamage *= 0.4f;
	}
	if (const AEnemyCharacter_AF* SourceEnemy = Cast<AEnemyCharacter_AF>(SourceActor))
	{
		FinalDamage *= 1.0f + 0.2f * SourceEnemy->GetAnchorEmpowerment();
	}
	if (AEnemyCharacter_AF* TargetEnemy = Cast<AEnemyCharacter_AF>(TargetActor))
	{
		FinalDamage *= FMath::Max(0.1f, 1.0f - 0.15f * TargetEnemy->GetAnchorEmpowerment());
		if (AHeroCharacter_AF* Striker = Cast<AHeroCharacter_AF>(SourceActor))
		{
			FinalDamage *= TargetEnemy->JudgeDuelHit(Striker);
		}
	}

	// 3. Precise hits on a weak point.
	if (Spec.GetDynamicAssetTags().HasTag(GameplayTags_AF::DamageWeakPoint))
	{
		FinalDamage *= WeakPointDamageMultiplier;
		FinalPostureDamage *= WeakPointPostureMultiplier;
	}

	// 4. Broken posture opens the target.
	if (TargetAbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateOpen))
	{
		FinalDamage *= OpenDamageMultiplier;
		FinalPostureDamage = 0.0f;
	}

	// 5. Blocking. The hit must come from the front of the defender.
	const bool bUnblockable = HitTags.HasTag(GameplayTags_AF::DamageTypeUnblockable);
	if (!bUnblockable && TargetAbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateBlocking))
	{
		const FGameplayEffectContextHandle& Context = Spec.GetEffectContext();
		const FVector HitOrigin = Context.HasOrigin() ? Context.GetOrigin() : (SourceActor ? SourceActor->GetActorLocation() : TargetActor->GetActorLocation());
		const FVector ToAttacker = (HitOrigin - TargetActor->GetActorLocation()).GetSafeNormal2D();
		const bool bFacingAttacker = FVector::DotProduct(TargetActor->GetActorForwardVector().GetSafeNormal2D(), ToAttacker) >= BlockFacingDot
			|| TargetAbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateAllRoundGuard);

		if (bFacingAttacker)
		{
			if (TargetAbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StatePerfectBlockWindow))
			{
				DamageStatics_AF::SendEventNextTick(TargetAbilitySystem, GameplayTags_AF::EventPerfectBlock, SourceActor, FinalPostureDamage);
				return;
			}

			FinalDamage *= (1.0f - BlockReduction);
			DamageStatics_AF::SendEventNextTick(TargetAbilitySystem, GameplayTags_AF::EventBlockedHit, SourceActor, FinalDamage);
		}
	}

	// 6. Fortified by an Anchor Acolyte (its chain holds the ally together): hits deal less. Kill the Acolyte first.
	if (TargetAbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateFortified) && !HitTags.HasTag(GameplayTags_AF::DamageTypeStatus))
	{
		FinalDamage *= FortifiedDamageMultiplier;
	}
	if (TargetAbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateSheltered))
	{
		FinalDamage *= ShelteredDamageMultiplier;
	}

	// Carapace Crack (Hans's Fracture at 3 stacks): the armor is split, hits land deeper.
	if (TargetAbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateCarapaceCrack))
	{
		FinalDamage *= CarapaceCrackMultiplier;
		FinalPostureDamage *= CarapaceCrackMultiplier;
	}

	// Computed by Nemo's True Line: his cells have worked out the real body, hits land truer.
	if (TargetAbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateComputed))
	{
		FinalDamage *= ComputedDamageMultiplier;
	}

	// Nemo's protocol bonus: the first hit of the weapon he just switched to (Nemo's cells take the bonus away after it).
	if (SourceAbilitySystem && SourceAbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateProtocolSurge))
	{
		FinalDamage *= ProtocolSurgeMultiplier;
		FinalPostureDamage *= ProtocolSurgeMultiplier;
	}

	// Callisto's orders and Jata's window; Zart's dodge and Closed Protocol.
	if (TargetAbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateCommandWindow))
	{
		FinalDamage *= CommandWindowMultiplier;
	}
	if (SourceAbilitySystem && SourceAbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateOrderAssault))
	{
		FinalDamage *= 1.0f + OrderAssaultBonus * (SourceAbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateOrderEmpowered) ? OrderEmpoweredScale : 1.0f);
	}
	if (TargetAbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateOrderShield))
	{
		FinalDamage *= 1.0f - OrderShieldReduction * (TargetAbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateOrderEmpowered) ? OrderEmpoweredScale : 1.0f);
	}
	if (TargetAbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateErrorStep))
	{
		FinalDamage *= ErrorStepMultiplier;
	}
	if (TargetAbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateClosedProtocol))
	{
		FinalDamage *= ClosedProtocolMultiplier;
	}

	// Okin's raised arm and the mark of Toria; the Sanctuary of the Last Bell.
	if (TargetAbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateArmCover))
	{
		FinalDamage *= ArmCoverMultiplier;
	}
	if (TargetAbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateToriaMark))
	{
		FinalPostureDamage *= ToriaMarkPostureMultiplier;
	}
	if (TargetAbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateSanctuaryExposed))
	{
		FinalPostureDamage *= SanctuaryPostureMultiplier;
	}

	// Artifacts of the attacker (GDD 16): the Torn Crown against elites, the Weak-Point Seal on a marked target.
	if (APlayerState_AF* AttackerPlayer = Artifacts_AF::FindOwner(SourceAbilitySystem))
	{
		const AActor* StruckActor = TargetAbilitySystem->GetAvatarActor();
		if (AttackerPlayer->HasArtifact(EArtifact_AF::TornCrown) && Artifacts_AF::IsElite(Cast<AEnemyCharacter_AF>(StruckActor)))
		{
			FinalDamage *= GameData_AF::GetArtifacts()->TornCrownDamage;
		}
		const bool bMarked = TargetAbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateMarked) || TargetAbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateCommandTarget)
			|| TargetAbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateToriaMark);
		if (bMarked && AttackerPlayer->TakeSealStrike(StruckActor))
		{
			FinalPostureDamage *= GameData_AF::GetArtifacts()->SealPostureDamage;
		}
	}

	// 7. Defender's own damage reduction.
	FinalDamage *= (1.0f - FMath::Clamp(DamageReduction, 0.0f, 0.9f));

	if (FinalDamage > 0.0f)
	{
		OutExecutionOutput.AddOutputModifier(FGameplayModifierEvaluatedData(UHealthSet_AF::GetDamageAttribute(), EGameplayModOp::AddBase, FinalDamage));
	}

	if (FinalPostureDamage > 0.0f)
	{
		OutExecutionOutput.AddOutputModifier(FGameplayModifierEvaluatedData(UHealthSet_AF::GetPostureDamageAttribute(), EGameplayModOp::AddBase, FinalPostureDamage));
	}
}
