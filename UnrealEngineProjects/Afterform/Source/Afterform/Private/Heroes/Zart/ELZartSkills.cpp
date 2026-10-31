#include "Heroes/Zart/ELZartSkills.h"

#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "AbilitySystem/Attributes/ELResourceSet.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "Characters/ELCharacterBase.h"
#include "Characters/ELEnemyCharacter.h"
#include "Characters/ELVoxelAnimator.h"
#include "Core/ELGameplayTags.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Heroes/Spite/ELSpiteAbilities.h"
#include "World/ELStatusZone.h"
#include "World/ELZartGear.h"

namespace ELZartSkillHelpers
{
	/** Server: lays a seal on the ground at Location. */
	static void SpawnSeal(AELCharacterBase* Zart, const FVector& Location, float Radius, float Seconds, bool bProtocol)
	{
		const FTransform Transform(FRotator::ZeroRotator, Location + FVector(0.0f, 0.0f, 3.0f));
		if (AELZartSeal* Seal = Zart->GetWorld()->SpawnActorDeferred<AELZartSeal>(AELZartSeal::StaticClass(), Transform, Zart))
		{
			Seal->Zart = Zart;
			Seal->Radius = Radius;
			Seal->Seconds = Seconds;
			Seal->bProtocol = bProtocol;
			Seal->FinishSpawning(Transform);
		}
	}
}

// ------------------------------------------------------------------------------------------------
// Q - Musta's Carpet
// ------------------------------------------------------------------------------------------------

UELAbilityZartCarpet::UELAbilityZartCarpet()
{
	DisplayName = NSLOCTEXT("Afterform", "ZartCarpet", "Musta's Carpet");
	HudIcon = TEXT("Carpet");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilitySkill));
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDodging);
	CooldownDuration = 14.0f;
	CooldownTag = ELGameplayTags::CooldownSkillQ;
}

void UELAbilityZartCarpet::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	AELCharacterBase* Zart = GetELCharacter();
	if (!Zart || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	Zart->FaceActionDirection();
	PlayMotionEverywhere(ELVoxelClips::SkillUnroll, 0.9f);
	UAbilityTask_WaitDelay* RollTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.4f);
	RollTask->OnFinish.AddDynamic(this, &UELAbilityZartCarpet::OnRolled);
	RollTask->ReadyForActivation();
}

void UELAbilityZartCarpet::OnRolled()
{
	AELCharacterBase* Zart = GetELCharacter();
	if (Zart && CurrentActorInfo && CurrentActorInfo->IsNetAuthority())
	{
		const FVector Feet = Zart->GetActorLocation() - FVector(0.0f, 0.0f, Zart->GetSimpleCollisionHalfHeight());
		const FTransform Transform(FRotator(0.0f, Zart->GetActorRotation().Yaw, 0.0f), Feet);
		if (AELZartCarpet* Carpet = GetWorld()->SpawnActorDeferred<AELZartCarpet>(AELZartCarpet::StaticClass(), Transform, Zart))
		{
			Carpet->Zart = Zart;
			Carpet->FinishSpawning(Transform);
		}
	}
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// X - Seal
// ------------------------------------------------------------------------------------------------

UELAbilityZartSeal::UELAbilityZartSeal()
{
	DisplayName = NSLOCTEXT("Afterform", "ZartSeal", "Musta: Seal");
	HudIcon = TEXT("Seal");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilitySkill));
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDodging);
	MuzzleOffset = FVector(100.0f, 0.0f, 200.0f);
	CooldownDuration = 14.0f;
	CooldownTag = ELGameplayTags::CooldownSkillX;
}

void UELAbilityZartSeal::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	AELCharacterBase* Zart = GetELCharacter();
	if (!Zart || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	FaceAimDirection();
	FVector Muzzle;
	FVector Direction;
	ComputeShot(SealRange, Muzzle, Direction);
	Landing = ELSpiteThrow::FindLandingPoint(GetWorld(), Zart, Muzzle, Direction, SealRange);
	PlayMotionEverywhere(ELVoxelClips::SkillSeal, 0.9f);

	UAbilityTask_WaitDelay* SetTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.45f);
	SetTask->OnFinish.AddDynamic(this, &UELAbilityZartSeal::OnSet);
	SetTask->ReadyForActivation();
}

void UELAbilityZartSeal::OnSet()
{
	AELCharacterBase* Zart = GetELCharacter();
	UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem();
	if (Zart && AbilitySystem && CurrentActorInfo && CurrentActorInfo->IsNetAuthority())
	{
		// Archival Fixation: a seal laid on a hazard holds longer.
		float Seconds = SealSeconds;
		for (TActorIterator<AELStatusZone> It(GetWorld()); It; ++It)
		{
			if (!It->bDrains && FVector::Dist2D(It->GetActorLocation(), Landing) <= It->Radius + 300.0f)
			{
				Seconds += 5.0f;
				break;
			}
		}
		// Rule Against Chaos: full Stability goes into a wider seal.
		bool bFound = false;
		const float Stability = AbilitySystem->GetGameplayAttributeValue(UELResourceSet::GetResourceAttribute(), bFound);
		const float Max = AbilitySystem->GetGameplayAttributeValue(UELResourceSet::GetMaxResourceAttribute(), bFound);
		const bool bFull = bFound && Max > 0.0f && Stability >= Max - KINDA_SMALL_NUMBER;
		if (bFull)
		{
			AbilitySystem->ChangeResource(-Stability);
		}
		ELZartSkillHelpers::SpawnSeal(Zart, Landing, bFull ? SealRadius * 1.5f : SealRadius, Seconds, false);
	}
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// C - Cancel
// ------------------------------------------------------------------------------------------------

UELAbilityZartCancel::UELAbilityZartCancel()
{
	DisplayName = NSLOCTEXT("Afterform", "ZartCancel", "Cancel");
	HudIcon = TEXT("Cancel");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilitySkill));
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDodging);
	ResourceCost = 2.0f;
	CooldownDuration = 12.0f;
	CooldownTag = ELGameplayTags::CooldownSkillC;
}

FText UELAbilityZartCancel::GetFailureHint() const
{
	return NSLOCTEXT("Afterform", "ZartCancelNone", "No attack to cancel under the crosshair");
}

void UELAbilityZartCancel::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	// Nothing being wound up: nothing happens and nothing is spent. A boss can be aimed at any time.
	AELEnemyCharacter* Enemy = Cast<AELEnemyCharacter>(FindAimedTarget(CancelRange, 200.0f));
	const bool bValid = Enemy && (Enemy->IsBoss() || Enemy->HasGameplayTag(ELGameplayTags::StateTelegraphing));
	if (!bValid || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	FaceAimDirection();
	PlayMotionEverywhere(ELVoxelClips::SkillCancel, 0.8f);
	if (ActorInfo->IsNetAuthority())
	{
		if (UELAbilitySystemComponent* EnemySystem = Enemy->GetELAbilitySystem())
		{
			if (Enemy->IsBoss())
			{
				EnemySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateStabilized), StabilizeSeconds, true);
			}
			else
			{
				// The attack ends as if it had never begun: its telegraphs are gone (UELAbilityEnemyAttack::EndAbility).
				EnemySystem->CancelAbilities();
			}
		}
	}
	UAbilityTask_WaitDelay* PoseTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.5f);
	PoseTask->OnFinish.AddDynamic(this, &UELAbilityZartCancel::OnFinished);
	PoseTask->ReadyForActivation();
}

void UELAbilityZartCancel::OnFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// Z - Closed Protocol
// ------------------------------------------------------------------------------------------------

UELAbilityZartProtocol::UELAbilityZartProtocol()
{
	DisplayName = NSLOCTEXT("Afterform", "ZartProtocol", "Closed Protocol");
	HudIcon = TEXT("ClosedProtocol");
	Duration = 10.0f;
	AwakenedTag = ELGameplayTags::StateAwakeningClosedProtocol;
}

void UELAbilityZartProtocol::OnAwaken()
{
	if (AELCharacterBase* Zart = GetELCharacter())
	{
		const FVector Feet = Zart->GetActorLocation() - FVector(0.0f, 0.0f, Zart->GetSimpleCollisionHalfHeight());
		ELZartSkillHelpers::SpawnSeal(Zart, Feet, ProtocolRadius, Duration, true);
	}
}
