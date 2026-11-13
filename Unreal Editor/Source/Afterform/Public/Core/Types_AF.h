#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/GameplayAbility_AF.h"
#include "Types_AF.generated.h"

class UEnemyData_AF;

/** Side an actor fights for. Characters of different teams are hostile to each other. */
UENUM(BlueprintType)
enum class ETeam_AF : uint8
{
	Heroes UMETA(DisplayName = "Heroes"),
	Enemies UMETA(DisplayName = "Enemies"),
	Neutral UMETA(DisplayName = "Neutral")
};

/** Combat role of an enemy (GDD 14.10). Drives AI behaviour and helps readability rules. */
UENUM(BlueprintType)
enum class EEnemyRole_AF : uint8
{
	Frontline UMETA(DisplayName = "Frontline Pressure"),
	HeavyFrontline UMETA(DisplayName = "Heavy Frontline"),
	Ranged UMETA(DisplayName = "Ranged Pressure"),
	Flanker UMETA(DisplayName = "Flanker"),
	AreaControl UMETA(DisplayName = "Area Control"),
	Support UMETA(DisplayName = "Summoning / Support"),
	StatusThreat UMETA(DisplayName = "Status Threat"),
	Elite UMETA(DisplayName = "Elite"),
	MiniBoss UMETA(DisplayName = "Mini-boss"),
	Boss UMETA(DisplayName = "Boss"),

	/** Dimension Guardian (GDD 15.12): a law of the world in a form; phases tied to key nodes. */
	Guardian UMETA(DisplayName = "Dimension Guardian")
};

/** Shape of an attack telegraph. The hit area always equals the telegraph shape (GDD 14.9). */
UENUM(BlueprintType)
enum class ETelegraphShape_AF : uint8
{
	/** Circle placed in front of the attacker. */
	Circle UMETA(DisplayName = "Circle"),

	/** Rectangle starting at the attacker and going forward (slams, sweeps, shot lines). */
	Line UMETA(DisplayName = "Line")
};

/** Where an enemy attack's telegraph appears. */
UENUM(BlueprintType)
enum class EAttackPlacement_AF : uint8
{
	/** In front of the enemy (or around it, for a circle with Reach 0): sweeps, slams, thrusts. */
	InFront UMETA(DisplayName = "In Front"),

	/** On the ground under the heroes, plus extra markers around the target: delayed strikes from above. */
	OnTargets UMETA(DisplayName = "On Targets"),

	/** MarkerCount lines from the enemy like the spokes of a wheel, the first toward the target (chain corridors). */
	Radial UMETA(DisplayName = "Radial Lines"),

	/** One line from the enemy to its linked partner (Terminal Warden's terminals: the current between two terminals). */
	ToPartner UMETA(DisplayName = "To Linked Partner"),

	/**
	 * Cartographer of Mirages: a big circle (Size) centered on the target with safe islands drawn inside it - one true
	 * (a steady outline) and FalseIslands mirages (flickering outlines). The strike hits the whole circle except the
	 * true island.
	 */
	MirageField UMETA(DisplayName = "Mirage Field"),

	/**
	 * Obsidian Refractor: a line that comes from the side of the target (a point Reach / 2 to its left or right) and
	 * runs through it - the redirected shots return from where the hero does not look.
	 */
	FromSide UMETA(DisplayName = "From the Side")
};

/**
 * Traffic signals of the Amber Metropolis (GDD 15.9, Mother Traffic Core): red - movement is dangerous, yellow -
 * projectiles and targeting lines, green - dash enemies and high-speed windows. Several can be lit at once.
 */
UENUM(BlueprintType)
enum class ETrafficSignal_AF : uint8
{
	/** No signal: the attack is used under any signal. */
	None UMETA(DisplayName = "None"),
	Red UMETA(DisplayName = "Red"),
	Yellow UMETA(DisplayName = "Yellow"),
	Green UMETA(DisplayName = "Green")
};

/**
 * A law of the Archive of the Nameless (GDD 15.9: the Judge of Unwritten Names imposes conditions - "do not jump",
 * "do not heal", "do not stand close" - and punishes violations, but a readable alternative always exists).
 */
UENUM(BlueprintType)
enum class ELaw_AF : uint8
{
	/** No law. */
	None UMETA(DisplayName = "None"),

	/** Do not jump (walk, dash or slide instead). */
	NoJump UMETA(DisplayName = "Do not jump"),

	/** Do not heal (any rise of health is a violation; shields are allowed). */
	NoHeal UMETA(DisplayName = "Do not heal"),

	/** Do not stand close to the judge (keep the distance of the law; fight from range or through its seals). */
	NoClose UMETA(DisplayName = "Do not stand close"),

	/** Do not dash or dodge (move and block instead). */
	NoDash UMETA(DisplayName = "Do not dash"),

	/** Do not stand still (keep moving; standing about 2.5 s is a violation). */
	KeepMoving UMETA(DisplayName = "Keep moving")
};

/** Names and hints of the laws (Characters/EnemyCharacter_AF.cpp). */
namespace Laws_AF
{
	/** The law as the HUD writes it ("DO NOT JUMP"). */
	AFTERFORM_API FText GetName(ELaw_AF Law);

	/** The bit of a law in a replicated mask. */
	inline uint8 Bit(ELaw_AF Law) { return Law == ELaw_AF::None ? 0 : uint8(1u << (uint8(Law) - 1)); }
}

/**
 * A rule of the area (Entropy Engine, GDD 15.9: anomalous rule modifiers; every rule is announced and shown). A rule
 * holder (Rulebreaker's Gear, the bosses of the Engine) puts its rules on the heroes and the enemies in its range.
 */
UENUM(BlueprintType)
enum class EAreaRule_AF : uint8
{
	/** No rule (in a phase's pool: a rest between rules). */
	None UMETA(DisplayName = "None"),

	/** Heavy gravity: heroes fall faster and jump lower. */
	Gravity UMETA(DisplayName = "Heavy gravity"),

	/** Acceleration: heroes move faster and are harder to stop. */
	Haste UMETA(DisplayName = "Acceleration"),

	/** Fast time: enemy warnings in range are shorter. */
	FastTime UMETA(DisplayName = "Fast time"),

	/** Slow time: enemy warnings in range are longer. */
	SlowTime UMETA(DisplayName = "Slow time"),

	/** Shifting form: attacks change their geometry (circles become lines, lines become circles). */
	Form UMETA(DisplayName = "Shifting form"),

	/** Inversion: attack patterns are mirrored (markers fall opposite, spokes turn, the safe and the dangerous swap). */
	Inversion UMETA(DisplayName = "Inversion")
};

/**
 * What the Borrowed Executioner (River of Captured Faces, GDD 15.9) copies from the hero who acted last: a strike, a
 * shot, a dash or a guard. An attack can be bound to one of them (FEnemyAttack_AF::RequiredCopy).
 */
UENUM(BlueprintType)
enum class ECopyKind_AF : uint8
{
	/** Nothing copied. */
	None UMETA(DisplayName = "None"),

	/** A blow at close range. */
	Strike UMETA(DisplayName = "Strike"),

	/** A shot from afar. */
	Shot UMETA(DisplayName = "Shot"),

	/** A dash, a slide or a dodge. */
	Dash UMETA(DisplayName = "Dash"),

	/** A block. */
	Guard UMETA(DisplayName = "Guard")
};

namespace Copy_AF
{
	/** The copied action as messages write it ("strike"). */
	AFTERFORM_API FText GetName(ECopyKind_AF Kind);
}

namespace Rules_AF
{
	/** The rule as the HUD writes it ("HEAVY GRAVITY"). */
	AFTERFORM_API FText GetName(EAreaRule_AF Rule);

	/** The bit of a rule in a replicated mask. */
	inline uint8 Bit(EAreaRule_AF Rule) { return Rule == EAreaRule_AF::None ? 0 : uint8(1u << (uint8(Rule) - 1)); }

	/** Every rule except None, in order. */
	inline const TArray<EAreaRule_AF>& All()
	{
		static const TArray<EAreaRule_AF> Rules = { EAreaRule_AF::Gravity, EAreaRule_AF::Haste, EAreaRule_AF::FastTime, EAreaRule_AF::SlowTime, EAreaRule_AF::Form, EAreaRule_AF::Inversion };
		return Rules;
	}
}

/**
 * What the terrace field of the Architect of False Steps does in a phase (GDD 15.9: raises and lowers platforms,
 * creates dangerous angles, changes engagement range).
 */
UENUM(BlueprintType)
enum class ETerraceMode_AF : uint8
{
	/** No terrace field. */
	None UMETA(DisplayName = "None"),

	/** False Staircase: some raised steps are false (they flicker violet) and strike whoever stands on them. */
	FalseStairs UMETA(DisplayName = "False Staircase"),

	/** Terrace Fracture: false steps, and platforms rise and sink a level after an amber warning. */
	Fracture UMETA(DisplayName = "Terrace Fracture"),

	/**
	 * True Path: the boss is sealed; columns of the field glow as paths to it - one steady (true), the others
	 * flickering (false). False paths strike; a hero at the end of the true path when the warning ends exposes the boss.
	 */
	TruePath UMETA(DisplayName = "True Path")
};

/**
 * How hard a landed hit feels (GDD 22.8.1: hit spark, screen shake; GDD 4.10: a brief impact moment). Decides the
 * freeze frames, the spark burst, the camera kick and the knockback of one hit.
 */
UENUM(BlueprintType)
enum class EImpactWeight_AF : uint8
{
	/** Nothing to show (evaded, or no health removed by an invulnerable target). */
	None,

	/** Stopped by a block: steel sparks, a short stop, no flash. */
	Blocked,

	/** A quick strike or a small shot. */
	Light,

	/** A solid hit. */
	Medium,

	/** A heavy attack or a big hit: longer freeze, more sparks, a knockback. */
	Heavy,

	/** A hit that breaks the posture (the target becomes Open) or a huge blow. */
	Crushing
};

/** Bit of a signal in a mask of lit signals (None = 0). */
inline uint8 SignalBit_AF(ETrafficSignal_AF Signal)
{
	return Signal == ETrafficSignal_AF::None ? 0 : static_cast<uint8>(1 << (static_cast<uint8>(Signal) - 1));
}

/** Negative effects (GDD 14.12, 14.20). Freezing comes later. */
UENUM(BlueprintType)
enum class EStatusEffect_AF : uint8
{
	/** No effect. */
	None UMETA(DisplayName = "None"),

	/** Fast damage over time; dashing at tier II+ adds ticks; dodge rolls lower the tier. */
	Burning UMETA(DisplayName = "Burning"),

	/** Long damage over time and less healing; leave the toxic zone. */
	Poison UMETA(DisplayName = "Poison"),

	/** Less outgoing and more incoming damage; ends when its source dies. */
	Weakening UMETA(DisplayName = "Weakening"),

	/** Punishes activity: hurts only while running, dashing, attacking and taking hits; calm lowers it. */
	Bleeding UMETA(DisplayName = "Bleeding"),

	/** Breaks the tempo: jolts that stop actions from starting, interrupted heavy attacks, a short stun at tier III. */
	Shock UMETA(DisplayName = "Shock"),

	/**
	 * The rare signature effect (GDD 14.12, 15.3): dodges veer off course (never into a pit), abilities start late from
	 * tier II, perception fractures. No damage; a rift stabilizer drains it.
	 */
	Distortion UMETA(DisplayName = "Distortion")
};

/** Shape of a hero's resource pips in the HUD (GDD 21.2: every hero's resource has its own visual form). */
enum class EResourcePip_AF : uint8
{
	/** Diamonds (Hans's Resolve). */
	Diamond,

	/** Arrowheads (Gwil's Focus). */
	Arrowhead,

	/** Falling blades (Gark's Sentence). */
	Blade,

	/** Spearheads (Lancer's Impulse). */
	Spearhead,

	/** Energy cells (Nemo: one pip per cell). */
	Cell,

	/** Flames (Rice's Heat: it rises as he fires). */
	Flame,

	/** Jester masks (Spite's Trick: one pip per charge). */
	Mask,

	/** Breath drops (Umas's Breath: it fills while he stands still). */
	Drop,

	/** Command seals (Callisto's Command: one pip per charge). */
	Seal,

	/** Rings (Zart's Stability: one pip per charge). */
	Ring,

	/** Fists (Okin's Authority). */
	Fist,

	/** Bells (Frida's Grace: one pip per charge). */
	Bell
};

/** Starting attribute values of a hero or an enemy. */
USTRUCT(BlueprintType)
struct AFTERFORM_API FAttributeDefaults_AF
{
	GENERATED_BODY()

	/** Maximum (and starting) health. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Attributes", meta = (ClampMin = "1"))
	float MaxHealth = 100.0f;

	/** Maximum (and starting) posture. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Attributes", meta = (ClampMin = "1"))
	float MaxPosture = 100.0f;

	/** Outgoing health damage multiplier. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Attributes", meta = (ClampMin = "0"))
	float AttackPower = 1.0f;

	/** Outgoing posture damage multiplier. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Attributes", meta = (ClampMin = "0"))
	float PosturePower = 1.0f;

	/** Share of incoming damage ignored (0..0.9). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Attributes", meta = (ClampMin = "0", ClampMax = "0.9"))
	float DamageReduction = 0.0f;

	/** Share of incoming damage removed by a normal block (0..1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Attributes", meta = (ClampMin = "0", ClampMax = "1"))
	float BlockReduction = 0.75f;

	/** Maximum personal resource. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Attributes", meta = (ClampMin = "0"))
	float MaxResource = 100.0f;

	/** Personal resource at the start of a run. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Attributes", meta = (ClampMin = "0"))
	float StartResource = 0.0f;

	/** Walking speed in cm/s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|Attributes", meta = (ClampMin = "0"))
	float MoveSpeed = 1800.0f;
};

/**
 * Weak point of an enemy (GDD 13.2, 14.14): a small spot that takes extra damage from precise shots.
 * It is invisible until a hero aims at the enemy or marks it; marked weak points are shown to the whole team.
 */
USTRUCT(BlueprintType)
struct AFTERFORM_API FWeakPoint_AF
{
	GENERATED_BODY()

	/** Position relative to the center of the enemy's body, in the enemy's local space (X forward, Z up), in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|WeakPoint")
	FVector Offset = FVector(54.0f, 0.0f, 210.0f);

	/** Radius of the weak point in cm. A shot must pass this close to its center. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|WeakPoint", meta = (ClampMin = "5"))
	float Radius = 72.0f;
};

/** Full description of one enemy attack: telegraph, timing and hit. */
USTRUCT(BlueprintType)
struct AFTERFORM_API FEnemyAttack_AF
{
	GENERATED_BODY()

	/** What the hit does to the hero. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack")
	FHitParameters_AF Hit;

	/** Shape of the telegraph and of the hit area. Ignored by projectile attacks (they show a Line toward the target). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack")
	ETelegraphShape_AF Shape = ETelegraphShape_AF::Circle;

	/** Circle: radius. Line: half width. In cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack", meta = (ClampMin = "10"))
	float Size = 420.0f;

	/** Circle: distance of the circle center in front of the enemy. Line: line length. In cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack", meta = (ClampMin = "0"))
	float Reach = 360.0f;

	/** The AI starts the attack when the target is closer than this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack", meta = (ClampMin = "0"))
	float TriggerDistance = 660.0f;

	/** Telegraph duration before the hit lands: the hero's reaction window. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack", meta = (ClampMin = "0.1"))
	float WindupTime = 0.9f;

	/** Time after the hit when the enemy stays vulnerable and does nothing (punish window). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack", meta = (ClampMin = "0"))
	float RecoveryTime = 0.8f;

	/** Delay before the same attack can be used again. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack", meta = (ClampMin = "0"))
	float Cooldown = 1.5f;

	/** If true, the attack fires a projectile instead of hitting an area. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack")
	bool bProjectile = false;

	/** Projectile speed in cm/s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack", meta = (EditCondition = "bProjectile", ClampMin = "100"))
	float ProjectileSpeed = 4200.0f;

	/** Projectile collision radius in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack", meta = (EditCondition = "bProjectile", ClampMin = "5"))
	float ProjectileRadius = 75.0f;

	/** Where the telegraph appears: in front of the enemy, or as markers on the ground under the heroes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack")
	EAttackPlacement_AF Placement = EAttackPlacement_AF::InFront;

	/** OnTargets: total number of markers (one under every hero in range first, the rest scattered around the target). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack", meta = (EditCondition = "Placement == EAttackPlacement_AF::OnTargets", ClampMin = "1", ClampMax = "8"))
	int32 MarkerCount = 3;

	/** OnTargets: how far from the target the extra markers may land, in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack", meta = (EditCondition = "Placement == EAttackPlacement_AF::OnTargets", ClampMin = "0"))
	float MarkerScatter = 660.0f;

	/** Negative effect this attack builds up on the hero it hits (GDD 14.12). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack")
	EStatusEffect_AF StatusEffect = EStatusEffect_AF::None;

	/** Buildup added per hit (0..300 scale: 100 = tier I, 200 = tier II, 300 = tier III). Halved by a block. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack", meta = (ClampMin = "0", ClampMax = "300"))
	float StatusBuildup = 0.0f;

	/**
	 * Seconds a hazardous zone stays where the attack struck (0 = none): fire left by a forge slam, burning chain lines.
	 * Circles leave one zone in their middle, lines a row of zones along their length.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack", meta = (ClampMin = "0"))
	float LeaveZoneSeconds = 0.0f;

	/** Radius of the zone(s) left behind, in cm (0 = the attack's own size). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack", meta = (ClampMin = "0"))
	float LeaveZoneRadius = 0.0f;

	/** Effect and buildup per second of the zone(s) left behind. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack")
	EStatusEffect_AF LeaveZoneEffect = EStatusEffect_AF::Burning;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack", meta = (ClampMin = "0"))
	float LeaveZoneBuildup = 40.0f;

	/** Chain grab: heroes hit are yanked toward the enemy at this speed, in cm/s (0 = no pull). A dodge escapes it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack", meta = (ClampMin = "0"))
	float PullStrength = 0.0f;

	/**
	 * Hook-Executioner: with PullStrength, the caught hero is dragged toward the nearest edge of the ground instead of
	 * toward the enemy - up to DragDistance cm, over the edge if it is closer. Without an edge nearby it is a plain pull.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack")
	bool bDragToEdge = false;

	/** How far a drag toward the edge carries the hero, in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack", meta = (ClampMin = "0", EditCondition = "bDragToEdge"))
	float DragDistance = 1500.0f;

	/**
	 * Rhythm: how many more strikes follow the first one (0 = a single strike). Each follow-up has its own telegraph,
	 * aimed again at the target, with RepeatInterval seconds of warning; recovery comes only after the last.
	 * Projectiles (Terrace Needlecaster): a volley - this many more shots fly along the same locked line, RepeatInterval
	 * seconds apart.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack", meta = (ClampMin = "0", ClampMax = "8"))
	int32 RepeatCount = 0;

	/** Warning time of each follow-up strike of a rhythm, in seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack", meta = (ClampMin = "0.2"))
	float RepeatInterval = 0.7f;

	/** Charge (Amber Bruiser): on release the enemy rushes along its line to the far end, striking with its body. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack")
	bool bChargeForward = false;

	/**
	 * Aim tracking (Glass-Line Sniper): for this many seconds of the windup the line keeps following the target; for the
	 * rest of the windup it is locked, so the hero has a fixed moment to step out. 0 = locked from the start.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack", meta = (ClampMin = "0"))
	float TrackTime = 0.0f;

	/**
	 * Summon (Terminal Warden): enemies of this data rise where the attack's markers were (OnTargets), linked in pairs
	 * (the first of each pair to the second: ToPartner attacks run between them).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack")
	TObjectPtr<UEnemyData_AF> SummonData;

	/** Seconds the summoned enemies stay before they shut down (0 = until destroyed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack", meta = (ClampMin = "0"))
	float SummonLifetime = 18.0f;

	/** How many summoned enemies of this attack may stand at once (the oldest shut down first). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack", meta = (ClampMin = "1"))
	int32 MaxSummons = 4;

	/**
	 * Signal (Signal Moth): heroes hit carry State.Signaled for this many seconds (0 = none). Enemy attacks aimed at a
	 * signaled hero lead its movement, and ranged windups are shorter: the team must break line of sight or kill the moth.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack", meta = (ClampMin = "0"))
	float MarkSeconds = 0.0f;

	/** Index Hand (Archive of the Nameless): a hero hit is held for this many seconds - no dash, slide or dodge, slower steps. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack", meta = (ClampMin = "0"))
	float HoldSeconds = 0.0f;

	/** Editor of Names: a hero hit loses enemy plates, the compass and target markers for this many seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack", meta = (ClampMin = "0"))
	float RedactSeconds = 0.0f;

	/** Contract Bailiff: a hero hit carries a debt seal for this many seconds - enemy blows deal 30% more. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack", meta = (ClampMin = "0"))
	float DebtSeconds = 0.0f;

	/** Error Leech: a hero hit gains no personal resource for this many seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack", meta = (ClampMin = "0"))
	float StallSeconds = 0.0f;

	/** Glitch Archer: the shot jerks this many degrees left or right once on its way (0 = it flies straight). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack", meta = (ClampMin = "0"))
	float GlitchTurn = 0.0f;

	/** Face Thief: a hero hit is Robbed for this many seconds (slower, a part of the resource taken) - unless the thief dies first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack", meta = (ClampMin = "0"))
	float StealSeconds = 0.0f;

	/** Masked Eel: a hero hit wears a mask for this many seconds - no Awakening while it clings. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack", meta = (ClampMin = "0"))
	float MaskSeconds = 0.0f;

	/** Borrowed Executioner: the attack is used only while it has copied this action (None = always). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack")
	ECopyKind_AF RequiredCopy = ECopyKind_AF::None;

	/**
	 * Mother Traffic Core: the attack is used only while this traffic signal is lit (None = always). A hero hit by a
	 * yellow attack breaks the clean run of the signal (Network Overload).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack")
	ETrafficSignal_AF RequiredSignal = ETrafficSignal_AF::None;

	/**
	 * Leap (Silicon Leaper): with OnTargets, one marker falls under the target and the enemy leaps onto it, landing at the
	 * moment of the strike (it takes off LeapTime seconds before).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack")
	bool bLeap = false;

	/** Seconds the leap is in the air. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack", meta = (EditCondition = "bLeap", ClampMin = "0.2"))
	float LeapTime = 0.5f;

	/**
	 * Mirror copy (Mirror Seed): on release a weak copy of the nearest ally rises beside it (SummonLifetime, MaxSummons).
	 * The attack waits while there is no ally to copy.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack")
	bool bCopyNearestAlly = false;

	/** Health and damage of a mirror copy compared to the original. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack", meta = (EditCondition = "bCopyNearestAlly", ClampMin = "0.05", ClampMax = "1"))
	float CopyHealthScale = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack", meta = (EditCondition = "bCopyNearestAlly", ClampMin = "0", ClampMax = "1"))
	float CopyDamageScale = 0.5f;

	/** MirageField: radius of each safe island (cm) and how many false islands are drawn beside the true one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack", meta = (EditCondition = "Placement == EAttackPlacement_AF::MirageField", ClampMin = "50"))
	float IslandRadius = 600.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack", meta = (EditCondition = "Placement == EAttackPlacement_AF::MirageField", ClampMin = "0", ClampMax = "4"))
	int32 FalseIslands = 1;

	/**
	 * Refracted (Obsidian Refractor): the attack is used only while the enemy holds refracted shots; it spends all of them
	 * and every one adds Hit.Damage to the strike.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Afterform|EnemyAttack")
	bool bRefracted = false;
};
