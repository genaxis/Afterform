"""
GDD update of 2026-10-28, both languages (python -X utf8 Utilities/GddUpdates/GarkLancer_2026_10_28.py). Safe to run again.
The prototype kits of Gark and Lancer approved by the user (Heroes/Gark/GarkSkills_AF.cpp, Heroes/Lancer/LancerSkills_AF.cpp):
- 18.5 / 18.8: the kits, written after the "Resource: ..." line of each hero;
- 21.15: the C key line lists the heroes that keep their third active ability on C.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditGdd import GddDocument  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
ENGLISH_GARK = [
    "Prototype kit of Gark: 130 health, 110 posture, slower than Hans. Execution: below a threshold Gark's skills take all "
    "the health an enemy has left in one unblockable blow - an ordinary enemy below 25%, an elite below 15%, never a boss "
    "or a Guardian. Gark's HUD marks the threshold on enemy bars and puts a skull over the enemies he can execute. "
    "Sentence (0-100): +6 per landed hit on an enemy below half health (+10 on a sentenced one), +10 per perfect block, "
    "+20 per execution.",
    "Basic attacks: three wide sweeps of Trion, 7.6 m deep, up to 3 enemies (15 / 17 / 28 damage, the third sweep 200 "
    "degrees wide); hold LMB - Executioner's Blow, 36 damage and 50 posture damage; RMB - guard with the haft.",
    "Q - Executioner's Step: Gark crosses up to 12 m to the most wounded enemy in front of him (an executable one first) "
    "and brings Trion down: an execution below the threshold, otherwise 22 damage and 22 posture damage. Cooldown 7 s.",
    "X - Mask of the Condemned: the enemy under the crosshair (up to 30 m) is sentenced for 8 s: its threshold is 10% "
    "higher, Gark's hits on it give more Sentence, and when it dies Gark heals 10. Cooldown 10 s.",
    "C - Verdict: Trion sweeps all around Gark (8.5 m); it spends all Sentence from 30 up to 100: 14 + 0.32 x Sentence "
    "spent damage (24-46), 10 + 0.45 x Sentence spent posture damage; every enemy below the threshold is executed. "
    "Cooldown 12 s.",
    "Z - Awakening \"Final Sentence\": for 10 s ordinary enemies below 40% of their health (elites below 25%) can be "
    "executed, and every execution makes Executioner's Step ready again.",
]
RUSSIAN_GARK = [
    "Прототип набора Гарка: 130 здоровья, 110 стойки, медленнее Ханса. Казнь: ниже порога способности Гарка одним "
    "неблокируемым ударом снимают всё оставшееся здоровье врага — обычного ниже 25%, элиты ниже 15%, босса и Стража "
    "никогда. В интерфейсе Гарка порог отмечен на полосках врагов, а над теми, кого можно казнить, висит череп. "
    "Приговор (0-100): +6 за попадание по врагу ниже половины здоровья (+10 по осуждённому), +10 за идеальный блок, "
    "+20 за казнь.",
    "Базовые атаки: три широких взмаха Триона на 7,6 м, до 3 врагов (15 / 17 / 28 урона, третий взмах шириной 200 "
    "градусов); удержание ЛКМ — Удар палача, 36 урона и 50 урона по стойке; ПКМ — блок древком.",
    "Q — Шаг палача: Гарк пересекает до 12 м к самому раненому врагу перед собой (сначала к тому, кого можно казнить) и "
    "обрушивает Трион: ниже порога — казнь, иначе 22 урона и 22 урона по стойке. Перезарядка 7 с.",
    "X — Маска осуждённого: враг под прицелом (до 30 м) осуждён на 8 с: его порог на 10% выше, удары Гарка по нему дают "
    "больше Приговора, а когда он умирает, Гарк лечится на 10. Перезарядка 10 с.",
    "C — Вердикт: Трион проходит круг вокруг Гарка (8,5 м); тратит весь Приговор от 30 до 100: 14 + 0,32 x потраченный "
    "Приговор урона (24-46), 10 + 0,45 x потраченный Приговор урона по стойке; каждый враг ниже порога казнён. "
    "Перезарядка 12 с.",
    "Z — Пробуждение «Последний Приговор»: на 10 с обычных врагов можно казнить ниже 40% здоровья (элиту ниже 25%), и "
    "каждая казнь снова делает Шаг палача готовым.",
]

ENGLISH_LANCER = [
    "Prototype kit of Lancer: 100 health, 85 posture, quick. He fights at the end of his spear. Impulse (0-100): +8 per "
    "landed hit from the tip (5.6 m or farther from the enemy's body), +2 per hit up close, +10 per perfect block.",
    "Basic attacks: thrusts of Raito instead of sweeps - two quick ones and a third that goes through, 9.5 m long and "
    "narrow, up to 2-3 enemies in a line (11 / 12 / 18 damage); hold LMB - Piercing Thrust, 11 m, 3 enemies, 30 damage; "
    "RMB - brace.",
    "Q - Thrust Through Ash: Lancer rushes 12 m straight along the spear and strikes every enemy on his path (up to 6): 18 "
    "damage and 16 posture damage. Cooldown 7 s.",
    "X - Hold the Line: Raito is planted and a 14 m line is drawn across the ground 4.5 m in front of Lancer for 5 s; an "
    "enemy that steps on it is thrown back to the far side and slowed for 2 s (a boss is only slowed). 20 Impulse, "
    "cooldown 14 s.",
    "C - Thrown Raito: the spear flies 22 m along the crosshair through every enemy on its line (up to 6, 24 damage, 20 "
    "posture damage; a wall stops it), and Lancer pulls himself after it to the farthest one. 30 Impulse, cooldown 12 s.",
    "Z - Awakening \"Skyward Pierce\": Lancer's dragon dives along the crosshair and strikes every enemy on 30 m of its "
    "path (30 damage, 40 posture damage); for 10 s every thrust leaves a trail of light along it for 1.6 s that hurts the "
    "enemies on it (5 damage every 0.5 s).",
]
RUSSIAN_LANCER = [
    "Прототип набора Лансера: 100 здоровья, 85 стойки, быстрый. Он сражается концом копья. Импульс (0-100): +8 за "
    "попадание острием (от 5,6 м до тела врага и дальше), +2 за попадание вблизи, +10 за идеальный блок.",
    "Базовые атаки: уколы Райто вместо взмахов — два быстрых и третий, который проходит насквозь, на 9,5 м в узкую "
    "линию, до 2-3 врагов (11 / 12 / 18 урона); удержание ЛКМ — Пронзающий укол, 11 м, 3 врага, 30 урона; ПКМ — упор.",
    "Q — Выпад через пепел: Лансер прорывается на 12 м прямо вдоль копья и бьёт всех врагов на пути (до 6): 18 урона и 16 "
    "урона по стойке. Перезарядка 7 с.",
    "X — Удержание линии: Райто втыкается в землю, и поперёк земли в 4,5 м перед Лансером на 5 с проводится линия длиной "
    "14 м; враг, ступивший на неё, отбрасывается на дальнюю сторону и замедляется на 2 с (босс только замедляется). "
    "20 Импульса, перезарядка 14 с.",
    "C — Брошенный Райто: копьё летит на 22 м по прицелу сквозь всех врагов на своей линии (до 6, 24 урона, 20 урона по "
    "стойке; стена его останавливает), и Лансер подтягивается за ним к самому дальнему. 30 Импульса, перезарядка 12 с.",
    "Z — Пробуждение «Небесный Прокол»: дракон Лансера пикирует вдоль прицела и бьёт всех врагов на 30 м своего пути "
    "(30 урона, 40 урона по стойке); 10 с каждый укол оставляет вдоль себя световой след на 1,6 с, который ранит врагов "
    "на нём (5 урона каждые 0,5 с).",
]

ENGLISH_C_OLD = "C — special hero action; heroes without one (Hans, Gwil) keep their third active ability here;"
ENGLISH_C_NEW = "C — special hero action; heroes without one (Hans, Gwil, Gark, Lancer) keep their third active ability here;"
RUSSIAN_C_OLD = "C — особое действие героя; у героев без него (Ханс, Гвил) здесь третья активная способность;"
RUSSIAN_C_NEW = "C — особое действие героя; у героев без него (Ханс, Гвил, Гарк, Лансер) здесь третья активная способность;"


def insert_chain(document, anchor, paragraphs):
    """Inserts the paragraphs one after another below the anchor, each styled like the anchor."""
    previous = anchor
    for text in paragraphs:
        document.insert_after(previous, text, like_text=anchor)
        previous = text


if __name__ == "__main__":
    for file_name, gark_anchor, gark, lancer_anchor, lancer in (
            ("Eng/Everlost_GDD_15-19_Eng.docx", "Resource: Sentence.", ENGLISH_GARK, "Resource: Impulse.", ENGLISH_LANCER),
            ("Rus/Everlost_GDD_15-19_Rus.docx", "Ресурс: Приговор.", RUSSIAN_GARK, "Ресурс: Импульс.", RUSSIAN_LANCER)):
        document = GddDocument(os.path.join(DOCUMENTS, file_name.replace("/", "/Word/", 1)))
        insert_chain(document, gark_anchor, gark)
        insert_chain(document, lancer_anchor, lancer)
        for change in document.save():
            print(file_name, "|", change[:90])

    for file_name, old, new in (("Eng/Everlost_GDD_20-24_Eng.docx", ENGLISH_C_OLD, ENGLISH_C_NEW),
                                ("Rus/Everlost_GDD_20-24_Rus.docx", RUSSIAN_C_OLD, RUSSIAN_C_NEW)):
        document = GddDocument(os.path.join(DOCUMENTS, file_name.replace("/", "/Word/", 1)))
        if document.has(old):
            document.replace(old, new)
        for change in document.save():
            print(file_name, "|", change[:90])
