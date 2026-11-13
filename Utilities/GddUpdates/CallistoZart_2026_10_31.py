"""
GDD update of 2026-10-31, both languages (python -X utf8 Utilities/GddUpdates/CallistoZart_2026_10_31.py). Safe to run again.
The prototype kits of Callisto and Zart approved by the user (Heroes/Callisto/CallistoSkills_AF.cpp, Heroes/Zart/ZartSkills_AF.cpp):
- 18.4 / 18.17: the kits, written after the "Resource: ..." line of each hero;
- 18.4 RT_CALISTO_A03: Jata is a rapier (the model), not a dagger;
- 21.15: the C key line names the special actions of Callisto and Zart.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditGdd import GddDocument  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
ENGLISH_CALLISTO = [
    "Prototype kit of Callisto: 110 health, 100 posture, a shield that holds 70% of a blow. One enemy at a time is his "
    "Command Target. Command (0-5 charges, one at the start): every second hit on the Target, by anyone, gives a charge.",
    "Basic attacks: LMB - Lasta: Line of Command, two thrusts and a wide sweep, 8.5 m (12 / 13 / 20 damage); the first "
    "thrust names the enemy it hits the Command Target for 5 s if there is none. Hold LMB - Jata: False Command, a lunge of "
    "the rapier up to 5 m at the Target (18 damage, 20 posture damage): a hit opens a window of 3 s in which the Target "
    "takes 30% more damage from everyone. Cooldown 8 s. RMB - Dirp, the shield.",
    "E - Dirp: Shield Pivot: for 1 s after a block the dodge is free and he keeps facing the enemy.",
    "Q - Order Target: for one charge the enemy under the crosshair (up to 30 m, a boss too) is the Command Target for 8 s. "
    "Cooldown 6 s.",
    "X - Morf: Banner of Pressure: the banner stands 12 s. Enemies within 9 m are marked, allies within 9 m gain resources "
    "half again as fast (not Rice's Heat). Callisto runs 25% faster for 2 s after planting it. Cooldown 18 s.",
    "C - Order (Callisto's special action): for one charge, Assault: every hero within 15 m deals 25% more damage and runs "
    "25% faster for 6 s; with the shield raised, Shield: they take 30% less damage for 6 s. Alone, the order reaches him. "
    "Cooldown 10 s.",
    "Firo: Repeated Decision: the sphere keeps the last order; the next order of the same form is free, once.",
    "Z - Awakening \"Archive of War\": the last three orders repeat half again as strong and as long; for 10 s the Command "
    "Target does not fade.",
]
RUSSIAN_CALLISTO = [
    "Прототип набора Калисто: 110 здоровья, 100 стойки, щит держит 70% удара. На врагах одновременно только одна Цель "
    "Приказа. Приказ (0-5 зарядов, один в начале): каждое второе попадание по Цели, чьё угодно, даёт заряд.",
    "Базовые атаки: ЛКМ — Ласта: Линия Приказа, два укола и широкий взмах, 8,5 м (12 / 13 / 20 урона); первый укол делает "
    "задетого врага Целью на 5 с, если Цели нет. Удержание ЛКМ — Джата: Ложный Приказ, выпад рапирой до 5 м к Цели (18 "
    "урона, 20 урона по стойке): попадание открывает окно на 3 с, в котором Цель получает на 30% больше урона от всех. "
    "Перезарядка 8 с. ПКМ — Дирп, щит.",
    "E — Дирп: Щитовой Разворот: 1 с после блока уклонение бесплатно, и Калисто остаётся лицом к врагу.",
    "Q — Приказ «Цель»: за заряд враг под прицелом (до 30 м, босс тоже) становится Целью Приказа на 8 с. Перезарядка 6 с.",
    "X — Морф: Знамя Давления: знамя стоит 12 с. Враги в 9 м помечены, союзники в 9 м получают ресурс в полтора раза "
    "быстрее (кроме Нагрева Райса). Калисто 2 с после установки бежит на 25% быстрее. Перезарядка 18 с.",
    "C — Приказ (особое действие Калисто): за заряд «Штурм»: герои в 15 м 6 с наносят на 25% больше урона и бегут на 25% "
    "быстрее; с поднятым щитом «Щит»: они 6 с получают на 30% меньше урона. В одиночку приказ действует на него самого. "
    "Перезарядка 10 с.",
    "Фиро: Повтор Решения: сфера хранит последний приказ; следующий приказ той же формы один раз бесплатен.",
    "Z — Пробуждение «Архив Войны»: три последних приказа повторяются в полтора раза сильнее и дольше; 10 с Цель Приказа "
    "не исчезает.",
]

ENGLISH_ZART = [
    "Prototype kit of Zart: 115 health, 95 posture, a guard that holds 60% of a blow, slow under the great pack. Stability "
    "(0-5 charges): +1 per negative effect he cleanses, +1 per hazard zone his seal stops, +1 per 4 hits of Nori (a prototype "
    "rule, so that he has it where no anomaly is around).",
    "Basic attacks: LMB - Nori: Stabilization Staff, three strikes of the pole, 7.8 m (11 / 12 / 17 damage); the third "
    "stabilizes the enemies it hits for 4 s: their attacks carry no negative effects and leave no zones (a boss: half the "
    "buildup, its zones stay). Hold LMB - slam: all around, 6 m, 18 damage, 40 posture damage; it takes every negative "
    "effect off Zart and his allies within 9 m. Cooldown 10 s. RMB - guard.",
    "E - Step Between Errors: a dodge across the edge of a hazard zone or a seal gives 30% less damage for 2 s.",
    "Q - Musta's Carpet (Bypass the Rule, Zero Error): the carpet rolls out 14 m ahead for 8 s, a safe passage: heroes on it "
    "run 25% faster and hazard zones do nothing to them; enemies on it are slowed. Cooldown 14 s.",
    "X - Musta: Pack-Borne Seal: a seal of 8 m on the crosshair (up to 20 m) for 10 s: hazard zones whose center lies inside "
    "go out, heroes inside build negative effects up half as fast and Distortion fades. Laid on a hazard it holds 5 s longer "
    "(Archival Fixation). At 5 Stability it spends them all and is half again as wide (Rule Against Chaos). Cooldown 14 s.",
    "C - Cancel (Zart's special action, a prototype reading of 13.16): for 2 Stability the attack an enemy under the "
    "crosshair (up to 20 m) is winding up never happens. A boss cannot be stopped: it is stabilized for 4 s. Cooldown 12 s.",
    "Z - Awakening \"Closed Protocol\": a great seal of 15 m around Zart for 10 s: everything a seal does, and decoys and "
    "projections inside break, heroes inside take 20% less damage.",
]
RUSSIAN_ZART = [
    "Прототип набора Зарта: 115 здоровья, 95 стойки, блок держит 60% удара, медленный из-за большого рюкзака. Стабильность "
    "(0-5 зарядов): +1 за снятый негативный эффект, +1 за опасную зону, остановленную печатью, +1 за 4 попадания Нори "
    "(правило прототипа, чтобы ресурс был там, где аномалий нет).",
    "Базовые атаки: ЛКМ — Нори: Посох Стабилизации, три удара шестом, 7,8 м (11 / 12 / 17 урона); третий стабилизирует "
    "задетых врагов на 4 с: их атаки не накладывают негативных эффектов и не оставляют зон (босс: вдвое меньше накопления, "
    "зоны остаются). Удержание ЛКМ — удар оземь: вокруг, 6 м, 18 урона, 40 урона по стойке; снимает все негативные эффекты "
    "с Зарта и союзников в 9 м. Перезарядка 10 с. ПКМ — блок.",
    "E — Шаг Между Ошибками: уклонение через край опасной зоны или печати даёт на 2 с на 30% меньше урона.",
    "Q — Ковёр Мусты (Обход Правила, Нулевая Ошибка): ковёр раскатывается на 14 м вперёд на 8 с, безопасный проход: герои "
    "на нём бегут на 25% быстрее, и опасные зоны им не вредят; враги на нём замедлены. Перезарядка 14 с.",
    "X — Муста: Печать Из Рюкзака: печать радиусом 8 м в прицел (до 20 м) на 10 с: опасные зоны с центром внутри гаснут, "
    "герои внутри накапливают негативные эффекты вдвое медленнее, Искажение уходит. На опасной зоне держится на 5 с дольше "
    "(Архивная Фиксация). При 5 Стабильности тратит её всю и становится в полтора раза шире (Правило Против Хаоса). "
    "Перезарядка 14 с.",
    "C — Отмена (особое действие Зарта, прототипное прочтение 13.16): за 2 Стабильности атака, которую заряжает враг под "
    "прицелом (до 20 м), не происходит. Босса не остановить: он стабилизируется на 4 с. Перезарядка 12 с.",
    "Z — Пробуждение «Закрытый Протокол»: большая печать радиусом 15 м вокруг Зарта на 10 с: всё, что делает печать, а "
    "приманки и проекции внутри ломаются, герои внутри получают на 20% меньше урона.",
]

ENGLISH_C_OLD = ("C — special hero action (Nemo: Protocol, the switch of his weapons; Rice: Amber Burst; Spite: Target Error; "
                 "Umas: Exima: Lens of Death); heroes without one (Hans, Gwil, Gark, Lancer) keep their third active "
                 "ability here;")
ENGLISH_C_NEW = ("C — special hero action (Nemo: Protocol, the switch of his weapons; Rice: Amber Burst; Spite: Target Error; "
                 "Umas: Exima: Lens of Death; Callisto: Order, Assault or, with the shield raised, Shield; Zart: Cancel); "
                 "heroes without one (Hans, Gwil, Gark, Lancer) keep their third active ability here;")
RUSSIAN_C_OLD = ("C — особое действие героя (Немо: Протокол, смена оружия; Райс: Янтарная Очередь; Спайт: Ошибка Цели; "
                 "Умас: Экзима: Линза Смерти); у героев без него (Ханс, Гвил, Гарк, Лансер) здесь третья активная "
                 "способность;")
RUSSIAN_C_NEW = ("C — особое действие героя (Немо: Протокол, смена оружия; Райс: Янтарная Очередь; Спайт: Ошибка Цели; "
                 "Умас: Экзима: Линза Смерти; Калисто: Приказ, «Штурм» или с поднятым щитом «Щит»; Зарт: Отмена); у героев "
                 "без него (Ханс, Гвил, Гарк, Лансер) здесь третья активная способность;")


def insert_chain(document, anchor, paragraphs):
    """Inserts the paragraphs one after another below the anchor, each styled like the anchor."""
    previous = anchor
    for text in paragraphs:
        document.insert_after(previous, text, like_text=anchor)
        previous = text


if __name__ == "__main__":
    for file_name, anchor_one, kit_one, anchor_two, kit_two, old, new in (
            ("Eng/Everlost_GDD_15-19_Eng.docx", "Resource: Command.", ENGLISH_CALLISTO, "Resource: Stability.", ENGLISH_ZART,
             "Striking the Command Target with the dagger creates a brief vulnerability window.",
             "Striking the Command Target with the rapier creates a brief vulnerability window."),
            ("Rus/Everlost_GDD_15-19_Rus.docx", "Ресурс: Приказ.", RUSSIAN_CALLISTO, "Ресурс: Стабильность.", RUSSIAN_ZART,
             "Удар кинжалом по Цели Приказа создаёт короткое окно уязвимости.",
             "Удар рапирой по Цели Приказа создаёт короткое окно уязвимости.")):
        document = GddDocument(os.path.join(DOCUMENTS, file_name.replace("/", "/Word/", 1)))
        insert_chain(document, anchor_one, kit_one)
        insert_chain(document, anchor_two, kit_two)
        if document.has(old):
            document.replace(old, new)
        for change in document.save():
            print(file_name, "|", change[:90])

    for file_name, old, new in (("Eng/Everlost_GDD_20-24_Eng.docx", ENGLISH_C_OLD, ENGLISH_C_NEW),
                                ("Rus/Everlost_GDD_20-24_Rus.docx", RUSSIAN_C_OLD, RUSSIAN_C_NEW)):
        document = GddDocument(os.path.join(DOCUMENTS, file_name.replace("/", "/Word/", 1)))
        if document.has(old):
            document.replace(old, new)
        for change in document.save():
            print(file_name, "|", change[:90])
