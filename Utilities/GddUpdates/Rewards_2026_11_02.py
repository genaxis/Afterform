"""
GDD update of 2026-11-02, both languages (python -X utf8 Utilities/GddUpdates/Rewards_2026_11_02.py). Safe to run again.
The rewards of the prototype (task PRG-05). Added to 19.6; the note of 11.4 now says what carries between dimensions; the version.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditGdd import GddDocument  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
def update(path, carry_old, carry_new, anchor, line):
    doc = GddDocument(path)
    doc.replace(carry_old, carry_new)
    doc.insert_after(anchor, line, anchor)
    doc.replace("2.8, 2026-11-02", "2.9, 2026-11-02")
    for change in doc.save():
        print(change[:110])


update(
    os.path.join(DOCUMENTS, "Eng", "Word", "Afterform_GDD_Eng.docx"),
    "Prototype: the goal of a dimension is to defeat its elite; in the third dimension of an attempt it is the boss, the culmination. After the goal the exit gathers for 10 seconds, then two portals stand: home and deeper; after the culmination only home. Deeper leads straight to the next dimension, never one already played. A defeat also leads to the Interworld. Between dimensions only the hero and the route carry over so far: health and resources start fresh.",
    "Prototype: the goal of a dimension is to defeat its elite; in the third dimension of an attempt it is the boss, the culmination. After the goal the exit gathers for 10 seconds, then two portals stand: home and deeper; after the culmination only home. Deeper leads straight to the next dimension, never one already played. A defeat also leads to the Interworld. Health, resource, ultimate charge, currencies and artifacts carry between dimensions; during a run spawners do not refill a cleared place.",
    "A physical merchant, altar, memory merchant, cursed intermediary or Resonance Forge. Six active offers; a merchant portal or rare echo island has seven or eight. Rerolls rise in price.",
    "Prototype: a shop stands next to the exits of every dimension as six crystals in the world: healing, cleansing, two artifacts, new goods and a resource refill. The goal's free reward stands the same way: three crystals, one to take. Seven artifacts of the registry work so far. Values: Afterform_GameData, sheets ARTIFACTS and ECONOMY.",
)

update(
    os.path.join(DOCUMENTS, "Rus", "Word", "Afterform_GDD_Rus.docx"),
    "Прототип: цель измерения — победить его элиту; в третьем измерении попытки цель — босс, это кульминация. После цели выход собирается 10 секунд, затем стоят два портала: домой и глубже; после кульминации только домой. Глубже ведёт сразу в следующее измерение, никогда не в уже пройденное. Поражение тоже возвращает в Междумирье. Между измерениями пока переносятся только герой и маршрут: здоровье и ресурсы начинаются заново.",
    "Прототип: цель измерения — победить его элиту; в третьем измерении попытки цель — босс, это кульминация. После цели выход собирается 10 секунд, затем стоят два портала: домой и глубже; после кульминации только домой. Глубже ведёт сразу в следующее измерение, никогда не в уже пройденное. Поражение тоже возвращает в Междумирье. Здоровье, ресурс, заряд ульты, валюты и артефакты переходят между измерениями; во время забега зачищенное место не заселяется заново.",
    "Физический торговец, алтарь, торговец памятью, проклятый посредник или Кузня Резонанса. Шесть активных предложений; у торгового портала или редкого острова-эхо семь-восемь. Переброс дорожает.",
    "Прототип: магазин стоит рядом с выходами каждого измерения: шесть кристаллов в мире — лечение, очищение, два артефакта, новые товары и восполнение ресурса. Свободная награда за цель стоит так же: три кристалла, взять можно один. Пока работают семь артефактов реестра. Значения: Afterform_GameData, листы ARTIFACTS и ECONOMY.",
)
