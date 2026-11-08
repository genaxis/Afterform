"""
The Heart of the Rift (GDD 26.4-26.6): the finale of the game, opened in the Interworld by three defeated Guardians. One
enemy with four phases, one per world, in the order of the GDD:
  Eydora: Growth - roots grow from the ground around it and grow back (re-forging anchors); its ground is poisoned.
  Mnemora: Echoes - echoes of the Heart stand around it (projections), a memory seal protects it among false ones
                     (the real one is bound to it by a line), its blows erase the heroes' markers.
  Nar-Kael: Changing Laws - the rules of the area change every few seconds, two at once at the end.
  The Interworld: The Obelisk - the shards of the Obelisk of Return rise around it: the heroes hold them all (the team
                     splits up) and the Heart opens for a moment; the chosen outcome is defended at the Obelisk.
Numbers are prototype values. Tools/CreateTestContent.py calls create(ctx) with its helpers.
"""

import unreal


def create(ctx):
    S = ctx.S
    make_enemy, weak_point, phase, save, log = ctx.make_enemy, ctx.weak_point, ctx.phase, ctx.save, ctx.log
    art = ctx.ROOT + "/Art/Enemies/"
    circle = unreal.ELTelegraphShape.CIRCLE
    line = unreal.ELTelegraphShape.LINE
    on_targets = unreal.ELAttackPlacement.ON_TARGETS
    radial = unreal.ELAttackPlacement.RADIAL
    poison = unreal.ELStatusEffect.POISON
    weakening = unreal.ELStatusEffect.WEAKENING
    distortion = unreal.ELStatusEffect.DISTORTION
    rule = unreal.ELAreaRule

    def anchor(name, code, display, model, color, height=0.6):
        data = make_enemy(
            name, code, display, unreal.ELEnemyRole.SUPPORT,
            {"max_health": 50.0, "max_posture": 999.0, "move_speed": 0.0},
            {"hit": {"damage": 0.0, "posture_damage": 0.0}, "shape": circle, "size": 30.0, "reach": 0.0,
             "trigger_distance": 0.0, "windup_time": 1.0, "recovery_time": 1.0, "cooldown": 99.0},
            0.0, 0.0, color, unreal.Vector(1.0, 1.0, height),
            weak_point(0.0, 0.0, 10.0, 15.0))
        data.set_editor_property("static_model", unreal.load_asset(art + model))
        save(data)
        return data

    root = anchor("DA_ELEnemyHeartRoot", "FINALE_HEART_ROOT", "Root of the Heart", "RiftHeart/SM_ELHeartRoot", unreal.LinearColor(0.3, 0.5, 0.2, 1.0))
    memory = anchor("DA_ELEnemyHeartMemory", "FINALE_HEART_MEMORY", "Memory Seal", "Contract/SM_ELLawSeal", unreal.LinearColor(0.5, 0.6, 0.8, 1.0))
    false_memory = anchor("DA_ELEnemyHeartFalseMemory", "FINALE_HEART_FALSE_MEMORY", "Memory Seal", "Contract/SM_ELLawSeal",
                          unreal.LinearColor(0.5, 0.6, 0.8, 1.0))

    pulse = {"hit": {"damage": 24.0, "posture_damage": 34.0}, "shape": circle, "size": 460.0 * S, "reach": 0.0,
             "trigger_distance": 470.0 * S, "windup_time": 1.6, "recovery_time": 1.4, "cooldown": 1.2}
    thorns = {"hit": {"damage": 12.0, "posture_damage": 12.0}, "shape": circle, "size": 140.0 * S, "reach": 0.0,
              "trigger_distance": 2000.0 * S, "windup_time": 1.5, "recovery_time": 0.7, "cooldown": 1.4,
              "placement": on_targets, "marker_count": 4, "marker_scatter": 400.0 * S,
              "leave_zone_seconds": 7.0, "leave_zone_radius": 160.0 * S, "leave_zone_effect": poison, "leave_zone_buildup": 40.0}
    vines = {"hit": {"damage": 16.0, "posture_damage": 18.0}, "shape": line, "size": 70.0 * S, "reach": 1500.0 * S,
             "trigger_distance": 1600.0 * S, "windup_time": 1.5, "recovery_time": 1.0, "cooldown": 1.2,
             "placement": radial, "marker_count": 6, "status_effect": poison, "status_buildup": 30.0}
    forgetting = {"hit": {"damage": 12.0, "posture_damage": 12.0}, "shape": circle, "size": 150.0 * S, "reach": 0.0,
                  "trigger_distance": 2000.0 * S, "windup_time": 1.6, "recovery_time": 0.7, "cooldown": 1.5,
                  "placement": on_targets, "marker_count": 3, "marker_scatter": 350.0 * S, "redact_seconds": 5.0,
                  "status_effect": weakening, "status_buildup": 30.0}
    rifts = {"hit": {"damage": 16.0, "posture_damage": 18.0}, "shape": line, "size": 60.0 * S, "reach": 1500.0 * S,
             "trigger_distance": 1600.0 * S, "windup_time": 1.5, "recovery_time": 1.0, "cooldown": 1.2,
             "placement": radial, "marker_count": 5, "status_effect": distortion, "status_buildup": 30.0}

    growth = phase("Eydora: Growth", 1.0, [pulse, thorns, vines], anchors=4, anchor_data=root, anchor_distance=800.0 * S,
                   hazard_radius=350.0 * S)
    growth.set_editor_property("reforge_anchors", True)
    growth.set_editor_property("hazard_effect", poison)
    growth.set_editor_property("hazard_buildup_per_second", 25.0)

    echoes = phase("Mnemora: Echoes", 0.75, [pulse, forgetting, vines], anchors=1, anchor_data=memory, anchor_distance=850.0 * S)
    echoes.set_editor_property("false_anchor_count", 2)
    echoes.set_editor_property("false_anchor_data", false_memory)
    echoes.set_editor_property("false_anchor_backlash", 14.0)
    echoes.set_editor_property("tether_real_anchors", True)
    echoes.set_editor_property("projections", 3)
    echoes.set_editor_property("projection_damage_scale", 0.25)
    echoes.set_editor_property("projection_shuffle_interval", 9.0)
    echoes.set_editor_property("projection_ring_radius", 1100.0 * S)

    laws = phase("Nar-Kael: Changing Laws", 0.5, [pulse, rifts, thorns])
    laws.set_editor_property("rules", [rule.GRAVITY, rule.HASTE, rule.FAST_TIME, rule.SLOW_TIME, rule.INVERSION])
    laws.set_editor_property("rules_at_once", 2)
    laws.set_editor_property("rule_interval", 8.0)

    obelisk = phase("The Interworld: The Obelisk", 0.25, [pulse, rifts, forgetting, vines], anchor_distance=900.0 * S)
    obelisk.set_editor_property("obelisk_shards", 3)
    obelisk.set_editor_property("shard_charge_time", 6.0)
    obelisk.set_editor_property("expose_window", 8.0)

    # The 12.6 m heart is centred on the capsule (576 cm x 2.2); the core of the Interworld glows on its front, 1.75 m over
    # the center. Weak point: the core.
    heart = make_enemy(
        "DA_ELEnemyRiftHeart", "FINALE_HEART_OF_THE_RIFT", "Heart of the Rift", unreal.ELEnemyRole.BOSS,
        {"max_health": 2600.0, "max_posture": 460.0, "move_speed": 0.0, "damage_reduction": 0.15},
        pulse, 3400.0 * S, 0.0, unreal.LinearColor(0.3, 0.28, 0.4, 1.0), unreal.Vector(3.4, 3.4, 2.2),
        weak_point(57.0, 0.0, 58.0, 30.0))
    heart.set_editor_property("stationary", True)
    heart.set_editor_property("static_model", unreal.load_asset(art + "RiftHeart/SM_ELRiftHeart"))
    heart.set_editor_property("landmark_model", unreal.load_asset(art + "RiftHeart/SM_ELHeartBeacon"))
    heart.set_editor_property("landmark_scale", unreal.Vector(6.0, 6.0, 12.0))
    heart.set_editor_property("phases", [growth, echoes, laws, obelisk])
    save(heart)

    log("Heart of the Rift")
    return {"heart": heart, "root": root, "memory": memory}
