"""
GDD update of 2026-11-02, both languages (python -X utf8 Utilities/GddUpdates/Abyss_2026_11_02.py). Safe to run again.
The Abyss of the prototype (task PRG-03, map L_Abyss):
- 8.1: the note of the hub no longer says the jump leads straight to the Forge;
- 8.2: what is built, and the rule that a missed landing costs nothing;
- the version on the title page.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditGdd import GddDocument  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
def update(path, hub_old, hub_new, anchor, line):
    doc = GddDocument(path)
    doc.replace(hub_old, hub_new)
    doc.insert_after(anchor, line, anchor)
    doc.replace("2.6, 2026-11-01", "2.7, 2026-11-02")
    for change in doc.save():
        print(change[:110])


update(
    os.path.join(DOCUMENTS, "Eng", "Word", "Afterform_GDD_Eng.docx"),
    "Prototype: all five zones stand on the map L_Interworld. The game starts in the Circle of Embodiment, a shell's card shows the hero before the choice, and the chosen hero stays with the player on the next map. A fall off the platform costs no health and returns the hero; only the rift past the end of the bridge starts the run. The Obelisk of Return only marks its place until the Return Tree exists, and until the Abyss exists the jump leads straight to the Forge.",
    "Prototype: all five zones stand on the map L_Interworld. The game starts in the Circle of Embodiment, a shell's card shows the hero before the choice, and the chosen hero stays with the player on the next map. A fall off the platform costs no health and returns the hero; only the rift past the end of the bridge starts the run. The Obelisk of Return only marks its place until the Return Tree exists.",
    "The Abyss differs per run: portals move, a broken portal may appear, the set adapts to party size, resonant heroes and Instability. World traces show the direction of each portal. Chains and threads of light link the top and bottom into one space.",
    "Prototype: the map L_Abyss. Heroes fall 300 m in about 8 seconds with full steering while the floor flies together from the seed, then the portals open around the landing platform. A hero who misses every platform is set down on it at no cost: the fall is a spectacle and a choice of direction, not a test. Portals of worlds that have no dimensions yet stand as closed silhouettes. Portal types differ in shape and card; their effect on rewards and threats comes later. Numbers: Afterform_GameData, sheet PORTAL DATA.",
)

update(
    os.path.join(DOCUMENTS, "Rus", "Word", "Afterform_GDD_Rus.docx"),
    "Прототип: все пять зон стоят на карте L_Interworld. Игра начинается в Круге Воплощения, карточка оболочки показывает героя до выбора, а выбранный герой остаётся с игроком на следующей карте. Падение с платформы не стоит здоровья и возвращает героя; забег начинается только в разломе за концом моста. Обелиск Возвращения пока только отмечает место, а пока нет Бездны, прыжок ведёт сразу в Кузню.",
    "Прототип: все пять зон стоят на карте L_Interworld. Игра начинается в Круге Воплощения, карточка оболочки показывает героя до выбора, а выбранный герой остаётся с игроком на следующей карте. Падение с платформы не стоит здоровья и возвращает героя; забег начинается только в разломе за концом моста. Обелиск Возвращения пока только отмечает место.",
    "Бездна меняется от забега к забегу: порталы смещаются, может появиться сломанный портал, набор подстраивается под размер группы, героев с откликом и Нестабильность. Следы миров показывают направление порталов. Цепи и нити света связывают верх и низ в одно пространство.",
    "Прототип: карта L_Abyss. Герои падают 300 м примерно за 8 секунд с полным управлением, пока пол слетается из блоков по сиду; затем вокруг посадочной платформы открываются порталы. Герой, промахнувшийся мимо всех платформ, бесплатно ставится на посадочную: падение здесь зрелище и выбор направления, а не испытание. Порталы миров, у которых ещё нет измерений, стоят закрытыми силуэтами. Типы порталов различаются формой и карточкой; их влияние на награды и угрозы придёт позже. Числа: Afterform_GameData, лист PORTAL DATA.",
)
