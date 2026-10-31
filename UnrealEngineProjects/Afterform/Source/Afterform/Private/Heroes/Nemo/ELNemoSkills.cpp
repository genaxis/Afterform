#include "Heroes/Nemo/ELNemoSkills.h"

#include "Abilities/Tasks/AbilityTask_ApplyRootMotionConstantForce.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "AbilitySystem/Attributes/ELResourceSet.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Characters/ELCharacterBase.h"
#include "Characters/ELEnemyCharacter.h"
#include "Characters/ELVoxelAnimator.h"
#include "Components/CapsuleComponent.h"
#include "Core/ELGameplayTags.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/RootMotionSource.h"
#include "World/ELAfterimage.h"

// ------------------------------------------------------------------------------------------------
// Q - Servo Step
// ------------------------------------------------------------------------------------------------

UELAbilityNemoServoStep::UELAbilityNemoServoStep()
{
	DisplayName = NSLOCTEXT("Afterform", "NemoServoStep", "Servo Step");
	HudIcon = TEXT("Servo");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilitySkill));
	ActivationOwnedTags.AddTag(ELGameplayTags::StateDodging);
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDodging);
	CancelAbilitiesWithTag.AddTag(ELGameplayTags::AbilityAttackLight);
	CancelAbilitiesWithTag.AddTag(ELGameplayTags::AbilityAttackHeavy);
	CancelAbilitiesWithTag.AddTag(ELGameplayTags::AbilityBlock);

	CooldownDuration = 8.0f;
	CooldownTag = ELGameplayTags::CooldownSkillQ;
}

void UELAbilityNemoServoStep::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	AELCharacterBase* Nemo = GetELCharacter();
	if (!Nemo || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	bFinished = false;

	// The false copy stays where Nemo stood, and enemies lose the real one.
	if (ActorInfo->IsNetAuthority())
	{
		const FTransform Transform = Nemo->GetActorTransform();
		if (AELAfterimage* Copy = Nemo->GetWorld()->SpawnActorDeferred<AELAfterimage>(AELAfterimage::StaticClass(), Transform, Nemo))
		{
			Copy->Source = Nemo;
			Copy->Lifetime = AfterimageSeconds;
			Copy->FinishSpawning(Transform);
		}
		if (UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem())
		{
			AbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateUnseen), UnseenSeconds, true);
		}
	}

	// Through enemies: for the blink the body does not collide with other characters.
	Nemo->GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Nemo->FaceActionDirection();
	const FVector Direction = Nemo->GetActorForwardVector().GetSafeNormal2D();
	UAbilityTask_ApplyRootMotionConstantForce* StepTask = UAbilityTask_ApplyRootMotionConstantForce::ApplyRootMotionConstantForce(
		this, TEXT("ServoStep"), Direction, StepDistance / StepTime, StepTime,
		false, nullptr, ERootMotionFinishVelocityMode::ClampVelocity, FVector::ZeroVector, 300.0f, false);
	StepTask->OnFinish.AddDynamic(this, &UELAbilityNemoServoStep::OnStepFinished);
	StepTask->ReadyForActivation();
	PlayMotionEverywhere(ELVoxelClips::SkillServo, StepTime + 0.25f);

	// Safety net in case the movement is interrupted without finishing.
	UAbilityTask_WaitDelay* SafetyTask = UAbilityTask_WaitDelay::WaitDelay(this, StepTime + 0.15f);
	SafetyTask->OnFinish.AddDynamic(this, &UELAbilityNemoServoStep::OnStepFinished);
	SafetyTask->ReadyForActivation();
}

void UELAbilityNemoServoStep::OnStepFinished()
{
	if (!bFinished)
	{
		bFinished = true;
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
	}
}

void UELAbilityNemoServoStep::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	// The body is solid again.
	if (AELCharacterBase* Nemo = GetELCharacter())
	{
		Nemo->GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

// ------------------------------------------------------------------------------------------------
// X - True Line
// ------------------------------------------------------------------------------------------------

UELAbilityNemoTrueLine::UELAbilityNemoTrueLine()
{
	DisplayName = NSLOCTEXT("Afterform", "NemoTrueLine", "True Line");
	HudIcon = TEXT("TrueLine");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilitySkill));
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDodging);

	ResourceCost = 1.0f;
	CooldownDuration = 14.0f;
	CooldownTag = ELGameplayTags::CooldownSkillX;
}

void UELAbilityNemoTrueLine::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	AELCharacterBase* Nemo = GetELCharacter();
	if (!Nemo || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	PlayMotionEverywhere(ELVoxelClips::SkillScan, ScanTime);

	if (ActorInfo->IsNetAuthority())
	{
		// Decoys and projections cannot fool the scan: they break. Nothing protects them from it.
		FELHitParameters Break;
		Break.Damage = 100000.0f;
		Break.PostureDamage = 0.0f;
		Break.DamageType = ELGameplayTags::DamageTypeUnblockable;
		TArray<AActor*> Real;
		for (AActor* Target : FindTargetsAround(ScanRadius, 64))
		{
			const AELEnemyCharacter* Enemy = Cast<AELEnemyCharacter>(Target);
			if (Enemy && Enemy->IsDecoy())
			{
				ApplyHitToTarget(Target, Break);
			}
			else if (Real.Num() < MaxComputed)
			{
				Real.Add(Target);
			}
		}
		// The nearest real enemies are computed (FindTargetsAround is sorted closest first).
		for (AActor* Target : Real)
		{
			if (UELAbilitySystemComponent* TargetSystem = Cast<UELAbilitySystemComponent>(UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Target)))
			{
				TargetSystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateComputed), ComputedSeconds, true);
			}
		}
	}

	UAbilityTask_WaitDelay* ScanTask = UAbilityTask_WaitDelay::WaitDelay(this, ScanTime);
	ScanTask->OnFinish.AddDynamic(this, &UELAbilityNemoTrueLine::OnScanned);
	ScanTask->ReadyForActivation();
}

void UELAbilityNemoTrueLine::OnScanned()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// Z - Shell Overload
// ------------------------------------------------------------------------------------------------

UELAbilityNemoShellOverload::UELAbilityNemoShellOverload()
{
	DisplayName = NSLOCTEXT("Afterform", "NemoShellOverload", "Shell Overload");
	HudIcon = TEXT("ShellOverload");
	Duration = 10.0f;
	AwakenedTag = ELGameplayTags::StateAwakeningShellOverload;
}

void UELAbilityNemoShellOverload::OnAwaken()
{
	// Every cell is full at once (the rest of the rules read State.Awakening.ShellOverload).
	if (UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem())
	{
		bool bFound = false;
		const float MaxCells = AbilitySystem->GetGameplayAttributeValue(UELResourceSet::GetMaxResourceAttribute(), bFound);
		AbilitySystem->ChangeResource(bFound ? MaxCells : 5.0f);
	}
}
