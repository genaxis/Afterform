#include "Heroes/Okin/ELOkinSkills.h"

#include "Abilities/Tasks/AbilityTask_ApplyRootMotionConstantForce.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "AbilitySystem/Attributes/ELResourceSet.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Characters/ELEnemyCharacter.h"
#include "Characters/ELVoxelAnimator.h"
#include "Core/ELGameplayTags.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/RootMotionSource.h"
#include "Heroes/Okin/ELOkinCharacter.h"
#include "World/ELLancerLine.h"
#include "World/ELOkinGear.h"

// ------------------------------------------------------------------------------------------------
// Hold LMB - Leader's Grip
// ------------------------------------------------------------------------------------------------

UELAbilityOkinGrip::UELAbilityOkinGrip()
{
	DisplayName = NSLOCTEXT("Afterform", "OkinGrip", "Leader's Grip");
	HudIcon = TEXT("LeaderGrip");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilityAttackHeavy));
	ActivationOwnedTags.AddTag(ELGameplayTags::StateAttacking);
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDodging);
	ActivationBlockedTags.AddTag(ELGameplayTags::StatePointingArm);
	CancelAbilitiesWithTag.AddTag(ELGameplayTags::AbilityAttackLight);
	MuzzleOffset = FVector(150.0f, 0.0f, 150.0f);

	BossHit.Damage = 0.0f;
	BossHit.PostureDamage = 30.0f;
	BossHit.DamageType = ELGameplayTags::DamageTypeWeapon;

	CooldownDuration = 8.0f;
	CooldownTag = ELGameplayTags::CooldownHeavy;
}

FText UELAbilityOkinGrip::GetFailureHint() const
{
	return NSLOCTEXT("Afterform", "OkinGripNone", "Nothing to grab under the crosshair");
}

void UELAbilityOkinGrip::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	// Nothing to grab: nothing happens and nothing is spent.
	AELCharacterBase* Target = FindAimedTarget(GripRange, 250.0f);
	if (!Target || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	Victim = Target;
	FaceAimDirection();
	PlaySwingEverywhere(0.65f, 0.0f, true);

	UAbilityTask_WaitDelay* ReachTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.22f);
	ReachTask->OnFinish.AddDynamic(this, &UELAbilityOkinGrip::OnReached);
	ReachTask->ReadyForActivation();
}

void UELAbilityOkinGrip::OnReached()
{
	AELOkinCharacter* Okin = Cast<AELOkinCharacter>(GetAvatarActorFromActorInfo());
	AELEnemyCharacter* Enemy = Cast<AELEnemyCharacter>(Victim.Get());
	if (Okin && Enemy && Enemy->IsAlive() && CurrentActorInfo && CurrentActorInfo->IsNetAuthority())
	{
		Okin->SetMark(Enemy, MarkSeconds);
		AELOkinTether::Show(Okin, Enemy);
		UELAbilitySystemComponent* EnemySystem = Enemy->GetELAbilitySystem();
		if (Enemy->IsBoss())
		{
			ApplyHitToTarget(Enemy, BossHit);
		}
		else if (Enemy->IsElite())
		{
			// Its preparation is broken: the attack ends as if it had never begun.
			if (EnemySystem && Enemy->HasGameplayTag(ELGameplayTags::StateTelegraphing))
			{
				EnemySystem->CancelAbilities();
			}
		}
		else
		{
			// A short arc to Okin that stops within reach of the arm (gravity is x3: a quarter of the speed upward keeps it in the air).
			const FVector ToOkin = Okin->GetActorLocation() - Enemy->GetActorLocation();
			const float StopDistance = Okin->GetSimpleCollisionRadius() + Enemy->GetSimpleCollisionRadius() + 300.0f;
			const float Distance = ToOkin.Size2D();
			if (Distance > StopDistance)
			{
				const float Speed = (Distance - StopDistance) / 0.7f;
				Enemy->LaunchCharacter(ToOkin.GetSafeNormal2D() * Speed + FVector(0.0f, 0.0f, Speed * 0.25f + 400.0f), true, true);
			}
			if (EnemySystem)
			{
				EnemySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateStunned), StunSeconds, true);
			}
		}
	}
	UAbilityTask_WaitDelay* RestTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.4f);
	RestTask->OnFinish.AddDynamic(this, &UELAbilityOkinGrip::OnFinished);
	RestTask->ReadyForActivation();
}

void UELAbilityOkinGrip::OnFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// Q - Command Dash
// ------------------------------------------------------------------------------------------------

UELAbilityOkinDash::UELAbilityOkinDash()
{
	DisplayName = NSLOCTEXT("Afterform", "OkinDash", "Command Dash");
	HudIcon = TEXT("CommandDash");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilitySkill));
	ActivationOwnedTags.AddTag(ELGameplayTags::StateAttacking);
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDodging);
	ActivationBlockedTags.AddTag(ELGameplayTags::StatePointingArm);
	CancelAbilitiesWithTag.AddTag(ELGameplayTags::AbilityAttackLight);

	Hit.Damage = 14.0f;
	Hit.PostureDamage = 25.0f;
	Hit.DamageType = ELGameplayTags::DamageTypeWeapon;

	CooldownDuration = 8.0f;
	CooldownTag = ELGameplayTags::CooldownSkillQ;
}

void UELAbilityOkinDash::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	AELCharacterBase* Okin = GetELCharacter();
	if (!Okin || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	AActor* Target = FindAimedTarget(DashDistance + 400.0f, 250.0f);
	Victim = Target;

	// At the enemy, stopping short of its body; otherwise straight ahead.
	float Distance = DashDistance;
	if (Target)
	{
		Okin->FaceLocation(Target->GetActorLocation());
		const float Gap = FVector::Dist2D(Okin->GetActorLocation(), Target->GetActorLocation()) - Target->GetSimpleCollisionRadius() - Okin->GetSimpleCollisionRadius() - 150.0f;
		Distance = FMath::Clamp(Gap, 0.0f, DashDistance);
	}
	else
	{
		Okin->FaceActionDirection();
	}
	const float DashTime = 0.3f;
	if (Distance > 20.0f)
	{
		UAbilityTask_ApplyRootMotionConstantForce* DashTask = UAbilityTask_ApplyRootMotionConstantForce::ApplyRootMotionConstantForce(
			this, TEXT("OkinDash"), Okin->GetActorForwardVector().GetSafeNormal2D(), Distance / DashTime, DashTime,
			false, nullptr, ERootMotionFinishVelocityMode::ClampVelocity, FVector::ZeroVector, 300.0f, false);
		DashTask->ReadyForActivation();
	}
	PlayMotionEverywhere(ELVoxelClips::SkillCharge, 0.6f);

	UAbilityTask_WaitDelay* StrikeTask = UAbilityTask_WaitDelay::WaitDelay(this, DashTime);
	StrikeTask->OnFinish.AddDynamic(this, &UELAbilityOkinDash::OnArrived);
	StrikeTask->ReadyForActivation();
}

void UELAbilityOkinDash::OnArrived()
{
	AELOkinCharacter* Okin = Cast<AELOkinCharacter>(GetAvatarActorFromActorInfo());
	if (Okin && CurrentActorInfo && CurrentActorInfo->IsNetAuthority())
	{
		AActor* Struck = Victim.Get();
		const bool bReaches = Struck && FVector::Dist2D(Struck->GetActorLocation(), Okin->GetActorLocation()) - Struck->GetSimpleCollisionRadius() <= Reach;
		if (!bReaches)
		{
			const TArray<AActor*> Ahead = FindTargetsInArc(Reach, 90.0f, 0.0f, 400.0f, 1);
			Struck = Ahead.Num() > 0 ? Ahead[0] : nullptr;
		}
		if (Struck)
		{
			if (!Okin->GetMark())
			{
				Okin->SetMark(Struck, MarkSeconds);
			}
			ApplyHitToTarget(Struck, Hit);
		}
	}
	UAbilityTask_WaitDelay* RestTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.3f);
	RestTask->OnFinish.AddDynamic(this, &UELAbilityOkinDash::OnFinished);
	RestTask->ReadyForActivation();
}

void UELAbilityOkinDash::OnFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// X - Pointing Arm
// ------------------------------------------------------------------------------------------------

UELAbilityOkinPoint::UELAbilityOkinPoint()
{
	DisplayName = NSLOCTEXT("Afterform", "OkinPoint", "Pointing Arm");
	HudIcon = TEXT("PointingArm");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilitySkill));
	ActivationOwnedTags.AddTag(ELGameplayTags::StatePointingArm);
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDodging);
	ActivationBlockedTags.AddTag(ELGameplayTags::StatePointingArm);
	CooldownDuration = 16.0f;
	CooldownTag = ELGameplayTags::CooldownSkillX;
}

void UELAbilityOkinPoint::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	AELOkinCharacter* Okin = Cast<AELOkinCharacter>(GetAvatarActorFromActorInfo());
	if (!Okin || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	PlayMotionEverywhere(ELVoxelClips::SkillRaise, HoldSeconds, true);
	if (ActorInfo->IsNetAuthority())
	{
		const FTransform Transform(FRotator::ZeroRotator, Okin->GetActorLocation());
		if (AELOkinField* Field = GetWorld()->SpawnActorDeferred<AELOkinField>(AELOkinField::StaticClass(), Transform, Okin))
		{
			Field->Okin = Okin;
			Field->Radius = CoverRadius;
			Field->Seconds = HoldSeconds;
			Field->bRift = false;
			Field->FinishSpawning(Transform);
		}
	}
	UAbilityTask_WaitDelay* HoldTask = UAbilityTask_WaitDelay::WaitDelay(this, HoldSeconds);
	HoldTask->OnFinish.AddDynamic(this, &UELAbilityOkinPoint::OnFinished);
	HoldTask->ReadyForActivation();
}

void UELAbilityOkinPoint::OnFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// C - Rift Palm
// ------------------------------------------------------------------------------------------------

UELAbilityOkinPalm::UELAbilityOkinPalm()
{
	DisplayName = NSLOCTEXT("Afterform", "OkinPalm", "Rift Palm");
	HudIcon = TEXT("RiftPalm");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilitySkill));
	ActivationOwnedTags.AddTag(ELGameplayTags::StateAttacking);
	ActivationBlockedTags.AddTag(ELGameplayTags::StateBlocking);
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDodging);
	ActivationBlockedTags.AddTag(ELGameplayTags::StatePointingArm);
	CancelAbilitiesWithTag.AddTag(ELGameplayTags::AbilityAttackLight);
	ResourceCost = 40.0f;
	CooldownDuration = 12.0f;
	CooldownTag = ELGameplayTags::CooldownSkillC;
}

void UELAbilityOkinPalm::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	AELCharacterBase* Okin = GetELCharacter();
	if (!Okin || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// The base cost is paid by the commit; the rest of the Authority goes into the blow too.
	Spent = ResourceCost;
	if (ActorInfo->IsNetAuthority())
	{
		if (UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem())
		{
			bool bFound = false;
			const float Left = AbilitySystem->GetGameplayAttributeValue(UELResourceSet::GetResourceAttribute(), bFound);
			if (bFound && Left > 0.0f)
			{
				Spent += Left;
				AbilitySystem->ChangeResource(-Left);
			}
		}
	}
	const AELOkinCharacter* Hero = Cast<AELOkinCharacter>(Okin);
	const AActor* Mark = Hero ? Hero->GetMark() : nullptr;
	if (Mark)
	{
		Okin->FaceLocation(Mark->GetActorLocation());
	}
	else
	{
		Okin->FaceActionDirection();
	}
	PlayMotionEverywhere(ELVoxelClips::SkillPalm, WindupTime + RecoveryTime);

	UAbilityTask_WaitDelay* ImpactTask = UAbilityTask_WaitDelay::WaitDelay(this, WindupTime);
	ImpactTask->OnFinish.AddDynamic(this, &UELAbilityOkinPalm::OnImpact);
	ImpactTask->ReadyForActivation();
}

void UELAbilityOkinPalm::OnImpact()
{
	AELOkinCharacter* Okin = Cast<AELOkinCharacter>(GetAvatarActorFromActorInfo());
	if (Okin && CurrentActorInfo && CurrentActorInfo->IsNetAuthority())
	{
		FELHitParameters Hit;
		Hit.Damage = 20.0f + 0.5f * Spent;
		Hit.PostureDamage = 30.0f + Spent;
		Hit.DamageType = ELGameplayTags::DamageTypeWeapon;

		AActor* Mark = Okin->GetMark();
		if (Mark && FVector::Dist2D(Mark->GetActorLocation(), Okin->GetActorLocation()) - Mark->GetSimpleCollisionRadius() <= MarkReach)
		{
			const FVector Center = Mark->GetActorLocation();
			Okin->ClearMark();
			AELOkinTether::Show(Okin, Mark);
			ApplyHitToTarget(Mark, Hit);
			if (Spent >= 100.0f - KINDA_SMALL_NUMBER)
			{
				const AELEnemyCharacter* Enemy = Cast<AELEnemyCharacter>(Mark);
				UELAbilitySystemComponent* TargetSystem = Cast<UELAbilitySystemComponent>(UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Mark));
				if (TargetSystem && Enemy && !Enemy->IsBoss())
				{
					TargetSystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateStunned), 1.5f, true);
				}
			}
			TArray<AActor*> Around;
			for (TActorIterator<AELEnemyCharacter> It(GetWorld()); It; ++It)
			{
				if (*It != Mark && It->IsAlive() && FVector::Dist2D(It->GetActorLocation(), Center) - It->GetSimpleCollisionRadius() <= SplashRadius)
				{
					Around.Add(*It);
				}
			}
			for (AActor* Enemy : Around)
			{
				AELLancerLine::DealHeroDamage(Okin, Enemy, Hit.Damage * 0.5f, Hit.PostureDamage * 0.5f);
			}
		}
		else
		{
			Hit.Damage *= 0.5f;
			Hit.PostureDamage *= 0.5f;
			for (AActor* Enemy : FindTargetsInArc(FreeReach, 90.0f, 0.0f, 400.0f, 4))
			{
				ApplyHitToTarget(Enemy, Hit);
			}
		}
	}
	UAbilityTask_WaitDelay* RecoveryTask = UAbilityTask_WaitDelay::WaitDelay(this, RecoveryTime);
	RecoveryTask->OnFinish.AddDynamic(this, &UELAbilityOkinPalm::OnRecovered);
	RecoveryTask->ReadyForActivation();
}

void UELAbilityOkinPalm::OnRecovered()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// Z - Rift Command
// ------------------------------------------------------------------------------------------------

UELAbilityOkinRiftCommand::UELAbilityOkinRiftCommand()
{
	DisplayName = NSLOCTEXT("Afterform", "OkinRiftCommand", "Rift Command");
	HudIcon = TEXT("RiftCommand");
	Duration = 10.0f;
	AwakenedTag = ELGameplayTags::StateAwakeningRiftCommand;
}

bool UELAbilityOkinRiftCommand::IsRunning(const FGameplayAbilityActorInfo* ActorInfo)
{
	const UAbilitySystemComponent* AbilitySystem = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	return AbilitySystem && AbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateAwakeningRiftCommand);
}

bool UELAbilityOkinRiftCommand::CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, FGameplayTagContainer* OptionalRelevantTags) const
{
	return IsRunning(ActorInfo) || Super::CheckCost(Handle, ActorInfo, OptionalRelevantTags);
}

void UELAbilityOkinRiftCommand::ApplyCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const
{
	if (!IsRunning(ActorInfo))
	{
		Super::ApplyCost(Handle, ActorInfo, ActivationInfo);
	}
}

void UELAbilityOkinRiftCommand::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!IsRunning(ActorInfo))
	{
		Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
		return;
	}

	// The second press: the strike lands now.
	PlayMotionEverywhere(ELVoxelClips::SkillPalm, 0.8f);
	if (ActorInfo->IsNetAuthority())
	{
		if (AELOkinCharacter* Okin = Cast<AELOkinCharacter>(GetAvatarActorFromActorInfo()))
		{
			Okin->ReleaseRiftStrike();
		}
	}
	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}

void UELAbilityOkinRiftCommand::OnAwaken()
{
	if (AELOkinCharacter* Okin = Cast<AELOkinCharacter>(GetAvatarActorFromActorInfo()))
	{
		Okin->StartRiftCommand(Duration);
	}
}
