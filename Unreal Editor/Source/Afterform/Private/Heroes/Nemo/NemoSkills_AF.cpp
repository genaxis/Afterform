#include "Heroes/Nemo/NemoSkills_AF.h"

#include "Abilities/Tasks/AbilityTask_ApplyRootMotionConstantForce.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "AbilitySystem/Attributes/ResourceSet_AF.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Characters/CharacterBase_AF.h"
#include "Characters/EnemyCharacter_AF.h"
#include "Characters/VoxelAnimator_AF.h"
#include "Components/CapsuleComponent.h"
#include "Core/GameplayTags_AF.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/RootMotionSource.h"
#include "World/Afterimage_AF.h"

// ------------------------------------------------------------------------------------------------
// Q - Servo Step
// ------------------------------------------------------------------------------------------------

UAbilityNemoServoStep_AF::UAbilityNemoServoStep_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "NemoServoStep", "Servo Step");
	HudIcon = TEXT("Servo");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilitySkill));
	ActivationOwnedTags.AddTag(GameplayTags_AF::StateDodging);
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);
	CancelAbilitiesWithTag.AddTag(GameplayTags_AF::AbilityAttackLight);
	CancelAbilitiesWithTag.AddTag(GameplayTags_AF::AbilityAttackHeavy);
	CancelAbilitiesWithTag.AddTag(GameplayTags_AF::AbilityBlock);

	CooldownDuration = 8.0f;
	CooldownTag = GameplayTags_AF::CooldownSkillQ;
}

void UAbilityNemoServoStep_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	ACharacterBase_AF* Nemo = GetELCharacter();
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
		if (AAfterimage_AF* Copy = Nemo->GetWorld()->SpawnActorDeferred<AAfterimage_AF>(AAfterimage_AF::StaticClass(), Transform, Nemo))
		{
			Copy->Source = Nemo;
			Copy->Lifetime = AfterimageSeconds;
			Copy->FinishSpawning(Transform);
		}
		if (UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem())
		{
			AbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateUnseen), UnseenSeconds, true);
		}
	}

	// Through enemies: for the blink the body does not collide with other characters.
	Nemo->GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Nemo->FaceActionDirection();
	const FVector Direction = Nemo->GetActorForwardVector().GetSafeNormal2D();
	UAbilityTask_ApplyRootMotionConstantForce* StepTask = UAbilityTask_ApplyRootMotionConstantForce::ApplyRootMotionConstantForce(
		this, TEXT("ServoStep"), Direction, StepDistance / StepTime, StepTime,
		false, nullptr, ERootMotionFinishVelocityMode::ClampVelocity, FVector::ZeroVector, 300.0f, false);
	StepTask->OnFinish.AddDynamic(this, &UAbilityNemoServoStep_AF::OnStepFinished);
	StepTask->ReadyForActivation();
	PlayMotionEverywhere(VoxelClips_AF::SkillServo, StepTime + 0.25f);

	// Safety net in case the movement is interrupted without finishing.
	UAbilityTask_WaitDelay* SafetyTask = UAbilityTask_WaitDelay::WaitDelay(this, StepTime + 0.15f);
	SafetyTask->OnFinish.AddDynamic(this, &UAbilityNemoServoStep_AF::OnStepFinished);
	SafetyTask->ReadyForActivation();
}

void UAbilityNemoServoStep_AF::OnStepFinished()
{
	if (!bFinished)
	{
		bFinished = true;
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
	}
}

void UAbilityNemoServoStep_AF::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	// The body is solid again.
	if (ACharacterBase_AF* Nemo = GetELCharacter())
	{
		Nemo->GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

// ------------------------------------------------------------------------------------------------
// X - True Line
// ------------------------------------------------------------------------------------------------

UAbilityNemoTrueLine_AF::UAbilityNemoTrueLine_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "NemoTrueLine", "True Line");
	HudIcon = TEXT("TrueLine");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilitySkill));
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);

	ResourceCost = 1.0f;
	CooldownDuration = 14.0f;
	CooldownTag = GameplayTags_AF::CooldownSkillX;
}

void UAbilityNemoTrueLine_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	ACharacterBase_AF* Nemo = GetELCharacter();
	if (!Nemo || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	PlayMotionEverywhere(VoxelClips_AF::SkillScan, ScanTime);

	if (ActorInfo->IsNetAuthority())
	{
		// Decoys and projections cannot fool the scan: they break. Nothing protects them from it.
		FHitParameters_AF Break;
		Break.Damage = 100000.0f;
		Break.PostureDamage = 0.0f;
		Break.DamageType = GameplayTags_AF::DamageTypeUnblockable;
		TArray<AActor*> Real;
		for (AActor* Target : FindTargetsAround(ScanRadius, 64))
		{
			const AEnemyCharacter_AF* Enemy = Cast<AEnemyCharacter_AF>(Target);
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
			if (UAbilitySystemComponent_AF* TargetSystem = Cast<UAbilitySystemComponent_AF>(UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Target)))
			{
				TargetSystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateComputed), ComputedSeconds, true);
			}
		}
	}

	UAbilityTask_WaitDelay* ScanTask = UAbilityTask_WaitDelay::WaitDelay(this, ScanTime);
	ScanTask->OnFinish.AddDynamic(this, &UAbilityNemoTrueLine_AF::OnScanned);
	ScanTask->ReadyForActivation();
}

void UAbilityNemoTrueLine_AF::OnScanned()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// Z - Shell Overload
// ------------------------------------------------------------------------------------------------

UAbilityNemoShellOverload_AF::UAbilityNemoShellOverload_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "NemoShellOverload", "Shell Overload");
	HudIcon = TEXT("ShellOverload");
	Duration = 10.0f;
	AwakenedTag = GameplayTags_AF::StateAwakeningShellOverload;
}

void UAbilityNemoShellOverload_AF::OnAwaken()
{
	// Every cell is full at once (the rest of the rules read State.Awakening.ShellOverload).
	if (UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem())
	{
		bool bFound = false;
		const float MaxCells = AbilitySystem->GetGameplayAttributeValue(UResourceSet_AF::GetMaxResourceAttribute(), bFound);
		AbilitySystem->ChangeResource(bFound ? MaxCells : 5.0f);
	}
}
