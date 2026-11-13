"""
GDD update of 2026-11-02, both languages (python -X utf8 Utilities/GddUpdates/Coop_2026_11_02.py). Safe to run again.
Co-op of the prototype (task PRG-08): notes in 19.9 and 22.20 say what works and what does not yet; the version.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditGdd import GddDocument  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
def update(path, reward_anchor, reward_line, net_anchor, net_line):
    doc = GddDocument(path)
    doc.insert_after(reward_anchor, reward_line, reward_anchor)
    doc.insert_after(net_anchor, net_line, net_anchor)
    doc.replace("2.11, 2026-11-02", "2.12, 2026-11-02")
    for change in doc.save():
        print(change[:110])


update(
    os.path.join(DOCUMENTS, "Eng", "Word", "Afterform_GDD_Eng.docx"),
    "Rewards are personal: Echoes and artifact choices per player, Crystal Fragments for the whole team, Seals by participation. The shop is shared, purchases are personal. Active souls get full rewards. The team never divides loot by hand.",
    "Prototype: each player's free crystals stand on the same spots and only that player sees them. Shop goods stay while anyone can use them; a player who carries an artifact cannot buy it again. A guest's bank goes to the profile on the guest's own machine. Seals are not yet paid by participation.",
    "Listen server, 4 players, server-authoritative damage, death, statuses, seed and rewards, Soul Form replication, reconnection within 60 to 90 seconds. No host migration, no rollback, no dedicated server yet.",
    "Prototype: two players pass a whole attempt over the real network code on one computer, Soul Form and team defeat included. Not checked over the internet or with four players. Not built yet: reconnection, a host-down message, ready check and leader, Soul Ether, Return Sparks. How to check: Afterform_CoopTest.",
)

update(
    os.path.join(DOCUMENTS, "Rus", "Word", "Afterform_GDD_Rus.docx"),
    "Награды личные: Отголоски и выбор артефактов у каждого свой, Фрагменты кристаллов на всю команду, Печати по участию. Магазин общий, покупки личные. Активные души получают полные награды. Команда никогда не делит добычу вручную.",
    "Прототип: свободные кристаллы каждого игрока стоят на одних местах, видит их только он. Товары магазина стоят, пока они кому-то нужны; уже имеющийся артефакт купить нельзя. Банк гостя закрепляется в профиле на его собственной машине. Печати по участию пока не считаются.",
    "Listen-сервер, 4 игрока, серверный урон, смерть, статусы, сид и награды, репликация формы души, переподключение в течение 60–90 секунд. Без миграции хоста, отката и выделенного сервера.",
    "Прототип: два игрока проходят целую попытку по настоящему сетевому коду на одном компьютере, включая форму души и поражение команды. Через интернет и вчетвером не проверено. Ещё нет: переподключения, сообщения о падении хоста, проверки готовности и лидера, Эфира души, Искр Возврата. Как проверить: Afterform_CoopTest.",
)
