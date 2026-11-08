#include "Heroes/Callisto/CallistoSkills_AF.h"

#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Characters/EnemyCharacter_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Characters/VoxelAnimator_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Heroes/Callisto/CallistoCharacter_AF.h"
#include "World/CallistoBanner_AF.h"

void CallistoRules_AF::CarryOut(ACallistoCharacter_AF* Callisto, ECallistoOrder_AF Form, AActor* Victim, float Scale, bool bEmpowered)
{
	if (!Callisto || !Callisto->HasAuthority())
	{
		return;
	}
	if (Form == ECallistoOrder_AF::Target)
	{
		// The enemy named then; if it fell, the current Target; if there is none, the nearest enemy.
		const ACharacterBase_AF* Living = Cast<ACharacterBase_AF>(Victim);
		AActor* Named = Living && Living->IsAlive() ? Victim : Callisto->GetCommandTarget();
		float Nearest = 1500.0f;
		for (TActorIterator<AEnemyCharacter_AF> It(Callisto->GetWorld()); !Named && It; ++It)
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
	const FGameplayTag Tag = Form == ECallistoOrder_AF::Assault ? GameplayTags_AF::StateOrderAssault.GetTag() : GameplayTags_AF::StateOrderShield.GetTag();
	for (TActorIterator<AHeroCharacter_AF> It(Callisto->GetWorld()); It; ++It)
	{
		UAbilitySystemComponent_AF* AbilitySystem = It->GetELAbilitySystem();
		if (AbilitySystem && It->IsAlive() && FVector::Dist2D(It->GetActorLocation(), Callisto->GetActorLocation()) <= 1500.0f)
		{
			AbilitySystem->ApplyTimedTags(FGameplayTagContainer(Tag), 6.0f * Scale, true);
			if (bEmpowered)
			{
				AbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateOrderEmpowered), 6.0f * Scale, true);
			}
		}
	}
}

// ------------------------------------------------------------------------------------------------
// Orders
// ------------------------------------------------------------------------------------------------

UAbilityCallistoOrderBase_AF::UAbilityCallistoOrderBase_AF()
{
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilitySkill));
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);
	ResourceCost = 1.0f;
}

bool UAbilityCallistoOrderBase_AF::IsFree(const FGameplayAbilityActorInfo* ActorInfo) const
{
	const ACallistoCharacter_AF* Callisto = ActorInfo ? Cast<ACallistoCharacter_AF>(ActorInfo->AvatarActor.Get()) : nullptr;
	return Callisto && Callisto->IsOrderFree(GetForm(ActorInfo));
}

bool UAbilityCallistoOrderBase_AF::CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, FGameplayTagContainer* OptionalRelevantTags) const
{
	return IsFree(ActorInfo) || Super::CheckCost(Handle, ActorInfo, OptionalRelevantTags);
}

void UAbilityCallistoOrderBase_AF::ApplyCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const
{
	if (!IsFree(ActorInfo))
	{
		Super::ApplyCost(Handle, ActorInfo, ActivationInfo);
	}
}

void UAbilityCallistoOrderBase_AF::GiveOrder(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, FName Clip, AActor* Victim)
{
	ACallistoCharacter_AF* Callisto = Cast<ACallistoCharacter_AF>(GetAvatarActorFromActorInfo());
	const ECallistoOrder_AF Form = GetForm(ActorInfo);
	if (!Callisto || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	PlayMotionEverywhere(Clip, 0.8f);
	if (ActorInfo->IsNetAuthority())
	{
		CallistoRules_AF::CarryOut(Callisto, Form, Victim, 1.0f, false);
		Callisto->NoteOrder(Form, Victim);
	}
	UAbilityTask_WaitDelay* PoseTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.45f);
	PoseTask->OnFinish.AddDynamic(this, &UAbilityCallistoOrderBase_AF::OnFinished);
	PoseTask->ReadyForActivation();
}

void UAbilityCallistoOrderBase_AF::OnFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

UAbilityCallistoOrderTarget_AF::UAbilityCallistoOrderTarget_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "CallistoOrderTarget", "Order: Target");
	HudIcon = TEXT("OrderTarget");
	CooldownDuration = 6.0f;
	CooldownTag = GameplayTags_AF::CooldownSkillQ;
}

FText UAbilityCallistoOrderTarget_AF::GetFailureHint() const
{
	return NSLOCTEXT("Afterform", "CallistoOrderNoTarget", "No enemy under the crosshair");
}

void UAbilityCallistoOrderTarget_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	// Nobody to name: nothing happens and nothing is spent.
	AActor* Victim = FindAimedTarget(3000.0f, 150.0f);
	if (!Victim)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	FaceAimDirection();
	GiveOrder(Handle, ActorInfo, ActivationInfo, VoxelClips_AF::SkillPoint, Victim);
}

UAbilityCallistoOrder_AF::UAbilityCallistoOrder_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "CallistoOrder", "Order");
	HudIcon = TEXT("OrderAssault");
	CooldownDuration = 10.0f;
	CooldownTag = GameplayTags_AF::CooldownSkillC;
}

ECallistoOrder_AF UAbilityCallistoOrder_AF::GetForm(const FGameplayAbilityActorInfo* ActorInfo) const
{
	const UAbilitySystemComponent* AbilitySystem = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	return AbilitySystem && AbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateBlocking) ? ECallistoOrder_AF::Shield : ECallistoOrder_AF::Assault;
}

void UAbilityCallistoOrder_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	GiveOrder(Handle, ActorInfo, ActivationInfo, VoxelClips_AF::SkillOrder, nullptr);
}

// ------------------------------------------------------------------------------------------------
// X - Morf
// ------------------------------------------------------------------------------------------------

UAbilityCallistoBanner_AF::UAbilityCallistoBanner_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "CallistoBanner", "Morf");
	HudIcon = TEXT("Banner");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilitySkill));
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);
	CooldownDuration = 18.0f;
	CooldownTag = GameplayTags_AF::CooldownSkillX;
}

void UAbilityCallistoBanner_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	ACharacterBase_AF* Callisto = GetELCharacter();
	if (!Callisto || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	PlayMotionEverywhere(VoxelClips_AF::SkillBanner, 1.0f);
	UAbilityTask_WaitDelay* PlantTask = UAbilityTask_WaitDelay::WaitDelay(this, 0.5f);
	PlantTask->OnFinish.AddDynamic(this, &UAbilityCallistoBanner_AF::OnPlanted);
	PlantTask->ReadyForActivation();
}

void UAbilityCallistoBanner_AF::OnPlanted()
{
	ACharacterBase_AF* Callisto = GetELCharacter();
	if (Callisto && CurrentActorInfo && CurrentActorInfo->IsNetAuthority())
	{
		// A new banner replaces the old one: the banner is a single object.
		TArray<ACallistoBanner_AF*> Old;
		for (TActorIterator<ACallistoBanner_AF> It(GetWorld()); It; ++It)
		{
			if (It->Callisto == Callisto)
			{
				Old.Add(*It);
			}
		}
		for (ACallistoBanner_AF* Banner : Old)
		{
			Banner->Destroy();
		}
		const FVector Feet = Callisto->GetActorLocation() - FVector(0.0f, 0.0f, Callisto->GetSimpleCollisionHalfHeight());
		const FTransform Transform(FRotator(0.0f, Callisto->GetActorRotation().Yaw, 0.0f), Feet + Callisto->GetActorForwardVector().GetSafeNormal2D() * 200.0f);
		if (ACallistoBanner_AF* Banner = GetWorld()->SpawnActorDeferred<ACallistoBanner_AF>(ACallistoBanner_AF::StaticClass(), Transform, Callisto))
		{
			Banner->Callisto = Callisto;
			Banner->FinishSpawning(Transform);
		}
		if (UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem())
		{
			AbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateQuickened), 2.0f, true);
		}
	}
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// Z - Archive of War
// ------------------------------------------------------------------------------------------------

UAbilityCallistoArchive_AF::UAbilityCallistoArchive_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "CallistoArchive", "Archive of War");
	HudIcon = TEXT("ArchiveOfWar");
	Duration = 10.0f;
	AwakenedTag = GameplayTags_AF::StateAwakeningArchiveOfWar;
}

void UAbilityCallistoArchive_AF::OnAwaken()
{
	ACallistoCharacter_AF* Callisto = Cast<ACallistoCharacter_AF>(GetAvatarActorFromActorInfo());
	if (!Callisto)
	{
		return;
	}
	for (const FCallistoOrderRecord_AF& Record : Callisto->GetRecentOrders())
	{
		CallistoRules_AF::CarryOut(Callisto, Record.Form, Record.Victim.Get(), 1.5f, true);
	}
	if (AActor* Target = Callisto->GetCommandTarget())
	{
		Callisto->SetCommandTarget(Target, Duration);
	}
}
