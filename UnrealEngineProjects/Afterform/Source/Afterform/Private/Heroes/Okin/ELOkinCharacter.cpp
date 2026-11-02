#include "Heroes/Okin/ELOkinCharacter.h"

#include "Heroes/ELHeroDodges.h"
#include "AbilitySystem/Abilities/ELAbilityMovement.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Characters/ELEnemyCharacter.h"
#include "Core/ELGameplayTags.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Heroes/Okin/ELOkinAbilities.h"
#include "Heroes/Okin/ELOkinSkills.h"
#include "Net/UnrealNetwork.h"
#include "World/ELLancerLine.h"
#include "World/ELOkinGear.h"

namespace ELOkinRules
{
	/** Authority for a hit on the mark: his own, an ally's. */
	static constexpr float OwnHitAuthority = 6.0f;
	static constexpr float AllyHitAuthority = 8.0f;

	/** Rift Command: its reach (cm), the share of damage it gathers, the most the shared strike can hold. */
	static constexpr float RiftRadius = 1400.0f;
	static constexpr float RiftShare = 0.3f;
	static constexpr float MaxStoredStrike = 150.0f;
}

AELOkinCharacter::AELOkinCharacter()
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
	auto AddDefault = [this](TSubclassOf<UELGameplayAbility> AbilityClass, const FGameplayTag& InputTag)
	{
		FELAbilitySetAbility Entry;
		Entry.Ability = AbilityClass;
		Entry.InputTag = InputTag;
		DefaultAbilities.Add(Entry);
	};
	AddDefault(UELAbilityJump::StaticClass(), ELGameplayTags::InputTagJump);
	AddDefault(UELAbilityMantle::StaticClass(), ELGameplayTags::InputTagJump);
	AddDefault(UELAbilityOkinDodge::StaticClass(), ELGameplayTags::InputTagAbilityOne);
	AddDefault(UELAbilityOkinToria::StaticClass(), ELGameplayTags::InputTagAttackPrimary);
	AddDefault(UELAbilityOkinGrip::StaticClass(), ELGameplayTags::InputTagAttackHeavy);
	AddDefault(UELAbilityOkinGuard::StaticClass(), ELGameplayTags::InputTagAttackSecondary);
	AddDefault(UELAbilityOkinAuthority::StaticClass(), FGameplayTag());
	// Active abilities (Q, X), the special action (C) and the Awakening (Z): prototype kit of GDD 18.27.
	AddDefault(UELAbilityOkinDash::StaticClass(), ELGameplayTags::InputTagAbilityTwo);
	AddDefault(UELAbilityOkinPoint::StaticClass(), ELGameplayTags::InputTagAbilityThree);
	AddDefault(UELAbilityOkinPalm::StaticClass(), ELGameplayTags::InputTagSpecial);
	AddDefault(UELAbilityOkinRiftCommand::StaticClass(), ELGameplayTags::InputTagUltimate);
}

AActor* AELOkinCharacter::GetMark() const
{
	const AELCharacterBase* Target = Cast<AELCharacterBase>(Mark.Get());
	return Target && Target->IsAlive() && Target->HasGameplayTag(ELGameplayTags::StateToriaMark) ? Mark.Get() : nullptr;
}

void AELOkinCharacter::SetMark(AActor* Enemy, float Seconds)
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
	if (UELAbilitySystemComponent* TargetSystem = Cast<UELAbilitySystemComponent>(UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Enemy)))
	{
		TargetSystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateToriaMark), Seconds, true);
	}
}

void AELOkinCharacter::ClearMark()
{
	if (Mark)
	{
		if (UAbilitySystemComponent* OldSystem = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Mark))
		{
			OldSystem->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(ELGameplayTags::StateToriaMark));
		}
	}
	Mark = nullptr;
}

void AELOkinCharacter::NoteHitOnMark(AActor* Target, AActor* Attacker, float HealthRemoved)
{
	if (!Target)
	{
		return;
	}
	for (TActorIterator<AELOkinCharacter> It(Target->GetWorld()); It; ++It)
	{
		AELOkinCharacter* Okin = *It;
		if (Okin->Mark != Target)
		{
			continue;
		}
		if (UELAbilitySystemComponent* AbilitySystem = Okin->GetELAbilitySystem())
		{
			AbilitySystem->ChangeResource(Attacker == Okin ? ELOkinRules::OwnHitAuthority : ELOkinRules::AllyHitAuthority);
		}
		if (Okin->HasGameplayTag(ELGameplayTags::StateAwakeningRiftCommand)
			&& FVector::Dist2D(Target->GetActorLocation(), Okin->GetActorLocation()) <= ELOkinRules::RiftRadius)
		{
			Okin->StoredStrike = FMath::Min(Okin->StoredStrike + HealthRemoved * ELOkinRules::RiftShare, ELOkinRules::MaxStoredStrike);
		}
	}
}

void AELOkinCharacter::StartRiftCommand(float Seconds)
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
		float NearestDistance = ELOkinRules::RiftRadius;
		for (TActorIterator<AELEnemyCharacter> It(GetWorld()); It; ++It)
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
	if (AELOkinField* Field = GetWorld()->SpawnActorDeferred<AELOkinField>(AELOkinField::StaticClass(), Transform, this))
	{
		Field->Okin = this;
		Field->Radius = ELOkinRules::RiftRadius;
		Field->Seconds = Seconds;
		Field->bRift = true;
		Field->FinishSpawning(Transform);
		RiftField = Field;
	}
}

void AELOkinCharacter::ReleaseRiftStrike()
{
	if (!HasAuthority() || !AbilitySystem)
	{
		return;
	}
	AbilitySystem->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(ELGameplayTags::StateAwakeningRiftCommand));
	if (AELOkinField* Field = RiftField.Get())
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
			AELLancerLine::DealHeroDamage(this, Target, Strike, Strike);
		}
	}
}

void AELOkinCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AELOkinCharacter, Mark);
}

TArray<FString> AELOkinCharacter::GetControlsHint() const
{
	return {
		FString(TEXT("WASD|")) + NSLOCTEXT("AfterformControls", "MoveJog", "Move (jog)").ToString(),
		FString(TEXT("Shift|")) + NSLOCTEXT("AfterformControls", "HoldToRun", "Hold to run").ToString(),
		FString(TEXT("N|")) + NSLOCTEXT("AfterformControls", "WalkOnOff", "Walk on / off").ToString(),
		FString(TEXT("Space|")) + NSLOCTEXT("AfterformControls", "JumpClimbABoxOrFence", "Jump, climb a box or fence").ToString(),
		FString(TEXT("LMB|")) + NSLOCTEXT("AfterformControls", "ToriaTwoPunchesAndAPalm", "Toria: two punches and a palm").ToString(),
		FString(TEXT("Hold LMB|")) + NSLOCTEXT("AfterformControls", "LeaderSGripPullAndMarkAnEnemy", "Leader's Grip: pull and mark an enemy").ToString(),
		FString(TEXT("RMB|")) + NSLOCTEXT("AfterformControls", "GuardWithToria", "Guard with Toria").ToString(),
		FString(TEXT("E|")) + NSLOCTEXT("AfterformControls", "Dodge", "Dodge").ToString(),
		FString(TEXT("Q|")) + NSLOCTEXT("AfterformControls", "CommandDashRushAtTheEnemy", "Command Dash: rush at the enemy").ToString(),
		FString(TEXT("X|")) + NSLOCTEXT("AfterformControls", "PointingArmProtectTheTeam", "Pointing Arm: protect the team").ToString(),
		FString(TEXT("C|")) + NSLOCTEXT("AfterformControls", "RiftPalmSpendAuthorityOnTheMark", "Rift Palm: spend Authority on the mark").ToString(),
		FString(TEXT("Z|")) + NSLOCTEXT("AfterformControls", "AwakeningRiftCommandAgainStrike", "Awakening: Rift Command (again: strike)").ToString(),
		FString(TEXT("MMB|")) + NSLOCTEXT("AfterformControls", "PingAPlaceOrAnEnemy", "Ping a place or an enemy").ToString(),
		FString(TEXT("F|")) + NSLOCTEXT("AfterformControls", "InteractRestoreAllySwitchHero", "Interact, restore ally, switch hero").ToString(),
	};
}
