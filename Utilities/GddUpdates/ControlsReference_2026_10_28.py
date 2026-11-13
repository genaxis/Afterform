"""
GDD update of 2026-10-28, both languages (python -X utf8 Utilities/GddUpdates/ControlsReference_2026_10_28.py). Safe to run again.
21.15: the controls reference on F2 (asked by the user: a paged reference of every keyboard and mouse input; remapping later),
as in Source/Everlost/Private/UI/ControlsReference_AF.cpp and APlayerController_AF::InputKey.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditGdd import GddDocument  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
ENGLISH_ANCHOR = "Esc — pause / system menu."
ENGLISH = ("F2 — controls reference: pages Movement, Combat (the current hero's attacks and abilities by name, with their "
           "icons), Team and World, Menus and Gamepad, built from the real key layout; planned controls are shown dimmed. "
           "Pages turn with Left / Right, A / D, the mouse wheel or 1-5; in single player the game pauses while it is "
           "open. Until the pause menu exists, Esc (Menu on a gamepad) opens it too. Remapping comes later (21.17).")
RUSSIAN_ANCHOR = "Esc — пауза / системное меню."
RUSSIAN = ("F2 — справка по управлению: страницы «Движение», «Бой» (атаки и способности текущего героя по названиям, с "
           "иконками), «Команда и мир», «Меню» и «Геймпад», собранные из настоящей раскладки клавиш; запланированные "
           "действия показаны приглушённо. Страницы листаются стрелками влево / вправо, A / D, колёсиком мыши или 1-5; в "
           "одиночной игре на время справки игра на паузе. Пока нет меню паузы, справку открывает и Esc (Menu на "
           "геймпаде). Переназначение клавиш — позже (21.17).")


if __name__ == "__main__":
    for file_name, anchor, text in (("Eng/Everlost_GDD_20-24_Eng.docx", ENGLISH_ANCHOR, ENGLISH),
                                    ("Rus/Everlost_GDD_20-24_Rus.docx", RUSSIAN_ANCHOR, RUSSIAN)):
        document = GddDocument(os.path.join(DOCUMENTS, file_name.replace("/", "/Word/", 1)))
        # A bullet of the 21.15 list, styled like the Esc bullet above it.
        document.insert_after(anchor, text)
        for change in document.save():
            print(file_name, "|", change[:90])
