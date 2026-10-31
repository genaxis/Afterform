#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ELHeroSwitchPoint.generated.h"

class AELHeroCharacter;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

/**
 * Prototype hero pedestal: a hero standing next to it and pressing Interact (F) becomes HeroClass.
 * Lets the test arena try every implemented hero. In the full game the hero is chosen in the Interworld (GDD 8).
 */
UCLASS()
class AFTERFORM_API AELHeroSwitchPoint : public AActor
{
	GENERATED_BODY()

public:
	AELHeroSwitchPoint();

	virtual void Tick(float DeltaSeconds) override;

	/** Hero class this pedestal turns the player into. */
	TSubclassOf<AELHeroCharacter> GetHeroClass() const { return HeroClass; }

	/** Name shown above the pedestal. */
	const FText& GetHeroName() const { return HeroName; }

	/** Distance (cm) within which a hero can use the pedestal. */
	float GetUseRadius() const { return UseRadius; }

protected:
	virtual void BeginPlay() override;

	/** Stone base. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|HeroSwitch")
	TObjectPtr<UStaticMeshComponent> BaseMesh;

	/** Floating crystal in the hero's color. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|HeroSwitch")
	TObjectPtr<UStaticMeshComponent> CrystalMesh;

	/** Hero class this pedestal turns the player into. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|HeroSwitch")
	TSubclassOf<AELHeroCharacter> HeroClass;

	/** Name shown above the pedestal. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|HeroSwitch")
	FText HeroName;

	/** Color of the crystal. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|HeroSwitch")
	FLinearColor CrystalColor = FLinearColor(0.25f, 1.0f, 0.75f);

	/** Distance (cm) within which a hero can use the pedestal. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|HeroSwitch", meta = (ClampMin = "50"))
	float UseRadius = 750.0f;

private:
	/** Server: earliest time of the next switch attempt (prevents repeating while F stays held). */
	float NextAttemptTime = 0.0f;
};
