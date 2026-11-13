"""
Excel update of 2026-11-07 (second round), both languages. Safe to run again: the open Amber Metropolis and Silicon
Terraces, enemies that keep to the ground, the jump animations.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditExcel import Workbook  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
ROWS = {
    "Eng": {
        "DECISIONS": [
            ("2026-11-07", "Walking enemies never step off an edge by themselves; blows, pulls and leaps still throw them over", "Owner: enemies walked after the hero straight into the abyss"),
            ("2026-11-07", "The Amber Metropolis and the Silicon Terraces are open dimension maps (L_Amber, L_Silicon); the old maps stay for tests", "Owner: make the other dimensions after the Forge"),
            ("2026-11-07", "No props or landmarks on boss arenas; a Guardian's pillar of light starts above its head", "Owner: Forge bosses stood inside objects, a beam ran through the Guardian"),
        ],
        "ART REPLACEMENT": [
            ["Environment", "L_Amber (districts, towers, elevated line, traffic poles, pylons)", "Script Utilities/AmberMap.py, engine cubes", "Replace with the Amber Metropolis environment kit", "Modeler3D", "M3", "To do"],
            ["Environment", "L_Silicon (terraces, glass plates, prism steps, workshop, hall)", "Script Utilities/SiliconMap.py, engine cubes", "Replace with the Silicon Terraces environment kit", "Modeler3D", "M3", "To do"],
            ["Animation", "Jump arc, second jump, landing (clips Fall, AirJump, Land)", "Code, VoxelPose_AF", "Replace with final hero clips", "Animator", "M2", "To do"],
        ],
    },
    "Rus": {
        "DECISIONS": [
            ("2026-11-07", "Идущие враги сами не сходят с края; удары, притягивания и прыжки по-прежнему их сбрасывают", "Автор: враги шли за героем прямо в бездну"),
            ("2026-11-07", "Янтарный Метрополис и Кремниевые Террасы — открытые карты измерений (L_Amber, L_Silicon); старые карты остаются для тестов", "Автор: после Кузни делать другие измерения"),
            ("2026-11-07", "На аренах боссов нет предметов и ориентиров; столп света Хранителя начинается над его головой", "Автор: боссы Кузни стояли в объектах, луч проходил сквозь Хранителя"),
        ],
        "ART REPLACEMENT": [
            ["Окружение", "L_Amber (районы, башни, эстакада, светофоры, пилоны)", "Скрипт Utilities/AmberMap.py, кубы движка", "Заменить набором окружения Янтарного Метрополиса", "Modeler3D", "M3", "To do"],
            ["Окружение", "L_Silicon (террасы, стёкла, призматические ступени, мастерская, зал)", "Скрипт Utilities/SiliconMap.py, кубы движка", "Заменить набором окружения Кремниевых Террас", "Modeler3D", "M3", "To do"],
            ["Анимация", "Дуга прыжка, второй прыжок, приземление (клипы Fall, AirJump, Land)", "Код, VoxelPose_AF", "Заменить финальными клипами героев", "Animator", "M2", "To do"],
        ],
    },
}

for language, sheets in ROWS.items():
    book = Workbook(os.path.join(DOCUMENTS, language, "Excel", "Afterform_ProjectTracker_%s.xlsx" % language))
    for sheet, rows in sheets.items():
        for row in rows:
            book.add_row(sheet, list(row))
    for change in book.save():
        print(change[:110])
