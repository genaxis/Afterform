#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HeroSwitchPoint_AF.generated.h"

class AHeroCharacter_AF;
class UMaterialInstanceDynamic;
class USkeletalMeshComponent;
class UStaticMeshComponent;

/**
 * Hero pedestal: a hero standing next to it and pressing Interact (F) becomes HeroClass.
 * In the Circle of Embodiment (GDD 8.1) it carries the hero's empty shell and the HUD shows the hero's card;
 * on the test maps it is a plain crystal that lets the tester try every implemented hero.
 */
UCLASS()
class AFTERFORM_API AHeroSwitchPoint_AF : public AActor
{
	GENERATED_BODY()

public:
	AHeroSwitchPoint_AF();

	virtual void Tick(float DeltaSeconds) override;

	/** Hero class this pedestal turns the player into. */
	TSubclassOf<AHeroCharacter_AF> GetHeroClass() const { return HeroClass; }

	/** Name shown above the pedestal. */
	const FText& GetHeroName() const { return HeroName; }

	/** Distance (cm) within which a hero can use the pedestal. */
	float GetUseRadius() const { return UseRadius; }

	/** True for a pedestal of the Circle of Embodiment: it shows a shell, and the HUD shows the hero's card near it. */
	bool ShowsShell() const { return bShowShell; }

protected:
	virtual void BeginPlay() override;

	/** Stone base. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|HeroSwitch")
	TObjectPtr<UStaticMeshComponent> BaseMesh;

	/** Floating crystal in the hero's color. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|HeroSwitch")
	TObjectPtr<UStaticMeshComponent> CrystalMesh;

	/** Empty shell of the hero: its model in the idle pose, in the color of souls. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Afterform|HeroSwitch")
	TObjectPtr<USkeletalMeshComponent> ShellMesh;

	/** The pale shell when the hero is one Static Mesh (2026-11-08). */
	UPROPERTY(VisibleAnywhere, Category = "Afterform|Interworld")
	TObjectPtr<UStaticMeshComponent> StaticShellMesh;

	/** Shows the shell instead of the crystal. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|HeroSwitch")
	bool bShowShell = false;

	/** Hero class this pedestal turns the player into. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|HeroSwitch")
	TSubclassOf<AHeroCharacter_AF> HeroClass;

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
	/** Puts the hero's model on the pedestal. */
	void SetupShell();

	/** Server: earliest time of the next switch attempt (prevents repeating while F stays held). */
	float NextAttemptTime = 0.0f;
};
