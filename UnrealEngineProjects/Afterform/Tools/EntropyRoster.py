"""
The Guardian of the Silicon Terraces and the enemies of the Entropy Engine (GDD 15.9; content register:
GUARDIANENEMY_90003; COMMONENEMY_50034-50037, ELITEENEMY_60017-60018, MINIBOSSENEMY_70009, BOSSENEMY_80009,
GUARDIANENEMY_90009). Numbers are prototype values (Afterform_GameData, sheets ENEMIES / BOSSES).

Tools/CreateTestContent.py calls create_lens(ctx) and create(ctx) with its helpers (the same ctx as ArchiveRoster).
"""

import unreal


def create_lens(ctx):
    """
    Aspect of Lumar: Lens Without a Center (GUARDIANENEMY_90003; GDD 15.9: tests perception, aiming, interface markers
    and range - it undermines the player's certainty about where the real target is). An enormous living glass eye whose
    iris has no centre: its pupil (the weak point) wanders between spots on the eye, lit for everybody.
      Refraction - light rays in spokes and a tracking focus beam, the pupil jumps every 5 s;
      Many Lenses - two false eyes mirror its attacks (a quarter of the damage), mirage fields, the pupil every 4 s;
      No Center - three false eyes that look real, its domain cuts out the heroes' markers, the pupil every 3 s.
    """
    S = ctx.S
    art = ctx.ROOT + "/Art/Enemies/"
    circle = unreal.ELTelegraphShape.CIRCLE
    line = unreal.ELTelegraphShape.LINE
    distortion = unreal.ELStatusEffect.DISTORTION
    rays = {"hit": {"damage": 16.0, "posture_damage": 18.0}, "shape": line, "size": 50.0 * S, "reach": 1500.0 * S,
            "trigger_distance": 1600.0 * S, "windup_time": 1.5, "recovery_time": 1.0, "cooldown": 1.2,
            "placement": unreal.ELAttackPlacement.RADIAL, "marker_count": 6, "status_effect": distortion, "status_buildup": 30.0}
    focus = {"hit": {"damage": 20.0, "posture_damage": 22.0}, "shape": line, "size": 40.0 * S, "reach": 1800.0 * S,
             "trigger_distance": 1800.0 * S, "windup_time": 1.8, "recovery_time": 1.0, "cooldown": 1.4, "track_time": 1.0,
             "status_effect": distortion, "status_buildup": 40.0}
    mirage = {"hit": {"damage": 14.0, "posture_damage": 14.0}, "shape": circle, "size": 520.0 * S, "reach": 0.0,
              "trigger_distance": 1800.0 * S, "windup_time": 2.0, "recovery_time": 1.0, "cooldown": 1.6,
              "placement": unreal.ELAttackPlacement.MIRAGE_FIELD, "island_radius": 130.0 * S, "false_islands": 2,
              "status_effect": distortion, "status_buildup": 35.0}
    shards = {"hit": {"damage": 12.0, "posture_damage": 12.0}, "shape": circle, "size": 120.0 * S, "reach": 0.0,
              "trigger_distance": 1800.0 * S, "windup_time": 1.6, "recovery_time": 0.7, "cooldown": 1.5,
              "placement": unreal.ELAttackPlacement.ON_TARGETS, "marker_count": 4, "marker_scatter": 380.0 * S, "redact_seconds": 4.0}
    # The 11.6 m eye is centred on the capsule (576 cm x 2.0); the pupil spots lie on its front, ~4.7 m out (cm, X forward).
    spots = [unreal.Vector(455.0, 0.0, 20.0), unreal.Vector(380.0, 230.0, 180.0), unreal.Vector(380.0, -230.0, 180.0),
             unreal.Vector(400.0, 200.0, -170.0), unreal.Vector(400.0, -200.0, -170.0), unreal.Vector(330.0, 0.0, 340.0)]

    def lens_phase(name, starts, attacks, interval, projections=0, damage=0.0, shuffle=0.0, real=False, domain=False):
        entry = ctx.phase(name, starts, attacks)
        entry.set_editor_property("weak_point_spots", spots)
        entry.set_editor_property("weak_point_shift_interval", interval)
        entry.set_editor_property("projections", projections)
        entry.set_editor_property("projection_damage_scale", damage)
        entry.set_editor_property("projections_look_real", real)
        entry.set_editor_property("projection_shuffle_interval", shuffle)
        entry.set_editor_property("projection_ring_radius", 1100.0 * S)
        entry.set_editor_property("lens_domain", domain)
        return entry

    lens = ctx.make_enemy(
        "DA_ELEnemyLens", "GUARDIANENEMY_90003", "Aspect of Lumar: Lens Without a Center", unreal.ELEnemyRole.GUARDIAN,
        {"max_health": 2200.0, "max_posture": 420.0, "move_speed": 0.0, "damage_reduction": 0.15},
        rays, 3200.0 * S, 0.0, unreal.LinearColor(0.8, 0.88, 0.95, 1.0), unreal.Vector(3.0, 3.0, 2.0),
        ctx.weak_point(152.0, 0.0, 7.0, 30.0))
    lens.set_editor_property("stationary", True)
    lens.set_editor_property("static_model", unreal.load_asset(art + "Lens/SM_ELLensEye"))
    lens.set_editor_property("landmark_model", unreal.load_asset(art + "Lens/SM_ELLensBeacon"))
    lens.set_editor_property("landmark_scale", unreal.Vector(6.0, 6.0, 12.0))
    lens.set_editor_property("phases", [
        lens_phase("Refraction", 1.0, [rays, focus], 5.0),
        lens_phase("Many Lenses", 0.66, [rays, focus, mirage], 4.0, projections=2, damage=0.25, shuffle=10.0),
        lens_phase("No Center", 0.33, [focus, mirage, shards], 3.0, projections=3, damage=0.25, shuffle=7.0, real=True, domain=True),
    ])
    ctx.save(lens)
    ctx.log("Guardian of the Terraces")
    return lens


def create(ctx):
    S = ctx.S
    make_enemy, phase, save, weak_point = ctx.make_enemy, ctx.phase, ctx.save, ctx.weak_point
    art = ctx.ROOT + "/Art/Enemies/"
    circle = unreal.ELTelegraphShape.CIRCLE
    line = unreal.ELTelegraphShape.LINE
    distortion = unreal.ELStatusEffect.DISTORTION
    on_targets = unreal.ELAttackPlacement.ON_TARGETS
    radial = unreal.ELAttackPlacement.RADIAL
    rule = unreal.ELAreaRule

    def rules(entry, pool, at_once, interval):
        entry.set_editor_property("rules", pool)
        entry.set_editor_property("rules_at_once", at_once)
        entry.set_editor_property("rule_interval", interval)
        return entry

    # ---------- Commons ----------
    # Frontal pressure (COMMONENEMY_50034: jerks the player into dangerous areas): the piston ram pulls the hero in and
    # leaves a Distortion zone where it struck. Weak point: the red pressure valve on its chest.
    piston = make_enemy(
        "DA_ELEnemyPistonOfLawlessness", "COMMONENEMY_50034", "Piston of Lawlessness", unreal.ELEnemyRole.FRONTLINE,
        {"max_health": 80.0, "max_posture": 60.0, "move_speed": 260.0 * S},
        {"hit": {"damage": 13.0, "posture_damage": 24.0}, "shape": line, "size": 90.0 * S, "reach": 320.0 * S,
         "trigger_distance": 340.0 * S, "windup_time": 1.1, "recovery_time": 1.1, "cooldown": 1.8, "pull_strength": 5000.0,
         "leave_zone_seconds": 6.0, "leave_zone_radius": 160.0 * S, "leave_zone_effect": distortion, "leave_zone_buildup": 40.0},
        1800.0 * S, 0.0, unreal.LinearColor(0.35, 0.33, 0.4, 1.0), unreal.Vector(1.25, 1.25, 0.9),
        weak_point(23.0, 0.0, 45.0, 18.0))

    # Ranged pressure (COMMONENEMY_50035: fires with a delay, the shot sometimes changes angle). Weak point: the core.
    archer = make_enemy(
        "DA_ELEnemyGlitchArcher", "COMMONENEMY_50035", "Glitch Archer", unreal.ELEnemyRole.RANGED,
        {"max_health": 40.0, "max_posture": 25.0, "move_speed": 260.0 * S},
        {"hit": {"damage": 11.0, "posture_damage": 10.0}, "shape": line, "size": 30.0 * S, "reach": 1300.0 * S,
         "trigger_distance": 1400.0 * S, "windup_time": 1.5, "recovery_time": 0.8, "cooldown": 2.0,
         "projectile": True, "projectile_speed": 1100.0 * S, "projectile_radius": 24.0 * S, "glitch_turn": 28.0,
         "status_effect": distortion, "status_buildup": 25.0},
        2400.0 * S, 900.0 * S, unreal.LinearColor(0.15, 0.1, 0.2, 1.0), unreal.Vector(0.8, 0.8, 1.23),
        weak_point(10.0, 0.0, 59.0, 14.0))

    # Support / summoning (COMMONENEMY_50036: splits into weak copies if ignored too long). Weak point: the core.
    bit = make_enemy(
        "DA_ELEnemyRecursiveBit", "COMMONENEMY_50036", "Recursive Bit", unreal.ELEnemyRole.SUPPORT,
        {"max_health": 30.0, "max_posture": 15.0, "move_speed": 340.0 * S},
        {"hit": {"damage": 6.0, "posture_damage": 6.0}, "shape": circle, "size": 100.0 * S, "reach": 80.0 * S,
         "trigger_distance": 180.0 * S, "windup_time": 0.8, "recovery_time": 0.8, "cooldown": 1.6},
        1800.0 * S, 0.0, unreal.LinearColor(0.1, 0.08, 0.16, 1.0), unreal.Vector(0.8, 0.8, 0.47),
        weak_point(22.0, 0.0, 4.0, 12.0))
    bit.set_editor_property("split_after", 5.0)
    bit.set_editor_property("max_splits", 3)
    save(bit)

    # Status threat (COMMONENEMY_50037: applies Distortion and delays the hero's resource). It leaps onto the hero
    # (a landing marker under it); a hero it reaches is jammed: no personal resource for 4 s. Weak point: the mouth.
    leech = make_enemy(
        "DA_ELEnemyErrorLeech", "COMMONENEMY_50037", "Error Leech", unreal.ELEnemyRole.STATUS_THREAT,
        {"max_health": 25.0, "max_posture": 10.0, "move_speed": 400.0 * S},
        {"hit": {"damage": 4.0, "posture_damage": 4.0}, "shape": circle, "size": 90.0 * S, "reach": 0.0,
         "trigger_distance": 700.0 * S, "windup_time": 0.9, "recovery_time": 0.8, "cooldown": 2.0,
         "placement": on_targets, "marker_count": 1, "leap": True, "leap_time": 0.4, "stall_seconds": 4.0,
         "status_effect": distortion, "status_buildup": 60.0},
        2200.0 * S, 0.0, unreal.LinearColor(0.08, 0.05, 0.14, 1.0), unreal.Vector(0.9, 0.9, 0.35),
        weak_point(47.0, 0.0, 6.0, 12.0))

    # ---------- Elites ----------
    # Space control (ELITEENEMY_60017: activates an area modifier - gravity, acceleration...): it rewrites the rules of
    # the area every 10 s for the heroes and enemies within 66 m. Weak point: the hub of the gear on its back.
    gear = make_enemy(
        "DA_ELEnemyRulebreakersGear", "ELITEENEMY_60017", "Rulebreaker's Gear", unreal.ELEnemyRole.AREA_CONTROL,
        {"max_health": 260.0, "max_posture": 200.0, "move_speed": 180.0 * S, "damage_reduction": 0.15},
        {"hit": {"damage": 18.0, "posture_damage": 32.0}, "shape": circle, "size": 300.0 * S, "reach": 0.0,
         "trigger_distance": 300.0 * S, "windup_time": 1.4, "recovery_time": 1.2, "cooldown": 1.6},
        2200.0 * S, 0.0, unreal.LinearColor(0.35, 0.32, 0.4, 1.0), unreal.Vector(1.7, 1.7, 1.8),
        weak_point(-33.0, 0.0, 61.0, 22.0))
    gear.set_editor_property("elite", True)
    gear.set_editor_property("extra_attacks", [ctx.make_attack(
        {"hit": {"damage": 14.0, "posture_damage": 16.0}, "shape": line, "size": 60.0 * S, "reach": 900.0 * S,
         "trigger_distance": 1000.0 * S, "windup_time": 1.5, "recovery_time": 1.0, "cooldown": 2.0,
         "placement": radial, "marker_count": 6})])
    gear.set_editor_property("phases", [rules(phase("Rulebreaking", 1.0, []),
                                              [rule.GRAVITY, rule.HASTE, rule.FAST_TIME, rule.SLOW_TIME], 1, 10.0)])
    save(gear)

    # Support (ELITEENEMY_60018: repairs enemies, but its healing can be turned against it): every 3 s it mends the most
    # hurt ally within 30 m by 25 along a green beam; a hero standing in the beam turns it into a blow on the Engineer.
    engineer = make_enemy(
        "DA_ELEnemyParadoxEngineer", "ELITEENEMY_60018", "Paradox Engineer", unreal.ELEnemyRole.SUPPORT,
        {"max_health": 180.0, "max_posture": 120.0, "move_speed": 220.0 * S, "damage_reduction": 0.1},
        {"hit": {"damage": 12.0, "posture_damage": 12.0}, "shape": line, "size": 40.0 * S, "reach": 900.0 * S,
         "trigger_distance": 900.0 * S, "windup_time": 1.2, "recovery_time": 0.9, "cooldown": 2.0,
         "status_effect": distortion, "status_buildup": 30.0},
        2400.0 * S, 700.0 * S, unreal.LinearColor(0.2, 0.22, 0.25, 1.0), unreal.Vector(1.0, 1.0, 1.51),
        weak_point(13.0, 0.0, 55.0, 16.0))
    engineer.set_editor_property("elite", True)
    engineer.set_editor_property("repair_amount", 25.0)
    engineer.set_editor_property("repair_interval", 3.0)
    engineer.set_editor_property("repair_range", 1000.0 * S)
    save(engineer)

    # ---------- Mini-boss: Inverted Mechanic ----------
    def anchor(name, code, display, model, height):
        data = make_enemy(
            name, code, display, unreal.ELEnemyRole.SUPPORT,
            {"max_health": 40.0, "max_posture": 999.0, "move_speed": 0.0},
            {"hit": {"damage": 0.0, "posture_damage": 0.0}, "shape": circle, "size": 30.0, "reach": 0.0,
             "trigger_distance": 0.0, "windup_time": 1.0, "recovery_time": 1.0, "cooldown": 99.0},
            0.0, 0.0, unreal.LinearColor(0.4, 0.4, 0.45, 1.0), unreal.Vector(1.0, 1.0, height),
            weak_point(0.0, 0.0, 10.0, 15.0))
        data.set_editor_property("static_model", unreal.load_asset(art + model))
        save(data)
        return data

    pylon = anchor("DA_ELEnemyRepairPylon", "MINIBOSSENEMY_70009_PYLON", "Repair Pylon", "InvertedMechanic/SM_ELRepairPylon", 0.62)
    pylon.set_editor_property("repair_amount", 30.0)
    pylon.set_editor_property("repair_interval", 3.0)
    pylon.set_editor_property("repair_range", 2000.0 * S)
    save(pylon)

    slam = {"hit": {"damage": 22.0, "posture_damage": 34.0}, "shape": circle, "size": 380.0 * S, "reach": 0.0,
            "trigger_distance": 1200.0 * S, "windup_time": 1.6, "recovery_time": 1.4, "cooldown": 1.2}
    spokes = {"hit": {"damage": 16.0, "posture_damage": 18.0}, "shape": line, "size": 70.0 * S, "reach": 1200.0 * S,
              "trigger_distance": 1300.0 * S, "windup_time": 1.5, "recovery_time": 1.0, "cooldown": 1.2,
              "placement": radial, "marker_count": 4}
    bolts = {"hit": {"damage": 12.0, "posture_damage": 12.0}, "shape": circle, "size": 120.0 * S, "reach": 0.0,
             "trigger_distance": 1500.0 * S, "windup_time": 1.5, "recovery_time": 0.7, "cooldown": 1.4,
             "placement": on_targets, "marker_count": 3, "marker_scatter": 320.0 * S, "status_effect": distortion, "status_buildup": 30.0}
    inversion = [rule.INVERSION, rule.NONE]

    def mechanic_phase(name, starts, attacks, interval, pylons=False):
        entry = rules(phase(name, starts, attacks, anchors=3 if pylons else 0, anchor_data=pylon if pylons else None,
                            anchor_distance=750.0 * S), inversion, 1, interval)
        if pylons:
            entry.set_editor_property("tether_real_anchors", True)
            entry.set_editor_property("anchors_repair", True)
        return entry

    # (MINIBOSSENEMY_70009: reverses the directions of danger zones and inverts patterns.) Weak point: the gauge on its chest.
    mechanic = make_enemy(
        "DA_ELEnemyInvertedMechanic", "MINIBOSSENEMY_70009", "Inverted Mechanic", unreal.ELEnemyRole.MINI_BOSS,
        {"max_health": 750.0, "max_posture": 300.0, "move_speed": 0.0},
        spokes, 1500.0 * S, 0.0, unreal.LinearColor(0.4, 0.35, 0.3, 1.0), unreal.Vector(1.9, 1.9, 1.77),
        weak_point(27.0, 0.0, -73.0, 22.0))
    mechanic.set_editor_property("stationary", True)
    mechanic.set_editor_property("upside_down", True)
    mechanic.set_editor_property("phases", [
        mechanic_phase("Line Inversion", 1.0, [spokes, bolts], 7.0),
        mechanic_phase("Changing Sides", 0.66, [slam, bolts, spokes], 6.0),
        mechanic_phase("Repair Paradox", 0.33, [slam, spokes, bolts], 6.0, pylons=True),
    ])
    save(mechanic)

    # ---------- Boss: Entropy Engine Core ----------
    hearts = [anchor("DA_ELEnemyEngineHeart%d" % (i + 1), "BOSSENEMY_80009_HEART%d" % (i + 1), name,
                     "EntropyCore/SM_ELEngineHeart%d" % (i + 1), 0.6)
              for i, name in enumerate(("First Heart", "Second Heart", "Third Heart"))]
    pistons = {"hit": {"damage": 22.0, "posture_damage": 34.0}, "shape": circle, "size": 420.0 * S, "reach": 0.0,
               "trigger_distance": 430.0 * S, "windup_time": 1.5, "recovery_time": 1.4, "cooldown": 1.2}
    steam = {"hit": {"damage": 16.0, "posture_damage": 18.0}, "shape": line, "size": 60.0 * S, "reach": 1400.0 * S,
             "trigger_distance": 1500.0 * S, "windup_time": 1.5, "recovery_time": 1.0, "cooldown": 1.2,
             "placement": radial, "marker_count": 6}
    sparks = {"hit": {"damage": 12.0, "posture_damage": 12.0}, "shape": circle, "size": 130.0 * S, "reach": 0.0,
              "trigger_distance": 1800.0 * S, "windup_time": 1.6, "recovery_time": 0.7, "cooldown": 1.5,
              "placement": on_targets, "marker_count": 3, "marker_scatter": 350.0 * S, "status_effect": distortion, "status_buildup": 30.0}
    drive = {"hit": {"damage": 18.0, "posture_damage": 20.0}, "shape": line, "size": 70.0 * S, "reach": 1600.0 * S,
             "trigger_distance": 1700.0 * S, "windup_time": 1.5, "recovery_time": 1.0, "cooldown": 1.4}
    cause = rules(phase("Law of Cause", 0.33, [steam, sparks, pistons], anchor_distance=800.0 * S),
                  [rule.FAST_TIME, rule.SLOW_TIME, rule.FORM], 1, 9.0)
    cause.set_editor_property("ordered_anchors", hearts)
    cause.set_editor_property("order_backlash", 14.0)
    # (BOSSENEMY_80009: an enormous engine with several hearts; each phase activates a new law of the area.)
    # The 11.9 m engine is centred on the capsule (576 cm x 2.07). Weak point: the violet heart chamber on its front.
    core = make_enemy(
        "DA_ELEnemyEntropyCore", "BOSSENEMY_80009", "Entropy Engine Core", unreal.ELEnemyRole.BOSS,
        {"max_health": 1600.0, "max_posture": 360.0, "move_speed": 0.0, "damage_reduction": 0.1},
        drive, 3000.0 * S, 0.0, unreal.LinearColor(0.35, 0.32, 0.4, 1.0), unreal.Vector(2.6, 2.6, 2.07),
        weak_point(67.0, 0.0, 41.0, 26.0))
    core.set_editor_property("stationary", True)
    core.set_editor_property("static_model", unreal.load_asset(art + "EntropyCore/SM_ELEntropyCore"))
    core.set_editor_property("phases", [
        rules(phase("Law of Speed", 1.0, [drive, pistons, sparks]), [rule.FAST_TIME, rule.SLOW_TIME], 1, 8.0),
        rules(phase("Law of Form", 0.66, [drive, steam, sparks, pistons]), [rule.FORM], 1, 10.0),
        cause,
    ])
    save(core)

    # ---------- Guardian: The Law That Never Existed ----------
    rifts = {"hit": {"damage": 16.0, "posture_damage": 18.0}, "shape": line, "size": 60.0 * S, "reach": 1400.0 * S,
             "trigger_distance": 1500.0 * S, "windup_time": 1.6, "recovery_time": 1.0, "cooldown": 1.2,
             "placement": radial, "marker_count": 5, "status_effect": distortion, "status_buildup": 30.0}
    breaks = {"hit": {"damage": 12.0, "posture_damage": 12.0}, "shape": circle, "size": 140.0 * S, "reach": 0.0,
              "trigger_distance": 1800.0 * S, "windup_time": 1.7, "recovery_time": 0.7, "cooldown": 1.5,
              "placement": on_targets, "marker_count": 4, "marker_scatter": 400.0 * S}
    collapse = {"hit": {"damage": 24.0, "posture_damage": 35.0}, "shape": circle, "size": 450.0 * S, "reach": 0.0,
                "trigger_distance": 450.0 * S, "windup_time": 1.8, "recovery_time": 1.5, "cooldown": 1.2}
    every = [rule.GRAVITY, rule.HASTE, rule.FAST_TIME, rule.SLOW_TIME, rule.FORM, rule.INVERSION]
    nothing_holds = rules(phase("Nothing Holds", 0.33, [rifts, breaks, collapse]), every, 2, 6.0)
    nothing_holds.set_editor_property("projections", 2)
    nothing_holds.set_editor_property("projection_damage_scale", 0.25)
    nothing_holds.set_editor_property("projections_look_real", True)
    nothing_holds.set_editor_property("projection_shuffle_interval", 8.0)
    nothing_holds.set_editor_property("projection_ring_radius", 1000.0 * S)
    forms = [unreal.load_asset(art + "LawThatNeverExisted/SM_ELLawForm%d" % i) for i in (1, 2, 3)]
    # (GUARDIANENEMY_90009: an empty silhouette around which geometry breaks; no stable form; tests adaptation, but
    # every attack keeps a clear warning.) Weak point: the glowing break at its middle.
    law = make_enemy(
        "DA_ELEnemyLawThatNeverExisted", "GUARDIANENEMY_90009", "The Law That Never Existed", unreal.ELEnemyRole.GUARDIAN,
        {"max_health": 2200.0, "max_posture": 420.0, "move_speed": 0.0, "damage_reduction": 0.15},
        rifts, 3200.0 * S, 0.0, unreal.LinearColor(0.3, 0.2, 0.4, 1.0), unreal.Vector(3.0, 3.0, 2.0),
        weak_point(15.0, 0.0, 0.0, 30.0))
    law.set_editor_property("stationary", True)
    law.set_editor_property("static_model", forms[0])
    law.set_editor_property("form_models", forms)
    law.set_editor_property("landmark_model", unreal.load_asset(art + "LawThatNeverExisted/SM_ELLawBeacon"))
    law.set_editor_property("landmark_scale", unreal.Vector(6.0, 6.0, 12.0))
    law.set_editor_property("phases", [
        rules(phase("Unwritten", 1.0, [rifts, breaks, collapse]), every, 1, 10.0),
        rules(phase("Contradicting Laws", 0.66, [rifts, breaks, collapse]), every, 2, 9.0),
        nothing_holds,
    ])
    save(law)

    ctx.log("Entropy Engine enemies")
    return {"piston": piston, "archer": archer, "bit": bit, "leech": leech, "gear": gear, "engineer": engineer,
            "mechanic": mechanic, "core": core, "law": law}
