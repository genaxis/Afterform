#pragma once

#include "CoreMinimal.h"
#include "Characters/CharacterBase_AF.h"
#include "EnemyCharacter_AF.generated.h"

class AEnemyCharacter_AF;
class AHeroCharacter_AF;
class ASignalLanes_AF;
class ATerraceField_AF;
class UCombatSet_AF;
class UEnemyData_AF;
struct FBossPhase_AF;
class UHealthSet_AF;
class UVoxelAnimator_AF;
class UPoseableMeshComponent;
class UPointLightComponent;
class UAbilitySystemComponent;

/** Raised on the server when an enemy dies. Used by spawners and encounter logic. */
DECLARE_MULTICAST_DELEGATE_OneParam(FEnemyDiedSignature_AF, AEnemyCharacter_AF* /*Enemy*/);

/**
 * Enemy driven by AEnemyAIController_AF. Owns its own ability system (enemies have no player state).
 * Everything that makes an enemy unique (role, numbers, attack, look) comes from UEnemyData_AF;
 * without data the inline FallbackAttack and DefaultAttributes are used.
 */
UCLASS(Blueprintable)
class AFTERFORM_API AEnemyCharacter_AF : public ACharacterBase_AF
{
	GENERATED_BODY()

public:
	AEnemyCharacter_AF();

	/** The enemy's own ability system: it exists from construction, because attributes reach a client before BeginPlay. */
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	/** Raised on the server when this enemy dies. */
	FEnemyDiedSignature_AF OnEnemyDied;

	/** Sets the archetype. Call before the enemy begins play (deferred spawn). */
	void SetEnemyData(UEnemyData_AF* NewData) { EnemyData = NewData; }

	/** Archetype data (may be null). */
	UFUNCTION(BlueprintPure, Category = "Afterform|Enemy")
	const UEnemyData_AF* GetEnemyData() const { return EnemyData; }

	/** The attack this enemy is using now (the one the AI selected; the main attack otherwise). */
	const FEnemyAttack_AF& GetAttack() const;

	/** Number of attacks: the main one plus the data's extra attacks. */
	int32 GetAttackCount() const;

	/** Attack by index: 0 = main attack, 1.. = extra attacks. */
	const FEnemyAttack_AF& GetAttackAt(int32 Index) const;

	/** Index of the attack used by the current / last attack ability. */
	int32 GetSelectedAttack() const { return SelectedAttack; }

	/** True for elites (data flag): the HUD gives them a gold nameplate. */
	UFUNCTION(BlueprintPure, Category = "Afterform|Enemy")
	bool IsElite() const;

	/** True for mini-bosses and bosses (role): boss bar, reduced control and status effects (GDD 14.14). */
	UFUNCTION(BlueprintPure, Category = "Afterform|Enemy")
	bool IsBoss() const;

	/** True for Dimension Guardians (role): the boss bar says so; they usually stand under a landmark pillar. */
	UFUNCTION(BlueprintPure, Category = "Afterform|Enemy")
	bool IsGuardian() const;

	/** True while the current phase re-forges its anchors after the exposure window (the HUD warns about it). */
	bool DoesPhaseReforge() const;

	/** Radius of the support aura (Anchor Acolyte), 0 = none. */
	float GetSupportAuraRadius() const;

	/** Allies this support strengthens now: the closest living non-support enemies in its radius (same on every machine). */
	void GetSupportTargets(TArray<AEnemyCharacter_AF*>& OutTargets) const;

	/** Linked partner (Terminal Warden's terminals: the current runs from this one to the partner), or null when dead. */
	AEnemyCharacter_AF* GetLinkPartner() const;

	/** Server: links this enemy to a partner (a glowing cable joins them on every machine). */
	void SetLinkPartner(AEnemyCharacter_AF* Partner) { LinkPartner = Partner; }

	/** Server: remembers an enemy this one summoned; beyond MaxSummons the oldest shuts down. They go when this one dies. */
	void RegisterSummon(AEnemyCharacter_AF* Summon, int32 MaxSummons);

	/**
	 * Server, before FinishSpawning: this enemy is a false silhouette (Prismatic Walker's decoy) - 1 health, its attacks
	 * are pale warnings that deal nothing, it flickers on every machine.
	 */
	void SetDecoy() { bDecoy = true; }

	/** True for a false silhouette. */
	UFUNCTION(BlueprintPure, Category = "Afterform|Silicon")
	bool IsDecoy() const { return bDecoy; }

	/** Server, before FinishSpawning: this enemy is a Mirror Seed's copy - scaled health and damage, glassy look. */
	void SetMirrorCopy(float HealthScale, float DamageScale);

	/** True for a mirror copy. */
	UFUNCTION(BlueprintPure, Category = "Afterform|Silicon")
	bool IsMirrorCopy() const { return bMirrorCopy; }

	/** Nearest living ally within Range a Mirror Seed may copy (not a decoy, copy, boss, stationary or seed), or null. */
	AEnemyCharacter_AF* FindMirrorTarget(float Range) const;

	/**
	 * Server: a hero projectile flying along ShotDirection hit this enemy. True if the obsidian shield caught it (the shot
	 * came into the front arc and the store is not full): the shot is stored instead of dealing damage.
	 */
	bool TryRefract(const FVector& ShotDirection);

	/** Refracted shots stored now (replicated for the HUD). */
	int32 GetRefractCharges() const { return RefractCharges; }

	/** Server: spends every stored refracted shot; returns how many there were. */
	int32 ConsumeRefractCharges();

	/** The living Amber Domain guardian (Aspect of Lumar) whose domain holds the hero, or null. */
	static AEnemyCharacter_AF* FindAmberDomain(const AActor* Hero);

	/** True for an enemy with an Amber Domain (data flag). */
	bool HasAmberDomain() const;

	/** How fast actions overload in the current phase, and the personal resource drained per second. */
	float GetOverloadScale() const;
	float GetResourceDrain() const;

	/** True while the current phase charges an Amber Cascade. */
	bool HasCascade() const;

	/** Charge of the Amber Cascade, 0..100 (replicated for the boss bar). */
	float GetCascadeCharge() const { return CascadeCharge; }

	/** True while the cascade is about to strike (its warning is shown). */
	bool IsCascadeFiring() const { return bCascadeFiring; }

	/** Server: sets the cascade charge (at 100 the cascade starts). */
	void SetCascadeCharge(float Charge);

	/** Server: a hero used an Awakening in the domain - the cascade breaks and the guardian is exposed. */
	void NotifyAwakeningInDomain(AHeroCharacter_AF* Hero);

	/** Lit traffic signals as a bit mask (SignalBit_AF; replicated). 0 = no signal. */
	uint8 GetActiveSignals() const { return ActiveSignals; }

	/** True while Signal is lit. */
	bool IsSignalLit(ETrafficSignal_AF Signal) const { return (ActiveSignals & SignalBit_AF(Signal)) != 0; }

	/** True if the attack at Index may be used now (its RequiredSignal is lit, or it needs none). The AI asks this. */
	bool IsAttackAllowed(int32 Index) const;

	/** Server: somebody broke the current signal (ran under red, was hit by yellow): no exposure for this one. */
	void NotifySignalViolation() { bSignalViolated = true; }

	/** True if the current signal has been broken. */
	bool IsSignalViolated() const { return bSignalViolated; }

	/** True while the current phase exposes the boss after a clean signal (Network Overload). */
	bool DoesPhaseExposeOnSignal() const;

	/** Seconds left on the current signal (server). */
	float GetSignalTimeLeft() const { return SignalTimer; }

	/** Server: ends the current signal (judging it in Network Overload) and lights the next. Normally called by the timer. */
	void AdvanceSignal();

	/** The signal lanes this boss controls (Conductor), or null. */
	ASignalLanes_AF* GetSignalLanes() const { return SignalLanes.Get(); }

	/** The terrace field this boss controls (Architect of False Steps), or null. */
	ATerraceField_AF* GetTerraceField() const;

	/** Laws in force (bits of Laws_AF::Bit) and the ones a broken seal suspended; replicated for the HUD. */
	uint8 GetActiveLaws() const { return ActiveLaws; }
	uint8 GetSuspendedLaws() const { return SuspendedLaws; }

	/** True while the current phase is a Verdict (break one law, keep the other). */
	bool IsLawVerdict() const;

	/** Server, tests and debugging: puts these laws (bits of Laws_AF::Bit) in force now; the next set comes a full interval later. */
	void ForceLaws(uint8 Laws);

	/** Rules of the area this enemy holds now (bits of Rules_AF::Bit); replicated for the HUD. */
	uint8 GetActiveRules() const { return ActiveRules; }

	/** Every rule in force at a place: the rules of each living rule holder whose range reaches it. */
	static uint8 GetRulesAt(const UWorld* World, const FVector& Where);

	/** Server, tests and debugging: puts these rules (bits of Rules_AF::Bit) in force now; the next set comes a full interval later. */
	void ForceRules(uint8 Rules);

	/** The spot the wandering weak point stands at now (Lens Without a Centre; 0 = its usual place, N = spot N of the phase). */
	uint8 GetWeakPointSpot() const { return WeakPointSpot; }

	/** Server, tests: moves the wandering weak point to a spot of the phase (0 = its usual place). */
	void SetWeakPointSpot(uint8 Spot);

	/** The ally this enemy repairs now (Paradox Engineer, repair pylons), or null. */
	AEnemyCharacter_AF* GetRepairTarget() const { return RepairTarget; }

	/** Copies this enemy split off that still live (Recursive Bit). */
	int32 GetSplitCount() const;

	/** Order of this heart among the ordered anchors of its boss (Law of Cause; -1 = not an ordered heart). */
	int32 GetAnchorOrder() const { return AnchorOrder; }

	/** Living empowering masks of the phase (Masked Toll Collector): each one, its blows +20% and the damage it takes -15%. */
	int32 GetAnchorEmpowerment() const;

	/** Faces this enemy wears (Collector of Faces, Toll Collector's Foreign Faces). Replicated for the plate. */
	int32 GetCollectedFaces() const { return CollectedFaces; }

	/** Server: one more face - stronger blows, more armour, a little health. */
	void AddCollectedFace();

	/**
	 * Server, from the damage of a hero's blow: the share of the damage it deals. A Duelist takes its first striker as its
	 * opponent and takes 30% from anybody else (with Bleeding for them); chaotic blows - more than five in 2 s - bleed.
	 */
	float JudgeDuelHit(AHeroCharacter_AF* Source);

	/** The hero this Duelist fights, or null. */
	AHeroCharacter_AF* GetDuelOpponent() const { return DuelOpponent.Get(); }

	/** Server: a Face Thief took something from a hero; it is given back early if the thief dies. */
	void NoteStolen(UAbilitySystemComponent* Hero, FActiveGameplayEffectHandle Handle);

	/** What the Borrowed Executioner copies now. Replicated for the HUD. */
	ECopyKind_AF GetCopiedKind() const { return CopiedKind; }

	/** Server, tests: copies this action now, as if from this hero. */
	void CopyKind(ECopyKind_AF Kind, const AHeroCharacter_AF* From);

	/** Living shards of the Obelisk of this boss (Heart of the Rift). */
	int32 GetShardCount() const;

	/** Server, tests: fills every shard of the Obelisk. */
	void ChargeAllShards();

	/** Server: a hero stood at the end of the true path when the warning ended - the sealed boss is exposed. */
	void ExposeOnTruePath();

	/**
	 * Server: makes this enemy a projection of a boss (Saint Parallax): a decoy whose strikes deal DamageScale of the real
	 * damage (no effects); bLooksReal drops the violet tint, the flicker and the pale warnings. Before or after spawning.
	 */
	void SetProjection(float DamageScale, bool bLooksReal);

	/** Share of the real damage a decoy's strike deals (0 = a harmless warning). */
	float GetDecoyDamageScale() const { return DecoyDamageScale; }

	/** True for a decoy that looks real (Perspective Decomposition). */
	bool DoesDecoyLookReal() const { return bDecoyLooksReal; }

	/** The living projections of this boss. */
	TArray<AEnemyCharacter_AF*> GetProjections() const;

	/** Server: the boss and its projections trade places on their ring (broken projections come back). Also a timer. */
	void ShuffleProjections();

	/** Where the boss started, on the ground (the middle of its arena). */
	FVector GetHomeLocation() const { return HomeLocation; }

	/** Number of phases (0 for ordinary enemies). */
	int32 GetPhaseCount() const;

	/** Current phase index (replicated). */
	int32 GetCurrentPhase() const { return CurrentPhase; }

	/** Data of a phase, or null. */
	const FBossPhase_AF* GetPhase(int32 Index) const;

	/** Phase anchors still standing (replicated). While above 0 the boss cannot be hurt. */
	int32 GetAnchorsAlive() const { return AnchorsAlive; }

	/** Server: checks the health thresholds and moves to the next phase when one is crossed. Called every tick. */
	void UpdatePhase();

	/** True for enemies that hold their place and only turn (data flag). */
	bool IsStationary() const;

	/** True while the current phase has overheating armor (Talos Varlo's last phase). */
	bool HasOverheatingArmor() const;

	/** Furnace heat 0..100 (replicated, shown on the boss bar). */
	float GetHeat() const { return Heat; }

	/** True while the furnaces are overheated: armor off, weak point open. */
	UFUNCTION(BlueprintPure, Category = "Afterform|Boss")
	bool IsOverheated() const;

	/** Server: adds furnace heat; at 100 the furnaces overheat. Called for every attack the boss releases. */
	void AddHeat(float Amount);

	/** Server: the attack ability just released a strike (heats overheating armor). */
	void NotifyAttackReleased();

	/** True while the weak point cannot be hit (armored phase, not overheated). */
	bool IsWeakPointClosed() const;

	/** Animator of the voxel model (weapons, poses). */
	virtual UVoxelAnimator_AF* GetVoxelAnimator() const override { return VoxelAnimator; }

	/** Bosses are too heavy to flinch at every blow: only a crushing one makes them flinch, never stagger. */
	virtual void PlayHitReaction(EImpactWeight_AF Weight) override;

	/** Combat role. */
	EEnemyRole_AF GetRole() const;

	/** Aggro range (cm). */
	float GetAggroRange() const;

	/** Distance ranged enemies try to keep (cm). */
	float GetPreferredDistance() const;

	/** Current target chosen by the AI. */
	AActor* GetCombatTarget() const { return CombatTarget.Get(); }

	/** Sets the target chosen by the AI (server only). */
	void SetCombatTarget(AActor* NewTarget) { CombatTarget = NewTarget; }

	/** Locks or unlocks turning: during a telegraph the enemy commits to its direction, so a sidestep works. */
	void SetRotationLocked(bool bLocked);

	/** Starts the enemy attack ability with the attack at AttackIndex (0 = main). Returns true if it started. */
	bool TryStartAttack(int32 AttackIndex = 0);

	/** The weak point description (from data, or the fallback). */
	const FWeakPoint_AF& GetWeakPoint() const;

	/** World position of the weak point's center. */
	UFUNCTION(BlueprintPure, Category = "Afterform|Enemy")
	FVector GetWeakPointLocation() const;

	/** Current weak point radius: marked enemies have a larger, easier weak point. */
	UFUNCTION(BlueprintPure, Category = "Afterform|Enemy")
	float GetWeakPointRadius() const;

	/** The weak point marker component (homing arrows of Dexo fly at it). */
	USceneComponent* GetWeakPointComponent() const { return WeakPointMesh; }

	/** True while the enemy carries State.Marked. */
	UFUNCTION(BlueprintPure, Category = "Afterform|Enemy")
	bool IsMarked() const;

	/**
	 * True if a shot flying from ShotPoint along ShotDirection goes through this enemy's weak point.
	 * ShotRadius is the radius of the projectile.
	 */
	bool IsWeakPointHit(const FVector& ShotPoint, const FVector& ShotDirection, float ShotRadius) const;

	/**
	 * Pure geometry behind IsWeakPointHit: the flight line must pass within WeakPointRadius + ShotRadius of the weak point
	 * center, and the weak point must face the shot (a weak point on the back cannot be hit through the chest).
	 * Outward is the direction the weak point looks at.
	 */
	static bool DoesShotPassThroughWeakPoint(const FVector& WeakPointCenter, const FVector& Outward, float WeakPointRadius,
		const FVector& ShotPoint, const FVector& ShotDirection, float ShotRadius);

	virtual FText GetDisplayName() const override;
	virtual void PlayWeaponSwing(float Duration, float ArcDegrees, bool bHeavy) override;
	virtual void Tick(float DeltaSeconds) override;

	/** True when the enemy shows its voxel model (not the placeholder cylinder). */
	bool HasVoxelModel() const;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void HandleOutOfHealth(AActor* DamageInstigator, AActor* DamageCauser, const FGameplayEffectSpec* DamageSpec, float DamageMagnitude) override;
	virtual void HandleDamageTaken(AActor* DamageInstigator, AActor* DamageCauser, const FGameplayEffectSpec* DamageSpec, float DamageMagnitude) override;

	/** Amber Cascade: charge lost per point of damage the guardian takes, warning seconds before it strikes, the
	 *  exposure after an Awakening breaks it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Amber", meta = (ClampMin = "0"))
	float CascadeChargePerDamage = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Amber", meta = (ClampMin = "0.5"))
	float CascadeWarning = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Amber", meta = (ClampMin = "0"))
	float AwakeningExposeWindow = 4.0f;

	/** Applies data-driven color, scale and the voxel model. */
	void ApplyLook();

	virtual void RefreshBodyColor() override;

	/** The voxel model (when shown) takes the hit flashes. */
	virtual UMeshComponent* GetBodyMeshForEffects() const override;

	/** Voxel model of the enemy, posed by VoxelAnimator. Hidden while the data has no model. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Enemy")
	TObjectPtr<UPoseableMeshComponent> VoxelBody;

	/** Animates VoxelBody from movement and tags (walk, windup during telegraphs, punch / slam, stagger, death). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Enemy")
	TObjectPtr<UVoxelAnimator_AF> VoxelAnimator;

	/** Tint material of the voxel model (Open / dead). */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> VoxelMaterial;

	/** Shows the weak point when the local player aims or when the enemy is marked (cosmetic, every machine with a screen). */
	void UpdateWeakPointMarker();

	/** Landmark pillar of a Guardian (data LandmarkModel). Hidden without a model and after death. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Boss")
	TObjectPtr<UStaticMeshComponent> LandmarkMesh;

	/** Warm light of a Guardian's heart in front of its chest (on with the landmark, off after death). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Boss")
	TObjectPtr<UPointLightComponent> HeartLight;

	/** Signal lamp of the Mother Traffic Core: a big lens that shows the lit signal (hidden on other enemies). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Signals")
	TObjectPtr<UStaticMeshComponent> SignalLamp;

	/** Light of the signal lamp, so the whole arena takes the signal's color. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Signals")
	TObjectPtr<UPointLightComponent> SignalLight;

	/** Dynamic material of the signal lamp. */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> SignalLampMaterial;

	/** Glowing sphere showing the weak point. Hidden until revealed. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Enemy")
	TObjectPtr<UStaticMeshComponent> WeakPointMesh;

	/** Weak point used when EnemyData is empty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Enemy")
	FWeakPoint_AF FallbackWeakPoint;

	/** How much bigger a marked weak point is (both the visual and the hit area). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Enemy", meta = (ClampMin = "1"))
	float MarkedWeakPointScale = 1.5f;

	/** Dynamic material of the weak point marker. */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> WeakPointMaterial;

	/** Called on clients when EnemyData arrives. */
	UFUNCTION()
	void OnRepEnemyData();

	/** Enemy ability system. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Enemy")
	TObjectPtr<UAbilitySystemComponent_AF> EnemyAbilitySystem;

	/** Enemy health and posture. */
	UPROPERTY()
	TObjectPtr<UHealthSet_AF> EnemyHealthSet;

	/** Enemy combat multipliers. */
	UPROPERTY()
	TObjectPtr<UCombatSet_AF> EnemyCombatSet;

	/** Archetype data. Replicated so clients can show the right name and look. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRepEnemyData, Category = "Afterform|Enemy", meta = (ExposeOnSpawn = "true"))
	TObjectPtr<UEnemyData_AF> EnemyData;

	/** Attack used when EnemyData is empty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Enemy")
	FEnemyAttack_AF FallbackAttack;

	/** Bosses: seconds the boss stays Open and stunned after its last anchor breaks (the reward window). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Boss", meta = (ClampMin = "0"))
	float AnchorBreakWindow = 4.0f;

	/** Bosses: pause before the first attack of a new phase, so the change can be read. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Boss", meta = (ClampMin = "0"))
	float PhaseChangePause = 2.5f;

	/** Red signal: damage and Shock buildup dealt twice a second to a hero who runs under it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Signals", meta = (ClampMin = "0"))
	float RedLightDamage = 6.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Signals", meta = (ClampMin = "0"))
	float RedLightShock = 25.0f;

	/** Movement speed multiplier while Slowed or held in Hans's chain zone. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Enemy", meta = (ClampMin = "0", ClampMax = "1"))
	float SlowedSpeedScale = 0.7f;

	/** Seconds the body stays after death before disappearing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Enemy", meta = (ClampMin = "0"))
	float CorpseLifetime = 3.0f;

private:
	/** Target chosen by the AI. */
	TWeakObjectPtr<AActor> CombatTarget;

	/** Server: starts a phase - new attacks, anchors, hazardous zone, announcement. */
	void EnterPhase(int32 PhaseIndex);

	/** Server: one of this boss's anchors was destroyed. */
	void OnAnchorDied(AEnemyCharacter_AF* Anchor);

	/** Server: removes anchors, the hazardous zone and the Weight of the Chain (boss death, end of play). */
	void CleanUpBossObjects();

	/** Server: raises the anchors of a phase around the boss and makes it invulnerable while they stand. */
	void SpawnAnchors(const FBossPhase_AF& Phase);

	/** Server: the exposure window passed and the phase still holds - the anchors rise again (bReforgeAnchors). */
	void ReforgeAnchors();

	/** Re-forges the anchors when the exposure window ends. */
	FTimerHandle ReforgeTimer;

	/** Server: puts the Weight of the Chain on heroes inside the aggro range and takes it off the others. */
	void UpdateChainWeight();

	/** Server: takes the Weight of the Chain off every hero (death, end of play). */
	void ClearChainWeight();

	/** Hero ability systems that carry this enemy's Weight of the Chain now. */
	TArray<TWeakObjectPtr<UAbilitySystemComponent>> ChainWeighted;

	/**
	 * Server: makes the characters in Wanted carry one count of Tag from this enemy and takes it off those in Current
	 * that are no longer wanted; Current becomes Wanted. Shared by every aura (Weight of the Chain, Fortified).
	 */
	static void SyncAuraTag(TArray<TWeakObjectPtr<UAbilitySystemComponent>>& Current, const TArray<TWeakObjectPtr<UAbilitySystemComponent>>& Wanted, const FGameplayTag& Tag);

	/** Server: puts State.Fortified on the allies this support strengthens and takes it off the others. */
	void UpdateSupportAura();

	/** Server: takes this support's State.Fortified off everyone (death, end of play) and hides the tethers. */
	void ClearSupportAura();

	/** Every machine with a screen: places the glowing chain tethers from this support to the allies it strengthens. */
	void UpdateTethers();

	/** Enemy ability systems that carry this support's State.Fortified now. */
	TArray<TWeakObjectPtr<UAbilitySystemComponent>> Fortified;

	/** Tether meshes of a support (created on demand, one per strengthened ally) or the cable to a linked partner. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> TetherMeshes;

	/** Linked partner (replicated so every machine draws the cable between the two terminals). */
	UPROPERTY(Replicated)
	TObjectPtr<AEnemyCharacter_AF> LinkPartner;

	/** Enemies this one summoned (terminals, mirror copies), oldest first. */
	TArray<TWeakObjectPtr<AEnemyCharacter_AF>> Summons;

	/** False silhouettes this one left, oldest first. */
	TArray<TWeakObjectPtr<AEnemyCharacter_AF>> Decoys;

	/** Server: the false silhouettes fade (death, end of play). */
	void DestroyDecoys();

	/** Server: shuts down every summoned enemy (death, end of play). */
	void DestroySummons();

	/** Lit traffic signals (bit mask, replicated for the HUD and the signal lamp). */
	UPROPERTY(Replicated)
	uint8 ActiveSignals = 0;

	/** Whether the current signal was broken (replicated: the HUD tells the team). */
	UPROPERTY(Replicated)
	bool bSignalViolated = false;

	/** Server: signal timer, step in the order, the last single signal. */
	float SignalTimer = 0.0f;
	int32 SignalStep = 0;
	ETrafficSignal_AF LastSignal = ETrafficSignal_AF::None;

	/** Server: seconds toward the next red-light penalty tick. */
	float RedPenaltyTimer = 0.0f;

	/** Hero ability systems that carry this boss's State.GreenWave now. */
	TArray<TWeakObjectPtr<UAbilitySystemComponent>> GreenWaved;

	/** Server: the lanes and the signals of the current phase (start, stop, reconfigure). */
	void SetupPhaseSignals(const FBossPhase_AF& Phase);

	/** Server: runs the signals - timer, the red-light penalty, the green high-speed window. Called every tick. */
	void UpdateTrafficSignals(float DeltaSeconds);

	/** Server: a clean signal in Network Overload - the core opens for the phase's ExposeWindow. */
	void ExposeOnSignal();

	/** Server: the exposure is over; the core closes again if the phase still holds. */
	void EndSignalExposure();

	/** Closes the core after an exposure. */
	FTimerHandle SignalExposeTimer;

	/** The signal lanes of this boss (Conductor). */
	TWeakObjectPtr<ASignalLanes_AF> SignalLanes;

	/** Every machine with a screen: colors the signal lamp by the lit signals (two alternate). */
	void UpdateSignalLamp();

	/** Hero ability systems that carry this guardian's State.AmberDomain now. */
	TArray<TWeakObjectPtr<UAbilitySystemComponent>> AmberDomained;

	/** Charge of the Amber Cascade (replicated) and whether it is striking now. */
	UPROPERTY(Replicated)
	float CascadeCharge = 0.0f;

	UPROPERTY(Replicated)
	bool bCascadeFiring = false;

	/** The cascade's warning circle and the timer of its strike. */
	TWeakObjectPtr<AActor> CascadeTelegraph;
	FTimerHandle CascadeTimer;

	/** Server: the domain aura and the cascade charge. Called every tick. */
	void UpdateAmberDomain(float DeltaSeconds);

	/** Server: the cascade strikes every hero in the domain (a dodge at the right moment avoids it). */
	void ReleaseCascade();

	/** Server: stops a cascade in progress (Awakening, death). */
	void CancelCascade();

	/** Server: center-screen message to every player. */
	void Announce(const FText& Message, float Duration) const;

	/** False silhouette / mirror copy flags (replicated: every machine draws the flicker or the glass). */
	UPROPERTY(Replicated)
	bool bDecoy = false;

	UPROPERTY(Replicated)
	bool bMirrorCopy = false;

	/** A projection that looks real (replicated: every machine drops its tint and flicker). */
	UPROPERTY(ReplicatedUsing = OnRepDecoyLook)
	bool bDecoyLooksReal = false;

	/** Clients: the projection's look changed. */
	UFUNCTION()
	void OnRepDecoyLook();

	/** Server: share of the real damage a decoy's strike deals. */
	float DecoyDamageScale = 0.0f;

	/** Laws in force and suspended laws (bits of Laws_AF::Bit). */
	UPROPERTY(Replicated)
	uint8 ActiveLaws = 0;

	UPROPERTY(Replicated)
	uint8 SuspendedLaws = 0;

	/** What the boss remembers of each hero to judge it. */
	struct FLawWatch_AF
	{
		float LastHealth = -1.0f;
		float StillTime = 0.0f;
		float LastViolation[8] = { -100.0f, -100.0f, -100.0f, -100.0f, -100.0f, -100.0f, -100.0f, -100.0f };
	};
	TMap<TWeakObjectPtr<AHeroCharacter_AF>, FLawWatch_AF> LawWatch;

	/** Seconds to the next laws. */
	float LawTimer = 0.0f;

	/** Server: judges the heroes in the arena against the laws in force; draws new laws in time. */
	void UpdateLaws(float DeltaSeconds);

	/** Server: draws the laws of the phase. */
	void PickLaws(const FBossPhase_AF& Phase);

	/** Server: the punishment of a broken law (unblockable damage and Weakening), Scale 2 for two at once. */
	void PunishHero(AHeroCharacter_AF* Hero, ELaw_AF Law, float Scale);

	/** Server: one law broken, the other kept - the Verdict opens the boss for a moment. */
	void OpenForVerdict(AHeroCharacter_AF* Hero);

	/** Server: the Verdict window ended - sealed again if the phase still judges. */
	void CloseVerdict();

	/** Server: lifts the suspension of the laws. */
	void EndLawSuspension();

	FTimerHandle VerdictTimer;
	FTimerHandle SuspensionTimer;
	FTimerHandle SealRewriteTimer;

	/** False contracts of the phase (Sealed Witness). */
	TArray<TWeakObjectPtr<AEnemyCharacter_AF>> FalseAnchors;

	/** Server: writes one false contract at a spot. */
	void SpawnFalseAnchor(FVector Spot);

	/** Server: a false contract broke - the ink lashes back, it is written again. */
	void OnFalseAnchorDied(AEnemyCharacter_AF* Anchor);

	/** Server: writes the law seals again after a suspension. */
	void RewriteSeals();

	/** Rules of the area in force (bits of Rules_AF::Bit). */
	UPROPERTY(Replicated)
	uint8 ActiveRules = 0;

	/** Seconds to the next set of rules. */
	float RuleTimer = 0.0f;

	/** Heroes this enemy's rules (gravity, acceleration) and lens domain hold now. */
	TArray<TWeakObjectPtr<UAbilitySystemComponent>> GravityHeroes;
	TArray<TWeakObjectPtr<UAbilitySystemComponent>> HasteHeroes;
	TArray<TWeakObjectPtr<UAbilitySystemComponent>> LensHeroes;

	/** Server: draws new rules in time, puts the heroes' rules and the lens domain on the heroes in range. */
	void UpdateRules(float DeltaSeconds);

	/** Server: draws the rules of the phase and announces them. */
	void PickRules(const FBossPhase_AF& Phase);

	/** The spot of the wandering weak point (0 = the usual place). Replicated: every machine aims at the same pupil. */
	UPROPERTY(ReplicatedUsing = OnRepWeakPointSpot)
	uint8 WeakPointSpot = 0;

	/** Clients: the pupil moved. */
	UFUNCTION()
	void OnRepWeakPointSpot();

	/** Seconds to the next jump of the pupil. */
	float WeakPointTimer = 0.0f;

	/** The weak point at its current spot (GetWeakPoint returns it while the pupil is away from its usual place). */
	mutable FWeakPoint_AF MovedWeakPoint;

	/** Server: moves the pupil in time. */
	void UpdateWeakPointSpot(float DeltaSeconds);

	/** The ally being repaired (replicated for the beam). */
	UPROPERTY(Replicated)
	TObjectPtr<AEnemyCharacter_AF> RepairTarget;

	/** Seconds to the next repair. */
	float RepairTimer = 0.0f;

	/** Server: repairs an ally in time - or, with a hero in the beam, the repair turns into a blow. */
	void UpdateRepair(float DeltaSeconds);

	/** Copies split off (Recursive Bit). */
	TArray<TWeakObjectPtr<AEnemyCharacter_AF>> Splits;

	/** Health a moment ago and how long the enemy has gone unhurt (Recursive Bit). */
	float LastHealthSeen = -1.0f;
	float UnhurtTime = 0.0f;

	/** Server: a Recursive Bit left alone splits off a weak copy. */
	void UpdateSplit(float DeltaSeconds);

	/** Law of Cause: the order of this heart among its boss's hearts, and on the boss the next heart that may break. */
	int32 AnchorOrder = -1;
	int32 NextAnchorOrder = 0;

	/** Server: unblockable damage and Weakening to the heroes near a place, with a message for them. */
	void LashHeroesNear(const FVector& Where, float Radius, float Damage, const FText& Message);

	/** The form shown now (The Law That Never Existed). Replicated: everybody sees the same shape. */
	UPROPERTY(ReplicatedUsing = OnRepFormIndex)
	uint8 FormIndex = 0;

	/** Clients: the form changed. */
	UFUNCTION()
	void OnRepFormIndex();

	/** Shows the static model of the current form. */
	void ApplyForm();

	/** Faces worn. */
	UPROPERTY(Replicated)
	int32 CollectedFaces = 0;

	/** The Duelist's opponent. */
	TWeakObjectPtr<AHeroCharacter_AF> DuelOpponent;

	/** When each hero struck it lately (chaotic blows). */
	TMap<TWeakObjectPtr<AHeroCharacter_AF>, TArray<float>> RecentHits;

	/** When a hero was last told why its blow did little (no message spam). */
	float LastDuelMessage = -100.0f;

	/** What a Face Thief took: the heroes and their Robbed effects. */
	TArray<TPair<TWeakObjectPtr<UAbilitySystemComponent>, FActiveGameplayEffectHandle>> Stolen;

	/** Server: gives back what this thief took. */
	void ReleaseStolen();

	/** Server: the faces of a fallen enemy go to the Collectors near it. */
	static void NotifyCollectors(const AEnemyCharacter_AF* Fallen);

	/** What the Borrowed Executioner copies. */
	UPROPERTY(Replicated)
	ECopyKind_AF CopiedKind = ECopyKind_AF::None;

	/** Seconds to the next copy. */
	float CopyTimer = 0.0f;

	/** Server: copies the hero who acted last, in time. */
	void UpdateCopy(float DeltaSeconds);

	/** The River That Accuses: true when somebody broke a law in this interval. */
	bool bLawBrokenThisInterval = false;

	/** Server: The River That Accuses opens after a clean interval. */
	void OpenForCleanInterval();

	/** Shards of the Obelisk of the phase. */
	TArray<TWeakObjectPtr<class AObeliskShard_AF>> Shards;

	/** Timer of the exposure the shards give. */
	FTimerHandle ShardTimer;

	/** True while the shards keep the Heart open. */
	bool bShardsOpen = false;

	/** Server: places the shards of a phase around the boss and seals it. */
	void SpawnShards(const FBossPhase_AF& Phase);

	/** Server: all shards charged - the boss is exposed. */
	void UpdateShards();

	/** Server: the exposure ended - the shards go dark, the boss is sealed again. */
	void ResetShards();

	/** Server: removes the shards. */
	void DestroyShards();

	/** Server: the enemies of an Elite portal are empowered (more health, stronger blows). */
	void ApplyPortalEmpowerment();

	/** Clients: the empowered look was shown. */
	bool bEmpowerShown = false;

	/** The terrace field of this boss (Architect of False Steps). Replicated: the guest's boss bar tells what the field asks. */
	UPROPERTY(Replicated)
	TObjectPtr<ATerraceField_AF> TerraceField;

	/** Projections of this boss (Saint Parallax), and the timer that shuffles them. */
	TArray<TWeakObjectPtr<AEnemyCharacter_AF>> Projections;
	FTimerHandle ShuffleTimer;

	/** Where the boss started, on the ground. */
	FVector HomeLocation = FVector::ZeroVector;

	/** Server: spawns, updates or removes the projections of a phase and starts their shuffle. */
	void SetupProjections(const FBossPhase_AF& Phase);

	/** Server: every projection starts the same attack as the boss, from its own place. */
	void MirrorAttack(int32 AttackIndex);

	/** Server: health and damage scale of a mirror copy (applied in BeginPlay). */
	float MirrorHealthScale = 1.0f;
	float MirrorDamageScale = 1.0f;

	/** Refracted shots held in the obsidian shield (replicated for the HUD). */
	UPROPERTY(Replicated)
	int32 RefractCharges = 0;

	/** Server: seconds toward the next false silhouette. */
	float DecoyTimer = 0.0f;

	/** Server: leaves a false silhouette every DecoyInterval seconds of a fight (Prismatic Walker). */
	void UpdateDecoys(float DeltaSeconds);

	/** Every machine with a screen: a decoy flickers (its body blinks out for a moment, twice a second). */
	void UpdateDecoyFlicker();

	/** Current phase (index into the data's Phases). */
	UPROPERTY(Replicated)
	int32 CurrentPhase = 0;

	/** Anchors of the current phase still standing. */
	UPROPERTY(Replicated)
	int32 AnchorsAlive = 0;

	/** Furnace heat of overheating armor (0..100). */
	UPROPERTY(Replicated)
	float Heat = 0.0f;

	/** Server: applies or removes the armor's damage reduction. */
	void SetArmor(bool bArmored);

	/** Server: the overheat window is over - armor back on, heat starts again from 0. */
	void EndOverheat();

	/** Damage reduction from the data (restored when the armor comes off). */
	float BaseDamageReduction = 0.0f;

	/** Ends the overheat window. */
	FTimerHandle OverheatTimer;

	/** Anchors spawned by this boss. */
	TArray<TWeakObjectPtr<AEnemyCharacter_AF>> Anchors;

	/** Hazardous zone spawned by this boss. */
	TWeakObjectPtr<AActor> HazardZone;

	/** Attack used by the current / last attack (index into GetAttackAt). Replicated so clients show the right windup. */
	UPROPERTY(ReplicatedUsing = OnRepSelectedAttack)
	int32 SelectedAttack = 0;

	/** Clients: the selected attack changed, update the windup pose kind. */
	UFUNCTION()
	void OnRepSelectedAttack();

	/** Tells the animator whether the selected attack is a slam (both arms) or a punch / point (one arm). */
	void UpdateAttackPose();
};
