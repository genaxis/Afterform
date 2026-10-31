#include "Heroes/Callisto/ELCallistoSkills.h"

#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Characters/ELEnemyCharacter.h"
#include "Characters/ELHeroCharacter.h"
#include "Characters/ELVoxelAnimator.h"
#include "Core/ELGameplayTags.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Heroes/Callisto/ELCallistoCharacter.h"
#include "World/ELCallistoBanner.h"

void ELCallistoRules::CarryOut(AELCallistoCharacter* Callisto, EELCallistoOrder Form, AActor* Victim, float Scale, bool bEmpowered)
{
	if (!Callisto || !Callisto->HasAuthority())
	{
		return;
	}
	if (Form == EELCallistoOrder::Target)
	{
		// The enemy named then; if it fell, the current Target; if there is none, the nearest enemy.
		const AELCharacterBase* Living = Cast<AELCharacterBase>(Victim);
		AActor* Named = Living && Living->IsAlive() ? Victim : Callisto->GetCommandTarget();
		float Nearest = 1500.0f;
		for (TActorIterator<AELEnemyCharacter> It(Callisto->GetWorld()); !Named && It; ++It)
		{
			const float Distance = FVector::Dist2D(It->GetActorLocation(), Callisto->GetActorLocation());
			if (It->IsAlive() && !It->IsDecoy() && Distance <= Nearest)
			{
				Victim = *It;
				Nearest = Distance;
			}
		}
		Callisto->SetCommandTarget(Named ? Named : Victim, 8.0f * Scale);
		return;
	}

	// Assault and Shield: every hero near him, himself too (alone he gives the order to himself).
	const FGameplayTag Tag = Form == EELCallistoOrder::Assault ? ELGameplayTags::StateOrderAssault.GetTag() : ELGameplayTags::StateOrderShield.GetTag();
	for (TActorIterator<AELHeroCharacter> It(Callisto->GetWorld()); It; ++It)
	{
		UELAbilitySystemComponent* AbilitySystem = It->GetELAbilitySystem();
		if (AbilitySystem && It->IsAlive() && FVector::Dist2D(It->GetActorLocation(), Callisto->GetActorLocation()) <= 1500.0f)
		{
			AbilitySystem->ApplyTimedTags(FGameplayTagContainer(Tag), 6.0f * Scale, true);
			if (bEmpowered)
			{
				AbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateOrderEmpowered), 6.0f * Scale, true);
			}
		}
	}
}

// ------------------------------------------------------------------------------------------------
// Orders
// ------------------------------------------------------------------------------------------------

UELAbilityCallistoOrderBase::UELAbilityCallistoOrderBase()
{
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilitySkill));
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDodging);
	ResourceCost = 1.0f;
}

bool UELAbilityCallistoOrderBase::IsFree(const FGameplayAbilityActorInfo* ActorInfo) const
{
	const AELCallistoCharacter* Callisto = ActorInfo ? Cast<AELCallistoCharacter>(ActorInfo->AvatarActor.Get()) : nullptr;
	return Callisto && Callisto->IsOrderFree(GetForm(ActorInfo));
}

bool UELAbilityCallistoOrderBase::CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, FGameplayTagContainer* OptionalRelevantTags) const
{
	return IsFree(ActorInfo) || Super::CheckCost(Handle, ActorInfo, OptionalRelevantTags);
}

void UELAbilityCallistoOrderBase::ApplyCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const
{
	if (!IsFree(ActorInfo))
	{
		Super::ApplyCost(Handle, ActorInfo, ActivationInfo);
	}
}

void UELAbilityCallistoOrderBase::GiveOrder(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, FName Clip, AActor* Victim)
{
	AELCallistoCharacter* Callisto = Cast<AELCallistoCharacter>(GetAvatarActorFromActorInfo());
	const EELCallistoOrder Form = GetForm(ActorInfo);
	if (!Callisto || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	PlayMotionEverywhere(Clip, 0.8f);
	if (ActorInfo->IsNetAuthority())
	{
		ELCallistoRules::CarryOut(Callisto, Form, Victim, 1.0f, false);
		Callisto->NoteOrder(Form, Victim);
	}
	UAbilityTask_WaitDelay* PoseTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.45f);
	PoseTask->OnFinish.AddDynamic(this, &UELAbilityCallistoOrderBase::OnFinished);
	PoseTask->ReadyForActivation();
}

void UELAbilityCallistoOrderBase::OnFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

UELAbilityCallistoOrderTarget::UELAbilityCallistoOrderTarget()
{
	DisplayName = NSLOCTEXT("Afterform", "CallistoOrderTarget", "Order: Target");
	HudIcon = TEXT("OrderTarget");
	CooldownDuration = 6.0f;
	CooldownTag = ELGameplayTags::CooldownSkillQ;
}

FText UELAbilityCallistoOrderTarget::GetFailureHint() const
{
	return NSLOCTEXT("Afterform", "CallistoOrderNoTarget", "No enemy under the crosshair");
}

void UELAbilityCallistoOrderTarget::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	// Nobody to name: nothing happens and nothing is spent.
	AActor* Victim = FindAimedTarget(3000.0f, 150.0f);
	if (!Victim)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	FaceAimDirection();
	GiveOrder(Handle, ActorInfo, ActivationInfo, ELVoxelClips::SkillPoint, Victim);
}

UELAbilityCallistoOrder::UELAbilityCallistoOrder()
{
	DisplayName = NSLOCTEXT("Afterform", "CallistoOrder", "Order");
	HudIcon = TEXT("OrderAssault");
	CooldownDuration = 10.0f;
	CooldownTag = ELGameplayTags::CooldownSkillC;
}

EELCallistoOrder UELAbilityCallistoOrder::GetForm(const FGameplayAbilityActorInfo* ActorInfo) const
{
	const UAbilitySystemComponent* AbilitySystem = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	return AbilitySystem && AbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateBlocking) ? EELCallistoOrder::Shield : EELCallistoOrder::Assault;
}

void UELAbilityCallistoOrder::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	GiveOrder(Handle, ActorInfo, ActivationInfo, ELVoxelClips::SkillOrder, nullptr);
}

// ------------------------------------------------------------------------------------------------
// X - Morf
// ------------------------------------------------------------------------------------------------

UELAbilityCallistoBanner::UELAbilityCallistoBanner()
{
	DisplayName = NSLOCTEXT("Afterform", "CallistoBanner", "Morf");
	HudIcon = TEXT("Banner");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilitySkill));
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDodging);
	CooldownDuration = 18.0f;
	CooldownTag = ELGameplayTags::CooldownSkillX;
}

void UELAbilityCallistoBanner::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	AELCharacterBase* Callisto = GetELCharacter();
	if (!Callisto || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	PlayMotionEverywhere(ELVoxelClips::SkillBanner, 1.0f);
	UAbilityTask_WaitDelay* PlantTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.5f);
	PlantTask->OnFinish.AddDynamic(this, &UELAbilityCallistoBanner::OnPlanted);
	PlantTask->ReadyForActivation();
}

void UELAbilityCallistoBanner::OnPlanted()
{
	AELCharacterBase* Callisto = GetELCharacter();
	if (Callisto && CurrentActorInfo && CurrentActorInfo->IsNetAuthority())
	{
		// A new banner replaces the old one: the banner is a single object.
		TArray<AELCallistoBanner*> Old;
		for (TActorIterator<AELCallistoBanner> It(GetWorld()); It; ++It)
		{
			if (It->Callisto == Callisto)
			{
				Old.Add(*It);
			}
		}
		for (AELCallistoBanner* Banner : Old)
		{
			Banner->Destroy();
		}
		const FVector Feet = Callisto->GetActorLocation() - FVector(0.0f, 0.0f, Callisto->GetSimpleCollisionHalfHeight());
		const FTransform Transform(FRotator(0.0f, Callisto->GetActorRotation().Yaw, 0.0f), Feet + Callisto->GetActorForwardVector().GetSafeNormal2D() * 200.0f);
		if (AELCallistoBanner* Banner = GetWorld()->SpawnActorDeferred<AELCallistoBanner>(AELCallistoBanner::StaticClass(), Transform, Callisto))
		{
			Banner->Callisto = Callisto;
			Banner->FinishSpawning(Transform);
		}
		if (UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem())
		{
			AbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateQuickened), 2.0f, true);
		}
	}
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// Z - Archive of War
// ------------------------------------------------------------------------------------------------

UELAbilityCallistoArchive::UELAbilityCallistoArchive()
{
	DisplayName = NSLOCTEXT("Afterform", "CallistoArchive", "Archive of War");
	HudIcon = TEXT("ArchiveOfWar");
	Duration = 10.0f;
	AwakenedTag = ELGameplayTags::StateAwakeningArchiveOfWar;
}

void UELAbilityCallistoArchive::OnAwaken()
{
	AELCallistoCharacter* Callisto = Cast<AELCallistoCharacter>(GetAvatarActorFromActorInfo());
	if (!Callisto)
	{
		return;
	}
	for (const FELCallistoOrderRecord& Record : Callisto->GetRecentOrders())
	{
		ELCallistoRules::CarryOut(Callisto, Record.Form, Record.Victim.Get(), 1.5f, true);
	}
	if (AActor* Target = Callisto->GetCommandTarget())
	{
		Callisto->SetCommandTarget(Target, Duration);
	}
}
