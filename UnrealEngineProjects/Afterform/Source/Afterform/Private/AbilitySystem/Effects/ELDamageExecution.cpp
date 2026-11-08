#include "AbilitySystem/Effects/ELDamageExecution.h"

#include "Characters/ELHeroCharacter.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/Attributes/ELCombatSet.h"
#include "AbilitySystem/Attributes/ELHealthSet.h"
#include "Characters/ELEnemyCharacter.h"
#include "Characters/ELStatusEffectsComponent.h"
#include "Core/ELArtifacts.h"
#include "Core/ELGameplayTags.h"
#include "Core/ELPlayerState.h"
#include "Engine/World.h"
#include "TimerManager.h"

namespace ELDamageStatics
{
	/** Attributes the calculation needs to read, and from whom. Not snapshotted: current values at the moment of the hit. */
	static const FGameplayEffectAttributeCaptureDefinition& AttackPowerDef()
	{
		static const FGameplayEffectAttributeCaptureDefinition Definition(UELCombatSet::GetAttackPowerAttribute(), EGameplayEffectAttributeCaptureSource::Source, false);
		return Definition;
	}

	static const FGameplayEffectAttributeCaptureDefinition& PosturePowerDef()
	{
		static const FGameplayEffectAttributeCaptureDefinition Definition(UELCombatSet::GetPosturePowerAttribute(), EGameplayEffectAttributeCaptureSource::Source, false);
		return Definition;
	}

	static const FGameplayEffectAttributeCaptureDefinition& DamageReductionDef()
	{
		static const FGameplayEffectAttributeCaptureDefinition Definition(UELCombatSet::GetDamageReductionAttribute(), EGameplayEffectAttributeCaptureSource::Target, false);
		return Definition;
	}

	static const FGameplayEffectAttributeCaptureDefinition& BlockReductionDef()
	{
		static const FGameplayEffectAttributeCaptureDefinition Definition(UELCombatSet::GetBlockReductionAttribute(), EGameplayEffectAttributeCaptureSource::Target, false);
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

UELDamageExecution::UELDamageExecution()
{
	RelevantAttributesToCapture.Add(ELDamageStatics::AttackPowerDef());
	RelevantAttributesToCapture.Add(ELDamageStatics::PosturePowerDef());
	RelevantAttributesToCapture.Add(ELDamageStatics::DamageReductionDef());
	RelevantAttributesToCapture.Add(ELDamageStatics::BlockReductionDef());
}

void UELDamageExecution::Execute_Implementation(const FGameplayEffectCustomExecutionParameters& ExecutionParams, FGameplayEffectCustomExecutionOutput& OutExecutionOutput) const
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
	if (TargetAbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateDead))
	{
		return;
	}

	const FGameplayTagContainer& HitTags = Spec.GetDynamicAssetTags();
	const bool bFire = HitTags.HasTag(ELGameplayTags::DamageTypeFire);

	// Damage over time of a negative effect (GDD 14.12): no dodge, block, weak point or attack power,
	// only protection, vulnerability (Weakening) and the target's own damage reduction.
	if (HitTags.HasTag(ELGameplayTags::DamageTypeStatus))
	{
		if (TargetAbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateInvulnerable)
			|| TargetAbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateReturnProtection))
		{
			return;
		}
		float StatusReduction = 0.0f;
		FAggregatorEvaluateParameters StatusParameters;
		ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(ELDamageStatics::DamageReductionDef(), StatusParameters, StatusReduction);
		const float StatusDamage = FMath::Max(Spec.GetSetByCallerMagnitude(ELGameplayTags::DataDamage, false, 0.0f), 0.0f)
			* UELStatusEffectsComponent::GetIncomingDamageMultiplier(TargetAbilitySystem, bFire)
			* (1.0f - FMath::Clamp(StatusReduction, 0.0f, 0.9f));
		if (StatusDamage > 0.0f)
		{
			OutExecutionOutput.AddOutputModifier(FGameplayModifierEvaluatedData(UELHealthSet::GetDamageAttribute(), EGameplayModOp::AddBase, StatusDamage));
		}
		return;
	}

	if (TargetAbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateDodging))
	{
		ELDamageStatics::SendEventNextTick(TargetAbilitySystem, ELGameplayTags::EventDodgeEvaded, SourceActor, 0.0f);
		return;
	}

	if (TargetAbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateInvulnerable)
		|| TargetAbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateReturnProtection))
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
	ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(ELDamageStatics::AttackPowerDef(), EvaluateParameters, AttackPower);
	ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(ELDamageStatics::PosturePowerDef(), EvaluateParameters, PosturePower);
	ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(ELDamageStatics::DamageReductionDef(), EvaluateParameters, DamageReduction);
	ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(ELDamageStatics::BlockReductionDef(), EvaluateParameters, BlockReduction);

	// 2. Base values scaled by the attacker.
	float FinalDamage = FMath::Max(Spec.GetSetByCallerMagnitude(ELGameplayTags::DataDamage, false, 0.0f), 0.0f) * FMath::Max(AttackPower, 0.0f);
	float FinalPostureDamage = FMath::Max(Spec.GetSetByCallerMagnitude(ELGameplayTags::DataPosture, false, 0.0f), 0.0f) * FMath::Max(PosturePower, 0.0f);

	// Weakening (GDD 14.12): a weakened attacker hits softer, a weakened defender takes more.
	FinalDamage *= UELStatusEffectsComponent::GetOutgoingDamageMultiplier(SourceAbilitySystem)
		* UELStatusEffectsComponent::GetIncomingDamageMultiplier(TargetAbilitySystem, bFire);

	// A debt seal (Contract Bailiff): the hero pays 30% more for every enemy blow while it lasts.
	if (TargetAbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateIndebted) && Cast<AELEnemyCharacter>(SourceActor))
	{
		FinalDamage *= 1.3f;
	}

	// Portals with meaning: the empowered enemies of an Elite portal (and a Face Thief with its loot) strike harder; the
	// Blood Debt of a Cursed portal makes the heroes' blows harder too.
	if (SourceAbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateEmpowered))
	{
		FinalDamage *= 1.25f;
	}
	if (SourceAbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateBloodDebt))
	{
		FinalDamage *= 1.2f;
	}
	// River of Captured Faces: a copied guard; the masks of the Toll Collector; the Duelist's fair duel.
	if (TargetAbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateCopiedGuard))
	{
		FinalDamage *= 0.4f;
	}
	if (const AELEnemyCharacter* SourceEnemy = Cast<AELEnemyCharacter>(SourceActor))
	{
		FinalDamage *= 1.0f + 0.2f * SourceEnemy->GetAnchorEmpowerment();
	}
	if (AELEnemyCharacter* TargetEnemy = Cast<AELEnemyCharacter>(TargetActor))
	{
		FinalDamage *= FMath::Max(0.1f, 1.0f - 0.15f * TargetEnemy->GetAnchorEmpowerment());
		if (AELHeroCharacter* Striker = Cast<AELHeroCharacter>(SourceActor))
		{
			FinalDamage *= TargetEnemy->JudgeDuelHit(Striker);
		}
	}

	// 3. Precise hits on a weak point.
	if (Spec.GetDynamicAssetTags().HasTag(ELGameplayTags::DamageWeakPoint))
	{
		FinalDamage *= WeakPointDamageMultiplier;
		FinalPostureDamage *= WeakPointPostureMultiplier;
	}

	// 4. Broken posture opens the target.
	if (TargetAbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateOpen))
	{
		FinalDamage *= OpenDamageMultiplier;
		FinalPostureDamage = 0.0f;
	}

	// 5. Blocking. The hit must come from the front of the defender.
	const bool bUnblockable = HitTags.HasTag(ELGameplayTags::DamageTypeUnblockable);
	if (!bUnblockable && TargetAbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateBlocking))
	{
		const FGameplayEffectContextHandle& Context = Spec.GetEffectContext();
		const FVector HitOrigin = Context.HasOrigin() ? Context.GetOrigin() : (SourceActor ? SourceActor->GetActorLocation() : TargetActor->GetActorLocation());
		const FVector ToAttacker = (HitOrigin - TargetActor->GetActorLocation()).GetSafeNormal2D();
		const bool bFacingAttacker = FVector::DotProduct(TargetActor->GetActorForwardVector().GetSafeNormal2D(), ToAttacker) >= BlockFacingDot
			|| TargetAbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateAllRoundGuard);

		if (bFacingAttacker)
		{
			if (TargetAbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StatePerfectBlockWindow))
			{
				ELDamageStatics::SendEventNextTick(TargetAbilitySystem, ELGameplayTags::EventPerfectBlock, SourceActor, FinalPostureDamage);
				return;
			}

			FinalDamage *= (1.0f - BlockReduction);
			ELDamageStatics::SendEventNextTick(TargetAbilitySystem, ELGameplayTags::EventBlockedHit, SourceActor, FinalDamage);
		}
	}

	// 6. Fortified by an Anchor Acolyte (its chain holds the ally together): hits deal less. Kill the Acolyte first.
	if (TargetAbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateFortified) && !HitTags.HasTag(ELGameplayTags::DamageTypeStatus))
	{
		FinalDamage *= FortifiedDamageMultiplier;
	}
	if (TargetAbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateSheltered))
	{
		FinalDamage *= ShelteredDamageMultiplier;
	}

	// Carapace Crack (Hans's Fracture at 3 stacks): the armor is split, hits land deeper.
	if (TargetAbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateCarapaceCrack))
	{
		FinalDamage *= CarapaceCrackMultiplier;
		FinalPostureDamage *= CarapaceCrackMultiplier;
	}

	// Computed by Nemo's True Line: his cells have worked out the real body, hits land truer.
	if (TargetAbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateComputed))
	{
		FinalDamage *= ComputedDamageMultiplier;
	}

	// Nemo's protocol bonus: the first hit of the weapon he just switched to (Nemo's cells take the bonus away after it).
	if (SourceAbilitySystem && SourceAbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateProtocolSurge))
	{
		FinalDamage *= ProtocolSurgeMultiplier;
		FinalPostureDamage *= ProtocolSurgeMultiplier;
	}

	// Callisto's orders and Jata's window; Zart's dodge and Closed Protocol.
	if (TargetAbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateCommandWindow))
	{
		FinalDamage *= CommandWindowMultiplier;
	}
	if (SourceAbilitySystem && SourceAbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateOrderAssault))
	{
		FinalDamage *= 1.0f + OrderAssaultBonus * (SourceAbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateOrderEmpowered) ? OrderEmpoweredScale : 1.0f);
	}
	if (TargetAbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateOrderShield))
	{
		FinalDamage *= 1.0f - OrderShieldReduction * (TargetAbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateOrderEmpowered) ? OrderEmpoweredScale : 1.0f);
	}
	if (TargetAbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateErrorStep))
	{
		FinalDamage *= ErrorStepMultiplier;
	}
	if (TargetAbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateClosedProtocol))
	{
		FinalDamage *= ClosedProtocolMultiplier;
	}

	// Okin's raised arm and the mark of Toria; the Sanctuary of the Last Bell.
	if (TargetAbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateArmCover))
	{
		FinalDamage *= ArmCoverMultiplier;
	}
	if (TargetAbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateToriaMark))
	{
		FinalPostureDamage *= ToriaMarkPostureMultiplier;
	}
	if (TargetAbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateSanctuaryExposed))
	{
		FinalPostureDamage *= SanctuaryPostureMultiplier;
	}

	// Artifacts of the attacker (GDD 16): the Torn Crown against elites, the Weak-Point Seal on a marked target.
	if (AELPlayerState* AttackerPlayer = ELArtifacts::FindOwner(SourceAbilitySystem))
	{
		const AActor* StruckActor = TargetAbilitySystem->GetAvatarActor();
		if (AttackerPlayer->HasArtifact(EELArtifact::TornCrown) && ELArtifacts::IsElite(Cast<AELEnemyCharacter>(StruckActor)))
		{
			FinalDamage *= ELArtifacts::TornCrownDamage;
		}
		const bool bMarked = TargetAbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateMarked) || TargetAbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateCommandTarget)
			|| TargetAbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateToriaMark);
		if (bMarked && AttackerPlayer->TakeSealStrike(StruckActor))
		{
			FinalPostureDamage *= ELArtifacts::SealPostureDamage;
		}
	}

	// 7. Defender's own damage reduction.
	FinalDamage *= (1.0f - FMath::Clamp(DamageReduction, 0.0f, 0.9f));

	if (FinalDamage > 0.0f)
	{
		OutExecutionOutput.AddOutputModifier(FGameplayModifierEvaluatedData(UELHealthSet::GetDamageAttribute(), EGameplayModOp::AddBase, FinalDamage));
	}

	if (FinalPostureDamage > 0.0f)
	{
		OutExecutionOutput.AddOutputModifier(FGameplayModifierEvaluatedData(UELHealthSet::GetPostureDamageAttribute(), EGameplayModOp::AddBase, FinalPostureDamage));
	}
}
