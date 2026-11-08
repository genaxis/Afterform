#include "Heroes/Okin/OkinSkills_AF.h"

#include "Abilities/Tasks/AbilityTask_ApplyRootMotionConstantForce.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "AbilitySystem/Attributes/ResourceSet_AF.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Characters/EnemyCharacter_AF.h"
#include "Characters/VoxelAnimator_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/RootMotionSource.h"
#include "Heroes/Okin/OkinCharacter_AF.h"
#include "World/LancerLine_AF.h"
#include "World/OkinGear_AF.h"

// ------------------------------------------------------------------------------------------------
// Hold LMB - Leader's Grip
// ------------------------------------------------------------------------------------------------

UAbilityOkinGrip_AF::UAbilityOkinGrip_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "OkinGrip", "Leader's Grip");
	HudIcon = TEXT("LeaderGrip");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilityAttackHeavy));
	ActivationOwnedTags.AddTag(GameplayTags_AF::StateAttacking);
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);
	ActivationBlockedTags.AddTag(GameplayTags_AF::StatePointingArm);
	CancelAbilitiesWithTag.AddTag(GameplayTags_AF::AbilityAttackLight);
	MuzzleOffset = FVector(150.0f, 0.0f, 150.0f);

	BossHit.Damage = 0.0f;
	BossHit.PostureDamage = 30.0f;
	BossHit.DamageType = GameplayTags_AF::DamageTypeWeapon;

	CooldownDuration = 8.0f;
	CooldownTag = GameplayTags_AF::CooldownHeavy;
}

FText UAbilityOkinGrip_AF::GetFailureHint() const
{
	return NSLOCTEXT("Afterform", "OkinGripNone", "Nothing to grab under the crosshair");
}

void UAbilityOkinGrip_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	// Nothing to grab: nothing happens and nothing is spent.
	ACharacterBase_AF* Target = FindAimedTarget(GripRange, 250.0f);
	if (!Target || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	Victim = Target;
	FaceAimDirection();
	PlaySwingEverywhere(0.65f, 0.0f, true);

	UAbilityTask_WaitDelay* ReachTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.22f);
	ReachTask->OnFinish.AddDynamic(this, &UAbilityOkinGrip_AF::OnReached);
	ReachTask->ReadyForActivation();
}

void UAbilityOkinGrip_AF::OnReached()
{
	AOkinCharacter_AF* Okin = Cast<AOkinCharacter_AF>(GetAvatarActorFromActorInfo());
	AEnemyCharacter_AF* Enemy = Cast<AEnemyCharacter_AF>(Victim.Get());
	if (Okin && Enemy && Enemy->IsAlive() && CurrentActorInfo && CurrentActorInfo->IsNetAuthority())
	{
		Okin->SetMark(Enemy, MarkSeconds);
		AOkinTether_AF::Show(Okin, Enemy);
		UAbilitySystemComponent_AF* EnemySystem = Enemy->GetELAbilitySystem();
		if (Enemy->IsBoss())
		{
			ApplyHitToTarget(Enemy, BossHit);
		}
		else if (Enemy->IsElite())
		{
			// Its preparation is broken: the attack ends as if it had never begun.
			if (EnemySystem && Enemy->HasGameplayTag(GameplayTags_AF::StateTelegraphing))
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
				EnemySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateStunned), StunSeconds, true);
			}
		}
	}
	UAbilityTask_WaitDelay* RestTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.4f);
	RestTask->OnFinish.AddDynamic(this, &UAbilityOkinGrip_AF::OnFinished);
	RestTask->ReadyForActivation();
}

void UAbilityOkinGrip_AF::OnFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// Q - Command Dash
// ------------------------------------------------------------------------------------------------

UAbilityOkinDash_AF::UAbilityOkinDash_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "OkinDash", "Command Dash");
	HudIcon = TEXT("CommandDash");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilitySkill));
	ActivationOwnedTags.AddTag(GameplayTags_AF::StateAttacking);
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);
	ActivationBlockedTags.AddTag(GameplayTags_AF::StatePointingArm);
	CancelAbilitiesWithTag.AddTag(GameplayTags_AF::AbilityAttackLight);

	Hit.Damage = 14.0f;
	Hit.PostureDamage = 25.0f;
	Hit.DamageType = GameplayTags_AF::DamageTypeWeapon;

	CooldownDuration = 8.0f;
	CooldownTag = GameplayTags_AF::CooldownSkillQ;
}

void UAbilityOkinDash_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	ACharacterBase_AF* Okin = GetELCharacter();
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
	PlayMotionEverywhere(VoxelClips_AF::SkillCharge, 0.6f);

	UAbilityTask_WaitDelay* StrikeTask = UAbilityTask_WaitDelay::WaitDelay(this, DashTime);
	StrikeTask->OnFinish.AddDynamic(this, &UAbilityOkinDash_AF::OnArrived);
	StrikeTask->ReadyForActivation();
}

void UAbilityOkinDash_AF::OnArrived()
{
	AOkinCharacter_AF* Okin = Cast<AOkinCharacter_AF>(GetAvatarActorFromActorInfo());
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
	RestTask->OnFinish.AddDynamic(this, &UAbilityOkinDash_AF::OnFinished);
	RestTask->ReadyForActivation();
}

void UAbilityOkinDash_AF::OnFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// X - Pointing Arm
// ------------------------------------------------------------------------------------------------

UAbilityOkinPoint_AF::UAbilityOkinPoint_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "OkinPoint", "Pointing Arm");
	HudIcon = TEXT("PointingArm");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilitySkill));
	ActivationOwnedTags.AddTag(GameplayTags_AF::StatePointingArm);
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);
	ActivationBlockedTags.AddTag(GameplayTags_AF::StatePointingArm);
	CooldownDuration = 16.0f;
	CooldownTag = GameplayTags_AF::CooldownSkillX;
}

void UAbilityOkinPoint_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	AOkinCharacter_AF* Okin = Cast<AOkinCharacter_AF>(GetAvatarActorFromActorInfo());
	if (!Okin || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	PlayMotionEverywhere(VoxelClips_AF::SkillRaise, HoldSeconds, true);
	if (ActorInfo->IsNetAuthority())
	{
		const FTransform Transform(FRotator::ZeroRotator, Okin->GetActorLocation());
		if (AOkinField_AF* Field = GetWorld()->SpawnActorDeferred<AOkinField_AF>(AOkinField_AF::StaticClass(), Transform, Okin))
		{
			Field->Okin = Okin;
			Field->Radius = CoverRadius;
			Field->Seconds = HoldSeconds;
			Field->bRift = false;
			Field->FinishSpawning(Transform);
		}
	}
	UAbilityTask_WaitDelay* HoldTask = UAbilityTask_WaitDelay::WaitDelay(this, HoldSeconds);
	HoldTask->OnFinish.AddDynamic(this, &UAbilityOkinPoint_AF::OnFinished);
	HoldTask->ReadyForActivation();
}

void UAbilityOkinPoint_AF::OnFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// C - Rift Palm
// ------------------------------------------------------------------------------------------------

UAbilityOkinPalm_AF::UAbilityOkinPalm_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "OkinPalm", "Rift Palm");
	HudIcon = TEXT("RiftPalm");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilitySkill));
	ActivationOwnedTags.AddTag(GameplayTags_AF::StateAttacking);
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateBlocking);
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);
	ActivationBlockedTags.AddTag(GameplayTags_AF::StatePointingArm);
	CancelAbilitiesWithTag.AddTag(GameplayTags_AF::AbilityAttackLight);
	ResourceCost = 40.0f;
	CooldownDuration = 12.0f;
	CooldownTag = GameplayTags_AF::CooldownSkillC;
}

void UAbilityOkinPalm_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	ACharacterBase_AF* Okin = GetELCharacter();
	if (!Okin || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// The base cost is paid by the commit; the rest of the Authority goes into the blow too.
	Spent = ResourceCost;
	if (ActorInfo->IsNetAuthority())
	{
		if (UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem())
		{
			bool bFound = false;
			const float Left = AbilitySystem->GetGameplayAttributeValue(UResourceSet_AF::GetResourceAttribute(), bFound);
			if (bFound && Left > 0.0f)
			{
				Spent += Left;
				AbilitySystem->ChangeResource(-Left);
			}
		}
	}
	const AOkinCharacter_AF* Hero = Cast<AOkinCharacter_AF>(Okin);
	const AActor* Mark = Hero ? Hero->GetMark() : nullptr;
	if (Mark)
	{
		Okin->FaceLocation(Mark->GetActorLocation());
	}
	else
	{
		Okin->FaceActionDirection();
	}
	PlayMotionEverywhere(VoxelClips_AF::SkillPalm, WindupTime + RecoveryTime);

	UAbilityTask_WaitDelay* ImpactTask = UAbilityTask_WaitDelay::WaitDelay(this, WindupTime);
	ImpactTask->OnFinish.AddDynamic(this, &UAbilityOkinPalm_AF::OnImpact);
	ImpactTask->ReadyForActivation();
}

void UAbilityOkinPalm_AF::OnImpact()
{
	AOkinCharacter_AF* Okin = Cast<AOkinCharacter_AF>(GetAvatarActorFromActorInfo());
	if (Okin && CurrentActorInfo && CurrentActorInfo->IsNetAuthority())
	{
		FHitParameters_AF Hit;
		Hit.Damage = 20.0f + 0.5f * Spent;
		Hit.PostureDamage = 30.0f + Spent;
		Hit.DamageType = GameplayTags_AF::DamageTypeWeapon;

		AActor* Mark = Okin->GetMark();
		if (Mark && FVector::Dist2D(Mark->GetActorLocation(), Okin->GetActorLocation()) - Mark->GetSimpleCollisionRadius() <= MarkReach)
		{
			const FVector Center = Mark->GetActorLocation();
			Okin->ClearMark();
			AOkinTether_AF::Show(Okin, Mark);
			ApplyHitToTarget(Mark, Hit);
			if (Spent >= 100.0f - KINDA_SMALL_NUMBER)
			{
				const AEnemyCharacter_AF* Enemy = Cast<AEnemyCharacter_AF>(Mark);
				UAbilitySystemComponent_AF* TargetSystem = Cast<UAbilitySystemComponent_AF>(UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Mark));
				if (TargetSystem && Enemy && !Enemy->IsBoss())
				{
					TargetSystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateStunned), 1.5f, true);
				}
			}
			TArray<AActor*> Around;
			for (TActorIterator<AEnemyCharacter_AF> It(GetWorld()); It; ++It)
			{
				if (*It != Mark && It->IsAlive() && FVector::Dist2D(It->GetActorLocation(), Center) - It->GetSimpleCollisionRadius() <= SplashRadius)
				{
					Around.Add(*It);
				}
			}
			for (AActor* Enemy : Around)
			{
				ALancerLine_AF::DealHeroDamage(Okin, Enemy, Hit.Damage * 0.5f, Hit.PostureDamage * 0.5f);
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
	RecoveryTask->OnFinish.AddDynamic(this, &UAbilityOkinPalm_AF::OnRecovered);
	RecoveryTask->ReadyForActivation();
}

void UAbilityOkinPalm_AF::OnRecovered()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// Z - Rift Command
// ------------------------------------------------------------------------------------------------

UAbilityOkinRiftCommand_AF::UAbilityOkinRiftCommand_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "OkinRiftCommand", "Rift Command");
	HudIcon = TEXT("RiftCommand");
	Duration = 10.0f;
	AwakenedTag = GameplayTags_AF::StateAwakeningRiftCommand;
}

bool UAbilityOkinRiftCommand_AF::IsRunning(const FGameplayAbilityActorInfo* ActorInfo)
{
	const UAbilitySystemComponent* AbilitySystem = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	return AbilitySystem && AbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateAwakeningRiftCommand);
}

bool UAbilityOkinRiftCommand_AF::CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, FGameplayTagContainer* OptionalRelevantTags) const
{
	return IsRunning(ActorInfo) || Super::CheckCost(Handle, ActorInfo, OptionalRelevantTags);
}

void UAbilityOkinRiftCommand_AF::ApplyCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const
{
	if (!IsRunning(ActorInfo))
	{
		Super::ApplyCost(Handle, ActorInfo, ActivationInfo);
	}
}

void UAbilityOkinRiftCommand_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!IsRunning(ActorInfo))
	{
		Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
		return;
	}

	// The second press: the strike lands now.
	PlayMotionEverywhere(VoxelClips_AF::SkillPalm, 0.8f);
	if (ActorInfo->IsNetAuthority())
	{
		if (AOkinCharacter_AF* Okin = Cast<AOkinCharacter_AF>(GetAvatarActorFromActorInfo()))
		{
			Okin->ReleaseRiftStrike();
		}
	}
	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}

void UAbilityOkinRiftCommand_AF::OnAwaken()
{
	if (AOkinCharacter_AF* Okin = Cast<AOkinCharacter_AF>(GetAvatarActorFromActorInfo()))
	{
		Okin->StartRiftCommand(Duration);
	}
}
