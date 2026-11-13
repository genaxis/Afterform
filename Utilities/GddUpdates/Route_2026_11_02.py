"""
GDD update of 2026-11-02, both languages (python -X utf8 Utilities/GddUpdates/Route_2026_11_02.py). Safe to run again.
Tempo and Instability of the prototype (task PRG-06): a note after 9.9 says what works and what does not yet; the version.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditGdd import GddDocument  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
def update(path, anchor, line):
    doc = GddDocument(path)
    doc.insert_after(anchor, line, anchor)
    doc.replace("2.10, 2026-11-02", "2.11, 2026-11-02")
    for change in doc.save():
        print(change[:110])


update(
    os.path.join(DOCUMENTS, "Eng", "Word", "Afterform_GDD_Eng.docx"),
    "Tempo shows as purity: steady portal light, clear audio, clean reward lines. Instability shows as destruction: cracks, trembling geometry, crimson flashes, audio distortion. Numbers stay in a tooltip.",
    "Prototype: an attempt starts at Tempo 20 and Instability 0. Portals add what their card says, time adds a little, more after the goal, falls add more. From Cracks on, invasions of the dimension's own enemies come near the heroes; at Rift negative effects build faster, at Collapse of Form the exit is defended. Instability raises Echoes and the odds of rewards; the shop sells stability from value 10. Tempo shapes the free reward: Clean makes one option a rarity better, Strong adds a fourth, Perfect uses its own table. Both show as two bars on the goal panel, numbers under Alt. Numbers: Afterform_GameData, sheet ECONOMY, 19.19.",
)

update(
    os.path.join(DOCUMENTS, "Rus", "Word", "Afterform_GDD_Rus.docx"),
    "Темп показывается как чистота: ровный свет портала, ясный звук, чистые линии на экране наград. Нестабильность показывается как разрушение: трещины, дрожащая геометрия, багровые вспышки, искажение звука. Числа остаются в подсказке.",
    "Прототип: попытка начинается с Темпа 20 и Нестабильности 0. Порталы прибавляют то, что написано на карточке, время — понемногу, после цели быстрее, падения — больше. С Трещин рядом с героями появляются вторжения врагов этого же измерения; на Разломе негативные эффекты копятся быстрее, на Разрушении формы защищён выход. Нестабильность повышает Отголоски и шансы наград; магазин продаёт стабилизацию со значения 10. Темп меняет свободную награду: Чистый поднимает редкость одного варианта, Сильный добавляет четвёртый, Идеальный берёт свою таблицу. Обе шкалы — две полосы на панели цели, числа под Alt. Числа: Afterform_GameData, лист ECONOMY, 19.19.",
)
