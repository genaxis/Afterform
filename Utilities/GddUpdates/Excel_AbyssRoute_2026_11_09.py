"""
Excel update of 2026-11-09 (Build 168), both languages. Safe to run again: the route back through the Abyss, the pale void of
blocks, smaller portals, the mist between maps, the Qubicle files read back, rigid voxel parts, the heroes' own motions.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditExcel import Workbook  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
GAME_DATA = {
    "Eng": {
        "PORTAL DATA": [
            ["Route (2026-11-09)", "After a dimension's goal one exit stands: back to the Abyss. There the portal taken is dark (Passed), a portal home stands in the middle of the landing platform, the others lead to dimensions not yet played (one of the same world first). After the culmination only the way home is open."],
            ["Portal size (2026-11-09)", "Outline radius 9.33 m (about 19 m across, 1.5 times smaller than before), outline 0.75 m thick, use radius 8 m."],
        ],
        "PROTOTYPE NOTES": [
            ["8.2", "The Abyss as a pale void (2026-11-09): the floor stands on stone columns 6-42 m deep; 150+ blocks of the void (2-7 cells wide, tops from 90 m below to 110 m above the floor) out to 360 m, at least 15 m (30 m for a block above the floor) from any walkable cell; they rise from the depth during the fall. Mist between maps: 1.3 s to cover, 2.4 s to clear. A hero low over the void drifts to the floor at 24 m/s; one under -15 m is lifted by a current (95 m/s up)."],
        ],
    },
    "Rus": {
        "PORTAL DATA": [
            ["Маршрут (2026-11-09)", "После цели измерения стоит один выход - обратно в Бездну. Там пройденный портал тёмный (Пройден), портал домой стоит в центре посадочной платформы, остальные ведут в ещё не пройденные измерения (сначала того же мира). После кульминации открыт только путь домой."],
            ["Размер портала (2026-11-09)", "Радиус контура 9,33 м (около 19 м в поперечнике, в 1,5 раза меньше прежнего), толщина контура 0,75 м, радиус использования 8 м."],
        ],
        "PROTOTYPE NOTES": [
            ["8.2", "Бездна как бледная пустота (2026-11-09): пол стоит на каменных столбах глубиной 6-42 м; 150+ блоков пустоты (2-7 клеток в ширину, верх от 90 м ниже до 110 м выше пола) до 360 м от центра, не ближе 15 м (30 м для блока выше пола) к клетке пола; они поднимаются из глубины во время падения. Туман между картами: 1,3 с набегает, 2,4 с рассеивается. Герой низко над пустотой смещается к полу со скоростью 24 м/с; ниже -15 м его поднимает поток (95 м/с вверх)."],
        ],
    },
}

TRACKER = {
    "Eng": {
        "DECISIONS": [
            ("2026-11-09", "Every dimension leads back to the Abyss; there the team picks the next portal or the way home", "Owner: portal to the dimension, back to the Abyss, then a new portal or the hub"),
            ("2026-11-09", "No cut between places: the mist of the rift covers the move and the fall goes on; a missed landing is a current of the void, not a jump", "Owner: no teleport when jumping into the Abyss"),
            ("2026-11-09", "The Abyss is a pale void of stone blocks and pillars of every height out to the horizon", "Owner: a better Abyss generation"),
            ("2026-11-09", "Portals 1.5 times smaller (about 19 m across)", "Owner: make the portals 1.5 times smaller"),
            ("2026-11-09", "Voxel parts stay rigid: every part (a palm) is 100% on one bone, no soft bends", "Owner: no soft bends"),
            ("2026-11-09", "Texts never name other works as sources; every mechanic is the game's own", "Owner: remove borrowings from all texts"),
            ("2026-11-09", "Qubicle: VoxToFbx reads Assets/Source/Qubicle/<Name>.qbcl back (matrix names = parts); the .qb axes match Qubicle's own files", "Owner: check the path through Qubicle"),
            ("2026-11-09", "Gark, Nemo and Lancer get motions of their own (Grim Stride, Mask, Last Sentence; protocol switch, Shell Overload; Sky Pierce)", "Owner: skill animations"),
        ],
        "ART REPLACEMENT": [
            ["Environment", "L_Abyss (columns of the floor, the field of the void's blocks)", "AAbyssDirector_AF, engine cubes, MI_AbyssStone / MI_AbyssTower", "Replace with the Abyss environment kit", "Modeler3D", "M3", "To do"],
        ],
    },
    "Rus": {
        "DECISIONS": [
            ("2026-11-09", "Каждое измерение ведёт обратно в Бездну; там команда выбирает следующий портал или путь домой", "Автор: портал в измерение, обратно в Бездну, затем новый портал или хаб"),
            ("2026-11-09", "Между местами нет обрыва: туман разлома скрывает переход, падение продолжается; промах мимо пола - поток пустоты, а не перенос", "Автор: без телепорта при прыжке в Бездну"),
            ("2026-11-09", "Бездна - бледная пустота из каменных блоков и столбов любой высоты до горизонта", "Автор: улучшенная генерация Бездны"),
            ("2026-11-09", "Порталы в 1,5 раза меньше (около 19 м в поперечнике)", "Автор: уменьшить порталы в 1,5 раза"),
            ("2026-11-09", "Части вокселей остаются жёсткими: каждая часть (ладонь) на 100% на одной кости, без мягких сгибов", "Автор: мягкие сгибы не нужны"),
            ("2026-11-09", "Тексты не называют другие произведения источниками; каждая механика - своя для игры", "Автор: убрать заимствования из всех текстов"),
            ("2026-11-09", "Qubicle: VoxToFbx читает обратно Assets/Source/Qubicle/<Имя>.qbcl (имена матриц = части); оси .qb совпадают с файлами самого Qubicle", "Автор: проверить путь через Qubicle"),
            ("2026-11-09", "Гарк, Немо и Лансер получили свои движения (Шаг палача, Маска, Последний Приговор; смена протокола, Перегруз Оболочки; Небесный Прокол)", "Автор: анимации умений"),
        ],
        "ART REPLACEMENT": [
            ["Окружение", "L_Abyss (столбы пола, поле блоков пустоты)", "AAbyssDirector_AF, кубы движка, MI_AbyssStone / MI_AbyssTower", "Заменить набором окружения Бездны", "Modeler3D", "M3", "К работе"],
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
