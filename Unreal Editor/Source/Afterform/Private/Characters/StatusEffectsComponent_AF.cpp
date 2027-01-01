#include "Characters/StatusEffectsComponent_AF.h"

#include "Abilities/GameplayAbility.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "AbilitySystem/Effects/GameplayEffects_AF.h"
#include "Characters/CharacterBase_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayEffect.h"
#include "Core/GameplayTags_AF.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"

namespace StatusRules_AF
{
	/** Seconds between damage ticks: fire burns fast, poison slowly. */
	static constexpr float BurningTickInterval = 0.5f;
	static constexpr float PoisonTickInterval = 1.0f;

	/** Burning + Poison: poison ticks 25% more often (sheet Interactions, Poison x Burning). */
	static constexpr float PoisonTickSpeedWithFire = 0.75f;

	/** Weakening + Poison: poison builds up 10% faster (Poison x Weakening). */
	static constexpr float PoisonBuildupWhenWeakened = 1.1f;

	/** All damage over time together may not exceed the strongest one times this (sheet Rules, Damage cap). */
	static constexpr float DamageOverTimeCap = 1.35f;

	/** Healing can be reduced by at most 55% in total (sheet Rules, Penalty cap). */
	static constexpr float MinHealingMultiplier = 0.45f;

	/** Cooldowns of the special rules, in seconds. */
	static constexpr float PoisonRefreshCooldown = 5.0f;
	static constexpr float BurningRollCooldown = 2.0f;
	static constexpr float BurningDashTickCooldown = 2.0f;
	static constexpr float BurningSpreadCooldown = 3.0f;

	/** Bleeding: seconds between active damage ticks while the character is active. */
	static constexpr float BleedingTickInterval = 0.5f;

	/** Bleeding III: damage of a wound burst (a dash or a hit taken), at most once per 2 s (sheet Tiers). */
	static constexpr float BleedingBurstDamage = 8.0f;
	static constexpr float BleedingBurstCooldown = 2.0f;

	/** Bleeding I-II: a dash or a hit taken adds one active tick, at most this often. */
	static constexpr float BleedingEventCooldown = 0.5f;

	/** Bleeding: seconds of calm (no running, dashing, attacking) that lower it by one tier; never below tier I. */
	static constexpr float BleedingCalmTime = 3.0f;

	/** Moving faster than this part of the normal running speed counts as running for Bleeding (walking is calm). */
	static constexpr float BleedingActiveSpeedFraction = 0.6f;

	/** Bleeding + Poison: open wounds take 20% more poison buildup (sheet Interactions). */
	static constexpr float PoisonBuildupWhenBleeding = 1.2f;

	/** Shock: seconds between jolts and how long a jolt stops actions from starting, by tier (I, II, III). */
	static constexpr float ShockJoltInterval[] = { 2.0f, 1.5f, 1.5f };
	static constexpr float ShockJoltDuration[] = { 0.15f, 0.25f, 0.25f };

	/** Shock II+: chance of a jolt to interrupt a heavy attack or a drawn shot being prepared. */
	static constexpr float ShockInterruptChance = 0.35f;

	/** Shock III: stun length (bosses: a short stagger instead), immunity after it, and how long cooldowns stay slower. */
	static constexpr float ShockStunDuration = 1.0f;
	static constexpr float ShockBossStaggerDuration = 0.3f;
	static constexpr float ShockStunImmunity = 3.0f;
	static constexpr float ShockDrainDuration = 10.0f;

	/** After a Shock stun cooldowns last this much longer (sheet Rules: cooldown penalty cap 30%). */
	static constexpr float ShockCooldownMultiplier = 1.3f;

	/** Shock: personal resource gains -10% at any tier. */
	static constexpr float ShockResourceMultiplier = 0.9f;

	/** Shock interruption x Bleeding (once per 2 s) and x Poison (once per 3 s): one extra tick. */
	static constexpr float ShockBleedCooldown = 2.0f;
	static constexpr float ShockPoisonCooldown = 3.0f;

	/** Distortion: how far a dodge veers off course (degrees) and how late an ability starts (seconds), by tier 0..3. */
	static constexpr float DistortionDodgeVeer[] = { 0.0f, 20.0f, 30.0f, 45.0f };
	static constexpr float DistortionInputDelay[] = { 0.0f, 0.0f, 0.2f, 0.35f };

	/** Buildup needed per tier. */
	static constexpr float BuildupPerTier = 100.0f;
	static constexpr float MaxBuildup = 300.0f;
}

UStatusEffectsComponent_AF::UStatusEffectsComponent_AF()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicatedByDefault(true);

	const int32 Count = GetHandledEffects().Num();
	Buildup.Init(0.0f, Count);
	LastBuildupTime.Init(-100.0f, Count);
	TickTimer.Init(0.0f, Count);
	LastRefreshTime.Init(-100.0f, Count);
}

const TArray<EStatusEffect_AF>& UStatusEffectsComponent_AF::GetHandledEffects()
{
	static const TArray<EStatusEffect_AF> Effects = { EStatusEffect_AF::Burning, EStatusEffect_AF::Poison, EStatusEffect_AF::Weakening, EStatusEffect_AF::Bleeding, EStatusEffect_AF::Shock, EStatusEffect_AF::Distortion };
	return Effects;
}

int32 UStatusEffectsComponent_AF::IndexOf(EStatusEffect_AF Effect)
{
	return GetHandledEffects().IndexOfByKey(Effect);
}

FGameplayTag UStatusEffectsComponent_AF::GetTierTag(EStatusEffect_AF Effect, int32 Tier)
{
	using namespace GameplayTags_AF;
	switch (Effect)
	{
	case EStatusEffect_AF::Burning:
		return Tier >= 3 ? StatusBurningTier3 : Tier == 2 ? StatusBurningTier2 : Tier == 1 ? StatusBurningTier1 : StatusBurning;
	case EStatusEffect_AF::Poison:
		return Tier >= 3 ? StatusPoisonTier3 : Tier == 2 ? StatusPoisonTier2 : Tier == 1 ? StatusPoisonTier1 : StatusPoison;
	case EStatusEffect_AF::Weakening:
		return Tier >= 3 ? StatusWeakeningTier3 : Tier == 2 ? StatusWeakeningTier2 : Tier == 1 ? StatusWeakeningTier1 : StatusWeakening;
	case EStatusEffect_AF::Bleeding:
		return Tier >= 3 ? StatusBleedingTier3 : Tier == 2 ? StatusBleedingTier2 : Tier == 1 ? StatusBleedingTier1 : StatusBleeding;
	case EStatusEffect_AF::Shock:
		return Tier >= 3 ? StatusShockTier3 : Tier == 2 ? StatusShockTier2 : Tier == 1 ? StatusShockTier1 : StatusShock;
	case EStatusEffect_AF::Distortion:
		return Tier >= 3 ? StatusDistortionTier3 : Tier == 2 ? StatusDistortionTier2 : Tier == 1 ? StatusDistortionTier1 : StatusDistortion;
	default:
		return FGameplayTag();
	}
}

FStatusTierInfo_AF UStatusEffectsComponent_AF::GetTierInfo(EStatusEffect_AF Effect, int32 Tier)
{
	// Durations come from the design table (sheet Tiers). Damage per second is the prototype tuning of
	// "small / medium / strong" damage over time, sized for heroes with 90-120 health.
	static const FStatusTierInfo_AF Burning[] = { { 6.0f, 3.0f }, { 8.0f, 5.0f }, { 10.0f, 7.0f } };
	static const FStatusTierInfo_AF Poison[] = { { 8.0f, 1.5f }, { 10.0f, 2.5f }, { 12.0f, 4.0f } };
	static const FStatusTierInfo_AF Weakening[] = { { 12.0f, 0.0f }, { 14.0f, 0.0f }, { 16.0f, 0.0f } };
	// Bleeding: damage per second only while active (tier I is the table's "active ticks x0.5").
	static const FStatusTierInfo_AF Bleeding[] = { { 10.0f, 1.5f }, { 12.0f, 3.0f }, { 14.0f, 4.5f } };
	// Shock does no damage over time: it breaks the tempo (jolts, interruptions, a stun).
	static const FStatusTierInfo_AF Shock[] = { { 6.0f, 0.0f }, { 8.0f, 0.0f }, { 10.0f, 0.0f } };
	// Distortion does no damage either: it bends dodges, delays actions and fractures perception (GDD 15.3).
	static const FStatusTierInfo_AF Distortion[] = { { 6.0f, 0.0f }, { 8.0f, 0.0f }, { 10.0f, 0.0f } };

	const int32 Index = FMath::Clamp(Tier, 1, 3) - 1;
	switch (Effect)
	{
	case EStatusEffect_AF::Burning:
		return Burning[Index];
	case EStatusEffect_AF::Poison:
		return Poison[Index];
	case EStatusEffect_AF::Weakening:
		return Weakening[Index];
	case EStatusEffect_AF::Bleeding:
		return Bleeding[Index];
	case EStatusEffect_AF::Shock:
		return Shock[Index];
	case EStatusEffect_AF::Distortion:
		return Distortion[Index];
	default:
		return FStatusTierInfo_AF();
	}
}

float UStatusEffectsComponent_AF::GetDodgeVeer(const UAbilitySystemComponent* AbilitySystem)
{
	return GetDodgeVeerForTier(GetTier(AbilitySystem, EStatusEffect_AF::Distortion));
}

float UStatusEffectsComponent_AF::GetInputDelay(const UAbilitySystemComponent* AbilitySystem)
{
	return GetInputDelayForTier(GetTier(AbilitySystem, EStatusEffect_AF::Distortion));
}

float UStatusEffectsComponent_AF::GetDodgeVeerForTier(int32 Tier)
{
	return StatusRules_AF::DistortionDodgeVeer[FMath::Clamp(Tier, 0, 3)];
}

float UStatusEffectsComponent_AF::GetInputDelayForTier(int32 Tier)
{
	return StatusRules_AF::DistortionInputDelay[FMath::Clamp(Tier, 0, 3)];
}

int32 UStatusEffectsComponent_AF::GetTier(const UAbilitySystemComponent* AbilitySystem, EStatusEffect_AF Effect)
{
	if (!AbilitySystem)
	{
		return 0;
	}
	for (int32 Tier = 3; Tier >= 1; --Tier)
	{
		if (AbilitySystem->HasMatchingGameplayTag(GetTierTag(Effect, Tier)))
		{
			return Tier;
		}
	}
	return 0;
}

float UStatusEffectsComponent_AF::GetOutgoingDamageMultiplier(const UAbilitySystemComponent* AbilitySystem)
{
	return GetWeakeningDamageMultiplierForTier(GetTier(AbilitySystem, EStatusEffect_AF::Weakening));
}

float UStatusEffectsComponent_AF::GetWeakeningDamageMultiplierForTier(int32 Tier)
{
	static constexpr float Multipliers[] = { 1.0f, 0.85f, 0.75f, 0.65f };
	return Multipliers[FMath::Clamp(Tier, 0, 3)];
}

float UStatusEffectsComponent_AF::GetIncomingDamageMultiplier(const UAbilitySystemComponent* AbilitySystem, bool bFire)
{
	static const float Multipliers[] = { 1.0f, 1.0f, 1.1f, 1.2f };
	const int32 WeakeningTier = GetTier(AbilitySystem, EStatusEffect_AF::Weakening);
	float Multiplier = Multipliers[WeakeningTier];
	if (bFire && WeakeningTier > 0)
	{
		// Burning x Weakening: fire finds a weakened target, through the shared vulnerability cap of +25%.
		Multiplier = FMath::Min(Multiplier + 0.1f, 1.25f);
	}
	return Multiplier;
}

float UStatusEffectsComponent_AF::GetHealingMultiplier(const UAbilitySystemComponent* AbilitySystem)
{
	static const float PoisonMultipliers[] = { 1.0f, 0.85f, 0.7f, 0.5f };
	float Multiplier = PoisonMultipliers[GetTier(AbilitySystem, EStatusEffect_AF::Poison)];
	if (GetTier(AbilitySystem, EStatusEffect_AF::Weakening) >= 3)
	{
		Multiplier *= 0.8f;
	}
	// Bleeding II: -20%, III: -35%; all healing penalties share the cap below.
	static const float BleedingMultipliers[] = { 1.0f, 1.0f, 0.8f, 0.65f };
	Multiplier *= BleedingMultipliers[GetTier(AbilitySystem, EStatusEffect_AF::Bleeding)];
	return FMath::Max(Multiplier, StatusRules_AF::MinHealingMultiplier);
}

float UStatusEffectsComponent_AF::GetResourceGainMultiplier(const UAbilitySystemComponent* AbilitySystem)
{
	const float PoisonMultiplier = GetTier(AbilitySystem, EStatusEffect_AF::Poison) >= 2 ? 0.85f : 1.0f;
	const float ShockMultiplier = GetTier(AbilitySystem, EStatusEffect_AF::Shock) > 0 ? StatusRules_AF::ShockResourceMultiplier : 1.0f;
	return PoisonMultiplier * ShockMultiplier;
}

float UStatusEffectsComponent_AF::GetCooldownMultiplier(const UAbilitySystemComponent* AbilitySystem)
{
	return AbilitySystem && AbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateShockDrain) ? StatusRules_AF::ShockCooldownMultiplier : 1.0f;
}

UAbilitySystemComponent* UStatusEffectsComponent_AF::GetOwnerAbilitySystem() const
{
	const ACharacterBase_AF* Character = Cast<ACharacterBase_AF>(GetOwner());
	return Character ? Character->GetAbilitySystemComponent() : nullptr;
}

int32 UStatusEffectsComponent_AF::GetEffectTier(EStatusEffect_AF Effect) const
{
	return GetTier(GetOwnerAbilitySystem(), Effect);
}

float UStatusEffectsComponent_AF::GetBuildup(EStatusEffect_AF Effect) const
{
	const int32 Index = IndexOf(Effect);
	return Buildup.IsValidIndex(Index) ? Buildup[Index] : 0.0f;
}

bool UStatusEffectsComponent_AF::HasSynergy(EStatusEffect_AF Effect) const
{
	if (GetEffectTier(Effect) == 0)
	{
		return false;
	}
	switch (Effect)
	{
	case EStatusEffect_AF::Poison:
		return GetEffectTier(EStatusEffect_AF::Burning) > 0 || GetEffectTier(EStatusEffect_AF::Weakening) > 0 || GetEffectTier(EStatusEffect_AF::Bleeding) > 0
			|| GetEffectTier(EStatusEffect_AF::Shock) > 0;
	case EStatusEffect_AF::Burning:
		return GetEffectTier(EStatusEffect_AF::Weakening) > 0;
	case EStatusEffect_AF::Bleeding:
		return GetEffectTier(EStatusEffect_AF::Poison) > 0 || GetEffectTier(EStatusEffect_AF::Shock) > 0;
	default:
		return false;
	}
}

void UStatusEffectsComponent_AF::AddBuildup(EStatusEffect_AF Effect, float Amount, AActor* Source)
{
	const int32 Index = IndexOf(Effect);
	const ACharacterBase_AF* Character = Cast<ACharacterBase_AF>(GetOwner());
	if (Index == INDEX_NONE || Amount <= 0.0f || !Character || !Character->HasAuthority() || !Character->IsAlive() || !GetOwnerAbilitySystem())
	{
		return;
	}
	// Invulnerable (debug god mode, a sealed boss): no effect builds up either.
	if (GetOwnerAbilitySystem()->HasMatchingGameplayTag(GameplayTags_AF::StateInvulnerable))
	{
		return;
	}

	// Prayer Veil keeps out the effect it took off; Okin's raised arm keeps the team in one world.
	if ((Effect == VeiledEffect && GetWorld()->GetTimeSeconds() < VeiledUntil)
		|| (Effect == EStatusEffect_AF::Distortion && GetOwnerAbilitySystem()->HasMatchingGameplayTag(GameplayTags_AF::StateArmCover))
		|| ((Effect == EStatusEffect_AF::Weakening || Effect == EStatusEffect_AF::Distortion)
			&& GetOwnerAbilitySystem()->HasMatchingGameplayTag(GameplayTags_AF::StateAnomalyBlessing)))
	{
		return;
	}

	// Inside Zart's seal negative effects build up half as fast.
	if (GetOwnerAbilitySystem()->HasMatchingGameplayTag(GameplayTags_AF::StateSealed))
	{
		Amount *= 0.5f;
	}

	// Frida: guarding with Vela, on the trail of her lamp, inside the Sanctuary of the Last Bell.
	if (GetOwnerAbilitySystem()->HasMatchingGameplayTag(GameplayTags_AF::StateVeilGuard))
	{
		Amount *= 0.5f;
	}
	if (GetOwnerAbilitySystem()->HasMatchingGameplayTag(GameplayTags_AF::StateLampTrail))
	{
		Amount *= 0.5f;
	}
	if (GetOwnerAbilitySystem()->HasMatchingGameplayTag(GameplayTags_AF::StateSanctuary))
	{
		Amount *= 0.3f;
	}

	if (Effect == EStatusEffect_AF::Poison && GetEffectTier(EStatusEffect_AF::Weakening) > 0)
	{
		Amount *= StatusRules_AF::PoisonBuildupWhenWeakened;
	}
	if (Effect == EStatusEffect_AF::Poison && GetEffectTier(EStatusEffect_AF::Bleeding) > 0)
	{
		Amount *= StatusRules_AF::PoisonBuildupWhenBleeding;
	}
	if (bBossRules)
	{
		Amount *= 0.5f;
	}
	if (Effect == EStatusEffect_AF::Weakening && Source && Source != GetOwner())
	{
		WeakeningSources.AddUnique(Source);
	}

	Buildup[Index] = FMath::Min(Buildup[Index] + Amount, StatusRules_AF::MaxBuildup);
	LastBuildupTime[Index] = GetWorld()->GetTimeSeconds();

	const int32 ReachedTier = FMath::FloorToInt(Buildup[Index] / StatusRules_AF::BuildupPerTier);
	const int32 CurrentTier = GetEffectTier(Effect);
	if (ReachedTier > CurrentTier)
	{
		// A higher tier: stronger effect with its own duration.
		SetTier(Effect, ReachedTier, false);
		if (Effect == EStatusEffect_AF::Shock && ReachedTier >= 3)
		{
			ShockStun();
		}
	}
	else if (CurrentTier > 0 && ReachedTier > 0)
	{
		// Same or lower tier: only the duration is refreshed (Poison III not more often than every 5 s;
		// zones add buildup every frame, so any refresh waits at least half a second).
		const float Now = GetWorld()->GetTimeSeconds();
		if (Now - LastRefreshTime[Index] < 0.5f)
		{
			return;
		}
		LastRefreshTime[Index] = Now;
		if (Effect == EStatusEffect_AF::Poison && CurrentTier >= 3)
		{
			if (Now - LastPoisonRefreshTime < StatusRules_AF::PoisonRefreshCooldown)
			{
				return;
			}
			LastPoisonRefreshTime = Now;
		}
		SetTier(Effect, CurrentTier, true);
	}
}

void UStatusEffectsComponent_AF::SetTier(EStatusEffect_AF Effect, int32 Tier, bool bRefreshOnly)
{
	UAbilitySystemComponent_AF* AbilitySystem = Cast<UAbilitySystemComponent_AF>(GetOwnerAbilitySystem());
	if (!AbilitySystem)
	{
		return;
	}

	// Only one tier of an effect at a time.
	FGameplayTagContainer OtherTiers;
	for (int32 Other = 1; Other <= 3; ++Other)
	{
		if (Other != Tier)
		{
			OtherTiers.AddTag(GetTierTag(Effect, Other));
		}
	}
	AbilitySystem->RemoveActiveEffectsWithGrantedTags(OtherTiers);

	if (Tier > 0)
	{
		AbilitySystem->ApplyTimedTags(FGameplayTagContainer(GetTierTag(Effect, Tier)), GetTierInfo(Effect, Tier).Duration, true);
	}
	else
	{
		AbilitySystem->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(GetTierTag(Effect, 1)));
	}

	if (!bRefreshOnly)
	{
		const int32 Index = IndexOf(Effect);
		if (TickTimer.IsValidIndex(Index))
		{
			TickTimer[Index] = 0.0f;
		}
	}
}

void UStatusEffectsComponent_AF::ClearEffect(EStatusEffect_AF Effect)
{
	const int32 Index = IndexOf(Effect);
	if (Index == INDEX_NONE || !GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	Buildup[Index] = 0.0f;
	SetTier(Effect, 0, false);
	if (Effect == EStatusEffect_AF::Weakening)
	{
		WeakeningSources.Reset();
	}
}

void UStatusEffectsComponent_AF::ReduceBuildup(EStatusEffect_AF Effect, float Amount)
{
	const int32 Index = IndexOf(Effect);
	if (Index == INDEX_NONE || Amount <= 0.0f || !GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	Buildup[Index] = FMath::Max(0.0f, Buildup[Index] - Amount);

	// The tier follows the drained buildup down (never up: draining does not refresh anything).
	const int32 CurrentTier = GetEffectTier(Effect);
	const int32 RemainingTier = FMath::FloorToInt(Buildup[Index] / StatusRules_AF::BuildupPerTier);
	if (RemainingTier < CurrentTier)
	{
		SetTier(Effect, RemainingTier, false);
	}
}

void UStatusEffectsComponent_AF::ReduceAllBuildup(float Amount)
{
	for (const EStatusEffect_AF Effect : GetHandledEffects())
	{
		ReduceBuildup(Effect, Amount);
	}
}

int32 UStatusEffectsComponent_AF::LowerEffect(EStatusEffect_AF Effect, int32 Levels)
{
	const int32 Index = IndexOf(Effect);
	const int32 Tier = GetEffectTier(Effect);
	if (Index == INDEX_NONE || Tier <= 0 || Levels <= 0 || !GetOwner() || !GetOwner()->HasAuthority())
	{
		return 0;
	}
	const int32 NewTier = FMath::Max(Tier - Levels, 0);
	if (NewTier == 0)
	{
		ClearEffect(Effect);
	}
	else
	{
		Buildup[Index] = NewTier * StatusRules_AF::BuildupPerTier;
		SetTier(Effect, NewTier, false);
	}
	LastCleansed = Effect;
	bHasLastCleansed = true;
	return Tier - NewTier;
}

bool UStatusEffectsComponent_AF::FindStrongestEffect(EStatusEffect_AF& OutEffect) const
{
	int32 Best = 0;
	for (const EStatusEffect_AF Effect : GetHandledEffects())
	{
		const int32 Tier = GetEffectTier(Effect);
		if (Tier > Best)
		{
			Best = Tier;
			OutEffect = Effect;
		}
	}
	return Best > 0;
}

void UStatusEffectsComponent_AF::HoldEffect(EStatusEffect_AF Effect, int32 Tier)
{
	const int32 Index = IndexOf(Effect);
	if (Index == INDEX_NONE || Tier <= 0 || !GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	Buildup[Index] = FMath::Clamp(Tier, 1, 3) * StatusRules_AF::BuildupPerTier;
	SetTier(Effect, FMath::Clamp(Tier, 1, 3), false);
}

void UStatusEffectsComponent_AF::ProtectFromLastCleansed(float Seconds)
{
	if (bHasLastCleansed && GetWorld())
	{
		VeiledEffect = LastCleansed;
		VeiledUntil = GetWorld()->GetTimeSeconds() + Seconds;
	}
}

bool UStatusEffectsComponent_AF::IsPreparingHeavyAttack() const
{
	const ACharacterBase_AF* Character = Cast<ACharacterBase_AF>(GetOwner());
	if (!Character)
	{
		return false;
	}
	if (Character->HasGameplayTag(GameplayTags_AF::StateDrawing))
	{
		return true;
	}
	const UAbilitySystemComponent* AbilitySystem = GetOwnerAbilitySystem();
	if (!AbilitySystem)
	{
		return false;
	}
	for (const FGameplayAbilitySpec& Spec : AbilitySystem->GetActivatableAbilities())
	{
		if (Spec.IsActive() && Spec.Ability && Spec.Ability->GetAssetTags().HasTag(GameplayTags_AF::AbilityAttackHeavy))
		{
			return true;
		}
	}
	return false;
}

void UStatusEffectsComponent_AF::ShockJolt(int32 Tier)
{
	UAbilitySystemComponent_AF* AbilitySystem = Cast<UAbilitySystemComponent_AF>(GetOwnerAbilitySystem());
	if (!AbilitySystem || Tier <= 0 || AbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateStandFirst))
	{
		return;
	}

	// A jolt: for a fraction of a second nothing can start (abilities are blocked by State.Jolted).
	AbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateJolted), StatusRules_AF::ShockJoltDuration[FMath::Clamp(Tier, 1, 3) - 1], true);

	// Shock II+: the jolt may break a heavy attack or a drawn shot (bosses: never, their attacks are not interrupted).
	if (Tier >= 2 && !bBossRules && IsPreparingHeavyAttack() && FMath::FRand() < StatusRules_AF::ShockInterruptChance)
	{
		FGameplayTagContainer Interrupted;
		Interrupted.AddTag(GameplayTags_AF::AbilityAttackHeavy);
		AbilitySystem->CancelAbilities(&Interrupted);
		OnShockInterrupt();
	}
}

void UStatusEffectsComponent_AF::ShockStun()
{
	UAbilitySystemComponent_AF* AbilitySystem = Cast<UAbilitySystemComponent_AF>(GetOwnerAbilitySystem());
	if (!AbilitySystem || AbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateShockImmune) || AbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateStandFirst))
	{
		return;
	}

	// Shock III: a short electric stun - what the character was doing is interrupted (bosses: only a short stagger).
	FGameplayTagContainer Interrupted;
	Interrupted.AddTag(GameplayTags_AF::AbilityAttackLight);
	Interrupted.AddTag(GameplayTags_AF::AbilityAttackHeavy);
	Interrupted.AddTag(GameplayTags_AF::AbilityBlock);
	Interrupted.AddTag(GameplayTags_AF::AbilityAim);
	Interrupted.AddTag(GameplayTags_AF::AbilitySkill);
	if (!bBossRules)
	{
		Interrupted.AddTag(GameplayTags_AF::AbilityEnemyAttack);
	}
	AbilitySystem->CancelAbilities(&Interrupted);
	const float StunDuration = bBossRules ? StatusRules_AF::ShockBossStaggerDuration : StatusRules_AF::ShockStunDuration;
	AbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateStunned), StunDuration, true);

	// No stunlock (sheet Rules: brief immunity after a stun), then abilities recover slower for a while.
	AbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateShockImmune), StunDuration + StatusRules_AF::ShockStunImmunity, true);
	AbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateShockDrain), StatusRules_AF::ShockDrainDuration, true);
	OnShockInterrupt();
}

void UStatusEffectsComponent_AF::OnShockInterrupt()
{
	const float Now = GetWorld()->GetTimeSeconds();

	// Bleeding x Shock: the spasm opens the wounds (one active tick, a burst at tier III).
	if (GetEffectTier(EStatusEffect_AF::Bleeding) > 0 && Now - LastShockBleedTime >= StatusRules_AF::ShockBleedCooldown)
	{
		LastShockBleedTime = Now;
		LastBleedingEventTime = -100.0f;
		OnBleedingEvent();
	}

	// Poison x Shock: the discharge pushes the poison through the body (one extra weak tick).
	const int32 PoisonTier = GetEffectTier(EStatusEffect_AF::Poison);
	if (PoisonTier > 0 && Now - LastShockPoisonTime >= StatusRules_AF::ShockPoisonCooldown)
	{
		LastShockPoisonTime = Now;
		ApplyStatusDamage(EStatusEffect_AF::Poison, GetTierInfo(EStatusEffect_AF::Poison, PoisonTier).DamagePerSecond);
	}
}

bool UStatusEffectsComponent_AF::IsActiveForBleeding() const
{
	const ACharacterBase_AF* Character = Cast<ACharacterBase_AF>(GetOwner());
	if (!Character)
	{
		return false;
	}
	if (Character->HasGameplayTag(GameplayTags_AF::StateAttacking) || Character->HasGameplayTag(GameplayTags_AF::StateDodging)
		|| Character->HasGameplayTag(GameplayTags_AF::StateSprinting) || Character->HasGameplayTag(GameplayTags_AF::StateMantling))
	{
		return true;
	}
	// Running (jog or faster) counts; walking (N) and standing are calm. Heroes compare with their normal running speed.
	const AHeroCharacter_AF* Hero = Cast<AHeroCharacter_AF>(Character);
	const float RunSpeed = Hero ? Hero->GetBaseMoveSpeed() : Character->GetCharacterMovement()->MaxWalkSpeed;
	return Character->GetVelocity().Size2D() > RunSpeed * StatusRules_AF::BleedingActiveSpeedFraction;
}

void UStatusEffectsComponent_AF::OnBleedingEvent()
{
	const int32 Tier = GetEffectTier(EStatusEffect_AF::Bleeding);
	if (!GetOwner() || !GetOwner()->HasAuthority() || Tier == 0)
	{
		return;
	}
	BleedingCalmTimer = 0.0f;
	const float Now = GetWorld()->GetTimeSeconds();

	// Bleeding III: the wounds burst (once per 2 s). Below: one active tick (at most every half second).
	if (Tier >= 3)
	{
		if (Now - LastBleedingBurstTime >= StatusRules_AF::BleedingBurstCooldown)
		{
			LastBleedingBurstTime = Now;
			ApplyStatusDamage(EStatusEffect_AF::Bleeding, StatusRules_AF::BleedingBurstDamage);
		}
	}
	else if (Now - LastBleedingEventTime >= StatusRules_AF::BleedingEventCooldown)
	{
		LastBleedingEventTime = Now;
		ApplyStatusDamage(EStatusEffect_AF::Bleeding, GetTierInfo(EStatusEffect_AF::Bleeding, Tier).DamagePerSecond * StatusRules_AF::BleedingTickInterval);
	}
}

void UStatusEffectsComponent_AF::NotifyHitTaken(const FGameplayEffectSpec* DamageSpec)
{
	// Damage over time (bleeding itself included) is not a "hit": only real blows open the wounds.
	if (DamageSpec && DamageSpec->GetDynamicAssetTags().HasTag(GameplayTags_AF::DamageTypeStatus))
	{
		return;
	}
	OnBleedingEvent();
}

void UStatusEffectsComponent_AF::NotifyDodge()
{
	OnBleedingEvent();

	const AActor* Owner = GetOwner();
	const int32 Tier = GetEffectTier(EStatusEffect_AF::Burning);
	if (!Owner || !Owner->HasAuthority() || Tier == 0)
	{
		return;
	}

	const float Now = GetWorld()->GetTimeSeconds();
	const int32 Index = IndexOf(EStatusEffect_AF::Burning);

	// Burning II+: dashing fans the flames (one extra tick, at most once per 2 s).
	if (Tier >= 2 && Now - LastBurningDashTickTime >= StatusRules_AF::BurningDashTickCooldown)
	{
		LastBurningDashTickTime = Now;
		ApplyStatusDamage(EStatusEffect_AF::Burning, GetTierInfo(EStatusEffect_AF::Burning, Tier).DamagePerSecond * StatusRules_AF::BurningTickInterval);
	}

	// The roll smothers the fire: one tier lower (not a free full removal: once per 2 s).
	if (Now - LastBurningRollTime >= StatusRules_AF::BurningRollCooldown)
	{
		LastBurningRollTime = Now;
		Buildup[Index] = FMath::Max(0.0f, FMath::Min(Buildup[Index], Tier * StatusRules_AF::BuildupPerTier) - StatusRules_AF::BuildupPerTier);
		SetTier(EStatusEffect_AF::Burning, Tier - 1, false);
	}
}

void UStatusEffectsComponent_AF::ApplyStatusDamage(EStatusEffect_AF Effect, float Damage)
{
	// Living Filter: what Frida holds in herself does her no damage.
	if (GetOwnerAbilitySystem() && GetOwnerAbilitySystem()->HasMatchingGameplayTag(GameplayTags_AF::StateLivingFilter))
	{
		return;
	}

	UAbilitySystemComponent* AbilitySystem = GetOwnerAbilitySystem();
	if (!AbilitySystem || Damage <= 0.0f)
	{
		return;
	}

	FGameplayEffectContextHandle Context = AbilitySystem->MakeEffectContext();
	FGameplayEffectSpecHandle Spec = AbilitySystem->MakeOutgoingSpec(UDamageEffect_AF::StaticClass(), 1.0f, Context);
	if (!Spec.IsValid())
	{
		return;
	}
	Spec.Data->SetSetByCallerMagnitude(GameplayTags_AF::DataDamage, Damage * (bBossRules ? 0.6f : 1.0f));
	Spec.Data->SetSetByCallerMagnitude(GameplayTags_AF::DataPosture, 0.0f);
	Spec.Data->AddDynamicAssetTag(GameplayTags_AF::DamageTypeStatus);
	Spec.Data->AddDynamicAssetTag(GetTierTag(Effect, 0));
	if (Effect == EStatusEffect_AF::Burning)
	{
		Spec.Data->AddDynamicAssetTag(GameplayTags_AF::DamageTypeFire);
	}
	AbilitySystem->ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
}

void UStatusEffectsComponent_AF::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (GetOwner() && GetOwner()->HasAuthority())
	{
		TickServer(DeltaTime);
	}
}

void UStatusEffectsComponent_AF::TickServer(float DeltaTime)
{
	ACharacterBase_AF* Character = Cast<ACharacterBase_AF>(GetOwner());
	if (!Character || !GetOwnerAbilitySystem())
	{
		return;
	}

	// Death clears every effect (nothing keeps burning a corpse, a returned hero starts clean).
	if (!Character->IsAlive())
	{
		for (const EStatusEffect_AF Effect : GetHandledEffects())
		{
			if (GetEffectTier(Effect) > 0 || GetBuildup(Effect) > 0.0f)
			{
				ClearEffect(Effect);
			}
		}
		return;
	}

	const float Now = GetWorld()->GetTimeSeconds();

	// Buildup fades a while after the last application.
	for (int32 Index = 0; Index < Buildup.Num(); ++Index)
	{
		if (Buildup[Index] > 0.0f && Now - LastBuildupTime[Index] > BuildupFadeDelay)
		{
			Buildup[Index] = FMath::Max(0.0f, Buildup[Index] - BuildupFadeRate * DeltaTime);
		}
	}

	// Damage over time, capped together at 1.35x the strongest.
	const int32 BurningTier = GetEffectTier(EStatusEffect_AF::Burning);
	const int32 PoisonTier = GetEffectTier(EStatusEffect_AF::Poison);
	const float BurningDps = BurningTier > 0 ? GetTierInfo(EStatusEffect_AF::Burning, BurningTier).DamagePerSecond : 0.0f;
	const float PoisonDps = PoisonTier > 0 ? GetTierInfo(EStatusEffect_AF::Poison, PoisonTier).DamagePerSecond : 0.0f;
	// Bleeding hurts only while the character is active; calm lowers it (never below tier I: a bandage is still needed).
	const int32 BleedingTier = GetEffectTier(EStatusEffect_AF::Bleeding);
	const bool bBleedingActive = BleedingTier > 0 && IsActiveForBleeding();
	const float BleedingDps = bBleedingActive ? GetTierInfo(EStatusEffect_AF::Bleeding, BleedingTier).DamagePerSecond : 0.0f;
	BleedingCalmTimer = BleedingTier > 0 && !bBleedingActive ? BleedingCalmTimer + DeltaTime : 0.0f;
	if (BleedingTier >= 2 && BleedingCalmTimer >= StatusRules_AF::BleedingCalmTime)
	{
		BleedingCalmTimer = 0.0f;
		const int32 Index = IndexOf(EStatusEffect_AF::Bleeding);
		Buildup[Index] = FMath::Min(Buildup[Index], (BleedingTier - 1) * StatusRules_AF::BuildupPerTier);
		SetTier(EStatusEffect_AF::Bleeding, BleedingTier - 1, false);
	}

	const float Strongest = FMath::Max3(BurningDps, PoisonDps, BleedingDps);
	const float Total = BurningDps + PoisonDps + BleedingDps;
	const float CapScale = Total > 0.0f ? FMath::Min(1.0f, Strongest * StatusRules_AF::DamageOverTimeCap / Total) : 1.0f;

	auto TickEffect = [&](EStatusEffect_AF Effect, float Dps, float Interval)
	{
		const int32 Index = IndexOf(Effect);
		if (Dps <= 0.0f)
		{
			TickTimer[Index] = 0.0f;
			return;
		}
		TickTimer[Index] += DeltaTime;
		while (TickTimer[Index] >= Interval)
		{
			TickTimer[Index] -= Interval;
			ApplyStatusDamage(Effect, Dps * Interval * CapScale);
		}
	};
	TickEffect(EStatusEffect_AF::Burning, BurningDps, StatusRules_AF::BurningTickInterval);
	TickEffect(EStatusEffect_AF::Poison, PoisonDps, StatusRules_AF::PoisonTickInterval * (BurningTier > 0 ? StatusRules_AF::PoisonTickSpeedWithFire : 1.0f));
	TickEffect(EStatusEffect_AF::Bleeding, BleedingDps, StatusRules_AF::BleedingTickInterval);

	// Shock: jolts at a steady beat (the first one a moment after the effect starts).
	const int32 ShockTier = GetEffectTier(EStatusEffect_AF::Shock);
	if (ShockTier > 0)
	{
		ShockJoltTimer += DeltaTime;
		if (ShockJoltTimer >= StatusRules_AF::ShockJoltInterval[ShockTier - 1])
		{
			ShockJoltTimer = 0.0f;
			ShockJolt(ShockTier);
		}
	}
	else
	{
		ShockJoltTimer = 0.0f;
	}

	// Burning III spreads to characters standing close (never more often than every 3 s).
	if (BurningTier >= 3 && Now - LastSpreadTime >= StatusRules_AF::BurningSpreadCooldown)
	{
		LastSpreadTime = Now;
		for (TActorIterator<ACharacterBase_AF> It(GetWorld()); It; ++It)
		{
			if (*It != Character && It->IsAlive() && FVector::Dist(It->GetActorLocation(), Character->GetActorLocation()) <= BurningSpreadRadius)
			{
				if (UStatusEffectsComponent_AF* Other = It->GetStatusEffects())
				{
					Other->AddBuildup(EStatusEffect_AF::Burning, BurningSpreadBuildup, Character);
				}
			}
		}
	}

	// Weakening is a curse: when every character that cast it is dead, it ends (GDD 14.13: destroy the source).
	if (WeakeningSources.Num() > 0 && GetEffectTier(EStatusEffect_AF::Weakening) > 0)
	{
		const bool bSourceAlive = WeakeningSources.ContainsByPredicate([](const TWeakObjectPtr<AActor>& Source)
		{
			const ACharacterBase_AF* SourceCharacter = Cast<ACharacterBase_AF>(Source.Get());
			return Source.IsValid() && (!SourceCharacter || SourceCharacter->IsAlive());
		});
		if (!bSourceAlive)
		{
			ClearEffect(EStatusEffect_AF::Weakening);
		}
	}
	else if (GetEffectTier(EStatusEffect_AF::Weakening) == 0 && GetBuildup(EStatusEffect_AF::Weakening) <= 0.0f)
	{
		WeakeningSources.Reset();
	}
}

void UStatusEffectsComponent_AF::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UStatusEffectsComponent_AF, Buildup);
}
