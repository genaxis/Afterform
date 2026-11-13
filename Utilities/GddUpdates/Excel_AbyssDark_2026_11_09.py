"""
Excel update of 2026-11-09, second round, both languages. Safe to run again: a dark and huge Abyss, smaller filled portals, the
broken passed portal, the dark veil between maps, the void under the Edge, the deep fall zone, the short default test run.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditExcel import Workbook  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
GAME_DATA = {
    "Eng": {
        "PORTAL DATA": [
            ["Portal size (2026-11-09, second round)", "Outline radius 7 m (14 m across), outline 0.6 m thick, use radius 6.5 m; the surface is 0.5 m voxels filling 90% of the outline's own shape."],
            ["Passed portal (2026-11-09)", "40% of its outline is gone, 20% lies at its foot, the rest hangs askew; light 150 instead of 6000; card: Passed."],
        ],
        "PROTOTYPE NOTES": [
            ["8.2", "The Abyss, second round (2026-11-09): dark; landing platform 15 x 15 cells (75 m); portals 30-62 cells (150-310 m) from it, reached over one or two stepping islands up to 7 cells off the line; about 1000 blocks of the void out to 575 m, those under the floor have no collision; the fall zone under the floor starts 200 m down. Veil between maps: dark, 1.3 s to cover, 1.8 s to clear."],
        ],
    },
    "Rus": {
        "PORTAL DATA": [
            ["Размер портала (2026-11-09, второй круг)", "Радиус контура 7 м (14 м в поперечнике), толщина контура 0,6 м, радиус использования 6,5 м; поверхность - воксели по 0,5 м, заполняющие 90% собственной формы контура."],
            ["Пройденный портал (2026-11-09)", "40% контура исчезает, 20% лежит у подножия, остальное висит криво; свет 150 вместо 6000; карточка: Пройден."],
        ],
        "PROTOTYPE NOTES": [
            ["8.2", "Бездна, второй круг (2026-11-09): тёмная; посадочная платформа 15 x 15 клеток (75 м); порталы в 30-62 клетках (150-310 м) от неё, путь через один-два островка, до 7 клеток в стороне от прямой; около 1000 блоков пустоты до 575 м, блоки ниже пола без столкновений; зона падения начинается в 200 м под полом. Завеса между картами: тёмная, 1,3 с набегает, 1,8 с уходит."],
        ],
    },
}

TRACKER = {
    "Eng": {
        "DECISIONS": [
            ("2026-11-09", "The Abyss is dark and huge: portals 150-310 m from the landing, long ways of bridges and stepping islands", "Owner: the Abyss is dark; it must be huge, not four portals close together"),
            ("2026-11-09", "Portals about 14 m across; the color fills them in their own outline (a star stays a star)", "Owner: portals a little smaller; the colored circle sticks out of a star"),
            ("2026-11-09", "A passed portal breaks: pieces gone, the rest askew or fallen, its light dies", "Owner: a passed portal must break"),
            ("2026-11-09", "The move between places fades into darkness, never a white flash; a portal's charge swells calmly", "Owner: the bright transition feels like a flash grenade"),
            ("2026-11-09", "Under the Edge of the hub the void of the Abyss begins (dark blocks, threads of light) instead of the violet glow", "Owner: I do not like jumping into a violet something"),
            ("2026-11-09", "The fall zone of the Abyss starts 200 m under the floor", "Owner: the fall hitbox is too high"),
            ("2026-11-09", "The default test run has 30 tests (about 7 minutes); the 30 deep tests and 15 screenshot tests run on demand (Deep.*, Shots.*)", "Owner: why 75 tests, 30 at most"),
        ],
    },
    "Rus": {
        "DECISIONS": [
            ("2026-11-09", "Бездна тёмная и огромная: порталы в 150-310 м от посадки, длинные пути из мостов и островков", "Автор: Бездна тёмная; она должна быть огромной, а не 4 портала рядом"),
            ("2026-11-09", "Порталы около 14 м в поперечнике; цвет заполняет их по собственному контуру (звезда остаётся звездой)", "Автор: порталы ещё чуть меньше; цветная окружность выпирает из звезды"),
            ("2026-11-09", "Пройденный портал разрушается: части исчезают, остальные висят криво или упали, свет гаснет", "Автор: пройденный портал должен ломаться"),
            ("2026-11-09", "Переход между местами уходит в темноту, без белой вспышки; зарядка портала нарастает спокойно", "Автор: светлый переход как световая граната"),
            ("2026-11-09", "Под Краем хаба начинается пустота Бездны (тёмные блоки, нити света) вместо фиолетового свечения", "Автор: не нравится прыгать в фиолетовое нечто"),
            ("2026-11-09", "Зона падения Бездны начинается в 200 м под полом", "Автор: хитбокс падения слишком высоко"),
            ("2026-11-09", "Обычный прогон тестов - 30 тестов (около 7 минут); 30 глубоких и 15 тестов снимков запускаются по запросу (Deep.*, Shots.*)", "Автор: зачем 75 тестов, хотя бы 30"),
        ],
    },
}

for language in ("Eng", "Rus"):
    for name, sheets in (("Afterform_GameData_%s.xlsx", GAME_DATA[language]), ("Afterform_ProjectTracker_%s.xlsx", TRACKER[language])):
        book = Workbook(os.path.join(DOCUMENTS, language, "Excel", name % language))
        for sheet, rows in sheets.items():
            for row in rows:
                book.add_row(sheet, list(row))
        for change in book.save():
            print(change[:100])
