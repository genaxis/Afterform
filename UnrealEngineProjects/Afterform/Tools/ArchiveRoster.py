"""
The enemies of the Archive of the Nameless (GDD 15.9; content register: COMMONENEMY_50022-50025, ELITEENEMY_60011-60012,
MINIBOSSENEMY_70006, BOSSENEMY_80006, GUARDIANENEMY_90006). World: Mnemora. Combat theme: contracts, names, seals, traps
of knowledge, hidden paths; status: Weakening, interface distortion, rule curses. The player must read the conditions
of the fight, break false contracts and find the real target. Numbers are prototype values (sheet ENEMIES / BOSSES).

Tools/CreateTestContent.py calls create(ctx) with its helpers; it returns the data assets by name.
"""

import unreal


def create(ctx):
    S = ctx.S
    make_enemy, make_attack, weak_point, phase, save, log = ctx.make_enemy, ctx.make_attack, ctx.weak_point, ctx.phase, ctx.save, ctx.log
    art = ctx.ROOT + "/Art/Enemies/"
    circle = unreal.ELTelegraphShape.CIRCLE
    line = unreal.ELTelegraphShape.LINE
    weakening = unreal.ELStatusEffect.WEAKENING
    on_targets = unreal.ELAttackPlacement.ON_TARGETS
    radial = unreal.ELAttackPlacement.RADIAL

    # ---------- Commons ----------
    # Frontal pressure (COMMONENEMY_50022: places a debt seal and fights in melee). A stamp blow in front: the debt seal
    # makes every enemy blow 30% stronger for 6 s. Weak point: the wax seal on its forehead.
    bailiff = make_enemy(
        "DA_ELEnemyContractBailiff", "COMMONENEMY_50022", "Contract Bailiff", unreal.ELEnemyRole.FRONTLINE,
        {"max_health": 70.0, "max_posture": 50.0, "move_speed": 300.0 * S},
        {"hit": {"damage": 12.0, "posture_damage": 22.0}, "shape": circle, "size": 130.0 * S, "reach": 120.0 * S,
         "trigger_distance": 220.0 * S, "windup_time": 0.9, "recovery_time": 1.0, "cooldown": 1.4,
         "debt_seconds": 6.0, "status_effect": weakening, "status_buildup": 20.0},
        1800.0 * S, 0.0, unreal.LinearColor(0.15, 0.17, 0.3, 1.0), unreal.Vector(1.1, 1.1, 1.1),
        weak_point(17.0, 0.0, 59.0, 16.0))

    # Ranged pressure (COMMONENEMY_50023: writes a line on the floor; a second later it cuts through space).
    scribe = make_enemy(
        "DA_ELEnemyInkScribe", "COMMONENEMY_50023", "Ink Scribe", unreal.ELEnemyRole.RANGED,
        {"max_health": 40.0, "max_posture": 25.0, "move_speed": 260.0 * S},
        {"hit": {"damage": 11.0, "posture_damage": 12.0}, "shape": line, "size": 35.0 * S, "reach": 1300.0 * S,
         "trigger_distance": 1200.0 * S, "windup_time": 1.0, "recovery_time": 0.9, "cooldown": 2.2},
        2400.0 * S, 900.0 * S, unreal.LinearColor(0.12, 0.12, 0.2, 1.0), unreal.Vector(0.8, 0.8, 1.17),
        weak_point(14.0, 0.0, 48.0, 14.0))

    # Status threat (COMMONENEMY_50024: attaches to the hero and applies Weakening). It hangs in the air and leaps onto
    # the hero (a landing marker under it). Weak point: the mouth.
    leech = make_enemy(
        "DA_ELEnemyPageLeech", "COMMONENEMY_50024", "Page Leech", unreal.ELEnemyRole.STATUS_THREAT,
        {"max_health": 20.0, "max_posture": 10.0, "move_speed": 420.0 * S},
        {"hit": {"damage": 4.0, "posture_damage": 4.0}, "shape": circle, "size": 90.0 * S, "reach": 0.0,
         "trigger_distance": 700.0 * S, "windup_time": 0.8, "recovery_time": 0.8, "cooldown": 1.8,
         "placement": on_targets, "marker_count": 1, "leap": True, "leap_time": 0.4,
         "status_effect": weakening, "status_buildup": 70.0},
        2200.0 * S, 0.0, unreal.LinearColor(0.8, 0.75, 0.6, 1.0), unreal.Vector(0.8, 0.8, 0.41),
        weak_point(16.0, 0.0, 39.0, 12.0))

    # Control (COMMONENEMY_50025: grabs the hero's legs and delays the dash): a short grab in front holds the hero for
    # 2 s - no dash, slide or dodge, slower steps. Weak point: the eye in its palm.
    hand = make_enemy(
        "DA_ELEnemyIndexHand", "COMMONENEMY_50025", "Index Hand", unreal.ELEnemyRole.AREA_CONTROL,
        {"max_health": 35.0, "max_posture": 25.0, "move_speed": 380.0 * S},
        {"hit": {"damage": 6.0, "posture_damage": 10.0}, "shape": circle, "size": 110.0 * S, "reach": 110.0 * S,
         "trigger_distance": 200.0 * S, "windup_time": 0.8, "recovery_time": 1.0, "cooldown": 2.5, "hold_seconds": 2.0},
        2000.0 * S, 0.0, unreal.LinearColor(0.6, 0.62, 0.7, 1.0), unreal.Vector(1.0, 1.0, 0.43),
        weak_point(36.0, 0.0, 18.0, 14.0))

    # ---------- Elites ----------
    # Control + status (ELITEENEMY_60011: cuts out part of the interface or the target marker). The scissors cut a line:
    # a hero caught loses enemy plates, the compass and target marks for 6 s, with Weakening. Ink blots on the heroes
    # leave Weakening pools. Weak point: the blank face.
    editor = make_enemy(
        "DA_ELEnemyEditorOfNames", "ELITEENEMY_60011", "Editor of Names", unreal.ELEnemyRole.AREA_CONTROL,
        {"max_health": 160.0, "max_posture": 110.0, "move_speed": 250.0 * S, "damage_reduction": 0.1},
        {"hit": {"damage": 14.0, "posture_damage": 18.0}, "shape": line, "size": 60.0 * S, "reach": 700.0 * S,
         "trigger_distance": 700.0 * S, "windup_time": 1.2, "recovery_time": 1.0, "cooldown": 2.0,
         "redact_seconds": 6.0, "status_effect": weakening, "status_buildup": 40.0},
        2400.0 * S, 500.0 * S, unreal.LinearColor(0.1, 0.1, 0.18, 1.0), unreal.Vector(1.0, 1.0, 1.41),
        weak_point(14.0, 0.0, 77.0, 16.0))
    editor.set_editor_property("elite", True)
    editor.set_editor_property("extra_attacks", [make_attack(
        {"hit": {"damage": 6.0, "posture_damage": 6.0}, "shape": circle, "size": 140.0 * S, "reach": 0.0,
         "trigger_distance": 1400.0 * S, "windup_time": 1.4, "recovery_time": 0.6, "cooldown": 2.5,
         "placement": on_targets, "marker_count": 2, "marker_scatter": 300.0 * S,
         "leave_zone_seconds": 7.0, "leave_zone_radius": 150.0 * S, "leave_zone_effect": weakening, "leave_zone_buildup": 35.0})])
    save(editor)

    # Support (ELITEENEMY_60012: binds an enemy into a contract; while the contract persists, that enemy is protected).
    # Its oath binds the two nearest allies (a chain of ink to each): they take 30% less damage while it stands. Its
    # book-chain sweeps around it. Weak point: the oath book on its back - flank it.
    librarian = make_enemy(
        "DA_ELEnemyLibrarianOfOaths", "ELITEENEMY_60012", "Librarian of Oaths", unreal.ELEnemyRole.SUPPORT,
        {"max_health": 220.0, "max_posture": 170.0, "move_speed": 200.0 * S, "damage_reduction": 0.15},
        {"hit": {"damage": 16.0, "posture_damage": 30.0}, "shape": circle, "size": 260.0 * S, "reach": 0.0,
         "trigger_distance": 260.0 * S, "windup_time": 1.3, "recovery_time": 1.2, "cooldown": 1.6,
         "status_effect": weakening, "status_buildup": 30.0},
        2400.0 * S, 300.0 * S, unreal.LinearColor(0.15, 0.17, 0.3, 1.0), unreal.Vector(1.6, 1.6, 1.52),
        weak_point(-30.0, 0.0, 60.0, 22.0))
    librarian.set_editor_property("elite", True)
    librarian.set_editor_property("support_aura_radius", 1000.0 * S)
    librarian.set_editor_property("support_aura_targets", 2)
    save(librarian)

    # ---------- Contracts and law seals (phase anchors) ----------
    def anchor(name, code, display, model, height=0.55):
        """A phase anchor: a still enemy with a static model; height = capsule scale (0.55 = 3.2 m, 0.6 = 3.5 m)."""
        data = make_enemy(
            name, code, display, unreal.ELEnemyRole.SUPPORT,
            {"max_health": 40.0, "max_posture": 999.0, "move_speed": 0.0},
            {"hit": {"damage": 0.0, "posture_damage": 0.0}, "shape": circle, "size": 30.0, "reach": 0.0,
             "trigger_distance": 0.0, "windup_time": 1.0, "recovery_time": 1.0, "cooldown": 99.0},
            0.0, 0.0, unreal.LinearColor(0.7, 0.6, 0.45, 1.0), unreal.Vector(1.0, 1.0, height),
            weak_point(0.0, 0.0, 10.0, 15.0))
        data.set_editor_property("static_model", unreal.load_asset(art + model))
        save(data)
        return data

    contract = anchor("DA_ELEnemyContract", "MINIBOSSENEMY_70006_CONTRACT", "Contract", "Contract/SM_ELContract")
    false_contract = anchor("DA_ELEnemyFalseContract", "MINIBOSSENEMY_70006_FALSE", "False Contract", "Contract/SM_ELFalseContract")
    # In Blind Name the false contracts look exactly like the real one: only the ink line to the Witness tells.
    blind_contract = anchor("DA_ELEnemyBlindContract", "MINIBOSSENEMY_70006_BLIND", "Contract", "Contract/SM_ELContract")
    law_seal = anchor("DA_ELEnemyLawSeal", "BOSSENEMY_80006_SEAL", "Law Seal", "Contract/SM_ELLawSeal", 0.6)
    mask = anchor("DA_ELEnemyOrdisMask", "GUARDIANENEMY_90006_MASK", "Mask of Judgment", "Contract/SM_ELLawSeal", 0.6)

    # ---------- Mini-boss: Sealed Witness ----------
    pages = {"hit": {"damage": 12.0, "posture_damage": 12.0}, "shape": circle, "size": 120.0 * S, "reach": 0.0,
             "trigger_distance": 1500.0 * S, "windup_time": 1.5, "recovery_time": 0.7, "cooldown": 1.4,
             "placement": on_targets, "marker_count": 3, "marker_scatter": 300.0 * S, "status_effect": weakening, "status_buildup": 30.0}
    testimony = {"hit": {"damage": 16.0, "posture_damage": 20.0}, "shape": line, "size": 60.0 * S, "reach": 1200.0 * S,
                 "trigger_distance": 1300.0 * S, "windup_time": 1.4, "recovery_time": 1.0, "cooldown": 1.2,
                 "placement": radial, "marker_count": 4}
    seal_burst = {"hit": {"damage": 18.0, "posture_damage": 30.0}, "shape": circle, "size": 350.0 * S, "reach": 0.0,
                  "trigger_distance": 340.0 * S, "windup_time": 1.4, "recovery_time": 1.4, "cooldown": 1.0}

    def witness_phase(name, starts, attacks, real, false_count, false_data, tether, reforge=False):
        entry = phase(name, starts, attacks, anchors=real, anchor_data=contract, anchor_distance=750.0 * S)
        entry.set_editor_property("false_anchor_count", false_count)
        entry.set_editor_property("false_anchor_data", false_data)
        entry.set_editor_property("false_anchor_backlash", 12.0)
        entry.set_editor_property("tether_real_anchors", tether)
        entry.set_editor_property("reforge_anchors", reforge)
        return entry

    # (MINIBOSSENEMY_70006: break the false contracts and identify the real one; vulnerability opens after the correct
    # contract is destroyed.) Weak point: the face behind the slit of the sarcophagus.
    witness = make_enemy(
        "DA_ELEnemySealedWitness", "MINIBOSSENEMY_70006", "Sealed Witness", unreal.ELEnemyRole.MINI_BOSS,
        {"max_health": 650.0, "max_posture": 280.0, "move_speed": 0.0},
        pages, 1300.0 * S, 0.0, unreal.LinearColor(0.7, 0.62, 0.45, 1.0), unreal.Vector(1.9, 1.9, 1.88),
        weak_point(30.0, 0.0, 84.0, 22.0))
    witness.set_editor_property("stationary", True)
    witness.set_editor_property("phases", [
        witness_phase("False Testimony", 1.0, [pages, testimony], 1, 3, false_contract, False),
        witness_phase("Blind Name", 0.66, [pages, testimony, seal_burst], 1, 3, blind_contract, True),
        witness_phase("Breaking the Seal", 0.33, [pages, testimony, seal_burst], 2, 3, blind_contract, True, reforge=True),
    ])
    save(witness)

    # ---------- Boss: Judge of Unwritten Names ----------
    gavel = {"hit": {"damage": 22.0, "posture_damage": 35.0}, "shape": circle, "size": 380.0 * S, "reach": 0.0,
             "trigger_distance": 380.0 * S, "windup_time": 1.4, "recovery_time": 1.5, "cooldown": 1.2}
    scales = {"hit": {"damage": 16.0, "posture_damage": 18.0}, "shape": line, "size": 70.0 * S, "reach": 1500.0 * S,
              "trigger_distance": 1600.0 * S, "windup_time": 1.4, "recovery_time": 1.0, "cooldown": 1.4,
              "status_effect": weakening, "status_buildup": 30.0}
    sentence = {"hit": {"damage": 12.0, "posture_damage": 14.0}, "shape": circle, "size": 130.0 * S, "reach": 0.0,
                "trigger_distance": 1800.0 * S, "windup_time": 1.6, "recovery_time": 0.7, "cooldown": 1.6,
                "placement": on_targets, "marker_count": 3, "marker_scatter": 350.0 * S}
    no_jump, no_heal, no_close, no_dash, keep_moving = (unreal.ELLaw.NO_JUMP, unreal.ELLaw.NO_HEAL, unreal.ELLaw.NO_CLOSE,
                                                        unreal.ELLaw.NO_DASH, unreal.ELLaw.KEEP_MOVING)

    def law_phase(name, starts, attacks, laws, at_once, interval, verdict=False, seals=0, seal_data=None):
        entry = phase(name, starts, attacks, anchors=seals, anchor_data=seal_data, anchor_distance=800.0 * S)
        entry.set_editor_property("laws", laws)
        entry.set_editor_property("laws_at_once", at_once)
        entry.set_editor_property("law_interval", interval)
        entry.set_editor_property("law_close_radius", 550.0 * S)
        entry.set_editor_property("law_punish_damage", 14.0)
        entry.set_editor_property("law_verdict", verdict)
        entry.set_editor_property("anchors_suspend_laws", seals > 0)
        entry.set_editor_property("law_suspend_time", 10.0)
        entry.set_editor_property("expose_window", 5.0)
        return entry

    # (BOSSENEMY_80006: imposes conditions such as "do not jump", "do not heal", "do not stand close"; violations are
    # punished, but a readable alternative always exists.) Weak point: the blank face.
    judge = make_enemy(
        "DA_ELEnemyJudge", "BOSSENEMY_80006", "Judge of Unwritten Names", unreal.ELEnemyRole.BOSS,
        {"max_health": 1500.0, "max_posture": 340.0, "move_speed": 90.0 * S, "damage_reduction": 0.1},
        scales, 3000.0 * S, 700.0 * S, unreal.LinearColor(0.12, 0.1, 0.16, 1.0), unreal.Vector(2.2, 2.2, 2.24),
        weak_point(30.0, 0.0, 112.0, 24.0))
    judge.set_editor_property("phases", [
        law_phase("Minor Laws", 1.0, [scales, gavel], [no_jump, no_heal, no_close, no_dash], 1, 12.0),
        law_phase("Contradiction", 0.66, [scales, gavel, sentence], [no_jump, no_close, no_dash, keep_moving], 2, 14.0,
                  seals=3, seal_data=law_seal),
        law_phase("Verdict", 0.33, [scales, sentence, gavel], [no_jump, no_close, no_dash, keep_moving], 2, 12.0, verdict=True),
    ])
    save(judge)

    # ---------- Guardian: Aspect of Ordis: Nameless Judgment ----------
    weigh = {"hit": {"damage": 24.0, "posture_damage": 35.0}, "shape": circle, "size": 450.0 * S, "reach": 0.0,
             "trigger_distance": 450.0 * S, "windup_time": 1.6, "recovery_time": 1.5, "cooldown": 1.2}
    masks = {"hit": {"damage": 16.0, "posture_damage": 18.0}, "shape": line, "size": 60.0 * S, "reach": 1400.0 * S,
             "trigger_distance": 1500.0 * S, "windup_time": 1.5, "recovery_time": 1.0, "cooldown": 1.2,
             "placement": radial, "marker_count": 5, "status_effect": weakening, "status_buildup": 30.0}
    documents = {"hit": {"damage": 12.0, "posture_damage": 12.0}, "shape": circle, "size": 140.0 * S, "reach": 0.0,
                 "trigger_distance": 1800.0 * S, "windup_time": 1.6, "recovery_time": 0.7, "cooldown": 1.5,
                 "placement": on_targets, "marker_count": 4, "marker_scatter": 400.0 * S, "redact_seconds": 5.0}
    # The 17.1 m static model (heavy since 2026-11-08) is centered on the capsule (576 cm x 2.95); the great mask sits 7.1 m
    # over the center.
    # (GUARDIANENEMY_90006: judges the player's actions in combat but always provides a readable alternative; tests
    # discipline and understanding of the rules.) Weak point: the great mask at the pivot of the beam.
    ordis = make_enemy(
        "DA_ELEnemyOrdis", "GUARDIANENEMY_90006", "Aspect of Ordis: Nameless Judgment", unreal.ELEnemyRole.GUARDIAN,
        {"max_health": 2200.0, "max_posture": 420.0, "move_speed": 0.0, "damage_reduction": 0.15},
        masks, 3200.0 * S, 0.0, unreal.LinearColor(0.7, 0.72, 0.8, 1.0), unreal.Vector(3.0, 3.0, 2.95),
        weak_point(43.0, 0.0, 235.0, 32.0))
    ordis.set_editor_property("stationary", True)
    ordis.set_editor_property("static_model", unreal.load_asset(art + "Ordis/SM_ELOrdis"))
    ordis.set_editor_property("landmark_model", unreal.load_asset(art + "Ordis/SM_ELOrdisBeacon"))
    ordis.set_editor_property("landmark_scale", unreal.Vector(6.0, 6.0, 12.0))
    ordis.set_editor_property("phases", [
        law_phase("Scales of Deeds", 1.0, [masks, weigh], [no_dash, keep_moving, no_jump], 1, 10.0),
        law_phase("Nameless Sentence", 0.66, [masks, weigh, documents], [no_dash, keep_moving, no_jump, no_close], 2, 12.0,
                  seals=4, seal_data=mask),
        law_phase("Judgment", 0.33, [masks, documents, weigh], [no_dash, keep_moving, no_jump, no_close], 2, 10.0, verdict=True),
    ])
    save(ordis)

    log("Archive of the Nameless enemies")
    return {"bailiff": bailiff, "scribe": scribe, "leech": leech, "hand": hand, "editor": editor, "librarian": librarian,
            "witness": witness, "judge": judge, "ordis": ordis}
