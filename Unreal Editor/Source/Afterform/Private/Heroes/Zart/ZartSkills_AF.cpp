#include "Heroes/Zart/ZartSkills_AF.h"

#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "AbilitySystem/Attributes/ResourceSet_AF.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Characters/CharacterBase_AF.h"
#include "Characters/EnemyCharacter_AF.h"
#include "Characters/VoxelAnimator_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Heroes/Spite/SpiteAbilities_AF.h"
#include "World/StatusZone_AF.h"
#include "World/ZartGear_AF.h"

namespace ZartSkillHelpers_AF
{
	/** Server: lays a seal on the ground at Location. */
	static void SpawnSeal(ACharacterBase_AF* Zart, const FVector& Location, float Radius, float Seconds, bool bProtocol)
	{
		const FTransform Transform(FRotator::ZeroRotator, Location + FVector(0.0f, 0.0f, 3.0f));
		if (AZartSeal_AF* Seal = Zart->GetWorld()->SpawnActorDeferred<AZartSeal_AF>(AZartSeal_AF::StaticClass(), Transform, Zart))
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

UAbilityZartCarpet_AF::UAbilityZartCarpet_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "ZartCarpet", "Musta's Carpet");
	HudIcon = TEXT("Carpet");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilitySkill));
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);
	CooldownDuration = 14.0f;
	CooldownTag = GameplayTags_AF::CooldownSkillQ;
}

void UAbilityZartCarpet_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	ACharacterBase_AF* Zart = GetELCharacter();
	if (!Zart || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	Zart->FaceActionDirection();
	PlayMotionEverywhere(VoxelClips_AF::SkillUnroll, 0.9f);
	UAbilityTask_WaitDelay* RollTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.4f);
	RollTask->OnFinish.AddDynamic(this, &UAbilityZartCarpet_AF::OnRolled);
	RollTask->ReadyForActivation();
}

void UAbilityZartCarpet_AF::OnRolled()
{
	ACharacterBase_AF* Zart = GetELCharacter();
	if (Zart && CurrentActorInfo && CurrentActorInfo->IsNetAuthority())
	{
		const FVector Feet = Zart->GetActorLocation() - FVector(0.0f, 0.0f, Zart->GetSimpleCollisionHalfHeight());
		const FTransform Transform(FRotator(0.0f, Zart->GetActorRotation().Yaw, 0.0f), Feet);
		if (AZartCarpet_AF* Carpet = GetWorld()->SpawnActorDeferred<AZartCarpet_AF>(AZartCarpet_AF::StaticClass(), Transform, Zart))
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

UAbilityZartSeal_AF::UAbilityZartSeal_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "ZartSeal", "Musta: Seal");
	HudIcon = TEXT("Seal");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilitySkill));
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);
	MuzzleOffset = FVector(100.0f, 0.0f, 200.0f);
	CooldownDuration = 14.0f;
	CooldownTag = GameplayTags_AF::CooldownSkillX;
}

void UAbilityZartSeal_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	ACharacterBase_AF* Zart = GetELCharacter();
	if (!Zart || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	FaceAimDirection();
	FVector Muzzle;
	FVector Direction;
	ComputeShot(SealRange, Muzzle, Direction);
	Landing = SpiteThrow_AF::FindLandingPoint(GetWorld(), Zart, Muzzle, Direction, SealRange);
	PlayMotionEverywhere(VoxelClips_AF::SkillSeal, 0.9f);

	UAbilityTask_WaitDelay* SetTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.45f);
	SetTask->OnFinish.AddDynamic(this, &UAbilityZartSeal_AF::OnSet);
	SetTask->ReadyForActivation();
}

void UAbilityZartSeal_AF::OnSet()
{
	ACharacterBase_AF* Zart = GetELCharacter();
	UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem();
	if (Zart && AbilitySystem && CurrentActorInfo && CurrentActorInfo->IsNetAuthority())
	{
		// Archival Fixation: a seal laid on a hazard holds longer.
		float Seconds = SealSeconds;
		for (TActorIterator<AStatusZone_AF> It(GetWorld()); It; ++It)
		{
			if (!It->bDrains && FVector::Dist2D(It->GetActorLocation(), Landing) <= It->Radius + 300.0f)
			{
				Seconds += 5.0f;
				break;
			}
		}
		// Rule Against Chaos: full Stability goes into a wider seal.
		bool bFound = false;
		const float Stability = AbilitySystem->GetGameplayAttributeValue(UResourceSet_AF::GetResourceAttribute(), bFound);
		const float Max = AbilitySystem->GetGameplayAttributeValue(UResourceSet_AF::GetMaxResourceAttribute(), bFound);
		const bool bFull = bFound && Max > 0.0f && Stability >= Max - KINDA_SMALL_NUMBER;
		if (bFull)
		{
			AbilitySystem->ChangeResource(-Stability);
		}
		ZartSkillHelpers_AF::SpawnSeal(Zart, Landing, bFull ? SealRadius * 1.5f : SealRadius, Seconds, false);
	}
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// C - Cancel
// ------------------------------------------------------------------------------------------------

UAbilityZartCancel_AF::UAbilityZartCancel_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "ZartCancel", "Cancel");
	HudIcon = TEXT("Cancel");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilitySkill));
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);
	ResourceCost = 2.0f;
	CooldownDuration = 12.0f;
	CooldownTag = GameplayTags_AF::CooldownSkillC;
}

FText UAbilityZartCancel_AF::GetFailureHint() const
{
	return NSLOCTEXT("Afterform", "ZartCancelNone", "No attack to cancel under the crosshair");
}

void UAbilityZartCancel_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	// Nothing being wound up: nothing happens and nothing is spent. A boss can be aimed at any time.
	AEnemyCharacter_AF* Enemy = Cast<AEnemyCharacter_AF>(FindAimedTarget(CancelRange, 200.0f));
	const bool bValid = Enemy && (Enemy->IsBoss() || Enemy->HasGameplayTag(GameplayTags_AF::StateTelegraphing));
	if (!bValid || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	FaceAimDirection();
	PlayMotionEverywhere(VoxelClips_AF::SkillCancel, 0.8f);
	if (ActorInfo->IsNetAuthority())
	{
		if (UAbilitySystemComponent_AF* EnemySystem = Enemy->GetELAbilitySystem())
		{
			if (Enemy->IsBoss())
			{
				EnemySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateStabilized), StabilizeSeconds, true);
			}
			else
			{
				// The attack ends as if it had never begun: its telegraphs are gone (UAbilityEnemyAttack_AF::EndAbility).
				EnemySystem->CancelAbilities();
			}
		}
	}
	UAbilityTask_WaitDelay* PoseTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.5f);
	PoseTask->OnFinish.AddDynamic(this, &UAbilityZartCancel_AF::OnFinished);
	PoseTask->ReadyForActivation();
}

void UAbilityZartCancel_AF::OnFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// Z - Closed Protocol
// ------------------------------------------------------------------------------------------------

UAbilityZartProtocol_AF::UAbilityZartProtocol_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "ZartProtocol", "Closed Protocol");
	HudIcon = TEXT("ClosedProtocol");
	Duration = 10.0f;
	AwakenedTag = GameplayTags_AF::StateAwakeningClosedProtocol;
}

void UAbilityZartProtocol_AF::OnAwaken()
{
	if (ACharacterBase_AF* Zart = GetELCharacter())
	{
		const FVector Feet = Zart->GetActorLocation() - FVector(0.0f, 0.0f, Zart->GetSimpleCollisionHalfHeight());
		ZartSkillHelpers_AF::SpawnSeal(Zart, Feet, ProtocolRadius, Duration, true);
	}
}
