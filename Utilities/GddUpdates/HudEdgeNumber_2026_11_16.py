"""
Tracker update of 2026-11-16, both languages (python -X utf8 Utilities/GddUpdates/HudEdgeNumber_2026_11_16.py).
Safe to run again. The owner's remarks on the HUD of the sketch: a larger heart, one number of health that rides the edge
of the arc, the team's events in the chat; second round: the menu and the direction of the look.

The rules were written into the chapter notes of the Obsidian vault on the same day (21, the paragraphs of the health arc
and of the team chat, same in GDD/Rus and GDD/Eng); this script adds the decisions to the tracker. Word is not touched.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditExcel import Workbook  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")

DECISIONS = {
    "Eng": [
        ("2026-11-16", "The arc of health is whole, with one number: the health left, written along the arc just past the edge of what is left, moving with it and never leaving the arc. The heart of the hero block is drawn one and a half times larger", "Owner: remarks on the HUD of 2026-11-16"),
        ("2026-11-16", "The look Seam of Worlds is in the game: common seam panels for everything, each hero's own five tones and rim (UHeroData_AF::HudTheme) for the hero block, resource strip, ability slots and seal; the default test run is 15 tests", "Owner: 2026-11-16, put the UI into the game; 15 tests, not 30"),
        ("2026-11-16", "The arc of health reads now/most (75/100) instead of one number; nothing stands under the arcs; the hero's name is not shown on the HUD", "Owner: third remark on the HUD of 2026-11-16"),
        ("2026-11-16", "Every hero has an interface of its own theme (hero block, ability icons in the hero's colors); everything else is one common interface. State icons and the chat have no frames. A sketch only, nothing in the game yet", "Owner: remarks on the sketch of 2026-11-16"),
        ("2026-11-16", "Menu: the first line of the main menu is Play; a slider is a bar beside the setting's name; long lists show a scroll bar with arrows of one size", "Owner: remarks on the menu of 2026-11-16"),
        ("2026-11-16", "The team chat also carries the team's events (a guest joins, a thread is severed, a player is back, a hero falls, a soul is restored and by whom); the thread messages leave the middle of the screen", "Owner: remarks on the HUD of 2026-11-16"),
    ],
    "Rus": [
        ("2026-11-16", "Дуга здоровья цельная, с одним числом: оставшееся здоровье написано вдоль дуги сразу за границей оставшегося, движется вместе с ней и не выходит за дугу. Сердце в блоке героя нарисовано в полтора раза крупнее", "Автор: замечания к HUD от 2026-11-16"),
        ("2026-11-16", "Вид «Шов миров» в игре: общие панели со швом для всего, свои пять тонов и обод каждого героя (UHeroData_AF::HudTheme) для блока героя, полосы ресурса, слотов способностей и печати; обычный прогон - 15 тестов", "Автор: 2026-11-16, занести UI в игру; 15 тестов, а не 30"),
        ("2026-11-16", "На дуге здоровья «текущее/максимальное» (75/100) вместо одного числа; под дугами ничего нет; имя героя в интерфейсе не показывается", "Автор: третье замечание к HUD от 2026-11-16"),
        ("2026-11-16", "У каждого героя свой тематический интерфейс (блок героя, иконки способностей в его цветах); всё остальное - один общий интерфейс. У иконок состояний и у чата нет рамок. Пока только эскиз, в игре ничего нет", "Автор: замечания к эскизу от 2026-11-16"),
        ("2026-11-16", "Меню: первая строка главного меню - «Играть»; ползунок - полоса рядом с названием настройки; у длинных списков видна полоса прокрутки со стрелками одного размера", "Автор: замечания к меню от 2026-11-16"),
        ("2026-11-16", "Чат команды несёт и события команды (гость вошёл, нить разорвана, игрок вернулся, герой пал, душу вернули и кто); сообщения о нити ушли из середины экрана", "Автор: замечания к HUD от 2026-11-16"),
    ],
}


def main():
    for language in ("Eng", "Rus"):
        book = Workbook(os.path.join(DOCUMENTS, language, "Excel", "Afterform_ProjectTracker_%s.xlsx" % language))
        for row in DECISIONS[language]:
            book.add_row("DECISIONS", list(row))
        for change in book.save():
            print(change[:110])


if __name__ == "__main__":
    main()
