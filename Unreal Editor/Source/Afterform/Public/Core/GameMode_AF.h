#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameMode_AF.generated.h"

enum class ETeamEvent_AF : uint8;

class AHeroCharacter_AF;
class ASoulShell_AF;

/**
 * Game mode of a dimension run. Owns the death rules (GDD 14.16, 17):
 * - Solo: the first death starts the Return Protocol (return at a safe point, protection, debuff, scar);
 *   the second death in the same dimension ends the attempt.
 * - Co-op: a fallen hero enters Soul Form while at least one ally lives; an ally restores them at their shell.
 *   When nobody is left alive the attempt ends.
 */
UCLASS()
class AFTERFORM_API AGameMode_AF : public AGameModeBase
{
	GENERATED_BODY()

public:
	AGameMode_AF();

	/** Called by a hero on the server when its health reaches zero. */
	void HandleHeroOutOfHealth(AHeroCharacter_AF* Hero);

	/** Returns all heroes controlled by players. */
	TArray<AHeroCharacter_AF*> GetAllHeroes() const;

	/**
	 * Replaces a player's hero with a hero of NewHeroClass at the same spot (server only).
	 * The old kit is removed and the new hero starts fresh; the Return Protocol state stays with the player.
	 * Refused while dead, in Soul Form, or with enemies within SwitchEnemyDistance (bForce skips that check; used by tests).
	 * Returns the new hero, or null if refused.
	 */
	AHeroCharacter_AF* SwitchHero(AHeroCharacter_AF* Hero, TSubclassOf<AHeroCharacter_AF> NewHeroClass, bool bForce = false);

	/** Co-op: switches the hero into Soul Form and leaves a shell allies can restore (public for tests). */
	void StartSoulForm(AHeroCharacter_AF* Hero);

	/** A hero jumped off the Immersion Edge: everyone moves to TargetMap as their chosen hero after DiveDelay seconds. */
	void BeginDive(const FString& TargetMap);

	/** The team opened a portal: everyone moves to TargetMap after DiveDelay seconds. */
	void BeginPortalTravel(const FString& TargetMap);

	/** The team took the way home: the attempt is over and everyone moves to the Interworld. */
	void BeginReturnHome();

	/** The team takes an unfinished attempt up again: back to the dimension it stopped in (GDD 23.14). */
	void BeginResume();

	/** The team enters the Heart of the Rift (GDD 26.4): an attempt of its own. */
	void BeginFinale();

	/**
	 * A guest asks to come in. The test tool Afterform.Net.RejectLogins turns the next guests away here, the way a host that
	 * is still loading its map does over Steam: it proves that a guest follows its host through refusals.
	 */
	virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;

	/** A player left: everyone is told the thread to them is severed (GDD 22.14); a player who comes back is greeted. */
	virtual void Logout(AController* Exiting) override;

	/** Sends a center-screen message to every player. */
	void BroadcastMessage(const FText& Message, float Duration) const;

	/**
	 * Tells every player's team chat what happened to a player (Who); Other is the second player of the event, if any
	 * (owner, 2026-11-16: the chat also carries the team's events). Nothing is said while the team is leaving the map.
	 */
	void TellTeam(ETeamEvent_AF Event, const APlayerState* Who, const APlayerState* Other = nullptr) const;

	/** A player who chose a hero earlier spawns as that hero, on any map. */
	virtual UClass* GetDefaultPawnClassForController_Implementation(AController* InController) override;

	/** A player arrived: during a run the wallet, the artifacts and the hero's state come back. */
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;

protected:
	/** Solo second chance: brings the hero back after ReturnDelay seconds. */
	void StartReturnProtocol(AHeroCharacter_AF* Hero);

	/** Marks the second chance as spent and leaves its scar until the end of the dimension. */
	void SpendSecondChance(AHeroCharacter_AF* Hero);

	/** Executes the delayed part of the Return Protocol. */
	void FinishReturnProtocol(TWeakObjectPtr<AHeroCharacter_AF> WeakHero);

	/** Ends the attempt for everybody and restarts the level after RestartDelay seconds. */
	void EndAttempt();

	/** After a defeat: home to the Interworld during a run, a reload of the level on a map opened on its own. */
	void RestartAttempt();

	/** Seconds between the death and the Return Protocol: lets the player read what killed them. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Death")
	float ReturnDelay = 1.5f;

	/** Share of maximum health restored by the Return Protocol. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Death", meta = (ClampMin = "0.05", ClampMax = "1"))
	float ReturnHealthFraction = 0.5f;

	/** Seconds of invulnerability right after returning. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Death", meta = (ClampMin = "0"))
	float ReturnProtectionDuration = 3.0f;

	/** Seconds of the strong Return Protocol debuff. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Death", meta = (ClampMin = "0"))
	float ReturnWeaknessDuration = 20.0f;

	/** Seconds before the level restarts after the attempt ends. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Death", meta = (ClampMin = "0"))
	float RestartDelay = 6.0f;

	/** Seconds between the jump and the change of map: the fall has to be felt. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Interworld", meta = (ClampMin = "0"))
	float DiveDelay = 1.3f;

	/** A hero cannot be switched while a living enemy is closer than this (cm). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Heroes", meta = (ClampMin = "0"))
	float SwitchEnemyDistance = 4500.0f;

	/** Class of the shell left behind by a hero in Soul Form. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Death")
	TSubclassOf<ASoulShell_AF> SoulShellClass;

private:
	/** True once the attempt has ended (prevents double restarts). */
	bool bAttemptOver = false;

	/** Moves everyone to TargetMap after DiveDelay seconds, once. */
	void TravelSoon(const FString& TargetMap, const FText& Message);

	/** True once a dive has started (the Edge may report several heroes). */
	bool bDiving = false;

public:
	/** True from the moment a map change was started (the jump into the Well, a portal): nothing sets a hero back any more. */
	bool IsLeavingMap() const { return bDiving; }

private:

	/** True when the attempt that just ended was a real run: the defeat leads home. */
	bool bDefeatGoesHome = false;

	/** Keys of the players who left this map; one who comes back is greeted (GDD 22.13). */
	TSet<FString> SeveredKeys;
};
