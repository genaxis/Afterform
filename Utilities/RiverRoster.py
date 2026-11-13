"""
The enemies of the River of Captured Faces (GDD 15.9; content register: COMMONENEMY_50030-50033, ELITEENEMY_60015-60016,
MINIBOSSENEMY_70008, BOSSENEMY_80008, GUARDIANENEMY_90008). World: Mnemora. Combat theme: property theft, bridges and
elites; status: Bleeding, Weakening, stolen bonuses and masks. Numbers are prototype values (sheet ENEMIES / BOSSES).

Utilities/CreateTestContent.py calls create(ctx) with its helpers (the same ctx as ArchiveRoster); it returns the data assets.
"""

import unreal


def create(ctx):
    S = ctx.S
    make_enemy, make_attack, weak_point, phase, save, log = ctx.make_enemy, ctx.make_attack, ctx.weak_point, ctx.phase, ctx.save, ctx.log
    art = ctx.ROOT + "/Art/Enemies/"
    circle = unreal.TelegraphShape_AF.CIRCLE
    line = unreal.TelegraphShape_AF.LINE
    bleeding = unreal.StatusEffect_AF.BLEEDING
    weakening = unreal.StatusEffect_AF.WEAKENING
    on_targets = unreal.AttackPlacement_AF.ON_TARGETS
    radial = unreal.AttackPlacement_AF.RADIAL
    copy = unreal.CopyKind_AF
    wet = unreal.LinearColor(0.18, 0.2, 0.24, 1.0)
    red = unreal.LinearColor(0.45, 0.08, 0.12, 1.0)

    # ---------- Commons ----------
    # Status threat (COMMONENEMY_50030: steals a minor bonus - speed, healing or part of the resource). A quick grab: the
    # hero is Robbed for 8 s (steps x0.8) and loses 15% of the resource; the thief grows bolder (Empowered) with its loot,
    # and everything comes back early if it dies. Weak point: the stolen mask over its face.
    thief = make_enemy(
        "DA_EnemyFaceThief", "COMMONENEMY_50030", "Face Thief", unreal.EnemyRole_AF.STATUS_THREAT,
        {"max_health": 30.0, "max_posture": 20.0, "move_speed": 440.0 * S},
        {"hit": {"damage": 6.0, "posture_damage": 8.0}, "shape": circle, "size": 110.0 * S, "reach": 100.0 * S,
         "trigger_distance": 190.0 * S, "windup_time": 0.7, "recovery_time": 0.8, "cooldown": 2.4, "steal_seconds": 8.0},
        2200.0 * S, 0.0, wet, unreal.Vector(0.9, 0.9, 1.1),
        weak_point(13.0, 0.0, 84.0, 14.0))

    # Frontal pressure (COMMONENEMY_50031: blocks bridges, inflicts Bleeding). The hook rakes a long line in front.
    # Weak point: the face behind the sack.
    butcher = make_enemy(
        "DA_EnemyBridgeButcher", "COMMONENEMY_50031", "Bridge Butcher", unreal.EnemyRole_AF.FRONTLINE,
        {"max_health": 90.0, "max_posture": 70.0, "move_speed": 240.0 * S},
        {"hit": {"damage": 14.0, "posture_damage": 26.0}, "shape": line, "size": 120.0 * S, "reach": 300.0 * S,
         "trigger_distance": 320.0 * S, "windup_time": 1.1, "recovery_time": 1.1, "cooldown": 1.6,
         "status_effect": bleeding, "status_buildup": 45.0},
        1800.0 * S, 0.0, red, unreal.Vector(1.4, 1.4, 1.22),
        weak_point(20.0, 0.0, 93.0, 16.0))

    # Ranged pressure (COMMONENEMY_50032: spits a mask projectile that attaches to the player). A masked hero cannot
    # awaken for 6 s. Weak point: the mask.
    eel = make_enemy(
        "DA_EnemyMaskedEel", "COMMONENEMY_50032", "Masked Eel", unreal.EnemyRole_AF.RANGED,
        {"max_health": 35.0, "max_posture": 20.0, "move_speed": 280.0 * S},
        {"hit": {"damage": 9.0, "posture_damage": 8.0}, "shape": line, "size": 30.0 * S, "reach": 1300.0 * S,
         "trigger_distance": 1300.0 * S, "windup_time": 1.2, "recovery_time": 0.8, "cooldown": 2.4,
         "projectile": True, "projectile_speed": 1200.0 * S, "projectile_radius": 26.0 * S, "mask_seconds": 6.0},
        2400.0 * S, 900.0 * S, wet, unreal.Vector(0.9, 0.9, 0.97),
        weak_point(17.0, 0.0, 72.0, 14.0))

    # Space control (COMMONENEMY_50033: knocks the player from narrow bridges and creates water zones). The pole sweeps
    # the hero toward the nearest edge and leaves a pool of river water (Weakening). Weak point: the face in the hood.
    ferryman = make_enemy(
        "DA_EnemySorrowfulFerryman", "COMMONENEMY_50033", "Sorrowful Ferryman", unreal.EnemyRole_AF.AREA_CONTROL,
        {"max_health": 60.0, "max_posture": 45.0, "move_speed": 220.0 * S},
        {"hit": {"damage": 10.0, "posture_damage": 18.0}, "shape": circle, "size": 180.0 * S, "reach": 140.0 * S,
         "trigger_distance": 260.0 * S, "windup_time": 1.2, "recovery_time": 1.0, "cooldown": 2.2,
         "pull_strength": 5000.0, "drag_to_edge": True, "drag_distance": 600.0 * S,
         "leave_zone_seconds": 7.0, "leave_zone_radius": 170.0 * S, "leave_zone_effect": weakening, "leave_zone_buildup": 35.0},
        2000.0 * S, 0.0, wet, unreal.Vector(1.0, 1.0, 1.11),
        weak_point(27.0, 0.0, 70.0, 14.0))

    # ---------- Elites ----------
    # Support + status (ELITEENEMY_60015: collects the faces of fallen enemies and gains all of their properties at once).
    # Every enemy that falls within 45 m gives it a face: blows +12%, armour +4%, back 15% of its health (five at most).
    # Weak point: the pale mask in the middle of the fan on its back.
    collector = make_enemy(
        "DA_EnemyCollectorOfFaces", "ELITEENEMY_60015", "Collector of Faces", unreal.EnemyRole_AF.SUPPORT,
        {"max_health": 200.0, "max_posture": 140.0, "move_speed": 220.0 * S, "damage_reduction": 0.1},
        {"hit": {"damage": 14.0, "posture_damage": 16.0}, "shape": line, "size": 50.0 * S, "reach": 900.0 * S,
         "trigger_distance": 1000.0 * S, "windup_time": 1.3, "recovery_time": 1.0, "cooldown": 2.0,
         "placement": radial, "marker_count": 5, "status_effect": bleeding, "status_buildup": 30.0},
        2400.0 * S, 600.0 * S, red, unreal.Vector(1.3, 1.3, 1.5),
        weak_point(-23.0, 0.0, 129.0, 20.0))
    collector.set_editor_property("elite", True)
    collector.set_editor_property("collect_range", 1500.0 * S)
    collector.set_editor_property("max_faces", 5)
    save(collector)

    # Frontal pressure (ELITEENEMY_60016: challenges the player to a fair duel and punishes chaotic attacks with
    # Bleeding). Its first striker is its opponent; blows of anyone else do 30% and bleed them; more than five blows in
    # 2 s bleed too. Weak point: the heart glowing through its breastplate.
    duelist = make_enemy(
        "DA_EnemyDuelistOfTheRedRiver", "ELITEENEMY_60016", "Duelist of the Red River", unreal.EnemyRole_AF.FRONTLINE,
        {"max_health": 220.0, "max_posture": 160.0, "move_speed": 330.0 * S, "damage_reduction": 0.1},
        {"hit": {"damage": 16.0, "posture_damage": 22.0}, "shape": line, "size": 60.0 * S, "reach": 420.0 * S,
         "trigger_distance": 440.0 * S, "windup_time": 0.9, "recovery_time": 0.9, "cooldown": 1.3,
         "status_effect": bleeding, "status_buildup": 35.0},
        2200.0 * S, 0.0, red, unreal.Vector(1.0, 1.0, 1.32),
        weak_point(17.0, 0.0, 65.0, 14.0))
    duelist.set_editor_property("elite", True)
    duelist.set_editor_property("duelist", True)
    save(duelist)

    # ---------- Mini-boss: Masked Toll Collector ----------
    toll_mask = make_enemy(
        "DA_EnemyTollMask", "MINIBOSSENEMY_70008_MASK", "Toll Mask", unreal.EnemyRole_AF.SUPPORT,
        {"max_health": 45.0, "max_posture": 999.0, "move_speed": 0.0},
        {"hit": {"damage": 0.0, "posture_damage": 0.0}, "shape": circle, "size": 30.0, "reach": 0.0,
         "trigger_distance": 0.0, "windup_time": 1.0, "recovery_time": 1.0, "cooldown": 99.0},
        0.0, 0.0, unreal.LinearColor(0.85, 0.82, 0.76, 1.0), unreal.Vector(1.0, 1.0, 0.6),
        weak_point(0.0, 0.0, 10.0, 15.0))
    toll_mask.set_editor_property("static_model", unreal.load_asset(art + "TollCollector/SM_TollMask"))
    save(toll_mask)

    gate = {"hit": {"damage": 18.0, "posture_damage": 28.0}, "shape": line, "size": 120.0 * S, "reach": 900.0 * S,
            "trigger_distance": 950.0 * S, "windup_time": 1.4, "recovery_time": 1.2, "cooldown": 1.3}
    toll = {"hit": {"damage": 20.0, "posture_damage": 32.0}, "shape": circle, "size": 380.0 * S, "reach": 0.0,
            "trigger_distance": 400.0 * S, "windup_time": 1.5, "recovery_time": 1.4, "cooldown": 1.3,
            "status_effect": bleeding, "status_buildup": 40.0}
    coins = {"hit": {"damage": 12.0, "posture_damage": 12.0}, "shape": circle, "size": 130.0 * S, "reach": 0.0,
             "trigger_distance": 1500.0 * S, "windup_time": 1.5, "recovery_time": 0.7, "cooldown": 1.5,
             "placement": on_targets, "marker_count": 3, "marker_scatter": 320.0 * S, "mask_seconds": 4.0}

    def toll_phase(name, starts, attacks, masks=0, hazard=0.0):
        entry = phase(name, starts, attacks, anchors=masks, anchor_data=toll_mask if masks else None,
                      anchor_distance=700.0 * S, hazard_radius=hazard)
        entry.set_editor_property("anchors_empower", masks > 0)
        entry.set_editor_property("hazard_effect", bleeding)
        entry.set_editor_property("hazard_buildup_per_second", 25.0)
        return entry

    # (MINIBOSSENEMY_70008: demands a "toll": destroy the masks, or the bridge becomes more dangerous.)
    #   Passage Toll - four masks: each one makes its blows 20% stronger and the damage it takes 15% smaller; the bridge
    #   under it bleeds. Foreign Faces - the masks left standing become its faces. Right of Passage - the bridge steadies.
    # Weak point: the face on its chest.
    tollkeeper = make_enemy(
        "DA_EnemyTollCollector", "MINIBOSSENEMY_70008", "Masked Toll Collector", unreal.EnemyRole_AF.MINI_BOSS,
        {"max_health": 800.0, "max_posture": 320.0, "move_speed": 120.0 * S, "damage_reduction": 0.1},
        gate, 1500.0 * S, 0.0, wet, unreal.Vector(2.2, 2.2, 2.08),
        weak_point(40.0, 0.0, 50.0, 26.0))
    tollkeeper.set_editor_property("phases", [
        toll_phase("Passage Toll", 1.0, [gate, toll], masks=4, hazard=380.0 * S),
        toll_phase("Foreign Faces", 0.6, [gate, toll, coins], hazard=380.0 * S),
        toll_phase("Right of Passage", 0.3, [gate, coins, toll]),
    ])
    save(tollkeeper)

    # ---------- Boss: Reflection of Gark: Borrowed Executioner ----------
    axe = {"hit": {"damage": 22.0, "posture_damage": 34.0}, "shape": circle, "size": 380.0 * S, "reach": 0.0,
           "trigger_distance": 400.0 * S, "windup_time": 1.5, "recovery_time": 1.4, "cooldown": 1.3,
           "status_effect": bleeding, "status_buildup": 40.0}
    sentence = {"hit": {"damage": 12.0, "posture_damage": 14.0}, "shape": circle, "size": 130.0 * S, "reach": 0.0,
                "trigger_distance": 1800.0 * S, "windup_time": 1.6, "recovery_time": 0.7, "cooldown": 1.6,
                "placement": on_targets, "marker_count": 3, "marker_scatter": 350.0 * S}
    verdict = {"hit": {"damage": 16.0, "posture_damage": 18.0}, "shape": line, "size": 70.0 * S, "reach": 1400.0 * S,
               "trigger_distance": 1500.0 * S, "windup_time": 1.4, "recovery_time": 1.0, "cooldown": 1.2,
               "placement": radial, "marker_count": 6, "status_effect": bleeding, "status_buildup": 30.0}
    # What it steals: the blow, the shot and the dash of the hero who acted last (the guard needs no attack: the copied
    # guard takes 60% off every blow for 5 s).
    stolen_strike = {"hit": {"damage": 20.0, "posture_damage": 30.0}, "shape": circle, "size": 300.0 * S, "reach": 220.0 * S,
                     "trigger_distance": 520.0 * S, "windup_time": 1.0, "recovery_time": 1.0, "cooldown": 1.0,
                     "required_copy": copy.STRIKE}
    stolen_shot = {"hit": {"damage": 16.0, "posture_damage": 14.0}, "shape": line, "size": 50.0 * S, "reach": 1600.0 * S,
                   "trigger_distance": 1700.0 * S, "windup_time": 1.2, "recovery_time": 0.9, "cooldown": 1.0,
                   "required_copy": copy.SHOT}
    stolen_dash = {"hit": {"damage": 18.0, "posture_damage": 26.0}, "shape": line, "size": 120.0 * S, "reach": 1200.0 * S,
                   "trigger_distance": 1300.0 * S, "windup_time": 1.2, "recovery_time": 1.2, "cooldown": 1.2,
                   "charge_forward": True, "required_copy": copy.DASH}

    def executioner_phase(name, starts, attacks, copies=False, defense=False, chaos=False, interval=8.0):
        entry = phase(name, starts, attacks)
        entry.set_editor_property("copy_heroes", copies)
        entry.set_editor_property("copy_defense", defense)
        entry.set_editor_property("copy_interval", interval)
        entry.set_editor_property("punish_chaos", chaos)
        return entry

    # (BOSSENEMY_80008: temporarily copies one mechanic from a hero or the team.)
    #   Stolen Strike - copies the blow or the shot of the hero who acted last; Foreign Sentence - the dash and the guard
    #   too; Executioner's Face - its own form, which punishes chaotic repetition of blows with Bleeding.
    # Weak point: its own face, deep in the hood.
    executioner = make_enemy(
        "DA_EnemyBorrowedExecutioner", "BOSSENEMY_80008", "Reflection of Gark: Borrowed Executioner", unreal.EnemyRole_AF.BOSS,
        {"max_health": 1600.0, "max_posture": 360.0, "move_speed": 110.0 * S, "damage_reduction": 0.1},
        axe, 3000.0 * S, 0.0, red, unreal.Vector(2.3, 2.3, 2.26),
        weak_point(23.0, 0.0, 175.0, 24.0))
    executioner.set_editor_property("phases", [
        executioner_phase("Stolen Strike", 1.0, [axe, sentence, stolen_strike, stolen_shot], copies=True, interval=8.0),
        executioner_phase("Foreign Sentence", 0.66, [axe, sentence, stolen_strike, stolen_shot, stolen_dash], copies=True, defense=True, interval=7.0),
        executioner_phase("Executioner's Face", 0.33, [axe, sentence, verdict], chaos=True),
    ])
    save(executioner)

    # ---------- Guardian: Aspect of Ordis: The River That Accuses ----------
    tide = {"hit": {"damage": 16.0, "posture_damage": 18.0}, "shape": line, "size": 70.0 * S, "reach": 1400.0 * S,
            "trigger_distance": 1500.0 * S, "windup_time": 1.5, "recovery_time": 1.0, "cooldown": 1.2,
            "placement": radial, "marker_count": 5, "status_effect": bleeding, "status_buildup": 30.0}
    hands = {"hit": {"damage": 22.0, "posture_damage": 32.0}, "shape": circle, "size": 420.0 * S, "reach": 0.0,
             "trigger_distance": 430.0 * S, "windup_time": 1.6, "recovery_time": 1.4, "cooldown": 1.2}
    drops = {"hit": {"damage": 12.0, "posture_damage": 12.0}, "shape": circle, "size": 140.0 * S, "reach": 0.0,
             "trigger_distance": 1800.0 * S, "windup_time": 1.6, "recovery_time": 0.7, "cooldown": 1.5,
             "placement": on_targets, "marker_count": 4, "marker_scatter": 400.0 * S,
             "leave_zone_seconds": 6.0, "leave_zone_radius": 150.0 * S, "leave_zone_effect": weakening, "leave_zone_buildup": 35.0}
    no_jump, no_heal, no_close, no_dash, keep_moving = (unreal.Law_AF.NO_JUMP, unreal.Law_AF.NO_HEAL, unreal.Law_AF.NO_CLOSE,
                                                        unreal.Law_AF.NO_DASH, unreal.Law_AF.KEEP_MOVING)

    def accusing_phase(name, starts, attacks, laws, at_once, interval):
        entry = phase(name, starts, attacks)
        entry.set_editor_property("laws", laws)
        entry.set_editor_property("laws_at_once", at_once)
        entry.set_editor_property("law_interval", interval)
        entry.set_editor_property("law_close_radius", 550.0 * S)
        entry.set_editor_property("law_punish_damage", 12.0)
        entry.set_editor_property("collective_laws", True)
        entry.set_editor_property("expose_window", 6.0)
        return entry

    # (GUARDIANENEMY_90008: the arena itself accuses the player; the player must understand which actions create a safe
    # path and which sink the team.) Sealed while it judges; a whole interval in which nobody breaks its laws opens it
    # for 6 s. A broken law sinks the ground under the offender into the river. The 15.2 m column of water is centred on
    # the capsule (576 cm x 2.65); the mask sits 5.3 m over the center. Weak point: the mask.
    river = make_enemy(
        "DA_EnemyOrdisRiver", "GUARDIANENEMY_90008", "Aspect of Ordis: The River That Accuses", unreal.EnemyRole_AF.GUARDIAN,
        {"max_health": 2000.0, "max_posture": 420.0, "move_speed": 0.0, "damage_reduction": 0.15},
        tide, 3200.0 * S, 0.0, red, unreal.Vector(3.5, 3.5, 2.65),
        weak_point(57.0, 0.0, 177.0, 34.0))
    river.set_editor_property("stationary", True)
    river.set_editor_property("static_model", unreal.load_asset(art + "OrdisRiver/SM_OrdisRiver"))
    river.set_editor_property("landmark_model", unreal.load_asset(art + "OrdisRiver/SM_RiverBeacon"))
    river.set_editor_property("landmark_scale", unreal.Vector(6.0, 6.0, 12.0))
    river.set_editor_property("phases", [
        accusing_phase("Accusation", 1.0, [tide, hands], [no_dash, keep_moving, no_jump], 1, 10.0),
        accusing_phase("Shared Guilt", 0.66, [tide, hands, drops], [no_dash, keep_moving, no_jump, no_close], 2, 12.0),
        accusing_phase("Sentence of the River", 0.33, [tide, drops, hands], [no_dash, keep_moving, no_jump, no_close, no_heal], 2, 10.0),
    ])
    save(river)

    log("River of Captured Faces enemies")
    return {"thief": thief, "butcher": butcher, "eel": eel, "ferryman": ferryman, "collector": collector, "duelist": duelist,
            "tollkeeper": tollkeeper, "executioner": executioner, "river": river}
