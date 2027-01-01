#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Core/Types_AF.h"
#include "GameplayTagContainer.h"
#include "StatusEffectsComponent_AF.generated.h"

class ACharacterBase_AF;
class UAbilitySystemComponent;
struct FGameplayEffectSpec;

/** Numbers of one tier of one negative effect (from Documents/Excel, Afterform_NegativeEffectsAndInteraction, sheet Tiers). */
struct FStatusTierInfo_AF
{
	/** How long the tier lasts, in seconds. */
	float Duration = 0.0f;

	/** Damage over time per second (0 = none). */
	float DamagePerSecond = 0.0f;
};

/**
 * Negative effects of one character (GDD 14.12: Burning, Poison, Weakening, Bleeding, Shock, Distortion).
 *
 * Every effect has a buildup from 0 to 300: hits and zones add to it, 100 / 200 / 300 = tier I / II / III.
 * The tier itself is a timed gameplay tag (Status.Burning.Tier2...) on the character's ability system, so it replicates,
 * survives a hero switch and the HUD can read its remaining time. Rules from the design table:
 * - reaching a higher tier applies it with its own duration; the same or a lower tier only refreshes the duration
 *   (Poison III at most once every 5 s), damage never grows without limit;
 * - buildup slowly fades 3 s after the last application;
 * - all damage over time together is capped at 1.35x the strongest one;
 * - healing penalties stack with a cap of 55%;
 * - counterplay: a dodge roll lowers Burning by one tier (once per 2 s), Weakening ends when its source dies,
 *   Poison stops growing once the hero leaves the toxic zone, Bleeding hurts only while the character is active
 *   (running, dashing, attacking, taking hits; tier III bursts) and calm lowers it down to tier I;
 *   Shock comes in jolts (State.Jolted: no action starts for a moment), from tier II a jolt may interrupt a heavy attack
 *   or a drawn shot, tier III stuns once (then immunity, no stunlock, and slower cooldowns); grounding zones drain it;
 *   Distortion bends dodges off course (never over an edge), delays ability presses from tier II and fractures perception
 *   (HUD); a rift stabilizer drains it, leaving the mirage lets it fade.
 * Interactions (sheet Interactions): Burning makes Poison tick faster; Weakening adds 10% to Poison buildup
 * and makes fire hit 10% harder; open wounds (Bleeding) add 20% to Poison buildup; a Shock interruption opens the
 * wounds (one Bleeding tick, once per 2 s) and makes poison spasm (one Poison tick, once per 3 s).
 * Everything that changes state runs on the server; reading works everywhere.
 */
UCLASS(ClassGroup = (Afterform), meta = (BlueprintSpawnableComponent))
class AFTERFORM_API UStatusEffectsComponent_AF : public UActorComponent
{
	GENERATED_BODY()

public:
	UStatusEffectsComponent_AF();

	/** Effects handled by this component, in display order. */
	static const TArray<EStatusEffect_AF>& GetHandledEffects();

	/** Tag of an effect's tier (1..3), or of the effect itself for tier 0. */
	static FGameplayTag GetTierTag(EStatusEffect_AF Effect, int32 Tier);

	/** Duration and damage of one tier (1..3). */
	static FStatusTierInfo_AF GetTierInfo(EStatusEffect_AF Effect, int32 Tier);

	/** Current tier (0 = not affected) read from the tags of an ability system. Works on clients. */
	static int32 GetTier(const UAbilitySystemComponent* AbilitySystem, EStatusEffect_AF Effect);

	/** Multiplier for damage dealt by a character with these tags (Weakening). */
	static float GetOutgoingDamageMultiplier(const UAbilitySystemComponent* AbilitySystem);

	/** Multiplier for damage taken (Weakening; fire hits a weakened target a little harder, capped at +25%). */
	static float GetIncomingDamageMultiplier(const UAbilitySystemComponent* AbilitySystem, bool bFire);

	/** Multiplier for healing received (Poison, Weakening III), never below 0.45 (penalty cap 55%). */
	static float GetHealingMultiplier(const UAbilitySystemComponent* AbilitySystem);

	/** Multiplier for personal resource gains (Poison II+ slows them by 15%, any Shock by 10%). */
	static float GetResourceGainMultiplier(const UAbilitySystemComponent* AbilitySystem);

	/** Multiplier for ability cooldowns (1.3 after a Shock stun: the cap of cooldown penalties). */
	static float GetCooldownMultiplier(const UAbilitySystemComponent* AbilitySystem);

	/** Distortion: degrees a dodge veers off the chosen direction (0 / 20 / 30 / 45 by tier). Works on clients. */
	static float GetDodgeVeer(const UAbilitySystemComponent* AbilitySystem);

	/** Distortion: seconds an ability press waits before the ability starts (0 below tier II, 0.2, 0.35). */
	static float GetInputDelay(const UAbilitySystemComponent* AbilitySystem);

	/** Distortion dodge deviation in degrees at a given tier (0..3). */
	static float GetDodgeVeerForTier(int32 Tier);

	/** Distortion input delay in seconds at a given tier (0..3). */
	static float GetInputDelayForTier(int32 Tier);

	/** Outgoing damage multiplier of Weakening at a given tier (0..3). */
	static float GetWeakeningDamageMultiplierForTier(int32 Tier);

	/** Server: adds buildup of an effect. Source is the character or object that caused it (for Weakening counterplay). */
	UFUNCTION(BlueprintCallable, Category = "Afterform|Status")
	void AddBuildup(EStatusEffect_AF Effect, float Amount, AActor* Source = nullptr);

	/** Server: removes an effect completely (cleansing). */
	UFUNCTION(BlueprintCallable, Category = "Afterform|Status")
	void ClearEffect(EStatusEffect_AF Effect);

	/**
	 * Server: drains buildup of an effect (grounding against Shock, GDD 14.13). The tier falls to what the remaining
	 * buildup reaches, so standing on the ground rod long enough removes the effect.
	 */
	UFUNCTION(BlueprintCallable, Category = "Afterform|Status")
	void ReduceBuildup(EStatusEffect_AF Effect, float Amount);

	/** Server: takes Amount of buildup off every effect (Frida's wave of light). */
	void ReduceAllBuildup(float Amount);

	/** Server: lowers an effect by Levels tiers (the last tier ends it). Returns how many tiers came off. */
	int32 LowerEffect(EStatusEffect_AF Effect, int32 Levels);

	/** Finds the effect with the highest tier on this character. False when there is none. */
	bool FindStrongestEffect(EStatusEffect_AF& OutEffect) const;

	/** Server: puts an effect at exactly this tier, with no side effects of reaching it (Frida holding what she took). */
	void HoldEffect(EStatusEffect_AF Effect, int32 Tier);

	/** Server: Prayer Veil: for Seconds the effect taken off last cannot build up again. */
	void ProtectFromLastCleansed(float Seconds);

	/**
	 * Server: the owner just dodged (dash or roll). Burning II+ adds a fire tick, then the roll lowers Burning by one tier.
	 * Bleeding: the lunge opens the wounds (one active tick, a burst at tier III).
	 */
	void NotifyDodge();

	/** Server: the owner took a hit (not damage over time). Bleeding: one active tick, a burst at tier III. */
	void NotifyHitTaken(const FGameplayEffectSpec* DamageSpec);

	/** True while the owner counts as active for Bleeding: running, sprinting, dashing, attacking or climbing. */
	bool IsActiveForBleeding() const;

	/** Bosses (GDD 14.14 and the effects table): buildup x0.5, damage over time x0.6. */
	void SetBossRules(bool bEnabled) { bBossRules = bEnabled; }

	/** Current tier of an effect on the owner (0..3). */
	UFUNCTION(BlueprintPure, Category = "Afterform|Status")
	int32 GetEffectTier(EStatusEffect_AF Effect) const;

	/** Current buildup of an effect (0..300, replicated for the HUD). */
	UFUNCTION(BlueprintPure, Category = "Afterform|Status")
	float GetBuildup(EStatusEffect_AF Effect) const;

	/** True if another effect currently strengthens this one (the HUD shows a synergy marker). */
	UFUNCTION(BlueprintPure, Category = "Afterform|Status")
	bool HasSynergy(EStatusEffect_AF Effect) const;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Seconds without new buildup before it starts to fade. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Status", meta = (ClampMin = "0"))
	float BuildupFadeDelay = 3.0f;

	/** Buildup lost per second once fading. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Status", meta = (ClampMin = "0"))
	float BuildupFadeRate = 25.0f;

	/** Radius (cm) in which Burning III spreads to other characters. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Status", meta = (ClampMin = "0"))
	float BurningSpreadRadius = 450.0f;

	/** Fire buildup given to characters nearby by Burning III (at most once every 3 s). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Status", meta = (ClampMin = "0"))
	float BurningSpreadBuildup = 40.0f;

private:
	/** Index of an effect in the arrays below (0..2), or INDEX_NONE. */
	static int32 IndexOf(EStatusEffect_AF Effect);

	/** The owner's ability system (on the player state for heroes). */
	UAbilitySystemComponent* GetOwnerAbilitySystem() const;

	/** Server: applies (or refreshes) a tier tag with its duration and removes the other tiers of the same effect. */
	void SetTier(EStatusEffect_AF Effect, int32 Tier, bool bRefreshOnly);

	/** The effect taken off last (Prayer Veil guards against it) and whether there is one. */
	EStatusEffect_AF LastCleansed = EStatusEffect_AF::Burning;
	bool bHasLastCleansed = false;

	/** The effect Prayer Veil guards against, and until when (world time). */
	EStatusEffect_AF VeiledEffect = EStatusEffect_AF::Burning;
	float VeiledUntil = -1.0f;

	/** Server: deals one damage-over-time tick to the owner. */
	void ApplyStatusDamage(EStatusEffect_AF Effect, float Damage);

	/** Server: damage over time, fading, spreading and the Weakening source check. */
	void TickServer(float DeltaTime);

	/** Buildup of Burning, Poison, Weakening (replicated for the HUD). */
	UPROPERTY(Replicated)
	TArray<float> Buildup;

	/** World time of the last buildup per effect. */
	TArray<float> LastBuildupTime;

	/** True on bosses: effects build up and hurt less. */
	bool bBossRules = false;

	/** World time of the last duration refresh per effect. */
	TArray<float> LastRefreshTime;

	/** Time accumulated toward the next damage tick per effect. */
	TArray<float> TickTimer;

	/** World time of the last Poison III refresh (refreshed at most once every 5 s). */
	float LastPoisonRefreshTime = -100.0f;

	/** World time of the last dodge that lowered Burning / added a fire tick (once per 2 s each). */
	float LastBurningRollTime = -100.0f;
	float LastBurningDashTickTime = -100.0f;

	/** World time of the last Burning III spread. */
	float LastSpreadTime = -100.0f;

	/** Server: a dash or a hit opened the wounds (Bleeding active tick or tier III burst). */
	void OnBleedingEvent();

	/** World time of the last Bleeding III burst (once per 2 s) and of the last tick from a dash or hit. */
	float LastBleedingBurstTime = -100.0f;
	float LastBleedingEventTime = -100.0f;

	/** Seconds the owner has stayed calm while bleeding (3 s lower Bleeding by one tier, not below I). */
	float BleedingCalmTimer = 0.0f;

	/** Server: one Shock jolt (State.Jolted); from tier II it may interrupt a heavy attack being prepared. */
	void ShockJolt(int32 Tier);

	/** Server: Shock III stuns once (bosses only stagger), then gives immunity and slower cooldowns. */
	void ShockStun();

	/** Server: Shock interrupted an action - the interactions with Bleeding and Poison. */
	void OnShockInterrupt();

	/** True while the owner prepares a heavy attack or draws a shot (what Shock II can interrupt). */
	bool IsPreparingHeavyAttack() const;

	/** Seconds since the last Shock jolt. */
	float ShockJoltTimer = 0.0f;

	/** World time of the last Bleeding tick and Poison tick caused by a Shock interruption. */
	float LastShockBleedTime = -100.0f;
	float LastShockPoisonTime = -100.0f;

	/** Characters whose curse keeps Weakening alive; when all are dead or gone, Weakening ends. */
	TArray<TWeakObjectPtr<AActor>> WeakeningSources;
};
