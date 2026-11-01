"""
Builds the sound mix of GDD 24.3 (run inside Unreal, editor closed):
  UnrealEditor-Cmd.exe Afterform.uproject -run=pythonscript -script="<path>/Tools/CreateAudioSetup.py" -unattended -nosplash

/Game/Afterform/Audio:
  Classes/SC_*     the categories: Master and its ten children,
  Mix/MIX_*        the base mix and the two rules of GDD 24.3 (boss telegraph, Soul Form), pushed by UELAudioSubsystem,
  Rules/SA_*       distance presets, Rules/SCON_* limits on how many sounds of a kind play at once (GDD 24.16).
The values are recorded in Afterform_GameData, sheet SOUND MIX. Running it again overwrites them.
"""

import unreal

ROOT = "/Game/Afterform/Audio"
CLASSES = ROOT + "/Classes"
MIXES = ROOT + "/Mix"
RULES = ROOT + "/Rules"

# The ten children of SC_Master (GDD 24.3).
CHILDREN = ("Music", "Ambience", "Player", "Enemy", "Boss", "Portal", "Soul", "UI", "Status", "Voice")

# Frequency in Hz where a low-pass filter is fully open: no filter.
OPEN_FILTER = 20000.0

# Class -> (volume, low-pass frequency). Classes not named stay untouched: boss signals, the Ether and hazards are never ducked (GDD 24.1).
# GDD 24.3 gives ranges: ambience -25..40%, secondary enemies -15..25%; these are the middles.
BOSS_TELEGRAPH = {"Ambience": (0.68, OPEN_FILTER), "Enemy": (0.8, OPEN_FILTER), "Music": (0.85, 2500.0), "UI": (0.7, OPEN_FILTER)}
SOUL_FORM = {"Player": (0.5, 6000.0), "Enemy": (0.65, 4000.0), "Ambience": (0.7, OPEN_FILTER), "Soul": (1.25, OPEN_FILTER), "Voice": (1.2, OPEN_FILTER)}

# Distance presets in cm, at the game's scale (GDD 5.6): name -> (inner radius, falloff).
ATTENUATIONS = {"SA_ELNear": (300.0, 2700.0), "SA_ELCombat": (1000.0, 8000.0), "SA_ELLandmark": (3000.0, 27000.0)}

# Limits: name -> (sounds at once, what gives way).
CONCURRENCY = {"SCON_ELCombat": (8, unreal.MaxConcurrentResolutionRule.STOP_QUIETEST), "SCON_ELSmallDetail": (4, unreal.MaxConcurrentResolutionRule.STOP_OLDEST),
               "SCON_ELBossSignal": (6, unreal.MaxConcurrentResolutionRule.STOP_OLDEST)}

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
asset_library = unreal.EditorAssetLibrary


def log(message):
    unreal.log("[AfterformAudio] " + message)


def ensure(name, folder, asset_class, factory):
    """Returns the existing asset, or creates it."""
    path = folder + "/" + name
    if asset_library.does_asset_exist(path):
        return unreal.load_asset(path)
    asset = asset_tools.create_asset(name, folder, asset_class, factory)
    if asset is None:
        raise RuntimeError("Could not create " + path)
    return asset


def create_classes():
    master = ensure("SC_Master", CLASSES, unreal.SoundClass, unreal.SoundClassFactory())
    classes = {"Master": master}
    children = []
    for name in CHILDREN:
        child = ensure("SC_" + name, CLASSES, unreal.SoundClass, unreal.SoundClassFactory())
        child.set_editor_property("parent_class", master)
        classes[name] = child
        children.append(child)
    master.set_editor_property("child_classes", children)
    for sound_class in classes.values():
        asset_library.save_loaded_asset(sound_class)
    log("Sound classes: %d" % len(classes))
    return classes


def create_mix(name, classes, rules, fade_in, fade_out):
    """A mix that stays on until the game removes it (duration below zero)."""
    mix = ensure(name, MIXES, unreal.SoundMix, unreal.SoundMixFactory())
    adjusters = []
    for key, (volume, frequency) in rules.items():
        adjuster = unreal.SoundClassAdjuster()
        adjuster.set_editor_property("sound_class_object", classes[key])
        adjuster.set_editor_property("volume_adjuster", volume)
        adjuster.set_editor_property("low_pass_filter_frequency", frequency)
        adjusters.append(adjuster)
    mix.set_editor_property("sound_class_effects", adjusters)
    mix.set_editor_property("fade_in_time", fade_in)
    mix.set_editor_property("fade_out_time", fade_out)
    mix.set_editor_property("duration", -1.0)
    asset_library.save_loaded_asset(mix)
    log("Mix " + name)


def create_rules():
    for name, (inner, falloff) in ATTENUATIONS.items():
        asset = ensure(name, RULES, unreal.SoundAttenuation, unreal.SoundAttenuationFactory())
        settings = asset.get_editor_property("attenuation")
        settings.set_editor_property("attenuation_shape_extents", unreal.Vector(inner, 0.0, 0.0))
        settings.set_editor_property("falloff_distance", falloff)
        settings.set_editor_property("spatialize", True)
        asset.set_editor_property("attenuation", settings)
        asset_library.save_loaded_asset(asset)
    for name, (voices, rule) in CONCURRENCY.items():
        asset = ensure(name, RULES, unreal.SoundConcurrency, unreal.SoundConcurrencyFactory())
        settings = asset.get_editor_property("concurrency")
        settings.set_editor_property("max_count", voices)
        settings.set_editor_property("resolution_rule", rule)
        asset.set_editor_property("concurrency", settings)
        asset_library.save_loaded_asset(asset)
    log("Rules: %d attenuation, %d concurrency" % (len(ATTENUATIONS), len(CONCURRENCY)))


def main():
    classes = create_classes()
    create_mix("MIX_ELBase", classes, {}, 0.2, 0.2)
    create_mix("MIX_ELBossTelegraph", classes, BOSS_TELEGRAPH, 0.15, 0.6)
    create_mix("MIX_ELSoulForm", classes, SOUL_FORM, 0.5, 0.8)
    create_rules()
    log("Done")


main()
