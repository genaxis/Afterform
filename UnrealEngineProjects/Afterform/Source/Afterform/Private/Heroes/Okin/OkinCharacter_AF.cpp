#include "Heroes/Okin/OkinCharacter_AF.h"

#include "AbilitySystem/Abilities/AbilityMovement_AF.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Characters/EnemyCharacter_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Heroes/Okin/OkinAbilities_AF.h"
#include "Heroes/Okin/OkinSkills_AF.h"
#include "Net/UnrealNetwork.h"
#include "World/LancerLine_AF.h"
#include "World/OkinGear_AF.h"

namespace OkinRules_AF
{
	/** Authority for a hit on the mark: his own, an ally's. */
	static constexpr float OwnHitAuthority = 6.0f;
	static constexpr float AllyHitAuthority = 8.0f;

	/** Rift Command: its reach (cm), the share of damage it gathers, the most the shared strike can hold. */
	static constexpr float RiftRadius = 1400.0f;
	static constexpr float RiftShare = 0.3f;
	static constexpr float MaxStoredStrike = 150.0f;
}

AOkinCharacter_AF::AOkinCharacter_AF()
{
	BodyColor = FLinearColor(0.72f, 0.68f, 0.64f);
	DefaultHeroName = NSLOCTEXT("Afterform", "OkinName", "Okin");
	DefaultResourceName = NSLOCTEXT("Afterform", "OkinResource", "Authority");
	DefaultResourceColor = FLinearColor(0.9f, 0.3f, 0.2f);

	// Okin's starting values: the frontline, slow, the largest posture of the heroes.
	DefaultAttributes.MaxHealth = 125.0f;
	DefaultAttributes.MaxPosture = 120.0f;
	DefaultAttributes.MaxResource = 100.0f;
	DefaultAttributes.StartResource = 0.0f;
	DefaultAttributes.BlockReduction = 0.6f;
	DefaultAttributes.MoveSpeed = 1560.0f;

	// Replace Hans's kit inherited from the parent with Okin's.
	DefaultAbilities.Reset();
	auto AddDefault = [this](TSubclassOf<UGameplayAbility_AF> AbilityClass, const FGameplayTag& InputTag)
	{
		FAbilitySetAbility_AF Entry;
		Entry.Ability = AbilityClass;
		Entry.InputTag = InputTag;
		DefaultAbilities.Add(Entry);
	};
	AddDefault(UAbilityJump_AF::StaticClass(), GameplayTags_AF::InputTagJump);
	AddDefault(UAbilityMantle_AF::StaticClass(), GameplayTags_AF::InputTagJump);
	AddDefault(UAbilityOkinToria_AF::StaticClass(), GameplayTags_AF::InputTagAttackPrimary);
	AddDefault(UAbilityOkinGrip_AF::StaticClass(), GameplayTags_AF::InputTagAttackHeavy);
	AddDefault(UAbilityOkinGuard_AF::StaticClass(), GameplayTags_AF::InputTagAttackSecondary);
	AddDefault(UAbilityOkinAuthority_AF::StaticClass(), FGameplayTag());
	// Active abilities (Q, X), the special action (C) and the Awakening (Z): prototype kit of GDD 18.27.
	AddDefault(UAbilityOkinDash_AF::StaticClass(), GameplayTags_AF::InputTagAbilityTwo);
	AddDefault(UAbilityOkinPoint_AF::StaticClass(), GameplayTags_AF::InputTagAbilityThree);
	AddDefault(UAbilityOkinPalm_AF::StaticClass(), GameplayTags_AF::InputTagSpecial);
	AddDefault(UAbilityOkinRiftCommand_AF::StaticClass(), GameplayTags_AF::InputTagUltimate);
}

AActor* AOkinCharacter_AF::GetMark() const
{
	const ACharacterBase_AF* Target = Cast<ACharacterBase_AF>(Mark.Get());
	return Target && Target->IsAlive() && Target->HasGameplayTag(GameplayTags_AF::StateToriaMark) ? Mark.Get() : nullptr;
}

void AOkinCharacter_AF::SetMark(AActor* Enemy, float Seconds)
{
	if (!HasAuthority() || !Enemy)
	{
		return;
	}
	// Only one enemy carries the mark: it moves.
	if (Mark != Enemy)
	{
		ClearMark();
	}
	Mark = Enemy;
	if (UAbilitySystemComponent_AF* TargetSystem = Cast<UAbilitySystemComponent_AF>(UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Enemy)))
	{
		TargetSystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateToriaMark), Seconds, true);
	}
}

void AOkinCharacter_AF::ClearMark()
{
	if (Mark)
	{
		if (UAbilitySystemComponent* OldSystem = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Mark))
		{
			OldSystem->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(GameplayTags_AF::StateToriaMark));
		}
	}
	Mark = nullptr;
}

void AOkinCharacter_AF::NoteHitOnMark(AActor* Target, AActor* Attacker, float HealthRemoved)
{
	if (!Target)
	{
		return;
	}
	for (TActorIterator<AOkinCharacter_AF> It(Target->GetWorld()); It; ++It)
	{
		AOkinCharacter_AF* Okin = *It;
		if (Okin->Mark != Target)
		{
			continue;
		}
		if (UAbilitySystemComponent_AF* AbilitySystem = Okin->GetELAbilitySystem())
		{
			AbilitySystem->ChangeResource(Attacker == Okin ? OkinRules_AF::OwnHitAuthority : OkinRules_AF::AllyHitAuthority);
		}
		if (Okin->HasGameplayTag(GameplayTags_AF::StateAwakeningRiftCommand)
			&& FVector::Dist2D(Target->GetActorLocation(), Okin->GetActorLocation()) <= OkinRules_AF::RiftRadius)
		{
			Okin->StoredStrike = FMath::Min(Okin->StoredStrike + HealthRemoved * OkinRules_AF::RiftShare, OkinRules_AF::MaxStoredStrike);
		}
	}
}

void AOkinCharacter_AF::StartRiftCommand(float Seconds)
{
	if (!HasAuthority())
	{
		return;
	}
	StoredStrike = 0.0f;

	// Without a mark the order falls on the nearest enemy in the zone.
	if (!GetMark())
	{
		AActor* Nearest = nullptr;
		float NearestDistance = OkinRules_AF::RiftRadius;
		for (TActorIterator<AEnemyCharacter_AF> It(GetWorld()); It; ++It)
		{
			const float Distance = FVector::Dist2D(It->GetActorLocation(), GetActorLocation());
			if (It->IsAlive() && !It->IsDecoy() && Distance <= NearestDistance)
			{
				Nearest = *It;
				NearestDistance = Distance;
			}
		}
		SetMark(Nearest, Seconds + 0.5f);
	}

	const FTransform Transform(FRotator::ZeroRotator, GetActorLocation());
	if (AOkinField_AF* Field = GetWorld()->SpawnActorDeferred<AOkinField_AF>(AOkinField_AF::StaticClass(), Transform, this))
	{
		Field->Okin = this;
		Field->Radius = OkinRules_AF::RiftRadius;
		Field->Seconds = Seconds;
		Field->bRift = true;
		Field->FinishSpawning(Transform);
		RiftField = Field;
	}
}

void AOkinCharacter_AF::ReleaseRiftStrike()
{
	if (!HasAuthority() || !AbilitySystem)
	{
		return;
	}
	AbilitySystem->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(GameplayTags_AF::StateAwakeningRiftCommand));
	if (AOkinField_AF* Field = RiftField.Get())
	{
		Field->Destroy();
	}
	RiftField = nullptr;

	// Taken out first: the strike must not feed itself.
	const float Strike = StoredStrike;
	StoredStrike = 0.0f;
	if (AActor* Target = GetMark())
	{
		if (Strike > 0.0f)
		{
			ALancerLine_AF::DealHeroDamage(this, Target, Strike, Strike);
		}
	}
}

void AOkinCharacter_AF::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AOkinCharacter_AF, Mark);
}

TArray<FString> AOkinCharacter_AF::GetControlsHint() const
{
	return {
		FString(TEXT("WASD|")) + NSLOCTEXT("AfterformControls", "MoveJog", "Move (jog)").ToString(),
		FString(TEXT("Shift|")) + NSLOCTEXT("AfterformControls", "HoldToRun", "Hold to run").ToString(),
		FString(TEXT("N|")) + NSLOCTEXT("AfterformControls", "WalkOnOff", "Walk on / off").ToString(),
		FString(TEXT("Space|")) + NSLOCTEXT("AfterformControls", "JumpClimbABoxOrFence", "Jump, climb a box or fence").ToString(),
		FString(TEXT("LMB|")) + NSLOCTEXT("AfterformControls", "ToriaTwoPunchesAndAPalm", "Toria: two punches and a palm").ToString(),
		FString(TEXT("Hold LMB|")) + NSLOCTEXT("AfterformControls", "LeaderSGripPullAndMarkAnEnemy", "Leader's Grip: pull and mark an enemy").ToString(),
		FString(TEXT("RMB|")) + NSLOCTEXT("AfterformControls", "GuardWithToria", "Guard with Toria").ToString(),
		FString(TEXT("Q|")) + NSLOCTEXT("AfterformControls", "CommandDashRushAtTheEnemy", "Command Dash: rush at the enemy").ToString(),
		FString(TEXT("X|")) + NSLOCTEXT("AfterformControls", "PointingArmProtectTheTeam", "Pointing Arm: protect the team").ToString(),
		FString(TEXT("C|")) + NSLOCTEXT("AfterformControls", "RiftPalmSpendAuthorityOnTheMark", "Rift Palm: spend Authority on the mark").ToString(),
		FString(TEXT("Z|")) + NSLOCTEXT("AfterformControls", "AwakeningRiftCommandAgainStrike", "Awakening: Rift Command (again: strike)").ToString(),
		FString(TEXT("MMB|")) + NSLOCTEXT("AfterformControls", "PingAPlaceOrAnEnemy", "Ping a place or an enemy").ToString(),
		FString(TEXT("F|")) + NSLOCTEXT("AfterformControls", "InteractRestoreAllySwitchHero", "Interact, restore ally, switch hero").ToString(),
	};
}
