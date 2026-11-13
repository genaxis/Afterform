"""
GDD update of 2026-10-28, both languages (python -X utf8 Utilities/GddUpdates/HeroAbilities_2026_10_28.py). Safe to run again.
The prototype kits of Hans and Gwil approved by the user: three active abilities on Q, X, C, the Awakening of the Return
Tree as the ultimate on Z, cooldowns plus personal resource for the stronger abilities.
- 14.2: how the ultimate charge fills (Source/Everlost/Private/AbilitySystem/AbilitySystemComponent_AF.cpp);
- 18.2 / 18.3: the kits (Source/Everlost/Private/Heroes/Hans/HansSkills_AF.cpp, Heroes/Gwil/GwilSkills_AF.cpp);
- 21.15: the C and Z keys of the default control scheme.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditGdd import GddDocument  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
# ---------- 14.2: the ultimate charge ----------
ENGLISH_ULTIMATE_ANCHOR = (
    "An ultimate is not merely a large damage number. The ultimate ability must change the state of the hero, scene, or "
    "encounter rules. It may temporarily reveal the hero's true form, change weapons, empower the team, stabilize a "
    "hazardous zone, slow a boss, expose weak points, or begin a special combat mode. Ultimate charge does not carry "
    "between runs.")
ENGLISH_ULTIMATE = (
    "Prototype values: the ultimate is the hero's Awakening from the Return Tree (Z). Its charge (0-100) fills by 0.4 per "
    "point of health a hero's hit removes, +5 for a weak point hit, +10 for breaking an enemy's posture and +5 for a "
    "perfect block - about 60-90 seconds of active combat. It needs the full charge, spends all of it, and gains nothing "
    "while the Awakening lasts. The three active abilities sit on Q, X and C (E stays the dash); every one has a "
    "cooldown, and the stronger ones also spend the personal resource.")
RUSSIAN_ULTIMATE_ANCHOR = (
    "Ульта — не просто большая цифра урона. Ультимативная способность должна менять состояние героя, сцены или правила "
    "столкновения. Она может временно раскрывать истинную форму героя, менять оружие, усиливать команду, стабилизировать "
    "опасную зону, замедлять босса, открывать слабые точки или запускать особый режим боя. Заряд ульты не переносится "
    "между забегами.")
RUSSIAN_ULTIMATE = (
    "Значения прототипа: ульта — это Пробуждение героя из Древа Возврата (Z). Её заряд (0-100) растёт на 0,4 за каждую "
    "единицу здоровья, снятую ударом героя, +5 за попадание в слабую точку, +10 за слом стойки врага и +5 за идеальный "
    "блок — примерно 60-90 секунд активного боя. Нужен полный заряд, тратится весь, и пока Пробуждение длится, заряд не "
    "копится. Три активные способности стоят на Q, X и C (E остаётся рывком); у каждой есть перезарядка, а сильные "
    "ещё и тратят личный ресурс.")

# ---------- 18.2: Hans ----------
ENGLISH_HANS = [
    "Prototype kit of Hans. Fracture: Hans's abilities put stacks of Fracture on enemies; three stacks split the armor - "
    "Carapace Crack: for 5 s the enemy takes 25% more damage and posture damage. Stacks fade after 8 s without a new "
    "one. The Arsenal nodes (Weight of the Fallen Blade, Nesk Sundering) will build on this.",
    "Q - Anvil Strike: a short lunge (about 5 m) and an overhead blow along a line 6 m long, up to 3 enemies: 18 damage, "
    "40 posture damage, +1 Fracture. Cooldown 8 s.",
    "X - Stand on the Bridge: for 4 s Hans blocks from every side, the first blow is a perfect block (the attacker loses "
    "40 posture), and allies behind his back (up to 15 m) take 30% less damage. 25 Resolve, cooldown 14 s.",
    "C - Sundering: Nesk is driven into the ground; it spends all Resolve from 30 up to 60 and strikes every enemy within "
    "7.5 m: 12 + 0.6 x Resolve spent damage (30-48), as much posture damage as Resolve spent, +1 Fracture. Cooldown 10 s.",
    "Z - Awakening \"Grace of the Fall\": for 10 s a chain zone 12 m around the place where Hans stood (dark gold, ringed "
    "by ten chain posts): enemies inside are 30% slower, and every hit of Hans on them adds Fracture.",
]
RUSSIAN_HANS = [
    "Прототип набора Ханса. Раскол: способности Ханса вешают на врагов стаки Раскола; три стака раскалывают броню — "
    "Трещина панциря: 5 с враг получает на 25% больше урона и урона по стойке. Стаки спадают через 8 с без нового. "
    "Узлы Арсенала («Тяжесть павшего клинка», «Раскол Неска») будут на это опираться.",
    "Q — Удар-Наковальня: короткий рывок (около 5 м) и удар сверху по линии длиной 6 м, до 3 врагов: 18 урона, "
    "40 урона по стойке, +1 Раскол. Перезарядка 8 с.",
    "X — Стоять на мосту: 4 с Ханс блокирует со всех сторон, первый удар — идеальный блок (атакующий теряет 40 стойки), "
    "а союзники за его спиной (до 15 м) получают на 30% меньше урона. 25 Решимости, перезарядка 14 с.",
    "C — Сокрушение: Неск вбивается в землю; тратит всю Решимость от 30 до 60 и бьёт всех врагов в радиусе 7,5 м: "
    "12 + 0,6 x потраченная Решимость урона (30-48), урон по стойке равен потраченной Решимости, +1 Раскол. "
    "Перезарядка 10 с.",
    "Z — Пробуждение «Милость Падения»: на 10 с цепная зона радиусом 12 м вокруг места, где стоял Ханс (тёмное золото, "
    "по краю десять цепных столбов): враги в ней на 30% медленнее, и каждый удар Ханса по ним добавляет Раскол.",
]

# ---------- 18.3: Gwil ----------
ENGLISH_GWIL = [
    "Prototype kit of Gwil: his abilities live on marks and Focus.",
    "Q - Ebb: Gwil leaps back about 9 m and shoots forward in the air: 8 damage, the target is slowed by 30% for 3 s. "
    "Cooldown 8 s.",
    "X - Dexo Volley: the quiver Dexo wakes and fires 6 faint arrows over 3 s at the marked enemies within 60 m, each "
    "curving toward the weak point (4 damage, weak point hits return Focus). Without a marked enemy it takes the one "
    "under the crosshair or the nearest in front and marks it; with no enemy at all nothing is spent. 30 Focus, "
    "cooldown 12 s.",
    "C - Coral Snare: a coral ring 5 m across is set 3.5 m in front of Gwil; it arms after 0.5 s and waits 20 s. The "
    "first enemy that steps in is rooted for 2 s (it can still attack), an elite is slowed for 3 s, a boss shrugs it "
    "off; the caught enemy is marked for 8 s. 15 Focus, cooldown 14 s.",
    "Z - Awakening \"Constellation Kasken\": for 12 s the marked enemies are joined by lines of Focus - 40% of the damage "
    "dealt to one of them reaches every other marked enemy within 45 m (it does not carry further); every drawn shot "
    "marks what it hits, the bow draws 30% faster and a focused shot costs no Focus.",
]
RUSSIAN_GWIL = [
    "Прототип набора Гвила: его способности живут метками и Фокусом.",
    "Q — Отлив: Гвил отпрыгивает назад примерно на 9 м и в прыжке стреляет вперёд: 8 урона, цель замедлена на 30% "
    "на 3 с. Перезарядка 8 с.",
    "X — Залп Дексо: колчан Дексо оживает и за 3 с выпускает 6 слабых стрел по отмеченным врагам в пределах 60 м, каждая "
    "заворачивает к слабой точке (4 урона, попадания в слабую точку возвращают Фокус). Без отмеченного врага берёт того, "
    "кто под прицелом, или ближайшего впереди и отмечает его; если врагов нет совсем, ничего не тратится. 30 Фокуса, "
    "перезарядка 12 с.",
    "C — Коралловый силок: кольцо коралла диаметром 5 м ставится в 3,5 м перед Гвилом; взводится через 0,5 с и ждёт "
    "20 с. Первый вошедший враг обездвижен на 2 с (атаковать может), элита замедлена на 3 с, на босса не действует; "
    "пойманный враг отмечен на 8 с. 15 Фокуса, перезарядка 14 с.",
    "Z — Пробуждение «Созвездие Каскена»: на 12 с отмеченные враги связаны линиями Фокуса — 40% урона по одному из них "
    "доходит до каждого другого отмеченного врага в пределах 45 м (дальше не передаётся); каждый натянутый выстрел "
    "отмечает того, в кого попал, лук натягивается на 30% быстрее, а сфокусированный выстрел не тратит Фокус.",
]

# ---------- 21.15: controls ----------
ENGLISH_C_OLD = "C — special hero action;"
ENGLISH_C_NEW = "C — special hero action; heroes without one (Hans, Gwil) keep their third active ability here;"
ENGLISH_Z = "Z — ultimate: the hero's Awakening from the Return Tree;"
RUSSIAN_C_OLD = "C — особое действие героя;"
RUSSIAN_C_NEW = "C — особое действие героя; у героев без него (Ханс, Гвил) здесь третья активная способность;"
RUSSIAN_Z = "Z — ульта: Пробуждение героя из Древа Возврата;"


def insert_chain(document, anchor, paragraphs):
    """Inserts the paragraphs one after another below the anchor, each styled like the anchor."""
    previous = anchor
    for text in paragraphs:
        document.insert_after(previous, text, like_text=anchor)
        previous = text


if __name__ == "__main__":
    # 10-14
    for file_name, anchor, text in (("Eng/Everlost_GDD_10-14_Eng.docx", ENGLISH_ULTIMATE_ANCHOR, ENGLISH_ULTIMATE),
                                    ("Rus/Everlost_GDD_10-14_Rus.docx", RUSSIAN_ULTIMATE_ANCHOR, RUSSIAN_ULTIMATE)):
        document = GddDocument(os.path.join(DOCUMENTS, file_name.replace("/", "/Word/", 1)))
        document.insert_after(anchor, text)
        for change in document.save():
            print(file_name, "|", change[:90])

    # 15-19
    for file_name, hans_anchor, hans, gwil_anchor, gwil in (
            ("Eng/Everlost_GDD_15-19_Eng.docx", "Resource: Resolve.", ENGLISH_HANS, "Resource: Focus.", ENGLISH_GWIL),
            ("Rus/Everlost_GDD_15-19_Rus.docx", "Ресурс: Решимость.", RUSSIAN_HANS, "Ресурс: Фокус.", RUSSIAN_GWIL)):
        document = GddDocument(os.path.join(DOCUMENTS, file_name.replace("/", "/Word/", 1)))
        insert_chain(document, hans_anchor, hans)
        insert_chain(document, gwil_anchor, gwil)
        for change in document.save():
            print(file_name, "|", change[:90])

    # 20-24
    for file_name, c_old, c_new, z_line in (("Eng/Everlost_GDD_20-24_Eng.docx", ENGLISH_C_OLD, ENGLISH_C_NEW, ENGLISH_Z),
                                            ("Rus/Everlost_GDD_20-24_Rus.docx", RUSSIAN_C_OLD, RUSSIAN_C_NEW, RUSSIAN_Z)):
        document = GddDocument(os.path.join(DOCUMENTS, file_name.replace("/", "/Word/", 1)))
        document.replace(c_old, c_new)
        document.insert_after(c_new, z_line)
        for change in document.save():
            print(file_name, "|", change[:90])
