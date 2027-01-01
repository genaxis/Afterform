"""
Tracker update of 2026-11-15, both languages (python -X utf8 Utilities/GddUpdates/OwnerRound9_2026_11_15.py).
Safe to run again. The owner's eight points after Build 176: artifacts, dimensions and portal types as config assets, the
arrival waits in the mist while the graphics card prepares the map, the key reference lives in the settings and the heavy
parts of the picture are set one by one, the seal of the Well, residents alive in their poses, a test of a guest that is
refused by its host, the developer notes split into "how it is built" and the history.

The rules were written into the chapter notes of the Obsidian vault by hand on the same day (8, 21.24, 22.18, same
paragraphs in GDD/Rus and GDD/Eng); this script adds the decisions to the tracker. Word is not touched.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditExcel import Workbook  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")

DECISIONS = {
    "Eng": [
        ("2026-11-15", "The Well of the Interworld is closed by a seal: the players stand on the opening itself, the seal has a sector for each player that lights when the player stands on it, and it opens under the whole team at once. No circle beside the Well", "Owner: point 6 of 2026-11-15"),
        ("2026-11-15", "No Controls line in the main menu: the key reference lives in the settings (tab Controls), where the rebinding of keys will be built. The heavy parts of the picture (shadows, effects, view distance, mist) are set one by one", "Owner: point 3 of 2026-11-15"),
        ("2026-11-15", "Artifacts (cards, prices, effect numbers) and dimensions with portal types (maps, names, worlds, risk, reward, effects) are config assets: DA_Artifacts, DA_Dimensions. A new dimension is a row of data", "Owner: points 1 and 4 of 2026-11-15"),
        ("2026-11-15", "The developer notes are two files: how the game is built now, by topic (DevNotes), and the history of changes by rounds of work (DevHistory)", "Owner: point 8 of 2026-11-15"),
    ],
    "Rus": [
        ("2026-11-15", "Колодец Междумирья закрыт печатью: игроки встают на само отверстие, у печати по сектору на игрока, сектор загорается, когда игрок встаёт на неё, и открывается она сразу под всей командой. Никакого круга рядом с Колодцем", "Автор: пункт 6 от 2026-11-15"),
        ("2026-11-15", "В главном меню нет строки «Управление»: справка по клавишам живёт в настройках (вкладка «Управление»), там же будет переназначение клавиш. Тяжёлые части картинки (тени, эффекты, дальность прорисовки, туман) настраиваются по отдельности", "Автор: пункт 3 от 2026-11-15"),
        ("2026-11-15", "Артефакты (карточки, цены, числа эффектов) и измерения с типами порталов (карты, имена, миры, риск, награда, эффекты) - ассеты конфигов: DA_Artifacts, DA_Dimensions. Новое измерение - это строка данных", "Автор: пункты 1 и 4 от 2026-11-15"),
        ("2026-11-15", "Заметки разработчика - два файла: как игра устроена сейчас, по темам (DevNotes), и история изменений по заходам работы (DevHistory)", "Автор: пункт 8 от 2026-11-15"),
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
