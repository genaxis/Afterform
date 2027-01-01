#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Core/Types_AF.h"
#include "AbilitySystem/AbilitySet_AF.h"
#include "Characters/VoxelAnimator_AF.h"
#include "CharacterData_AF.generated.h"

class UAnimSequence;
class UEnemyData_AF;
class UMaterialInterface;
class USkeletalMesh;
class UStaticMesh;

/**
 * One phase of a mini-boss or boss (GDD 14.14: phases change behavior, not only damage).
 * A phase starts when health falls below StartsBelowHealth and replaces the attacks the boss uses.
 * It can raise Phase Anchors (GDD 7.7): objects that keep the boss invulnerable until they are destroyed,
 * and turn the middle of the boss arena into a hazardous zone.
 */
USTRUCT(BlueprintType)
struct AFTERFORM_API FBossPhase_AF
{
	GENERATED_BODY()

	/** Name shown on the boss bar and announced when the phase starts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Boss")
	FText Name;

	/** The phase starts when health (0..1) falls below this. The first phase uses 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Boss", meta = (ClampMin = "0", ClampMax = "1"))
	float StartsBelowHealth = 1.0f;

	/** Attacks of this phase (the first one is the one the boss "walks" toward; bosses that stand still only turn). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Boss")
	TArray<FEnemyAttack_AF> Attacks;

	/** Anchors raised when the phase starts; the boss cannot be hurt while any of them stands. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Boss", meta = (ClampMin = "0", ClampMax = "8"))
	int32 AnchorCount = 0;

	/** Enemy data of the anchors (stationary enemies with health, so every hero can break them). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Boss")
	TObjectPtr<UEnemyData_AF> AnchorData;

	/** Distance of the anchors from the boss, in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Boss", meta = (ClampMin = "0"))
	float AnchorDistance = 2200.0f;

	/** Radius of the hazardous zone around the boss from this phase on (0 = none), in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Boss", meta = (ClampMin = "0"))
	float HazardRadius = 0.0f;

	/** Effect and buildup per second of that zone. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Boss")
	EStatusEffect_AF HazardEffect = EStatusEffect_AF::Burning;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Boss", meta = (ClampMin = "0"))
	float HazardBuildupPerSecond = 40.0f;

	/**
	 * Overheating armor (Talos Varlo, GDD 15): the boss takes reduced damage and its weak point is closed; every attack it
	 * releases heats its furnaces, at 100 heat they overheat - armor off, weak point open and shown to all for a while.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Boss")
	bool bOverheatingArmor = false;

	/** Share of damage the armor stops while not overheated (0..0.9). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Boss", meta = (EditCondition = "bOverheatingArmor", ClampMin = "0", ClampMax = "0.9"))
	float ArmorDamageReduction = 0.65f;

	/** Heat added by every attack the boss releases (100 = overheat). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Boss", meta = (EditCondition = "bOverheatingArmor", ClampMin = "1"))
	float HeatPerAttack = 34.0f;

	/** Seconds the boss stays overheated (exposed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Boss", meta = (EditCondition = "bOverheatingArmor", ClampMin = "0.5"))
	float OverheatWindow = 5.0f;

	/**
	 * The chain re-forges itself (Aspect of Tarvel): when the exposure window after breaking the anchors ends and the
	 * phase is still going, the anchors rise again and the boss is invulnerable again.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Boss")
	bool bReforgeAnchors = false;

	/**
	 * Signal lanes (Conductor of the Thirteenth Line, GDD 15.9: controls the electrical routes and changes which sections
	 * are safe): a field of parallel lanes (ASignalLanes_AF) near the boss. Every LaneInterval seconds some lanes light up
	 * amber (warning) and then go live - standing in a live lane hurts and builds Shock.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Signals")
	bool bSignalLanes = false;

	/** Number of lanes (they run along X and are stacked along Y). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Signals", meta = (EditCondition = "bSignalLanes", ClampMin = "2", ClampMax = "12"))
	int32 LaneCount = 6;

	/** How many lanes go live at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Signals", meta = (EditCondition = "bSignalLanes", ClampMin = "1"))
	int32 LiveLanes = 2;

	/** Line Fault: how many lanes show a false warning (they flicker dimly and never go live). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Signals", meta = (EditCondition = "bSignalLanes", ClampMin = "0"))
	int32 FalseLanes = 0;

	/** Schedule Change: the next schedule is the opposite of the last (safe lanes go live, live lanes become safe). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Signals", meta = (EditCondition = "bSignalLanes"))
	bool bSwapLanes = false;

	/** Seconds of one schedule (warning + live), and of its warning. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Signals", meta = (EditCondition = "bSignalLanes", ClampMin = "1"))
	float LaneInterval = 6.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Signals", meta = (EditCondition = "bSignalLanes", ClampMin = "0.5"))
	float LaneWarning = 2.0f;

	/** Center of the lane field relative to the boss's feet (world axes), and its size along X and Y, in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Signals", meta = (EditCondition = "bSignalLanes"))
	FVector LaneFieldOffset = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Signals", meta = (EditCondition = "bSignalLanes"))
	FVector2D LaneFieldSize = FVector2D(10000.0f, 7200.0f);

	/** Damage and Shock buildup per second for a hero standing in a live lane. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Signals", meta = (EditCondition = "bSignalLanes", ClampMin = "0"))
	float LaneDamagePerSecond = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Signals", meta = (EditCondition = "bSignalLanes", ClampMin = "0"))
	float LaneShockPerSecond = 70.0f;

	/**
	 * Traffic signals (Mother Traffic Core): how many signals are lit at once (0 = none). With 1 they come in order red,
	 * yellow, green; with 2 in pairs. Red punishes running, yellow brings targeting lines, green speeds the heroes up and
	 * brings dash enemies (the boss's attacks pick their signal through FEnemyAttack_AF::RequiredSignal).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Signals", meta = (ClampMin = "0", ClampMax = "2"))
	int32 SignalsAtOnce = 0;

	/** Seconds a signal (or a pair) stays lit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Signals", meta = (ClampMin = "2"))
	float SignalDuration = 9.0f;

	/**
	 * Network Overload: the boss cannot be hurt, signals come one at a time in a random order, and a signal completed
	 * cleanly (nobody ran under red, nobody was hit by yellow, every green dash enemy destroyed) exposes it.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Signals")
	bool bSignalExposes = false;

	/** Seconds the boss stays exposed after a clean signal. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Signals", meta = (EditCondition = "bSignalExposes", ClampMin = "1"))
	float ExposeWindow = 6.0f;

	/** Amber Domain (Aspect of Lumar): how fast the heroes' actions overload in this phase (1 = normal). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Amber", meta = (ClampMin = "0"))
	float OverloadScale = 1.0f;

	/** Amber Domain: personal resource drained from every hero in the domain per second (use it or lose it). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Amber", meta = (ClampMin = "0"))
	float ResourceDrainPerSecond = 0.0f;

	/**
	 * Amber Cascade: seconds for the boss to charge a cascade that strikes every hero in the domain (0 = none). Damage to
	 * the boss slows the charge down; an Awakening used in the domain breaks it at once and exposes the boss.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Amber", meta = (ClampMin = "0"))
	float CascadeChargeTime = 0.0f;

	/** Damage of the cascade (unblockable: only a dodge at the right moment avoids it). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Amber", meta = (ClampMin = "0"))
	float CascadeDamage = 30.0f;

	/**
	 * Terrace field (Architect of False Steps): a grid of platforms (ATerraceField_AF) laid near the boss; the mode says what
	 * it does in this phase. True Path also seals the boss and uses ExposeWindow.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Terraces")
	ETerraceMode_AF TerraceMode = ETerraceMode_AF::None;

	/** Center of the terrace field relative to the boss's feet (world axes), in cm (the field lies on the ground there). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Terraces")
	FVector TerraceFieldOffset = FVector::ZeroVector;

	/** Seconds of one cycle of the field, and of its warning (marks shown -> strike / move). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Terraces", meta = (ClampMin = "1"))
	float TerraceInterval = 7.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Terraces", meta = (ClampMin = "0.5"))
	float TerraceWarning = 2.0f;

	/** False steps (False Staircase, Fracture) or false paths (True Path) marked every cycle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Terraces", meta = (ClampMin = "0"))
	int32 TerraceFalseMarks = 3;

	/** Fracture: platforms that rise or sink a level every cycle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Terraces", meta = (ClampMin = "0"))
	int32 TerraceShifts = 0;

	/** Damage and Distortion buildup of a false step's (or a false path's) strike. A dodge at that moment avoids it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Terraces", meta = (ClampMin = "0"))
	float TerraceDamage = 14.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Terraces", meta = (ClampMin = "0"))
	float TerraceDistortion = 40.0f;

	/**
	 * Projections (Saint Parallax, GDD 15.9: real attacks hidden among false projections): displaced silhouettes of the
	 * boss standing on a ring around its arena. Every attack the boss starts, each projection starts too, from its own
	 * place. A projection has 1 health and casts no shadow; broken ones come back at the next shuffle.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Parallax", meta = (ClampMin = "0", ClampMax = "6"))
	int32 Projections = 0;

	/** Share of the real damage a projection's strike deals (0 = only a warning). Projections never build up effects. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Parallax", meta = (ClampMin = "0", ClampMax = "1"))
	float ProjectionDamageScale = 0.0f;

	/**
	 * Perspective Decomposition: projections look real (no violet tint, no flicker, real-looking warnings). Only the
	 * shadow and the lit central lens tell the real boss.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Parallax")
	bool bProjectionsLookReal = false;

	/** Seconds between shuffles: the boss and its projections trade places on the ring (0 = never). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Parallax", meta = (ClampMin = "0"))
	float ProjectionShuffleInterval = 0.0f;

	/** Radius of the ring the boss and its projections stand on, around the boss's starting point, in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Parallax", meta = (ClampMin = "0"))
	float ProjectionRingRadius = 2700.0f;

	// ---------- Archive of the Nameless: contracts and laws ----------

	/**
	 * Sealed Witness: false contracts standing among the real anchors (the real ones are AnchorCount). Breaking a false
	 * one lashes the heroes near it with ink and it is written again after a few seconds; only the real ones open the boss.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Archive", meta = (ClampMin = "0"))
	int32 FalseAnchorCount = 0;

	/** Data of a false contract (its look tells it apart, or, in Blind Name, does not). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Archive")
	TObjectPtr<UEnemyData_AF> FalseAnchorData;

	/** Damage of the ink that lashes the heroes near a broken false contract. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Archive", meta = (ClampMin = "0"))
	float FalseAnchorBacklash = 12.0f;

	/** The real contracts are tied to the boss by a line of ink (the behavior that tells them when they look alike). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Archive")
	bool bTetherRealAnchors = false;

	/** Laws the boss draws from (Judge of Unwritten Names, Aspect of Ordis). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Archive")
	TArray<ELaw_AF> Laws;

	/** Laws in force at once (0 = no laws in this phase). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Archive", meta = (ClampMin = "0"))
	int32 LawsAtOnce = 0;

	/** Seconds between new laws. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Archive", meta = (ClampMin = "1"))
	float LawInterval = 12.0f;

	/** "Do not stand close": the distance of the law, cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Archive", meta = (ClampMin = "0"))
	float LawCloseRadius = 1800.0f;

	/** Damage of a punishment (unblockable), with a Weakening buildup. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Archive", meta = (ClampMin = "0"))
	float LawPunishDamage = 14.0f;

	/**
	 * Verdict: the boss is sealed; a hero who breaks exactly one of the laws in force and keeps the other opens it for
	 * ExposeWindow seconds; breaking both at once is punished twice.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Archive")
	bool bLawVerdict = false;

	/** The phase anchors are law seals: they do not protect the boss; breaking one suspends a law for LawSuspendTime. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Archive")
	bool bAnchorsSuspendLaws = false;

	/** Seconds a broken law seal suspends a law (the seals are written again after it). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Archive", meta = (ClampMin = "0"))
	float LawSuspendTime = 10.0f;

	/** Entropy Engine: the rules of the area this phase draws from (None = a rest), RulesAtOnce at a time. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Entropy")
	TArray<EAreaRule_AF> Rules;

	/** How many rules hold at once (0 = the phase sets no rules). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Entropy", meta = (ClampMin = "0"))
	int32 RulesAtOnce = 0;

	/** Seconds between new sets of rules. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Entropy", meta = (ClampMin = "1"))
	float RuleInterval = 10.0f;

	/** Entropy Engine Core (Law of Cause): the hearts of the phase, to be broken in this order; a wrong one brings them all back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Entropy")
	TArray<TObjectPtr<UEnemyData_AF>> OrderedAnchors;

	/** Damage (through the guard) to the heroes near a heart broken out of order. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Entropy", meta = (ClampMin = "0"))
	float OrderBacklash = 14.0f;

	/**
	 * Inverted Mechanic (Repair Paradox): the phase anchors are repair pylons - they do not protect the boss, they repair
	 * it (enemy data Repair*), and when all are broken they are built again after 12 s.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Entropy")
	bool bAnchorsRepair = false;

	/** Lens Without a Centre: places the weak point (the pupil) jumps between, as offsets from the body centre. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Silicon")
	TArray<FVector> WeakPointSpots;

	/** Seconds between two jumps of the pupil. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Silicon", meta = (ClampMin = "0.5"))
	float WeakPointShiftInterval = 5.0f;

	/** Lens Without a Centre: heroes in range lose their markers (State.Redacted) while this phase holds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Silicon")
	bool bLensDomain = false;

	/**
	 * Masked Toll Collector (Passage Toll): the phase anchors are masks that empower the boss instead of protecting it -
	 * each one standing makes its blows 20% stronger and it takes 15% less; masks left standing when the phase ends become
	 * its faces (Foreign Faces).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|River")
	bool bAnchorsEmpower = false;

	/** Borrowed Executioner: it copies the action of the hero who acted last (attacks bound by RequiredCopy). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|River")
	bool bCopyHeroes = false;

	/** Seconds between two copies. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|River", meta = (ClampMin = "1"))
	float CopyInterval = 8.0f;

	/** It may copy a dash or a guard too (Foreign Sentence); otherwise only a strike or a shot. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|River")
	bool bCopyDefense = false;

	/** Executioner's Face: chaotic blows (more than five in 2 s from one hero) are punished with Bleeding. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|River")
	bool bPunishChaos = false;

	/**
	 * The River That Accuses: the laws judge the team - a broken law floods the ground under the offender, and the boss,
	 * sealed in this phase, opens only after a whole interval in which nobody broke a law.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|River")
	bool bCollectiveLaws = false;

	/** Heart of the Rift (Interworld): shards of the Obelisk the heroes must hold; all charged expose the sealed boss. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Finale", meta = (ClampMin = "0"))
	int32 ObeliskShards = 0;

	/** Seconds of standing beside a shard that charge it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Finale", meta = (ClampMin = "0.5"))
	float ShardChargeTime = 6.0f;
};

/** How the rim around a hero's heart in the HUD looks (owner, 2026-11-16: every hero has an interface of its own theme). */
UENUM(BlueprintType)
enum class EHudRim_AF : uint8
{
	/** A plain band. */
	Plain,

	/** Links of a chain, every second one dark. */
	Chain,

	/** A band with small branches of coral. */
	Coral,

	/** Segments with notches and bolts. */
	Machine,

	/** Tongues of flame along the band. */
	Flame,

	/** Round studs, like a gilded or sealed rim. */
	Studs,

	/** Stitches across the band, like a scar sewn up. */
	Stitches
};

/**
 * The hero's own look of the HUD (owner, 2026-11-16): the hero block, the resource strip and the ability slots are drawn
 * in these five tones and with this rim; everything else of the HUD is the common interface. Five tones from light to
 * dark, stored as linear colors like every color of the HUD (the editor's color picker shows them as the screen does;
 * Utilities/CreateTestContent.py turns its table of screen tones into linear ones).
 */
USTRUCT(BlueprintType)
struct FHudTheme_AF
{
	GENERATED_BODY()

	/** False until the theme is filled in: the HUD then builds one from the color of the health emblem. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|HUD")
	bool bThemed = false;

	/** The lightest tone: the pictures of the abilities, the light edge of the arc of health. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|HUD")
	FLinearColor Light = FLinearColor(0.95f, 0.9f, 0.78f);

	/** The bright tone: the health that is left, the names, the Awakening. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|HUD")
	FLinearColor Bright = FLinearColor(0.85f, 0.25f, 0.2f);

	/** The middle tone: the lit half of the slots' backgrounds, the rim. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|HUD")
	FLinearColor Middle = FLinearColor(0.55f, 0.15f, 0.14f);

	/** The deep tone: the lost health, the dark half of the slots' backgrounds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|HUD")
	FLinearColor Deep = FLinearColor(0.3f, 0.08f, 0.08f);

	/** The darkest tone: the outlines of the pictures, the backing of the resource strip. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|HUD")
	FLinearColor Dark = FLinearColor(0.1f, 0.04f, 0.05f);

	/** How the rim around the heart looks. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|HUD")
	EHudRim_AF Rim = EHudRim_AF::Plain;
};

/** The emblem and health arc in one hero's HUD (GDD 21.3). */
USTRUCT(BlueprintType)
struct FHealthEmblem_AF
{
	GENERATED_BODY()

	/** Icon name (T_Icon_<Icon>). An empty or missing icon uses the standard heart icon. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|HUD")
	FName Icon;

	/** Localized title of the emblem's tooltip. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|HUD")
	FText Title;

	/** Tooltip title color, also used to build the HUD palette when the hero has no theme. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|HUD")
	FLinearColor Color = FLinearColor(0.78f, 0.08f, 0.1f);

	/** The border between filled and empty health is straight instead of slanted. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|HUD")
	bool bStraight = false;
};

/** What crowns a hero's Return Tree. */
UENUM(BlueprintType)
enum class ETreeCrown_AF : uint8
{
	/** Nothing. */
	None,

	/** A ring of stones around the top. */
	Ring,

	/** Blades standing up. */
	Blades,

	/** Strands hanging down. */
	Strands,

	/** A cap of slabs. */
	Cap
};

/**
 * The look of a hero's Return Tree at the Obelisk (GDD 18.1; owner, 2026-11-12: every hero's tree has its own model).
 * AObelisk_AF builds the tree of blocks from these numbers.
 */
USTRUCT(BlueprintType)
struct FTreeLook_AF
{
	GENERATED_BODY()

	/** Stone of the trunk, the roots and the boughs. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Tree")
	TObjectPtr<UMaterialInterface> Trunk;

	/** Stone of the tree's marks: the tips of the boughs and the crown. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Tree")
	TObjectPtr<UMaterialInterface> Marks;

	/** Height of the trunk (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Tree", meta = (ClampMin = "500.0"))
	float Height = 2300.0f;

	/** Thickness of the trunk at its foot (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Tree", meta = (ClampMin = "50.0"))
	float Girth = 300.0f;

	/** How far the trunk winds around the upright at its top (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Tree", meta = (ClampMin = "0.0"))
	float Wind = 0.0f;

	/** How much the trunk leans: cm sideways for every cm of height. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Tree", meta = (ClampMin = "0.0"))
	float Lean = 0.0f;

	/** How the boughs rise (1) or stay level (0) on their way out. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Tree", meta = (ClampMin = "0.0"))
	float Rise = 0.55f;

	/** What crowns the tree. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Tree")
	ETreeCrown_AF Crown = ETreeCrown_AF::None;
};

/**
 * Data of one playable hero (GDD 12): name, role, resource, attributes and ability sets.
 * One asset per hero, for example DA_Hero_Hans.
 */
UCLASS(BlueprintType, Const)
class AFTERFORM_API UHeroData_AF : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Stable code of the hero used by saves and tables (HERO_001...). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Hero")
	FName HeroCode;

	/** Name shown to the player. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Hero")
	FText DisplayName;

	/** Short role description (heavy swordsman, scout archer...). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Hero")
	FText Role;

	/** Name of the personal resource shown in the HUD (Resolve, Focus, Order...). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Hero")
	FText ResourceName;

	/** Color of the resource bar. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Hero")
	FLinearColor ResourceColor = FLinearColor(1.0f, 0.55f, 0.15f);

	/** Card in the Circle of Embodiment (GDD 8.1, 12): the hero's weapons by name. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Hero|Card")
	FText WeaponNames;

	/** Card: the hero's style, the core theme of Afterform_GameData, sheet HEROES. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Hero|Card")
	FText Style;

	/** Card: the hero's native dimension. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Hero|Card")
	FText NativeDimension;

	/** Card: what the hero does in Soul Form. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Hero|Card")
	FText SoulFeature;

	/** Placeholder body color until the voxel model is imported. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Hero")
	FLinearColor BodyColor = FLinearColor(0.2f, 0.55f, 0.6f);

	/** The look of the hero's Return Tree at the Obelisk. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Hero")
	FTreeLook_AF TreeLook;

	/** The hero's own look of the HUD: the tones and the rim of the hero block, the resource strip and the ability slots. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Hero")
	FHudTheme_AF HudTheme;

	/** Icon, tooltip and health arc cut of this hero. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Hero")
	FHealthEmblem_AF HealthEmblem;

	/** Starting attributes. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Hero")
	FAttributeDefaults_AF Attributes;

	/** Ability sets granted when the hero spawns (shared movement, personal kit, unlocked Return Tree nodes). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Hero")
	TArray<TObjectPtr<UAbilitySet_AF>> AbilitySets;

	/** Voxel model of the hero (rigid skeletal mesh made by Utilities/VoxToGltf.py). Empty = placeholder cylinder. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Model")
	TObjectPtr<USkeletalMesh> BodyModel;

	/**
	 * The voxel model as one Static Mesh (Utilities/VoxToFbx.py -> Utilities/ImportVoxelModels.py; owner, 2026-11-08): origin on the
	 * ground between the feet, front +X, every body part its own material slot, sockets at the joints for the weapons. It is
	 * shown rigid, in its rest pose, and wins over BodyModel.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Model")
	TObjectPtr<UStaticMesh> StaticBody;

	/** How the model holds its weapons (decides attack, guard and aiming poses). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Model")
	EVoxelPoseStyle_AF PoseStyle = EVoxelPoseStyle_AF::Unarmed;

	/** Weapons and items attached to the model's bones. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Model")
	TArray<FWeaponModel_AF> Weapons;

	/** Model of the hero's projectile (Gwil's Kasken arrow). Empty = a glowing streak. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Model")
	TObjectPtr<UStaticMesh> ProjectileModel;

	/**
	 * Animation clips by name (Idle, Walk, Jog, Run, AttackLight1, Aim...: see VoxelClips_AF).
	 * Filled by the console command Afterform.BakeAnimations; any clip can be replaced by a hand-made one.
	 * Missing clips are posed live from code.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Model")
	TMap<FName, TObjectPtr<UAnimSequence>> Animations;
};

/**
 * Data of one enemy archetype (GDD 15): role, attributes, the single readable attack and look.
 * One asset per enemy, for example DA_Enemy_ChainWorker.
 */
UCLASS(BlueprintType, Const)
class AFTERFORM_API UEnemyData_AF : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Stable code of the enemy (ENEMY_001...). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Enemy")
	FName EnemyCode;

	/** Name shown to the player. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Enemy")
	FText DisplayName;

	/** Combat role: decides how the AI moves. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Enemy")
	EEnemyRole_AF Role = EEnemyRole_AF::Frontline;

	/** Starting attributes. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Enemy")
	FAttributeDefaults_AF Attributes;

	/** The enemy's main attack (the AI walks into its trigger distance). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Enemy")
	FEnemyAttack_AF Attack;

	/** More attacks (elites, bosses). The AI picks among the attacks whose trigger distance the target is in, alternating. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Enemy")
	TArray<FEnemyAttack_AF> ExtraAttacks;

	/** Elite (GDD 15): stronger, and readable without text: bigger body, gold nameplate and bars. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Enemy")
	bool bElite = false;

	/**
	 * Mini-bosses and bosses: phases by health. When set, the attacks of the current phase replace Attack / ExtraAttacks.
	 * The HUD shows a boss bar with the phase name and marks at the phase thresholds.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Boss")
	TArray<FBossPhase_AF> Phases;

	/** Weak point: where precise shots deal double damage (GDD 14.14). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Enemy")
	FWeakPoint_AF WeakPoint;

	/** Distance at which the enemy notices heroes. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Enemy", meta = (ClampMin = "0"))
	float AggroRange = 7500.0f;

	/** Ranged enemies try to stay at this distance. 0 = walk right up to the target. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Enemy", meta = (ClampMin = "0"))
	float PreferredDistance = 0.0f;

	/** Placeholder body color: the role must be readable from far away (GDD 14.10). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Enemy")
	FLinearColor BodyColor = FLinearColor(0.55f, 0.12f, 0.1f);

	/** Placeholder body scale: heavy enemies are wide, ranged ones tall and thin, flankers low. Also sizes the capsule. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Enemy")
	FVector BodyScale = FVector(1.0f, 1.0f, 1.0f);

	/** Voxel model (Utilities/MakeEnemyModels.py -> VoxToGltf -> ImportVoxelModels). Empty = the placeholder cylinder. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Model")
	TObjectPtr<USkeletalMesh> BodyModel;

	/**
	 * The voxel model as one Static Mesh (Utilities/VoxToFbx.py -> Utilities/ImportVoxelModels.py; owner, 2026-11-08): origin on the
	 * ground between the feet, front +X, every body part its own material slot, sockets at the joints for the weapons. It is
	 * shown rigid, in its rest pose, and wins over BodyModel.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Model")
	TObjectPtr<UStaticMesh> StaticBody;

	/** Rigid voxel model for enemies that do not move their limbs (chain anchors, totems). Used when BodyModel is empty. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Model")
	TObjectPtr<UStaticMesh> StaticModel;

	/** Weapons carried by the voxel model (Talos Varlo's forge hammer). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Model")
	TArray<FWeaponModel_AF> Weapons;

	/** True for enemies that hold their place and only turn toward the target (the Warden). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Enemy")
	bool bStationary = false;

	/**
	 * Weight of the Chain (Aspect of Tarvel): heroes inside the aggro range carry State.ChainWeight, so their posture
	 * (the stamina of blocking and dodging) recovers much slower.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Boss")
	bool bChainWeightAura = false;

	/**
	 * Support aura (Anchor Acolyte, GDD 15: strengthens nearby enemies): allies within this radius (cm) are chained to
	 * the support and carry State.Fortified - they take less damage until it dies. 0 = no aura.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Enemy", meta = (ClampMin = "0"))
	float SupportAuraRadius = 0.0f;

	/** How many allies the support aura strengthens at once (the closest ones). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Enemy", meta = (ClampMin = "1"))
	int32 SupportAuraTargets = 3;

	/**
	 * Amber Domain (Aspect of Lumar, GDD 15.9: overloads abilities, punishes mindless repetition): heroes inside the aggro
	 * range carry State.AmberDomain; every action they start loads its key, a fully loaded key shorts out (a backlash and
	 * a lock), and the load fades while the key rests.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Amber")
	bool bAmberDomain = false;

	/**
	 * False silhouette (Prismatic Walker, GDD 15.9): every DecoyInterval seconds of a fight the enemy leaves a decoy of
	 * itself where it stands (0 = never). A decoy looks the same but flickers, its warnings are pale and deal nothing,
	 * and any hit shatters it.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Silicon", meta = (ClampMin = "0"))
	float DecoyInterval = 0.0f;

	/** Seconds a decoy stays, and how many may stand at once (the oldest shatters first). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Silicon", meta = (ClampMin = "0.5"))
	float DecoyLifetime = 5.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Silicon", meta = (ClampMin = "1"))
	int32 MaxDecoys = 2;

	/** Zigzag (Prismatic Walker): it approaches in a zigzag, changing side every second. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Silicon")
	bool bZigzag = false;

	/**
	 * Refraction (Obsidian Refractor): hero projectiles that hit the front within this arc (degrees, 0 = none) are
	 * caught in the shield and stored, up to MaxRefractCharges; attacks marked bRefracted send them back from the side.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Silicon", meta = (ClampMin = "0", ClampMax = "360"))
	float RefractArc = 0.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Silicon", meta = (ClampMin = "1"))
	int32 MaxRefractCharges = 3;

	/** Echo dummy of the Trial Ground (GDD 8.1): a pale soul-colored body that only takes hits. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Enemy")
	bool bEchoDummy = false;

	/** Central lens (Saint Parallax): a cold light shines from the weak point of the real body (never from a projection). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Silicon")
	bool bLensLight = false;

	/** Landmark (GDD 15.12: a Guardian is visible from afar): a glowing voxel model standing over the enemy. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Boss")
	TObjectPtr<UStaticMesh> LandmarkModel;

	/** Scale of the landmark model (a thin model stretched upward makes a pillar of light). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Boss")
	FVector LandmarkScale = FVector::OneVector;

	/**
	 * Paradox Engineer / repair pylons: health restored every RepairInterval seconds (0 = none). The repair goes to the
	 * link partner if there is one (the pylons repair their Mechanic), otherwise to the most hurt ally within RepairRange.
	 * A hero standing in the beam turns it around: the blow lands on the partner (pylons) or on the repairer itself.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Entropy", meta = (ClampMin = "0"))
	float RepairAmount = 0.0f;

	/** Seconds between two repairs. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Entropy", meta = (ClampMin = "0.5"))
	float RepairInterval = 3.0f;

	/** How far the repair reaches (cm). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Entropy", meta = (ClampMin = "0"))
	float RepairRange = 3000.0f;

	/** Recursive Bit: left unhurt this many seconds in a fight it splits off a weak copy (0 = never). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Entropy", meta = (ClampMin = "0"))
	float SplitAfter = 0.0f;

	/** Most copies of one Recursive Bit alive at once. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Entropy", meta = (ClampMin = "0"))
	int32 MaxSplits = 3;

	/** Inverted Mechanic: the model stands upside down, its feet at the top of the capsule. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Entropy")
	bool bUpsideDown = false;

	/** The Law That Never Existed: static models it changes between with every new set of rules (no stable form). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Entropy")
	TArray<TObjectPtr<UStaticMesh>> FormModels;

	/** Collector of Faces: an ally falling within this range (cm) gives it a face - stronger blows, more armour, some health (0 = none). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|River", meta = (ClampMin = "0"))
	float CollectRange = 0.0f;

	/** Most faces it can wear. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|River", meta = (ClampMin = "0"))
	int32 MaxFaces = 5;

	/** Duelist of the Red River: it fights one hero at a time; blows from the others deal 30% and cause Bleeding, chaotic blows too. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|River")
	bool bDuelist = false;

	/** Baked clips of the model by clip name (filled by the console command Afterform.BakeAnimations). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|Model")
	TMap<FName, TObjectPtr<UAnimSequence>> Animations;
};
