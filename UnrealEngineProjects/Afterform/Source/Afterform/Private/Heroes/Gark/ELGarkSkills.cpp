#include "Heroes/Gark/ELGarkSkills.h"

#include "Abilities/Tasks/AbilityTask_ApplyRootMotionConstantForce.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "AbilitySystem/Attributes/ELResourceSet.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "Characters/ELEnemyCharacter.h"
#include "Characters/ELHeroCharacter.h"
#include "Characters/ELVoxelAnimator.h"
#include "Core/ELGameplayTags.h"
#include "GameFramework/RootMotionSource.h"

// ------------------------------------------------------------------------------------------------
// Execution rules
// ------------------------------------------------------------------------------------------------

float ELGarkRules::ExecutionThreshold(const AELCharacterBase* Gark, const AELCharacterBase* Target)
{
	if (!Gark || !Target || !Target->IsAlive() || !Gark->IsHostileTo(Target))
	{
		return 0.0f;
	}
	// A boss or a Guardian is never executed (GDD 13.4: not a free execution of a boss).
	const AELEnemyCharacter* Enemy = Cast<AELEnemyCharacter>(Target);
	if (!Enemy || Enemy->IsBoss() || Enemy->IsGuardian())
	{
		return 0.0f;
	}
	const bool bLastSentence = Gark->HasGameplayTag(ELGameplayTags::StateAwakeningLastSentence);
	float Threshold = Enemy->IsElite() ? (bLastSentence ? 0.25f : 0.15f) : (bLastSentence ? 0.4f : 0.25f);
	if (Target->HasGameplayTag(ELGameplayTags::StateSentenced))
	{
		Threshold += 0.1f;
	}
	return Threshold;
}

bool ELGarkRules::CanExecute(const AELCharacterBase* Gark, const AELCharacterBase* Target)
{
	const float Threshold = ExecutionThreshold(Gark, Target);
	return Threshold > 0.0f && Target->GetHealth() <= Target->GetMaxHealth() * Threshold;
}

bool UELAbilityGarkSkill::TryExecute(AActor* Target) const
{
	const AELCharacterBase* Gark = GetELCharacter();
	AELCharacterBase* Victim = Cast<AELCharacterBase>(Target);
	if (!CurrentActorInfo || !CurrentActorInfo->IsNetAuthority() || !ELGarkRules::CanExecute(Gark, Victim))
	{
		return false;
	}

	// One unblockable blow far above what is left (no armor or aura can save it).
	FELHitParameters Execution;
	Execution.Damage = Victim->GetHealth() * 3.0f + 100.0f;
	Execution.PostureDamage = 100.0f;
	Execution.DamageType = ELGameplayTags::DamageTypeUnblockable;
	ApplyHitToTarget(Victim, Execution);

	if (UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem())
	{
		AbilitySystem->ChangeResource(ELGarkRules::SentencePerExecution);
		// Last Sentence: every execution makes Executioner's Step ready again.
		if (Gark->HasGameplayTag(ELGameplayTags::StateAwakeningLastSentence))
		{
			AbilitySystem->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(ELGameplayTags::CooldownSkillQ));
		}
	}
	return true;
}

// ------------------------------------------------------------------------------------------------
// Q - Executioner's Step
// ------------------------------------------------------------------------------------------------

UELAbilityGarkStep::UELAbilityGarkStep()
{
	DisplayName = NSLOCTEXT("Afterform", "GarkStep", "Executioner's Step");
	HudIcon = TEXT("Execution");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilitySkill));
	ActivationOwnedTags.AddTag(ELGameplayTags::StateAttacking);
	ActivationBlockedTags.AddTag(ELGameplayTags::StateBlocking);
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDodging);
	CancelAbilitiesWithTag.AddTag(ELGameplayTags::AbilityAttackLight);

	Strike.Hit.Damage = 22.0f;
	Strike.Hit.PostureDamage = 22.0f;
	Strike.Hit.DamageType = ELGameplayTags::DamageTypeHeavy;
	Strike.Range = 800.0f;
	Strike.HitArc = 120.0f;
	Strike.MaxTargets = 2;
	Strike.WindupTime = 0.32f;
	Strike.RecoveryTime = 0.4f;

	CooldownDuration = 7.0f;
	CooldownTag = ELGameplayTags::CooldownSkillQ;
}

AActor* UELAbilityGarkStep::ChooseVictim() const
{
	const AELCharacterBase* Gark = GetELCharacter();
	AActor* Best = nullptr;
	float BestScore = TNumericLimits<float>::Max();
	for (AActor* Candidate : FindTargetsInArc(StepRange, StepArc, 0.0f, 600.0f, 12))
	{
		const AELCharacterBase* Enemy = Cast<AELCharacterBase>(Candidate);
		if (!Enemy)
		{
			continue;
		}
		// Executable first (score below 0), then the most wounded; the distance only breaks ties.
		const float Share = Enemy->GetHealth() / FMath::Max(Enemy->GetMaxHealth(), 1.0f);
		const float Score = (ELGarkRules::CanExecute(Gark, Enemy) ? -1.0f : 0.0f) + Share + FVector::Dist2D(Gark->GetActorLocation(), Enemy->GetActorLocation()) / StepRange * 0.05f;
		if (Score < BestScore)
		{
			BestScore = Score;
			Best = Candidate;
		}
	}
	return Best;
}

void UELAbilityGarkStep::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	AELCharacterBase* Gark = GetELCharacter();
	if (!Gark || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// Face where the player looks, then pick the victim and cross the distance to stop just short of it.
	Gark->FaceActionDirection();
	AActor* Chosen = ChooseVictim();
	Victim = Chosen;
	FVector Direction = Gark->GetActorForwardVector().GetSafeNormal2D();
	float Distance = 500.0f;
	if (Chosen)
	{
		const FVector ToVictim = Chosen->GetActorLocation() - Gark->GetActorLocation();
		Direction = ToVictim.GetSafeNormal2D();
		Distance = FMath::Clamp(ToVictim.Size2D() - Chosen->GetSimpleCollisionRadius() - StopShort, 0.0f, StepRange);
		Gark->SetActorRotation(FRotator(0.0f, Direction.Rotation().Yaw, 0.0f));
	}
	if (Distance > 10.0f)
	{
		UAbilityTask_ApplyRootMotionConstantForce* StepTask = UAbilityTask_ApplyRootMotionConstantForce::ApplyRootMotionConstantForce(
			this, TEXT("ExecutionerStep"), Direction, Distance / StepTime, StepTime,
			false, nullptr, ERootMotionFinishVelocityMode::ClampVelocity, FVector::ZeroVector, 200.0f, false);
		StepTask->OnFinish.AddDynamic(this, &UELAbilityGarkStep::OnStepFinished);
		StepTask->ReadyForActivation();
	}

	// Trion rises during the step and falls at the moment of the blow (the motion's blade lands at ~62%).
	PlayMotionEverywhere(ELVoxelClips::SkillAnvil, Strike.WindupTime / 0.62f);
	UAbilityTask_WaitDelay* ImpactTask = UAbilityTask_WaitDelay::WaitDelay(this, Strike.WindupTime);
	ImpactTask->OnFinish.AddDynamic(this, &UELAbilityGarkStep::OnImpact);
	ImpactTask->ReadyForActivation();
}

void UELAbilityGarkStep::OnStepFinished()
{
	// The movement only carries Gark; the blow keeps its own timing.
}

void UELAbilityGarkStep::OnImpact()
{
	if (CurrentActorInfo && CurrentActorInfo->IsNetAuthority())
	{
		// The victim: executed if it is under the threshold, otherwise struck. Others in the sweep are struck too.
		AActor* Chosen = Victim.Get();
		const AELCharacterBase* Gark = GetELCharacter();
		const bool bReachable = Chosen && Gark && FVector::Dist2D(Chosen->GetActorLocation(), Gark->GetActorLocation()) <= Strike.Range + Chosen->GetSimpleCollisionRadius();
		const bool bExecuted = bReachable && TryExecute(Chosen);
		TArray<AActor*> Exclude;
		if (bExecuted)
		{
			Exclude.Add(Chosen);
		}
		for (AActor* Target : FindTargetsInArc(Strike.Range, Strike.HitArc, 0.0f, Strike.HeightReach, Strike.MaxTargets, Exclude))
		{
			if (!TryExecute(Target))
			{
				ApplyHitToTarget(Target, Strike.Hit);
			}
		}
	}

	UAbilityTask_WaitDelay* RecoveryTask = UAbilityTask_WaitDelay::WaitDelay(this, Strike.RecoveryTime);
	RecoveryTask->OnFinish.AddDynamic(this, &UELAbilityGarkStep::OnRecovered);
	RecoveryTask->ReadyForActivation();
}

void UELAbilityGarkStep::OnRecovered()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// X - Mask of the Condemned
// ------------------------------------------------------------------------------------------------

UELAbilityGarkMask::UELAbilityGarkMask()
{
	DisplayName = NSLOCTEXT("Afterform", "GarkMask", "Mask of the Condemned");
	HudIcon = TEXT("Sentence");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilitySkill));
	// The server knows where the player looks and who stands there; Gark keeps fighting meanwhile.
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;

	CooldownDuration = 10.0f;
	CooldownTag = ELGameplayTags::CooldownSkillX;
}

void UELAbilityGarkMask::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	// The enemy under the crosshair, or the nearest one in front.
	AELCharacterBase* Target = FindAimedTarget(MaskRange, 200.0f);
	if (!Target)
	{
		const TArray<AActor*> InFront = FindTargetsInFront(MaskRange * 0.4f, MaskRange * 0.4f, 1);
		Target = InFront.Num() > 0 ? Cast<AELCharacterBase>(InFront[0]) : nullptr;
	}
	// Nothing to sentence: the mask stays and costs nothing.
	UELAbilitySystemComponent* TargetAbilitySystem = Target ? Target->GetELAbilitySystem() : nullptr;
	if (!TargetAbilitySystem || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	TargetAbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateSentenced), SentenceSeconds, true);

	// Gark points at the condemned.
	if (AELHeroCharacter* Gark = Cast<AELHeroCharacter>(GetELCharacter()))
	{
		Gark->MulticastPlayPing();
	}
	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// C - Verdict
// ------------------------------------------------------------------------------------------------

UELAbilityGarkVerdict::UELAbilityGarkVerdict()
{
	DisplayName = NSLOCTEXT("Afterform", "GarkVerdict", "Verdict");
	HudIcon = TEXT("Verdict");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilitySkill));
	ActivationOwnedTags.AddTag(ELGameplayTags::StateAttacking);
	ActivationBlockedTags.AddTag(ELGameplayTags::StateBlocking);
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDodging);
	CancelAbilitiesWithTag.AddTag(ELGameplayTags::AbilityAttackLight);

	ResourceCost = 30.0f;
	CooldownDuration = 12.0f;
	CooldownTag = ELGameplayTags::CooldownSkillC;
}

void UELAbilityGarkVerdict::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	AELCharacterBase* Gark = GetELCharacter();
	if (!Gark || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// The base cost is paid by the commit; the rest of the Sentence (up to ExtraSentence) goes into the verdict too.
	SentenceSpent = ResourceCost;
	if (ActorInfo->IsNetAuthority())
	{
		if (UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem())
		{
			bool bFound = false;
			const float Left = AbilitySystem->GetGameplayAttributeValue(UELResourceSet::GetResourceAttribute(), bFound);
			const float Extra = FMath::Clamp(Left, 0.0f, ExtraSentence);
			if (Extra > 0.0f)
			{
				AbilitySystem->ChangeResource(-Extra);
				SentenceSpent += Extra;
			}
		}
	}

	// A sweep all around: the widest swing of the poleaxe.
	Gark->FaceActionDirection();
	PlaySwingEverywhere(WindupTime + 0.3f, 330.0f, false);
	UAbilityTask_WaitDelay* ImpactTask = UAbilityTask_WaitDelay::WaitDelay(this, WindupTime);
	ImpactTask->OnFinish.AddDynamic(this, &UELAbilityGarkVerdict::OnImpact);
	ImpactTask->ReadyForActivation();
}

void UELAbilityGarkVerdict::OnImpact()
{
	if (CurrentActorInfo && CurrentActorInfo->IsNetAuthority())
	{
		FELHitParameters Hit;
		Hit.Damage = BaseDamage + DamagePerSentence * SentenceSpent;
		Hit.PostureDamage = BasePosture + PosturePerSentence * SentenceSpent;
		Hit.DamageType = ELGameplayTags::DamageTypeHeavy;
		for (AActor* Target : FindTargetsAround(Radius, 10))
		{
			if (!TryExecute(Target))
			{
				ApplyHitToTarget(Target, Hit);
			}
		}
	}

	UAbilityTask_WaitDelay* RecoveryTask = UAbilityTask_WaitDelay::WaitDelay(this, RecoveryTime);
	RecoveryTask->OnFinish.AddDynamic(this, &UELAbilityGarkVerdict::OnRecovered);
	RecoveryTask->ReadyForActivation();
}

void UELAbilityGarkVerdict::OnRecovered()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// Z - Last Sentence
// ------------------------------------------------------------------------------------------------

UELAbilityGarkLastSentence::UELAbilityGarkLastSentence()
{
	DisplayName = NSLOCTEXT("Afterform", "GarkLastSentence", "Final Sentence");
	HudIcon = TEXT("LastSentence");
	Duration = 10.0f;
	AwakenedTag = ELGameplayTags::StateAwakeningLastSentence;
}
