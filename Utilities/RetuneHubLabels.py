"""
The texts of the zone labels of the Interworld, written into the map that exists (L_Interworld) without rebuilding it.
Run inside Unreal, editor closed:
  UnrealEditor-Cmd.exe Afterform.uproject -run=pythonscript -script="<path>/Utilities/RetuneHubLabels.py" -unattended -nosplash
Utilities/CreateTestContent.py writes the same texts when it builds the map anew. After a change of a text run
Utilities/Localize.ps1: the label gets its key and its Russian line (Utilities/Localization/GameText_ru.json).
Safe to run again.
"""

import unreal

MAP = "/Game/Afterform/Maps/L_Interworld"

# (the words a label starts with, its new text)
LABELS = (
    ("The Well", "The Well: stand on its seal to begin the attempt"),
)


def log(message):
    unreal.log("[AfterformHubLabels] " + message)


def main():
    level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if not level_subsystem.load_level(MAP):
        raise RuntimeError("Could not open " + MAP)
    changed = 0
    for actor in actor_subsystem.get_all_level_actors():
        if not isinstance(actor, unreal.HubLabel_AF):
            continue
        text = str(actor.get_editor_property("label_text"))
        for start, new in LABELS:
            if text.startswith(start) and text != new:
                actor.set_editor_property("label_text", new)
                changed += 1
                log("'%s' -> '%s'" % (text, new))
    if changed:
        level_subsystem.save_current_level()
    log("Done: %d labels changed" % changed)


if __name__ == "__main__":
    main()
