#include "Heroes/Gark/GarkSkills_AF.h"

#include "Abilities/Tasks/AbilityTask_ApplyRootMotionConstantForce.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "AbilitySystem/Attributes/ResourceSet_AF.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Characters/EnemyCharacter_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Characters/VoxelAnimator_AF.h"
#include "Core/GameplayTags_AF.h"
#include "GameFramework/RootMotionSource.h"

// ------------------------------------------------------------------------------------------------
// Execution rules
// ------------------------------------------------------------------------------------------------

float GarkRules_AF::ExecutionThreshold(const ACharacterBase_AF* Gark, const ACharacterBase_AF* Target)
{
	if (!Gark || !Target || !Target->IsAlive() || !Gark->IsHostileTo(Target))
	{
		return 0.0f;
	}
	// A boss or a Guardian is never executed (GDD 13.4: not a free execution of a boss).
	const AEnemyCharacter_AF* Enemy = Cast<AEnemyCharacter_AF>(Target);
	if (!Enemy || Enemy->IsBoss() || Enemy->IsGuardian())
	{
		return 0.0f;
	}
	const bool bLastSentence = Gark->HasGameplayTag(GameplayTags_AF::StateAwakeningLastSentence);
	float Threshold = Enemy->IsElite() ? (bLastSentence ? 0.25f : 0.15f) : (bLastSentence ? 0.4f : 0.25f);
	if (Target->HasGameplayTag(GameplayTags_AF::StateSentenced))
	{
		Threshold += 0.1f;
	}
	return Threshold;
}

bool GarkRules_AF::CanExecute(const ACharacterBase_AF* Gark, const ACharacterBase_AF* Target)
{
	const float Threshold = ExecutionThreshold(Gark, Target);
	return Threshold > 0.0f && Target->GetHealth() <= Target->GetMaxHealth() * Threshold;
}

bool UAbilityGarkSkill_AF::TryExecute(AActor* Target) const
{
	const ACharacterBase_AF* Gark = GetELCharacter();
	ACharacterBase_AF* Victim = Cast<ACharacterBase_AF>(Target);
	if (!CurrentActorInfo || !CurrentActorInfo->IsNetAuthority() || !GarkRules_AF::CanExecute(Gark, Victim))
	{
		return false;
	}

	// One unblockable blow far above what is left (no armor or aura can save it).
	FHitParameters_AF Execution;
	Execution.Damage = Victim->GetHealth() * 3.0f + 100.0f;
	Execution.PostureDamage = 100.0f;
	Execution.DamageType = GameplayTags_AF::DamageTypeUnblockable;
	ApplyHitToTarget(Victim, Execution);

	if (UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem())
	{
		AbilitySystem->ChangeResource(GarkRules_AF::SentencePerExecution);
		// Last Sentence: every execution makes Executioner's Step ready again.
		if (Gark->HasGameplayTag(GameplayTags_AF::StateAwakeningLastSentence))
		{
			AbilitySystem->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(GameplayTags_AF::CooldownSkillQ));
		}
	}
	return true;
}

// ------------------------------------------------------------------------------------------------
// Q - Executioner's Step
// ------------------------------------------------------------------------------------------------

UAbilityGarkStep_AF::UAbilityGarkStep_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "GarkStep", "Executioner's Step");
	HudIcon = TEXT("Execution");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilitySkill));
	ActivationOwnedTags.AddTag(GameplayTags_AF::StateAttacking);
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateBlocking);
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);
	CancelAbilitiesWithTag.AddTag(GameplayTags_AF::AbilityAttackLight);

	Strike.Hit.Damage = 22.0f;
	Strike.Hit.PostureDamage = 22.0f;
	Strike.Hit.DamageType = GameplayTags_AF::DamageTypeHeavy;
	Strike.Range = 800.0f;
	Strike.HitArc = 120.0f;
	Strike.MaxTargets = 2;
	Strike.WindupTime = 0.32f;
	Strike.RecoveryTime = 0.4f;

	CooldownDuration = 7.0f;
	CooldownTag = GameplayTags_AF::CooldownSkillQ;
}

AActor* UAbilityGarkStep_AF::ChooseVictim() const
{
	const ACharacterBase_AF* Gark = GetELCharacter();
	AActor* Best = nullptr;
	float BestScore = TNumericLimits<float>::Max();
	for (AActor* Candidate : FindTargetsInArc(StepRange, StepArc, 0.0f, 600.0f, 12))
	{
		const ACharacterBase_AF* Enemy = Cast<ACharacterBase_AF>(Candidate);
		if (!Enemy)
		{
			continue;
		}
		// Executable first (score below 0), then the most wounded; the distance only breaks ties.
		const float Share = Enemy->GetHealth() / FMath::Max(Enemy->GetMaxHealth(), 1.0f);
		const float Score = (GarkRules_AF::CanExecute(Gark, Enemy) ? -1.0f : 0.0f) + Share + FVector::Dist2D(Gark->GetActorLocation(), Enemy->GetActorLocation()) / StepRange * 0.05f;
		if (Score < BestScore)
		{
			BestScore = Score;
			Best = Candidate;
		}
	}
	return Best;
}

void UAbilityGarkStep_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	ACharacterBase_AF* Gark = GetELCharacter();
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
		StepTask->OnFinish.AddDynamic(this, &UAbilityGarkStep_AF::OnStepFinished);
		StepTask->ReadyForActivation();
	}

	// Trion rises during the step and falls at the moment of the blow (the motion's blade lands at ~62%).
	PlayMotionEverywhere(VoxelClips_AF::SkillStep, Strike.WindupTime / 0.62f);
	UAbilityTask_WaitDelay* ImpactTask = UAbilityTask_WaitDelay::WaitDelay(this, Strike.WindupTime);
	ImpactTask->OnFinish.AddDynamic(this, &UAbilityGarkStep_AF::OnImpact);
	ImpactTask->ReadyForActivation();
}

void UAbilityGarkStep_AF::OnStepFinished()
{
	// The movement only carries Gark; the blow keeps its own timing.
}

void UAbilityGarkStep_AF::OnImpact()
{
	if (CurrentActorInfo && CurrentActorInfo->IsNetAuthority())
	{
		// The victim: executed if it is under the threshold, otherwise struck. Others in the sweep are struck too.
		AActor* Chosen = Victim.Get();
		const ACharacterBase_AF* Gark = GetELCharacter();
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
	RecoveryTask->OnFinish.AddDynamic(this, &UAbilityGarkStep_AF::OnRecovered);
	RecoveryTask->ReadyForActivation();
}

void UAbilityGarkStep_AF::OnRecovered()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// X - Mask of the Condemned
// ------------------------------------------------------------------------------------------------

UAbilityGarkMask_AF::UAbilityGarkMask_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "GarkMask", "Mask of the Condemned");
	HudIcon = TEXT("Sentence");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilitySkill));
	// The server knows where the player looks and who stands there; Gark keeps fighting meanwhile.
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;

	CooldownDuration = 10.0f;
	CooldownTag = GameplayTags_AF::CooldownSkillX;
}

void UAbilityGarkMask_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	// The enemy under the crosshair, or the nearest one in front.
	ACharacterBase_AF* Target = FindAimedTarget(MaskRange, 200.0f);
	if (!Target)
	{
		const TArray<AActor*> InFront = FindTargetsInFront(MaskRange * 0.4f, MaskRange * 0.4f, 1);
		Target = InFront.Num() > 0 ? Cast<ACharacterBase_AF>(InFront[0]) : nullptr;
	}
	// Nothing to sentence: the mask stays and costs nothing.
	UAbilitySystemComponent_AF* TargetAbilitySystem = Target ? Target->GetELAbilitySystem() : nullptr;
	if (!TargetAbilitySystem || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	TargetAbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateSentenced), SentenceSeconds, true);

	// Gark covers his face with the mask and points at the condemned (his own motion since 2026-11-09).
	PlayMotionEverywhere(VoxelClips_AF::SkillMask, 0.8f);
	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// C - Verdict
// ------------------------------------------------------------------------------------------------

UAbilityGarkVerdict_AF::UAbilityGarkVerdict_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "GarkVerdict", "Verdict");
	HudIcon = TEXT("Verdict");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilitySkill));
	ActivationOwnedTags.AddTag(GameplayTags_AF::StateAttacking);
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateBlocking);
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);
	CancelAbilitiesWithTag.AddTag(GameplayTags_AF::AbilityAttackLight);

	ResourceCost = 30.0f;
	CooldownDuration = 12.0f;
	CooldownTag = GameplayTags_AF::CooldownSkillC;
}

void UAbilityGarkVerdict_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	ACharacterBase_AF* Gark = GetELCharacter();
	if (!Gark || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// The base cost is paid by the commit; the rest of the Sentence (up to ExtraSentence) goes into the verdict too.
	SentenceSpent = ResourceCost;
	if (ActorInfo->IsNetAuthority())
	{
		if (UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem())
		{
			bool bFound = false;
			const float Left = AbilitySystem->GetGameplayAttributeValue(UResourceSet_AF::GetResourceAttribute(), bFound);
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
	ImpactTask->OnFinish.AddDynamic(this, &UAbilityGarkVerdict_AF::OnImpact);
	ImpactTask->ReadyForActivation();
}

void UAbilityGarkVerdict_AF::OnImpact()
{
	if (CurrentActorInfo && CurrentActorInfo->IsNetAuthority())
	{
		FHitParameters_AF Hit;
		Hit.Damage = BaseDamage + DamagePerSentence * SentenceSpent;
		Hit.PostureDamage = BasePosture + PosturePerSentence * SentenceSpent;
		Hit.DamageType = GameplayTags_AF::DamageTypeHeavy;
		for (AActor* Target : FindTargetsAround(Radius, 10))
		{
			if (!TryExecute(Target))
			{
				ApplyHitToTarget(Target, Hit);
			}
		}
	}

	UAbilityTask_WaitDelay* RecoveryTask = UAbilityTask_WaitDelay::WaitDelay(this, RecoveryTime);
	RecoveryTask->OnFinish.AddDynamic(this, &UAbilityGarkVerdict_AF::OnRecovered);
	RecoveryTask->ReadyForActivation();
}

void UAbilityGarkVerdict_AF::OnRecovered()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// Z - Last Sentence
// ------------------------------------------------------------------------------------------------

UAbilityGarkLastSentence_AF::UAbilityGarkLastSentence_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "GarkLastSentence", "Final Sentence");
	HudIcon = TEXT("LastSentence");
	Duration = 10.0f;
	AwakenedTag = GameplayTags_AF::StateAwakeningLastSentence;
}

FName UAbilityGarkLastSentence_AF::GetAwakenMotion() const
{
	return VoxelClips_AF::AwakenSentence;
}
