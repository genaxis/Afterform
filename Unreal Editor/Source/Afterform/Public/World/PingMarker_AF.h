#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PingMarker_AF.generated.h"

class ACharacterBase_AF;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

/**
 * Team ping (GDD 14.15: priority marks, clear pings): a marker one player places with the middle mouse button.
 * On an enemy it follows the enemy and reads as danger; on the ground it means "here". Visible to the whole team
 * in the world (a floating diamond and a light beam) and on the HUD (label and distance, also off-screen).
 */
UCLASS()
class AFTERFORM_API APingMarker_AF : public AActor
{
	GENERATED_BODY()

public:
	APingMarker_AF();

	/** Server: sets what the ping points at and who placed it (before replication). */
	void Configure(ACharacterBase_AF* InTarget, const FString& InOwnerName, int32 InPlayerId);

	/** The enemy this ping follows, or null for a place ping. */
	ACharacterBase_AF* GetTarget() const { return Target.Get(); }

	/** Name of the player who pinged. */
	const FString& GetOwnerName() const { return OwnerName; }

	/** Color of the pinging player (each player has one). */
	FLinearColor GetPingColor() const;

	/** Color of a player slot (pings, ally markers on the compass). */
	static FLinearColor GetPlayerColor(int32 InPlayerId);

	/** Seconds this ping lives (the HUD fades it near the end). */
	float GetLifetime() const { return PingLifetime; }

	/** Seconds since the ping appeared (for the pop-in animation). */
	float GetAge() const { return Age; }

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

	/** Floating diamond above the spot. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Ping")
	TObjectPtr<UStaticMeshComponent> DiamondMesh;

	/** Thin light beam down to the spot. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|Ping")
	TObjectPtr<UStaticMeshComponent> BeamMesh;

	/** Seconds the ping stays. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Ping", meta = (ClampMin = "1"))
	float PingLifetime = 8.0f;

private:
	/** Followed enemy (replicated). */
	UPROPERTY(Replicated)
	TWeakObjectPtr<ACharacterBase_AF> Target;

	/** Name of the pinging player (replicated). */
	UPROPERTY(Replicated)
	FString OwnerName;

	/** Player id of the pinging player, picks the color (replicated). */
	UPROPERTY(Replicated)
	int32 PlayerId = 0;

	/** Seconds since the ping appeared. */
	float Age = 0.0f;

	/** Colored material of the diamond and the beam. */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> PingMaterial;
};
