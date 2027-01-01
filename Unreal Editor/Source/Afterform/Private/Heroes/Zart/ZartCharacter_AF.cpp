#include "Heroes/Zart/ZartCharacter_AF.h"

#include "AbilitySystem/Abilities/AbilityMovement_AF.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Core/GameplayTags_AF.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Heroes/Zart/ZartAbilities_AF.h"
#include "Heroes/Zart/ZartSkills_AF.h"
#include "Net/UnrealNetwork.h"

AZartCharacter_AF::AZartCharacter_AF()
{
	BodyColor = FLinearColor(0.3f, 0.26f, 0.2f);
	DefaultHeroName = NSLOCTEXT("Afterform", "ZartName", "Zart");
	DefaultResourceName = NSLOCTEXT("Afterform", "ZartResource", "Pulse");
	DefaultResourceColor = FLinearColor(0.85f, 0.8f, 0.5f);

	DefaultAttributes.MaxHealth = 115.0f;
	DefaultAttributes.MaxPosture = 95.0f;
	DefaultAttributes.MaxResource = 5.0f;
	DefaultAttributes.StartResource = 0.0f;
	DefaultAttributes.BlockReduction = 0.6f;
	DefaultAttributes.MoveSpeed = 1620.0f;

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
	AddDefault(UAbilityZartMusta_AF::StaticClass(), GameplayTags_AF::InputTagAttackPrimary);
	AddDefault(UAbilityZartAnomaly_AF::StaticClass(), GameplayTags_AF::InputTagAttackHeavy);
	AddDefault(UAbilityZartGuard_AF::StaticClass(), GameplayTags_AF::InputTagAttackSecondary);
	AddDefault(UAbilityZartRefill_AF::StaticClass(), GameplayTags_AF::InputTagAbilityOne);
	AddDefault(UAbilityZartSmallAnomalies_AF::StaticClass(), GameplayTags_AF::InputTagSpecial);
	AddDefault(UAbilityZartEnhance_AF::StaticClass(), GameplayTags_AF::InputTagZartEnhance);
	AddDefault(UAbilityZartSummon_AF::StaticClass(), GameplayTags_AF::InputTagZartAwakening);
}

TArray<FString> AZartCharacter_AF::GetControlsHint() const
{
	return {
		FString(TEXT("WASD|")) + NSLOCTEXT("AfterformControls", "MoveJog", "Move (jog)").ToString(),
		FString(TEXT("Shift|")) + NSLOCTEXT("AfterformControls", "HoldToRun", "Hold to run").ToString(),
		FString(TEXT("N|")) + NSLOCTEXT("AfterformControls", "WalkOnOff", "Walk on / off").ToString(),
		FString(TEXT("Space|")) + NSLOCTEXT("AfterformControls", "JumpClimbABoxOrFence", "Jump, climb a box or fence").ToString(),
		FString(TEXT("LMB|")) + NSLOCTEXT("AfterformControls", "ZartMustaCombo", "Musta: three staff strikes").ToString(),
		FString(TEXT("Hold LMB|")) + NSLOCTEXT("AfterformControls", "ZartAnomalyShot", "Anomaly: spends one charge; a hit restores Pulse").ToString(),
		FString(TEXT("RMB|")) + NSLOCTEXT("AfterformControls", "Guard", "Guard").ToString(),
		FString(TEXT("E|")) + NSLOCTEXT("AfterformControls", "ZartRefillHint", "Charge Replenishment").ToString(),
		FString(TEXT("C|")) + NSLOCTEXT("AfterformControls", "ZartSmallAnomaliesHint", "Small Anomalies: return and restore health").ToString(),
		FString(TEXT("Mouse 4|")) + NSLOCTEXT("AfterformControls", "ZartEnhanceHint", "Hold with E or C: enhanced ability (uses Pulse)").ToString(),
		FString(TEXT("R|")) + NSLOCTEXT("AfterformControls", "ZartSummonHint", "Awakening: Summon Anomalies").ToString(),
		FString(TEXT("MMB|")) + NSLOCTEXT("AfterformControls", "PingAPlaceOrAnEnemy", "Ping a place or an enemy").ToString(),
		FString(TEXT("F|")) + NSLOCTEXT("AfterformControls", "InteractRestoreAllySwitchHero", "Interact, restore ally, switch hero").ToString(),
	};
}

bool AZartCharacter_AF::SpendAnomalyCharge()
{
	if (!HasAuthority() || AnomalyCharges <= 0)
	{
		return false;
	}
	--AnomalyCharges;
	return true;
}

void AZartCharacter_AF::RefillAnomalyCharges()
{
	if (HasAuthority())
	{
		AnomalyCharges = 3;
	}
}

void AZartCharacter_AF::PrepareEnhancedAnomaly()
{
	if (HasAuthority())
	{
		bEnhancedAnomalyPrepared = true;
	}
}

bool AZartCharacter_AF::TakeEnhancedAnomaly()
{
	if (!HasAuthority() || !bEnhancedAnomalyPrepared)
	{
		return false;
	}
	bEnhancedAnomalyPrepared = false;
	return true;
}

void AZartCharacter_AF::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateAnomalyBlessing();
}

void AZartCharacter_AF::UpdateAnomalyBlessing()
{
	UAbilitySystemComponent_AF* ZartAbilitySystem = GetELAbilitySystem();
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	const bool bBlessed = ZartAbilitySystem && ZartAbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateAnomalyBlessing);
	if (bBlessed == bAnomalyBlessingApplied || !Movement)
	{
		return;
	}
	if (bBlessed)
	{
		Movement->JumpZVelocity *= 1.25f;
		Movement->GravityScale *= 0.7f;
	}
	else
	{
		Movement->JumpZVelocity /= 1.25f;
		Movement->GravityScale /= 0.7f;
	}
	bAnomalyBlessingApplied = bBlessed;
}

void AZartCharacter_AF::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AZartCharacter_AF, AnomalyCharges);
	DOREPLIFETIME(AZartCharacter_AF, bEnhancedAnomalyPrepared);
}
