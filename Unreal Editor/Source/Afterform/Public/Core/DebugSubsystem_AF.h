#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DebugSubsystem_AF.generated.h"

class AEnemyCharacter_AF;
class AHeroCharacter_AF;

/**
 * Development helpers of one game world (not a game feature): the debug panel (F1, then the digit keys), console commands
 * Afterform.Debug.* and the switches the game code asks about. Every switch acts on the machine that owns the world:
 * in single player and on a listen server's host that is the whole game; on a pure client only the visual switches
 * (telegraphs, hero attack areas, collision) have an effect.
 */
UCLASS()
class AFTERFORM_API UDebugSubsystem_AF : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** The subsystem of the world an object lives in (null outside game worlds). */
	static UDebugSubsystem_AF* Get(const UObject* WorldContext);

	/** True while enemies are frozen: no AI, no attacks, boss mechanics paused (the fight is stopped). */
	static bool AreEnemiesFrozen(const UObject* WorldContext);

	/** True while heroes use abilities without cooldowns and without spending resource. */
	static bool AreAbilitiesFree(const UObject* WorldContext);

	/** False while enemy telegraphs are hidden (their hit areas still work: only the drawing is off). */
	static bool AreEnemyTelegraphsShown(const UObject* WorldContext);

	/** True while the areas of hero melee hits are drawn for a moment when they are checked. */
	static bool AreHeroAttackAreasShown(const UObject* WorldContext);

	/** True while capsules and weak points of every character are drawn. */
	static bool IsCollisionShown(const UObject* WorldContext);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;

	// ---------- Switches (each also a console command) ----------

	/** Opens or closes the panel (F1). */
	void SetPanelOpen(bool bOpen) { bPanelOpen = bOpen; }
	bool IsPanelOpen() const { return bPanelOpen; }

	/** Stops or resumes the fight: enemy AI, attacks in progress, enemy projectiles in flight, boss mechanics. */
	void SetEnemiesFrozen(bool bFrozen);
	bool GetEnemiesFrozen() const { return bEnemiesFrozen; }

	/** God mode: heroes take no damage and no negative effects. */
	void SetGodMode(bool bEnabled);
	bool GetGodMode() const { return bGodMode; }

	/** Free abilities: no cooldowns and no resource costs for heroes (turning it on also refills them). */
	void SetAbilitiesFree(bool bFree);
	bool GetAbilitiesFree() const { return bAbilitiesFree; }

	/** Shows or hides the telegraphs of enemy attacks. */
	void SetEnemyTelegraphsShown(bool bShown) { bEnemyTelegraphsShown = bShown; }
	bool GetEnemyTelegraphsShown() const { return bEnemyTelegraphsShown; }

	/** Draws the areas of hero melee hits. */
	void SetHeroAttackAreasShown(bool bShown) { bHeroAttackAreasShown = bShown; }
	bool GetHeroAttackAreasShown() const { return bHeroAttackAreasShown; }

	/** Draws capsules and weak points. */
	void SetCollisionShown(bool bShown) { bCollisionShown = bShown; }
	bool GetCollisionShown() const { return bCollisionShown; }

	/** Game speed: 1, 0.5, 0.25, then 1 again (slow motion to read telegraphs and hits). */
	void CycleTimeScale();
	void SetTimeScale(float Scale);
	float GetTimeScale() const { return TimeScale; }

	// ---------- Actions ----------

	/** Heroes: full health, resource and ultimate charge, no negative effects, no cooldowns running. */
	void RefillHeroes();

	/** Kills every living enemy (anchors and seals do not protect them). */
	void KillAllEnemies();

	/** Puts the first hero in front of the next living boss (bosses in name order, one after another). */
	void TeleportToNextBoss();

	/** Spawns Count enemies of the data asset DA_Enemy<DataName> in front of the first hero. */
	void SpawnEnemies(const FString& DataName, int32 Count);

	/** Moves the nearest boss to phase Number (1-based; phases only go forward) by lowering its health. */
	void SetBossPhase(int32 Number);

	/** The panel's digit keys: 1..9 and 0 (= 10) run the panel line with that number. */
	void HandlePanelKey(int32 Digit);

	/** Lines of the panel: key, label and current state (for the HUD). */
	struct FPanelLine
	{
		FString Key;
		FString Label;
		FString State;
		bool bOn = false;
	};
	TArray<FPanelLine> GetPanelLines() const;

	/** Last action result, shown under the panel for a few seconds. */
	const FString& GetLastMessage() const { return LastMessage; }
	float GetLastMessageTime() const { return LastMessageTime; }

	/** First hero of the world (the local player's in single player). */
	AHeroCharacter_AF* GetFirstHero() const;

private:
	/** Remembers and shows an action result. */
	void Report(const FString& Message);

	/** Living bosses (not projections), sorted by name. */
	TArray<AEnemyCharacter_AF*> GetBosses() const;

	bool bPanelOpen = false;
	bool bEnemiesFrozen = false;
	bool bGodMode = false;
	bool bAbilitiesFree = false;
	bool bEnemyTelegraphsShown = true;
	bool bHeroAttackAreasShown = false;
	bool bCollisionShown = false;
	float TimeScale = 1.0f;

	/** Index of the last boss teleported to. */
	int32 BossCursor = -1;

	FString LastMessage;
	float LastMessageTime = -100.0f;
};
