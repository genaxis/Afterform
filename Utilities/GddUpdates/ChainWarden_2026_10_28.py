"""
GDD update of 2026-10-28: prototype of the mini-boss Warden of the Celestial Chain (section 15), both languages
(python -X utf8 Utilities/GddUpdates/ChainWarden_2026_10_28.py). Safe to run again.
The numbers match Utilities/CreateTestContent.py (DA_EnemyChainWarden, DA_EnemyChainAnchor).
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditGdd import GddDocument  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
ENGLISH_ANCHOR = "Tension — the platform becomes dangerous; the player must fight near the edge without suffering arbitrary falls."
ENGLISH_STYLE = ("A gigantic mask mounted on a chain-like spine. Tests movement, jumps between platforms, strikes against weak points, "
                 "and anchor cleansing.")
ENGLISH_TEXT = (
    "Warden, prototype: 13.8 m, 600 health; it holds the middle of a round arena 66 m across and only turns toward its target. "
    "Weak point: the glowing seal on the forehead of the mask, high up (a target for ranged heroes). Chain Corridor (100–66% "
    "health): four chain lines strike from the Warden to the arena edge like wheel spokes, the first one at the hero (1.6 s "
    "warning) — the gaps are the corridors; up close, a sweep around itself that weakens. Hooks and Anchors (66–33%): three "
    "Chain Anchors rise 22 m from the Warden and it cannot be hurt until all are broken; hooks fall on the heroes meanwhile "
    "(ground markers with Burning). Breaking the last anchor exposes the Warden for 4 s. Tension (33–0%): the middle of the "
    "arena (radius 21 m) catches fire — only low, so the three platforms near the Warden are safe islands and the edge stays "
    "safe; faster spokes, hooks and the sweep. No falls. Boss rules: effects build up at half rate and deal 60% damage over "
    "time, shorter stun; every phase change pauses the Warden for 2.5 s and is announced.")

RUSSIAN_ANCHOR = "Натяжение — платформа становится опасной, игрок должен играть на краю, но без случайных падений."
RUSSIAN_STYLE = "Огромная маска на цепном хребте. Проверяет движение, прыжки между платформами, удары по слабым точкам и очистку якорей."
RUSSIAN_TEXT = (
    "Смотритель, прототип: рост 13,8 м, 600 здоровья; стоит в центре круглой арены 66 м и только поворачивается к цели. "
    "Слабая точка — светящаяся печать на лбу маски, высоко (цель для дальнобойных героев). Цепной коридор (100–66% здоровья): "
    "четыре цепные линии бьют от Смотрителя до края арены, как спицы колеса, первая — в героя (предупреждение 1,6 с); "
    "промежутки — коридоры; вблизи — взмах вокруг себя с Ослаблением. Крюки и якоря (66–33%): в 22 м от Смотрителя встают "
    "три Цепных якоря, пока они стоят, Смотритель неуязвим; на героев падают крюки (маркеры на земле с Горением). "
    "После разрушения последнего якоря Смотритель открыт на 4 с. Натяжение (33–0%): центр арены (радиус 21 м) загорается — "
    "низко, поэтому три платформы рядом со Смотрителем — безопасные островки, и край арены безопасен; спицы быстрее, крюки "
    "и взмах. Падений нет. Правила боссов: эффекты накапливаются вдвое медленнее и дают 60% урона со временем, оглушение "
    "короче; смена фазы — пауза 2,5 с и объявление.")


if __name__ == "__main__":
    for file_name, anchor, style, text in (("Eng/Everlost_GDD_15-19_Eng.docx", ENGLISH_ANCHOR, ENGLISH_STYLE, ENGLISH_TEXT),
                                           ("Rus/Everlost_GDD_15-19_Rus.docx", RUSSIAN_ANCHOR, RUSSIAN_STYLE, RUSSIAN_TEXT)):
        document = GddDocument(os.path.join(DOCUMENTS, file_name.replace("/", "/Word/", 1)))
        document.insert_after(anchor, text, like_text=style)
        for change in document.save():
            print(file_name, "|", change[:90])
