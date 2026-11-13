"""
GDD update of 2026-11-02, both languages (python -X utf8 Utilities/GddUpdates/Saves_2026_11_02.py). Safe to run again.
The saves of the prototype (task PRG-07): a note in 23.3 says which moments are confirmed and how an attempt continues; the version.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditGdd import GddDocument  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
def update(path, anchor, line):
    doc = GddDocument(path)
    doc.insert_after(anchor, line, anchor)
    doc.replace("2.9, 2026-11-02", "2.10, 2026-11-02")
    for change in doc.save():
        print(change[:110])


update(
    os.path.join(DOCUMENTS, "Eng", "Word", "Afterform_GDD_Eng.docx"),
    "Solo may be suspended; rolling back death, a reward or a portal is impossible. In co-op the server holds the truth and the client receives a snapshot. Unbanked Echoes, Memories and Soul Sparks live in RunSave and move to the profile after a confirmed safe return; after a defeat a quarter of them moves (19.2).",
    "Prototype: the confirmed moments are a portal entered, the goal done, a free reward taken, a purchase and a fall; a crash returns to the last of them. Gains between them are not confirmed: their enemies come back with the dimension. After the goal the place stays cleared, and rewards and shop stand as they stood. An unfinished attempt waits in the Interworld as a portal; a jump from the Edge gives it up and counts as a defeat. A spent second chance stays spent. Details: Afterform_TechData, sheet SAVE DATA, 23.28.",
)

update(
    os.path.join(DOCUMENTS, "Rus", "Word", "Afterform_GDD_Rus.docx"),
    "Соло можно приостановить; откатить смерть, награду или портал нельзя. В кооперативе истину хранит сервер, клиент получает снимок. Незакреплённые Отголоски, Воспоминания и Искры души лежат в RunSave и переходят в профиль после подтверждённого безопасного возвращения; после поражения переходит четверть (19.2).",
    "Прототип: подтверждённые моменты — вход в портал, выполненная цель, взятая свободная награда, покупка и падение героя; вылет возвращает к последнему из них. Добыча между ними не подтверждена: её враги возвращаются вместе с измерением. После цели место остаётся зачищенным, награды и магазин стоят как стояли. Незавершённая попытка ждёт в Междумирье порталом; прыжок с Края отказывается от неё и считается поражением. Потраченный второй шанс остаётся потраченным. Подробности: Afterform_TechData, лист SAVE DATA, 23.28.",
)
