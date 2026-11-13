"""
GDD update of 2026-11-01, both languages (python -X utf8 Utilities/GddUpdates/Interworld_2026_11_01.py). Safe to run again.
The hub of the prototype (task PRG-02, map L_Interworld):
- 8.1: what is built, and that a fall in the hub is harmless while the jump is the rift past the bridge;
- the version on the title page.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditGdd import GddDocument  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
def update(path, anchor, line, version_old, version_new):
    doc = GddDocument(path)
    doc.insert_after(anchor, line, anchor)
    doc.replace(version_old, version_new)
    for change in doc.save():
        print(change[:110])


update(
    os.path.join(DOCUMENTS, "Eng", "Word", "Afterform_GDD_Eng.docx"),
    "A gigantic floating platform of cracked stone, debris from different worlds, chains and roots, above endless depth. Dark blue and gray-purple base, golden memory lights, turquoise soul trails, crimson veins. Silence, wind, faint hum: a place between life and disappearance. Safe, never cozy.",
    "Prototype: all five zones stand on the map L_Interworld. The game starts in the Circle of Embodiment, a shell's card shows the hero before the choice, and the chosen hero stays with the player on the next map. A fall off the platform costs no health and returns the hero; only the rift past the end of the bridge starts the run. The Obelisk of Return only marks its place until the Return Tree exists, and until the Abyss exists the jump leads straight to the Forge.",
    "2.5, 2026-11-01", "2.6, 2026-11-01",
)

update(
    os.path.join(DOCUMENTS, "Rus", "Word", "Afterform_GDD_Rus.docx"),
    "Гигантская парящая платформа из треснувшего камня, обломков разных миров, цепей и корней над бесконечной глубиной. Тёмно-синяя и серо-фиолетовая основа, золотые огни памяти, бирюзовые следы душ, багровые жилы. Тишина, ветер, слабый гул: место между жизнью и исчезновением. Безопасно, но не уютно.",
    "Прототип: все пять зон стоят на карте L_Interworld. Игра начинается в Круге Воплощения, карточка оболочки показывает героя до выбора, а выбранный герой остаётся с игроком на следующей карте. Падение с платформы не стоит здоровья и возвращает героя; забег начинается только в разломе за концом моста. Обелиск Возвращения пока только отмечает место, а пока нет Бездны, прыжок ведёт сразу в Кузню.",
    "2.5, 2026-11-01", "2.6, 2026-11-01",
)
