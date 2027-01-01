#include "Data/StatusData_AF.h"

#include "Core/GameplayTags_AF.h"
#include "Core/ReturnTree_AF.h"

#define LOCTEXT_NAMESPACE "StatusCatalog_AF"

UStatusData_AF::UStatusData_AF()
{
	/** Color categories (GDD 21.6). */
	static const FLinearColor Danger(1.0f, 0.26f, 0.14f);
	static const FLinearColor Gold(0.95f, 0.72f, 0.28f);
	static const FLinearColor Steel(0.95f, 0.78f, 0.22f);
	static const FLinearColor Soul(0.42f, 0.95f, 0.9f);
	static const FLinearColor Violet(0.66f, 0.42f, 0.9f);
	static const FLinearColor Amber(1.0f, 0.62f, 0.15f);
	static const FLinearColor Pale(0.93f, 0.9f, 0.84f);

	TaggedStates =
	{
		{ GameplayTags_AF::StateStunned, { TEXT("Stun"), LOCTEXT("Stunned", "Staggered"),
			LOCTEXT("StunnedText", "You cannot act until it passes."), Danger }, EStatusKind_AF::Debuff, true },
		{ GameplayTags_AF::StateRooted, { TEXT("Snare"), LOCTEXT("Rooted", "Rooted"),
			LOCTEXT("RootedText", "You cannot move, but you can still fight."), Danger }, EStatusKind_AF::Debuff, true },
		{ GameplayTags_AF::StateJolted, { TEXT("Shock"), LOCTEXT("Jolted", "Jolted"),
			LOCTEXT("JoltedText", "A shock jolt: no action can start for a moment."), FLinearColor(1.0f, 0.9f, 0.35f) }, EStatusKind_AF::Debuff, true },
		{ GameplayTags_AF::StateShockDrain, { TEXT("Shock"), LOCTEXT("ShockDrain", "Drained"),
			LOCTEXT("ShockDrainText", "After a shock stun your cooldowns run 30% slower."), FLinearColor(1.0f, 0.9f, 0.35f) }, EStatusKind_AF::Debuff, false },
		{ GameplayTags_AF::StateSlowed, { TEXT("Walk"), LOCTEXT("Slowed", "Slowed"),
			LOCTEXT("SlowedText", "You move slower."), FLinearColor(0.55f, 0.75f, 1.0f) }, EStatusKind_AF::Debuff, false },
		{ GameplayTags_AF::StateReturnWeakness, { TEXT("Weak"), LOCTEXT("ReturnWeakness", "Frail return"),
			LOCTEXT("ReturnWeaknessText", "Back from Soul Form: the body is still frail for a while."), Violet }, EStatusKind_AF::Debuff, true },
		{ GameplayTags_AF::StateHeld, { TEXT("Snare"), LOCTEXT("Held", "Held"),
			LOCTEXT("HeldText", "An Index Hand holds your legs: no dash, slide or dodge, and you walk slower. It lets go soon."), Violet }, EStatusKind_AF::Debuff, true },
		{ GameplayTags_AF::StateRedacted, { TEXT("Eye"), LOCTEXT("Redacted", "Cut out"),
			LOCTEXT("RedactedText", "An Editor of Names cut out your markers: no enemy plates, compass or target marks for a while. Read the bodies."), Violet }, EStatusKind_AF::Debuff, true },
		{ GameplayTags_AF::StateIndebted, { TEXT("Seal"), LOCTEXT("Indebted", "Debt seal"),
			LOCTEXT("IndebtedText", "A Contract Bailiff sealed a debt on you: enemy blows deal 30% more until it fades."), Danger }, EStatusKind_AF::Debuff, true },
		{ GameplayTags_AF::StateBloodDebt, { TEXT("Blood"), LOCTEXT("BloodDebt", "Blood Debt"),
			LOCTEXT("BloodDebtText", "The curse of the portal you chose: you deal 20% more damage, but all healing is halved in this dimension."), Danger }, EStatusKind_AF::Debuff, false },
		{ GameplayTags_AF::StateRobbed, { TEXT("Gift"), LOCTEXT("Robbed", "Robbed"),
			LOCTEXT("RobbedText", "A Face Thief took your speed and some of your resource: you move slower until it fades - or until the thief dies."), Violet }, EStatusKind_AF::Debuff, true },
		{ GameplayTags_AF::StateMasked, { TEXT("Curse"), LOCTEXT("Masked", "Masked"),
			LOCTEXT("MaskedText", "A Masked Eel's mask clings to your face: no Awakening until it falls off."), Violet }, EStatusKind_AF::Debuff, true },
		{ GameplayTags_AF::StateStalled, { TEXT("Lock"), LOCTEXT("Stalled", "Jammed"),
			LOCTEXT("StalledText", "An Error Leech jammed you: your personal resource does not grow until it fades."), Violet }, EStatusKind_AF::Debuff, true },
		{ GameplayTags_AF::StateHeavyGravity, { TEXT("Anvil"), LOCTEXT("HeavyGravity", "Heavy gravity"),
			LOCTEXT("HeavyGravityText", "A rule of the area: you fall faster and jump lower while it holds."), Violet }, EStatusKind_AF::Mode, false },
		{ GameplayTags_AF::StateHaste, { TEXT("Run"), LOCTEXT("Haste", "Acceleration"),
			LOCTEXT("HasteText", "A rule of the area: you move faster while it holds - mind where you stop."), Amber }, EStatusKind_AF::Mode, false },
		{ GameplayTags_AF::StateSignaled, { TEXT("Signal"), LOCTEXT("Signaled", "Signaled"),
			LOCTEXT("SignaledText", "A Signal Moth marked you: enemy attacks lead your steps and ranged windups are faster."), Amber }, EStatusKind_AF::Debuff, true },
		{ GameplayTags_AF::StateChainWeight, { TEXT("ChainZone"), LOCTEXT("ChainWeight", "Weight of the Chain"),
			LOCTEXT("ChainWeightText", "Your posture recovers slowly near the chain."), Steel }, EStatusKind_AF::Debuff, false },
		{ GameplayTags_AF::StateAmberDomain, { TEXT("Signal"), LOCTEXT("AmberDomain", "Amber Domain"),
			LOCTEXT("AmberDomainText", "Pressing the same key again and again overloads it until it shorts out. Vary your actions."), Amber }, EStatusKind_AF::Debuff, false },
		{ GameplayTags_AF::StateOverheated, { TEXT("Overheat"), LOCTEXT("Overheated", "Overheated"),
			LOCTEXT("OverheatedText", "The pistols reached 100 Heat and jammed: no shots for 2 seconds."), Danger }, EStatusKind_AF::Debuff, true },
		{ GameplayTags_AF::StateUnseen, { TEXT("Servo"), LOCTEXT("Unseen", "Unseen"),
			LOCTEXT("UnseenText", "Enemies lost you after Servo Step and chase the false copy or someone else."), FLinearColor(1.0f, 0.3f, 0.25f) }, EStatusKind_AF::Buff, false },
		{ GameplayTags_AF::StateProtocolSurge, { TEXT("Protocol"), LOCTEXT("ProtocolSurge", "Cross Protocol"),
			LOCTEXT("ProtocolSurgeText", "You switched weapons right after a hit: the next hit of the new weapon deals 50% more."), FLinearColor(1.0f, 0.3f, 0.25f) }, EStatusKind_AF::Buff, false },
		{ GameplayTags_AF::StateColdRelease, { TEXT("ColdRelease"), LOCTEXT("ColdRelease", "Cold Trigger"),
			LOCTEXT("ColdReleaseText", "The hot pistols rested: the next shot is a critical one (60% more)."), FLinearColor(0.6f, 0.85f, 1.0f) }, EStatusKind_AF::Buff, false },
		{ GameplayTags_AF::StateQuickened, { TEXT("Run"), LOCTEXT("Quickened", "Quick step"),
			LOCTEXT("QuickenedText", "You run 25% faster for a moment."), FLinearColor(0.8f, 0.45f, 1.0f) }, EStatusKind_AF::Buff, false },
		{ GameplayTags_AF::StateOrderAssault, { TEXT("OrderAssault"), LOCTEXT("OrderAssault", "Order: Assault"),
			LOCTEXT("OrderAssaultText", "Callisto's order: you deal 25% more damage and run 25% faster."), Gold }, EStatusKind_AF::Buff, false },
		{ GameplayTags_AF::StateOrderShield, { TEXT("OrderShield"), LOCTEXT("OrderShield", "Order: Shield"),
			LOCTEXT("OrderShieldText", "Callisto's order: you take 30% less damage."), Gold }, EStatusKind_AF::Buff, false },
		{ GameplayTags_AF::StateUnderBanner, { TEXT("Banner"), LOCTEXT("UnderBanner", "Banner of Pressure"),
			LOCTEXT("UnderBannerText", "Under Morf: your resource comes half again as fast."), Gold }, EStatusKind_AF::Buff, false },
		{ GameplayTags_AF::StateShieldPivot, { TEXT("Shield"), LOCTEXT("ShieldPivot", "Shield Pivot"),
			LOCTEXT("ShieldPivotText", "You just blocked: your dodge is free and you keep facing the enemy."), Steel }, EStatusKind_AF::Buff, false },
		{ GameplayTags_AF::StateErrorStep, { TEXT("Seal"), LOCTEXT("ErrorStep", "Step Between Errors"),
			LOCTEXT("ErrorStepText", "You crossed the edge of a zone: 30% less damage for a moment."), Soul }, EStatusKind_AF::Buff, false },
		{ GameplayTags_AF::StateSafePassage, { TEXT("Carpet"), LOCTEXT("SafePassage", "Safe passage"),
			LOCTEXT("SafePassageText", "On Zart's carpet: you run 25% faster, hazard zones do nothing."), Soul }, EStatusKind_AF::Buff, false },
		{ GameplayTags_AF::StateSealed, { TEXT("Seal"), LOCTEXT("Sealed", "Sealed"),
			LOCTEXT("SealedText", "Inside Zart's seal: negative effects build up half as fast, Distortion fades."), Soul }, EStatusKind_AF::Buff, false },
		{ GameplayTags_AF::StateClosedProtocol, { TEXT("ClosedProtocol"), LOCTEXT("ClosedProtocol", "Closed Protocol"),
			LOCTEXT("ClosedProtocolText", "Inside the great seal: you take 20% less damage."), Soul }, EStatusKind_AF::Buff, false },
		{ GameplayTags_AF::StateShielded, { TEXT("Ward"), LOCTEXT("Shielded", "Shielded"),
			LOCTEXT("ShieldedText", "A shield takes hits before your health does. Damage over time goes past it."), Pale }, EStatusKind_AF::Buff, false },
		{ GameplayTags_AF::StateStandFirst, { TEXT("StandFirst"), LOCTEXT("StandFirst", "Stand First"),
			LOCTEXT("StandFirstText", "You struck first: for a moment nothing interrupts you."), Gold }, EStatusKind_AF::Buff, false },
		{ GameplayTags_AF::StateArmCover, { TEXT("PointingArm"), LOCTEXT("ArmCover", "Pointing Arm"),
			LOCTEXT("ArmCoverText", "Under Okin's raised arm: you take 20% less damage and Distortion cannot touch you."), Gold }, EStatusKind_AF::Buff, false },
		{ GameplayTags_AF::StateLampTrail, { TEXT("LampStep"), LOCTEXT("LampTrail", "Lamp Step"),
			LOCTEXT("LampTrailText", "On Frida's trail of light: negative effects build up half as fast."), Pale }, EStatusKind_AF::Buff, false },
		{ GameplayTags_AF::StateVeiled, { TEXT("PrayerVeil"), LOCTEXT("Veiled", "Prayer Veil"),
			LOCTEXT("VeiledText", "The effect taken off you last cannot build up again for now."), Pale }, EStatusKind_AF::Buff, false },
		{ GameplayTags_AF::StateLivingFilter, { TEXT("LivingFilter"), LOCTEXT("LivingFilter", "Living Filter"),
			LOCTEXT("LivingFilterText", "You hold the effects you took: they do you no damage. In a moment they burst out as a wave."), Pale }, EStatusKind_AF::Buff, false },
		{ GameplayTags_AF::StateSanctuary, { TEXT("LastBell"), LOCTEXT("Sanctuary", "Sanctuary"),
			LOCTEXT("SanctuaryText", "Inside the sanctuary: negative effects build up 70% slower."), Pale }, EStatusKind_AF::Buff, false },
		{ GameplayTags_AF::StatePositioned, { TEXT("Kit"), LOCTEXT("Positioned", "Positioned"),
			LOCTEXT("PositionedText", "You stand by Gibson: Breath fills twice as fast, shots are 30% stronger and 20% more frequent."), FLinearColor(0.55f, 0.9f, 0.85f) }, EStatusKind_AF::Buff, false },
		{ GameplayTags_AF::StateHovering, { TEXT("Jet"), LOCTEXT("Hovering", "Hovering"),
			LOCTEXT("HoveringText", "Sessil holds you in the air: shots bring half the Heat."), Amber }, EStatusKind_AF::Buff, false },
		{ ReturnTree_AF::StateTidalStep, { TEXT("Roll"), LOCTEXT("TidalStep", "Tidal Step"),
			LOCTEXT("TidalStepText", "Just dodged: the bow draws faster for a moment."), Soul }, EStatusKind_AF::Buff, false },
		{ GameplayTags_AF::StateReturnProtection, { TEXT("Protect"), LOCTEXT("ReturnProtection", "Protected"),
			LOCTEXT("ReturnProtectionText", "Just came back: no damage for a moment."), Soul }, EStatusKind_AF::Buff, false },
		{ GameplayTags_AF::StatePerfectBlockWindow, { TEXT("Shield"), LOCTEXT("PerfectBlock", "Perfect block ready"),
			LOCTEXT("PerfectBlockText", "The next blow you block is a perfect block."), FLinearColor(1.0f, 1.0f, 0.6f) }, EStatusKind_AF::Buff, false },
		{ GameplayTags_AF::StateAllRoundGuard, { TEXT("Bridge"), LOCTEXT("AllRoundGuard", "Stand on the Bridge"),
			LOCTEXT("AllRoundGuardText", "You block from every side; allies behind you take 30% less damage."), Steel }, EStatusKind_AF::Buff, false },
		{ GameplayTags_AF::StateSheltered, { TEXT("Bridge"), LOCTEXT("Sheltered", "Sheltered"),
			LOCTEXT("ShelteredText", "Behind Hans's stand: you take 30% less damage."), Steel }, EStatusKind_AF::Buff, false },
		{ GameplayTags_AF::StateAwakeningChain, { TEXT("ChainZone"), LOCTEXT("AwakeningChain", "Grace of the Fall"),
			LOCTEXT("AwakeningChainText", "Awakening: enemies in the chain zone are slowed, and every hit on them adds Fracture."), Gold }, EStatusKind_AF::Buff, false },
		{ GameplayTags_AF::StateAwakeningConstellation, { TEXT("Constellation"), LOCTEXT("AwakeningConstellation", "Constellation Kasken"),
			LOCTEXT("AwakeningConstellationText", "Awakening: 40% of the damage to a marked enemy reaches the other marked ones; drawn shots mark, draw 30% faster and cost no Focus."), Gold }, EStatusKind_AF::Buff, false },
		{ GameplayTags_AF::StateAwakeningLastSentence, { TEXT("LastSentence"), LOCTEXT("AwakeningLastSentence", "Final Sentence"),
			LOCTEXT("AwakeningLastSentenceText", "Awakening: ordinary enemies below 40% of their health (elites below 25%) can be executed, and every execution makes Executioner's Step ready again."), Gold }, EStatusKind_AF::Buff, false },
		{ GameplayTags_AF::StateAwakeningSkyPierce, { TEXT("SkyPierce"), LOCTEXT("AwakeningSkyPierce", "Skyward Pierce"),
			LOCTEXT("AwakeningSkyPierceText", "Awakening: every thrust of Raito leaves a trail of light on the ground that hurts the enemies on it."), Gold }, EStatusKind_AF::Buff, false },
		{ GameplayTags_AF::StateAwakeningShellOverload, { TEXT("ShellOverload"), LOCTEXT("AwakeningShellOverload", "Shell Overload"),
			LOCTEXT("AwakeningShellOverloadText", "Awakening: a cell every second, Vex makes a cell every 2 hits and its bolts pierce, every Spek cut sends an energy arc."), Gold }, EStatusKind_AF::Buff, false },
		{ GameplayTags_AF::StateAwakeningFinalJoke, { TEXT("FinalJoke"), LOCTEXT("AwakeningFinalJoke", "Final Joke"),
			LOCTEXT("AwakeningFinalJokeText", "Awakening: every Moka throw is a trick, Kumo has a full charge for free, your silhouettes burst when hit."), Gold }, EStatusKind_AF::Buff, false },
		{ GameplayTags_AF::StateAwakeningOneLine, { TEXT("OneLine"), LOCTEXT("AwakeningOneLine", "One Line"),
			LOCTEXT("AwakeningOneLineText", "Awakening: shots pierce up to 4 enemies, Breath does not run out, a precision shot costs half."), Gold }, EStatusKind_AF::Buff, false },
		{ GameplayTags_AF::StateAwakeningArchiveOfWar, { TEXT("ArchiveOfWar"), LOCTEXT("AwakeningArchiveOfWar", "Archive of War"),
			LOCTEXT("AwakeningArchiveOfWarText", "Awakening: your last three orders were repeated half again as strong, and the Command Target does not fade."), Gold }, EStatusKind_AF::Buff, false },
		{ GameplayTags_AF::StateAwakeningRiftCommand, { TEXT("RiftCommand"), LOCTEXT("AwakeningRiftCommand", "Rift Command"),
			LOCTEXT("AwakeningRiftCommandText", "Awakening: part of the damage to your mark gathers into one strike of Toria. It lands when time runs out or when you press the key again."), Gold }, EStatusKind_AF::Buff, false },
		{ GameplayTags_AF::StateAwakeningLastBell, { TEXT("LastBell"), LOCTEXT("AwakeningLastBell", "Sanctuary of the Last Bell"),
			LOCTEXT("AwakeningLastBellText", "Awakening: heroes in the sanctuary are safer from effects, enemies in it lose posture faster."), Gold }, EStatusKind_AF::Buff, false },
		{ GameplayTags_AF::StateAwakeningClosedProtocol, { TEXT("ClosedProtocol"), LOCTEXT("AwakeningClosedProtocol", "Closed Protocol"),
			LOCTEXT("AwakeningClosedProtocolText", "Awakening: the great seal holds, and every zone it stops restores Stability."), Gold }, EStatusKind_AF::Buff, false },
		{ GameplayTags_AF::StateAwakeningAmberRain, { TEXT("AmberRain"), LOCTEXT("AwakeningAmberRain", "Amber Rain"),
			LOCTEXT("AwakeningAmberRainText", "Awakening: you hover above the fight; the pistols fire 50% faster with half the Heat, Reactive Shift holds you up longer."), Gold }, EStatusKind_AF::Buff, false },
		{ GameplayTags_AF::StateGreenWave, { TEXT("Signal"), LOCTEXT("GreenWave", "Green wave"),
			LOCTEXT("GreenWaveText", "The signal is green: you run 30% faster."), FLinearColor(0.36f, 0.9f, 0.52f) }, EStatusKind_AF::Buff, false },
		{ GameplayTags_AF::StateShockImmune, { TEXT("Protect"), LOCTEXT("ShockImmune", "Grounded"),
			LOCTEXT("ShockImmuneText", "Shock cannot stun you again for now."), FLinearColor(1.0f, 0.9f, 0.35f) }, EStatusKind_AF::Buff, false },
	};

	Effects = {
		{ EStatusEffect_AF::Burning, { TEXT("Burn"), LOCTEXT("Burning", "Burning"),
			LOCTEXT("BurningText", "Fire: {0} damage per second. A dodge roll knocks it down a tier."), FLinearColor(1.0f, 0.42f, 0.08f) }, {}, {} },
		{ EStatusEffect_AF::Poison, { TEXT("Poison"), LOCTEXT("Poison", "Poison"),
			LOCTEXT("PoisonText", "{0} damage per second, and healing works worse. Leave the toxic zone so it stops growing."), FLinearColor(0.35f, 0.95f, 0.3f) }, {}, {} },
		{ EStatusEffect_AF::Bleeding, { TEXT("Blood"), LOCTEXT("Bleeding", "Bleeding"),
			LOCTEXT("BleedingText", "{0} damage per second, but only while you act (attack, run, dodge). Stay calm to stop it."), FLinearColor(0.85f, 0.12f, 0.14f) }, {}, {} },
		{ EStatusEffect_AF::Shock, { TEXT("Shock"), LOCTEXT("Shock", "Shock"),
			LOCTEXT("ShockText1", "Every few seconds a jolt stops your actions for a moment. Grounding rods drain it."), FLinearColor(1.0f, 0.9f, 0.35f) },
			LOCTEXT("ShockText2", "Jolts stop your actions for a moment and may break a heavy attack or a drawn shot. Grounding rods drain it."),
			LOCTEXT("ShockText3", "Jolts stop your actions for a moment, and the next one stuns you once. Grounding rods drain it.") },
		{ EStatusEffect_AF::Distortion, { TEXT("Distortion"), LOCTEXT("Distortion", "Distortion"),
			LOCTEXT("DistortionText1", "Dodges veer {0} degrees off course. A rift stabilizer drains it."), FLinearColor(0.72f, 0.5f, 1.0f) },
			LOCTEXT("DistortionText2", "Dodges veer {0} degrees off course; abilities start {1} s late. A rift stabilizer drains it."), {} },
		{ EStatusEffect_AF::Weakening, { TEXT("Curse"), LOCTEXT("Weakening", "Weakening"),
			LOCTEXT("WeakeningText1", "Your hits deal {0}% damage. It ends when its source dies."), FLinearColor(0.68f, 0.45f, 0.95f) },
			LOCTEXT("WeakeningText2", "Your hits deal {0}% damage and you take more. It ends when its source dies."), {} },
	};

	WalkMode = { TEXT("Walk"), LOCTEXT("WalkMode", "Walk mode"),
		LOCTEXT("WalkModeText", "Slow, quiet steps. N switches it off."), Pale };
	BuildingDescription = LOCTEXT("Building", "Building up: {0}");
}

const FTieredStatusLook_AF* UStatusData_AF::FindEffect(EStatusEffect_AF Effect) const
{
	return Effects.FindByPredicate([Effect](const FTieredStatusLook_AF& Row) { return Row.Effect == Effect; });
}

#undef LOCTEXT_NAMESPACE
