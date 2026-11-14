#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HeroSwitchPoint_AF.generated.h"

class AHeroCharacter_AF;
class UMaterialInstanceDynamic;
class UPoseableMeshComponent;
class UVoxelAnimator_AF;
class USkeletalMeshComponent;
class UStaticMeshComponent;

/**
 * Hero pedestal: a hero standing next to it and pressing Interact (F) becomes HeroClass.
 * In the Circle of Embodiment (GDD 8.1) it carries the hero's empty shell and the HUD shows the hero's card;
 * on the test maps it is a plain crystal that lets the tester try every implemented hero.
 * Since 2026-11-12 (owner: no pedestals in the Interworld) a point can be a resident: the hero itself, in its own colors and
 * with its weapons, sitting or standing about the place (RestPose). A player who comes up and presses Interact goes into
 * that hero: the body of the resident is the player's from then on (the player appears where it rested), and the hero the
 * player left goes back to its own place. A hero somebody plays is not at its place, so no two players wear one hero.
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

	/** True for a hero shown in the Interworld (a shell on a pedestal, or a resident): the HUD shows the hero's card near it. */
	bool ShowsShell() const { return bShowShell || bResident; }

	/** True for a resident: the hero itself resting in the Interworld, no pedestal. */
	bool IsResident() const { return bResident; }

	/** True while some player wears this hero: the resident is not at its place and cannot be entered. */
	bool IsTaken() const { return bTaken; }

	/** The pose the resident rests in (a clip of VoxelClips_AF; none = it stands as heroes stand). */
	FName GetRestPose() const { return RestPose; }

	/** Seconds the resident has been going into its resting pose (0 = it has not moved out of its first frame). */
	float GetRestTime() const;

	/** True when the resident's body is posed (not in the rest pose of its model). */
	bool IsResidentPosed() const;

	/** What the resident's animator is doing, in one line (for tests and logs). */
	FString DescribeResident() const;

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

	/** The hero's own body with its weapons, for a resident. */
	UPROPERTY(VisibleAnywhere, Category = "Afterform|Interworld")
	TObjectPtr<UPoseableMeshComponent> ResidentBody;

	UPROPERTY(VisibleAnywhere, Category = "Afterform|Interworld")
	TObjectPtr<UVoxelAnimator_AF> ResidentAnimator;

	/** The stone a sitting resident sits on. */
	UPROPERTY(VisibleAnywhere, Category = "Afterform|Interworld")
	TObjectPtr<UStaticMeshComponent> SeatMesh;

	/** A resident: the hero itself rests here, no pedestal and no pale shell. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|HeroSwitch")
	bool bResident = false;

	/** How the resident rests: HubSit, HubKneel, HubLean, HubWatch, or none. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|HeroSwitch")
	FName RestPose;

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

	/** Puts the hero itself at its place, in its pose. */
	void SetupResident();

	/** True while some player wears this hero. */
	bool bTaken = false;

	/** Server: earliest time of the next switch attempt (prevents repeating while F stays held). */
	float NextAttemptTime = 0.0f;
};
