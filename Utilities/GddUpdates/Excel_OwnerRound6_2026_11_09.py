"""
Excel update of 2026-11-09, sixth round (after Build 170), both languages. Safe to run again: the grey world (the masters lost
their camera values), drifting far blocks solid, the ribbon trail, the menu (one text size, one tab row, arrows, 1% sliders, a
sliding window), the Profiles page.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditExcel import Workbook  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
GAME_DATA = {
    "Eng": {
        "PROTOTYPE NOTES": [
            ["5.5", "Weapon trail, second pass (2026-11-09): one ribbon (procedural mesh) through the blade's frames of the last 0.2 s, bent along a Catmull-Rom curve, at most 12 cm a piece at the tip; from 40% of the weapon to its tip; light = color x (body V^1.8 x 0.8 + rim smoothstep(0.78, 1, V) x 1.3) x (1 - age)^2 x 2.2."],
            ["8.2", "Abyss, sixth round (2026-11-09): the drifting far blocks (one in twelve, +-9 m, at most 1.5 m/s) are solid too."],
            ["20.3", "Menu (2026-11-09, sixth round): one text size for every page = the largest whole scale up to 2x the HUD's at which the five settings tabs fit one row; window 60% of the screen wide; slides to a new height (rate 20/s), new lines fade in over 0.14 s; a page with tabs keeps its fullest tab's height. Sliders: mouse 1 shown unit (1%, 1 degree), arrows 5% / 10% / 5 degrees."],
        ],
    },
    "Rus": {
        "PROTOTYPE NOTES": [
            ["5.5", "След оружия, второй проход (2026-11-09): одна лента (процедурный меш) через положения клинка за последние 0,2 с, изогнутая по кривой Катмулла-Рома, кусок у острия не длиннее 12 см; от 40% длины оружия до острия; свет = цвет x (тело V^1,8 x 0,8 + кайма smoothstep(0,78, 1, V) x 1,3) x (1 - возраст)^2 x 2,2."],
            ["8.2", "Бездна, шестой круг (2026-11-09): плавающие дальние блоки (каждый двенадцатый, +-9 м, не быстрее 1,5 м/с) тоже твёрдые."],
            ["20.3", "Меню (2026-11-09, шестой круг): один размер текста для всех страниц = самый крупный целый масштаб до 2x от HUD, при котором пять вкладок настроек помещаются в одну строку; окно шириной 60% экрана; плавно меняет высоту (скорость 20/с), новые строки проявляются за 0,14 с; страница с вкладками держит высоту самой полной вкладки. Слайдеры: мышь по 1 единице (1%, 1 градус), стрелки 5% / 10% / 5 градусов."],
        ],
    },
}

TRACKER = {
    "Eng": {
        "DECISIONS": [
            ("2026-11-09", "Every far block of the Abyss can be stood on, the drifting ones too", "Owner: point 2 of the sixth round"),
            ("2026-11-09", "The weapon trail is one smooth ribbon along the blade", "Owner: point 3 of the sixth round"),
            ("2026-11-09", "Menu: one text size (titles keep theirs), tabs in one row, settings change only through their arrows, sliders move by 1% with the mouse, the window slides between pages, nothing runs out of the frame", "Owner: points 5-7, 9-13 of the sixth round"),
            ("2026-11-09", "Profiles are chosen, made and removed on the Profiles page; making one does not start a game", "Owner: point 8 of the sixth round"),
        ],
    },
    "Rus": {
        "DECISIONS": [
            ("2026-11-09", "На каждый дальний блок Бездны можно встать, на плавающие тоже", "Автор: пункт 2 шестого круга"),
            ("2026-11-09", "След оружия - одна гладкая лента вдоль клинка", "Автор: пункт 3 шестого круга"),
            ("2026-11-09", "Меню: один размер текста (заголовки свои), вкладки в одну строку, настройки меняются только стрелками, мышь двигает слайдер по 1%, окно плавно переходит между страницами, ничего не вылезает за рамку", "Автор: пункты 5-7, 9-13 шестого круга"),
            ("2026-11-09", "Профили выбирают, создают и удаляют на странице Профили; создание профиля не запускает игру", "Автор: пункт 8 шестого круга"),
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
            print(change[:110])
