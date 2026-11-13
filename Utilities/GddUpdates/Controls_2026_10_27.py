"""
GDD update of 2026-10-27: controls changed by the user (python -I Utilities/GddUpdates/Controls_2026_10_27.py).
  - Shift (hold) = run, jog is the default pace, N = walk toggle;
  - dash / dodge and other movement abilities sit on ability keys (E by default), not on Shift;
  - ping on the middle mouse button;
  - every hero climbs obstacles (crates, fences) with the jump button.
Sections: 14.6, 21.15, 21.16, 21.17 in both languages. Safe to run again (already applied edits are skipped).
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditGdd import GddDocument  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
def english():
    combat = GddDocument(os.path.join(DOCUMENTS, "Eng", "Word", "Everlost_GDD_10-14_Eng.docx"))
    combat.insert_after(
        "Jumping and verticality are used not only for traversal but for combat: avoiding waves, crossing rifts, attacks from above, "
        "reaching weak points, dodging horizontal telegraphs, and interacting with platforms and dimension objects.",
        "Pace and climbing: the default pace is a jog; holding Run makes the hero faster, and the Walk toggle slows them down for careful "
        "movement. Every hero can climb onto obstacles up to about 5 m (crates, ledges, platforms) and vault over thin ones (fences) with "
        "the jump button; in front of a climbable obstacle the jump button climbs instead of jumping. Dash / dodge is a hero ability on an "
        "ability key, so every hero can have their own movement ability.")

    ui = GddDocument(os.path.join(DOCUMENTS, "Eng", "Word", "Everlost_GDD_20-24_Eng.docx"))
    ui.replace("WASD — movement;", "WASD — movement (the default pace is a jog);")
    ui.replace("Space — jump;", "Space — jump; in front of an obstacle (crate, fence, ledge) — climb onto it or vault over it;")
    ui.replace("Shift — dash / dodge;", "Shift (hold) — run;")
    ui.insert_after("Shift (hold) — run;", "N — walk mode on / off;")
    ui.replace("E — ability 1;", "E — ability 1; by default the dash / dodge: movement abilities always sit on ability keys, not on Shift;")
    ui.replace("G — ping;", "Middle mouse button — ping (a place or an enemy);")
    ui.insert_after(
        "Specific heroes may change the meaning of individual actions, but they must not break basic muscle memory. If a hero does not "
        "reload, R may perform a hero reset, stabilization, stance change, or another action tied to that hero’s combat cycle.",
        "Run is on Shift rather than Left Ctrl: Shift sits under the little finger right next to WASD and is comfortable to hold while "
        "moving, while Left Ctrl stays free for crouching or cover actions.")
    ui.insert_after("Left stick — movement;", "Left stick press (L3, hold) — run;")
    ui.replace("B / Circle — dodge;", "B / Circle — dash / dodge (the hero's movement ability, the same slot as E);")
    ui.replace("D-pad — pings, quick commands, consumables, or contextual actions;",
               "D-pad up — ping; other directions — quick commands, consumables, or contextual actions;")
    ui.insert_after("Jump;", "Run and walk;")
    return combat, ui


def russian():
    combat = GddDocument(os.path.join(DOCUMENTS, "Rus", "Word", "Everlost_GDD_10-14_Rus.docx"))
    combat.insert_after(
        "Прыжок и вертикальность используются не только для перемещения, но и для боя: уход от волн, переход через разломы, атаки сверху, "
        "доступ к слабым точкам, уклонение от горизонтальных телеграфов, взаимодействие с платформами и объектами измерения.",
        "Темп и преодоление препятствий: по умолчанию герой движется пробежкой; удержание бега ускоряет его, а режим ходьбы замедляет "
        "для осторожного передвижения. Каждый герой может залезть на препятствие высотой примерно до 5 м (ящик, уступ, платформа) "
        "и перемахнуть через тонкое (забор) кнопкой прыжка; перед таким препятствием кнопка прыжка не прыгает, а залезает. "
        "Рывок / уклонение — способность героя на кнопке способности, поэтому у каждого героя может быть своё перемещение.")

    ui = GddDocument(os.path.join(DOCUMENTS, "Rus", "Word", "Everlost_GDD_20-24_Rus.docx"))
    ui.replace("WASD — движение;", "WASD — движение (по умолчанию — пробежка);")
    ui.replace("Space — прыжок;", "Space — прыжок; перед препятствием (ящик, забор, уступ) — залезть на него или перемахнуть;")
    ui.replace("Shift — рывок / уклонение;", "Shift (удерживать) — бег;")
    ui.insert_after("Shift (удерживать) — бег;", "N — режим ходьбы (включить / выключить);")
    ui.replace("E — способность 1;", "E — способность 1; по умолчанию рывок / уклонение: способности перемещения всегда стоят на кнопках способностей, а не на Shift;")
    ui.replace("G — пинг;", "Средняя кнопка мыши — пинг (место или враг);")
    ui.insert_after(
        "Конкретные герои могут менять смысл отдельных действий, но не должны ломать базовую мышечную память. Если герой не использует "
        "перезарядку, R может отвечать за геройский сброс, стабилизацию, смену стойки или другое действие, привязанное к его боевому циклу.",
        "Бег назначен на Shift, а не на левый Ctrl: Shift находится под мизинцем рядом с WASD, его удобно удерживать на ходу, "
        "а левый Ctrl остаётся свободным для приседания или укрытия.")
    ui.insert_after("Левый стик — движение;", "Нажатие левого стика (L3, удерживать) — бег;")
    ui.replace("B / Круг — уклонение;", "B / Круг — рывок / уклонение (способность перемещения героя, тот же слот, что E);")
    ui.replace("Крестовина — пинги, быстрые команды, расходники или контекстные действия;",
               "Крестовина вверх — пинг; остальные направления — быстрые команды, расходники или контекстные действия;")
    ui.insert_after("Прыжок;", "Бег и ходьба;")
    return combat, ui


if __name__ == "__main__":
    for document in english() + russian():
        for change in document.save():
            print(os.path.basename(document.path), "|", change)
