"""
GDD update of 2026-11-02, both languages (python -X utf8 Utilities/GddUpdates/RunLoop_2026_11_02.py). Safe to run again.
The whole loop of an attempt in the prototype (task PRG-04): goal, exits, culmination, return. Added to 11.4; the version on the title page.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditGdd import GddDocument  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
def update(path, anchor, line):
    doc = GddDocument(path)
    doc.insert_after(anchor, line, anchor)
    doc.replace("2.7, 2026-11-02", "2.8, 2026-11-02")
    for change in doc.save():
        print(change[:110])


update(
    os.path.join(DOCUMENTS, "Eng", "Word", "Afterform_GDD_Eng.docx"),
    "The exit is visible from afar through a column of light, audio call and marker.",
    "Prototype: the goal of a dimension is to defeat its elite; in the third dimension of an attempt it is the boss, the culmination. After the goal the exit gathers for 10 seconds, then two portals stand: home and deeper; after the culmination only home. Deeper leads straight to the next dimension, never one already played. A defeat also leads to the Interworld. Between dimensions only the hero and the route carry over so far: health and resources start fresh.",
)

update(
    os.path.join(DOCUMENTS, "Rus", "Word", "Afterform_GDD_Rus.docx"),
    "Выход виден издалека благодаря столбу света, звуковому зову и маркеру.",
    "Прототип: цель измерения — победить его элиту; в третьем измерении попытки цель — босс, это кульминация. После цели выход собирается 10 секунд, затем стоят два портала: домой и глубже; после кульминации только домой. Глубже ведёт сразу в следующее измерение, никогда не в уже пройденное. Поражение тоже возвращает в Междумирье. Между измерениями пока переносятся только герой и маршрут: здоровье и ресурсы начинаются заново.",
)
