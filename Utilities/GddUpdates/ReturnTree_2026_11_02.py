"""
GDD update of 2026-11-02, both languages (python -X utf8 Utilities/GddUpdates/ReturnTree_2026_11_02.py). Safe to run again.
The Return Tree of the prototype: the note of 8.1 no longer says the Obelisk only marks its place; a note in 18.1 says what works; the version.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditGdd import GddDocument  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
def update(path, obelisk_old, obelisk_new, anchor, line):
    doc = GddDocument(path)
    doc.replace(obelisk_old, obelisk_new)
    doc.insert_after(anchor, line, anchor)
    doc.replace("2.12, 2026-11-02", "2.13, 2026-11-02")
    for change in doc.save():
        print(change[:110])


update(
    os.path.join(DOCUMENTS, "Eng", "Word", "Afterform_GDD_Eng.docx"),
    "Prototype: all five zones stand on the map L_Interworld. The game starts in the Circle of Embodiment, a shell's card shows the hero before the choice, and the chosen hero stays with the player on the next map. A fall off the platform costs no health and returns the hero; only the rift past the end of the bridge starts the run. The Obelisk of Return only marks its place until the Return Tree exists.",
    "Prototype: all five zones stand on the map L_Interworld. The game starts in the Circle of Embodiment, a shell's card shows the hero before the choice, and the chosen hero stays with the player on the next map. A fall off the platform costs no health and returns the hero; only the rift past the end of the bridge starts the run. The Return Tree of the current hero floats around the Obelisk of Return (18.1).",
    "A full tree costs 7900 Echoes, 54 Memories and 18 Soul Sparks: about 12 good runs if about half of a run's currency is banked. These are starting values to test in play.",
    "Prototype: the nodes of the current hero float around the Obelisk as crystals, one ray per branch, deeper levels farther out. Walk up to read the card, hold F for a second to return the node with the bank. Gold is returned, cyan can be bought, dim waits for a node or the bank, dark is not in the game yet. Nodes stay through a change of hero; each hero uses only its own. Working so far: Hans A01, A02, E01 and Gwil A01, M01, E01. A charge of Resolve or Focus is the price of one empowered heavy strike or focused arrow.",
)

update(
    os.path.join(DOCUMENTS, "Rus", "Word", "Afterform_GDD_Rus.docx"),
    "Прототип: все пять зон стоят на карте L_Interworld. Игра начинается в Круге Воплощения, карточка оболочки показывает героя до выбора, а выбранный герой остаётся с игроком на следующей карте. Падение с платформы не стоит здоровья и возвращает героя; забег начинается только в разломе за концом моста. Обелиск Возвращения пока только отмечает место.",
    "Прототип: все пять зон стоят на карте L_Interworld. Игра начинается в Круге Воплощения, карточка оболочки показывает героя до выбора, а выбранный герой остаётся с игроком на следующей карте. Падение с платформы не стоит здоровья и возвращает героя; забег начинается только в разломе за концом моста. Вокруг Обелиска Возвращения парит Древо Возвращения текущего героя (18.1).",
    "Полное дерево стоит 7900 Отголосков, 54 Воспоминания и 18 Искр души: примерно 12 хороших забегов, если закрепляется около половины валюты забега. Это стартовые значения, их нужно проверить в игре.",
    "Прототип: узлы текущего героя парят вокруг Обелиска кристаллами, по лучу на ветвь, дальние уровни дальше от центра. Подойдите, чтобы прочитать карточку, и удерживайте F секунду, чтобы вернуть узел за закреплённую валюту. Золотой — возвращён, бирюзовый — можно купить, тусклый — ждёт узла или денег, тёмный — ещё нет в игре. Узлы остаются при смене героя; каждый герой пользуется только своими. Пока действуют: Ханс A01, A02, E01 и Гвил A01, M01, E01. Заряд Решимости или Фокуса — это цена одной усиленной тяжёлой атаки или сфокусированной стрелы.",
)
