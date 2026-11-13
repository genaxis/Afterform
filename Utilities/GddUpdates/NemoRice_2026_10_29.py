"""
GDD update of 2026-10-29, both languages (python -X utf8 Utilities/GddUpdates/NemoRice_2026_10_29.py). Safe to run again.
The prototype kits of Nemo and Rice approved by the user (Heroes/Nemo/NemoSkills_AF.cpp, Heroes/Rice/RiceSkills_AF.cpp):
- 18.6 / 18.9: the kits, written after the "Resource: ..." line of each hero;
- 21.15: the C key line names the special actions of Nemo and Rice.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditGdd import GddDocument  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
ENGLISH_NEMO = [
    "Prototype kit of Nemo: 105 health, 90 posture, a guard that holds 60% of a blow. He fights with two protocols: the "
    "blaster Vex in the left hand and the saber Spek in the right; LMB, hold LMB and RMB do something different in each. "
    "Energy Cells (0-5, one at the start): every 3 Vex hits make a cell; the strong moves spend one.",
    "C - Protocol: Vex and Spek switch at once (0.4 s cooldown). Cross Protocol: a switch within 1.5 s after a landed hit "
    "makes the first hit of the other weapon (within 2.5 s) deal 50% more damage and posture damage.",
    "Vex: LMB - red bolts every 0.2 s, 7 damage; hold LMB - Vex Beam, charged in 0.6 s (12 to 30 damage), a full charge "
    "spends a cell and pierces 3 enemies; RMB - aim.",
    "Spek: LMB - three quick cuts, 6.4-7 m, up to 3 enemies (10 / 11 / 16 damage); hold LMB - Arc Cut, 24 damage and 28 "
    "posture damage, with a cell it spends one and sends an energy arc 10 m ahead (16 damage, 12 posture damage, up to 5 "
    "enemies); RMB - parry (perfect window 0.2 s).",
    "Q - Servo Step: Nemo blinks 8 m ahead straight through enemies (no damage during the blink). A flickering red false "
    "copy stays where he stood for 1.5 s, and for 1.5 s enemies lose him and pick another target. Cooldown 8 s.",
    "X - True Line: for one cell Nemo scans 25 m around him. Decoys and projections break at once; up to 3 nearest real "
    "enemies are computed for 8 s and take 30% more damage from everyone. Cooldown 14 s.",
    "Z - Awakening \"Shell Overload\": for 10 s the cells refill and one more comes every second; Vex makes a cell every 2 "
    "hits and its bolts pierce 2 enemies; every Spek cut sends an energy arc, and the Arc Cut's arc costs no cell.",
]
RUSSIAN_NEMO = [
    "Прототип набора Немо: 105 здоровья, 90 стойки, блок держит 60% удара. Он сражается двумя протоколами: бластер Векс в "
    "левой руке и сабля Спек в правой; ЛКМ, удержание ЛКМ и ПКМ в каждом делают своё. Энергетические ячейки (0-5, одна в "
    "начале): каждые 3 попадания Векса дают ячейку; сильные приёмы тратят одну.",
    "C — Протокол: Векс и Спек меняются мгновенно (перезарядка 0,4 с). Перекрёстный Протокол: смена в течение 1,5 с после "
    "попадания делает первое попадание другого оружия (в течение 2,5 с) на 50% сильнее по урону и стойке.",
    "Векс: ЛКМ — красные заряды каждые 0,2 с, 7 урона; удержание ЛКМ — луч Векса, заряжается за 0,6 с (от 12 до 30 "
    "урона), полный заряд тратит ячейку и пробивает 3 врагов; ПКМ — прицел.",
    "Спек: ЛКМ — три быстрых разреза, 6,4-7 м, до 3 врагов (10 / 11 / 16 урона); удержание ЛКМ — Разрез с дугой, 24 урона "
    "и 28 урона по стойке, с ячейкой тратит её и выпускает энергетическую дугу на 10 м вперёд (16 урона, 12 урона по "
    "стойке, до 5 врагов); ПКМ — парирование (идеальное окно 0,2 с).",
    "Q — Сервошаг: Немо мгновенно переносится на 8 м вперёд прямо сквозь врагов (во время переноса урон не проходит). На "
    "его месте 1,5 с мерцает красная ложная копия, и 1,5 с враги теряют Немо и выбирают другую цель. Перезарядка 8 с.",
    "X — Истинная Линия: за одну ячейку Немо сканирует 25 м вокруг. Приманки и проекции сразу ломаются; до 3 ближайших "
    "настоящих врагов рассчитаны на 8 с и получают на 30% больше урона от всех. Перезарядка 14 с.",
    "Z — Пробуждение «Перегруз Оболочки»: на 10 с ячейки заполняются, и каждую секунду приходит ещё одна; Векс даёт ячейку "
    "каждые 2 попадания, а его заряды пробивают 2 врагов; каждый разрез Спека выпускает энергетическую дугу, а дуга "
    "Разреза с дугой не тратит ячейку.",
]

ENGLISH_RICE = [
    "Prototype kit of Rice: 85 health, 65 posture, no guard, the fastest of the heroes. Heat (0-100) rises as he fires: "
    "+4 per shot; after 0.5 s without firing the pistols cool 25 a second. At 100 the pistols jam for 2 s. Cold Trigger: "
    "stopping at 70-99 Heat and waiting 0.6 s makes the next shot a critical one (60% more damage, the bonus waits 4 s).",
    "Basic attacks: LMB - Lexon and Dikon fire in turn every 0.12 s, 6 damage; hold LMB - fire without pause every "
    "0.11 s; RMB - aim; V - kick.",
    "Q - Sessil: Reactive Shift: the jetpack throws Rice 9 m where he moves, on the ground or in the air. Ended in the air, "
    "it leaves him hovering for 1.2 s; shots while hovering bring half the Heat. Cooldown 6 s.",
    "X - Cross Volley: both pistols spray a fan of 10 bullets over 90 degrees around the crosshair (8 damage each, 45 m); "
    "+30 Heat. Cooldown 9 s.",
    "C - Amber Burst (Rice's special action): needs 20 Heat; 8 shots in 0.64 s that follow the enemy under the crosshair, "
    "each from 6 damage (cold) to 16 (at 100 Heat); then the Heat drops to 0. Cooldown 12 s.",
    "Z - Awakening \"Amber Rain\": Sessil lifts Rice and holds him in the air for 8 s; the jam is cleared, the pistols fire "
    "50% faster and bring half the Heat, and Reactive Shift extends the hover by 2 s.",
]
RUSSIAN_RICE = [
    "Прототип набора Райса: 85 здоровья, 65 стойки, без блока, самый быстрый из героев. Нагрев (0-100) растёт от стрельбы: "
    "+4 за выстрел; после 0,5 с без стрельбы пистолеты остывают на 25 в секунду. На 100 пистолеты заедает на 2 с. "
    "Холодный Спуск: если остановиться на 70-99 Нагрева и подождать 0,6 с, следующий выстрел критический (на 60% больше "
    "урона, бонус ждёт 4 с).",
    "Базовые атаки: ЛКМ — Лексон и Дикон стреляют по очереди каждые 0,12 с, 6 урона; удержание ЛКМ — огонь без пауз каждые "
    "0,11 с; ПКМ — прицел; V — удар ногой.",
    "Q — Сессил: Реактивный Сдвиг: ранец бросает Райса на 9 м туда, куда он движется, на земле или в воздухе. Если рывок "
    "закончился в воздухе, Райс зависает на 1,2 с; выстрелы в зависании дают вдвое меньше Нагрева. Перезарядка 6 с.",
    "X — Перекрёстный Залп: оба пистолета дают веер из 10 пуль на 90 градусов вокруг прицела (по 8 урона, 45 м); "
    "+30 Нагрева. Перезарядка 9 с.",
    "C — Янтарная Очередь (особое действие Райса): нужно 20 Нагрева; 8 выстрелов за 0,64 с, которые следуют за врагом под "
    "прицелом, каждый от 6 урона (холодные пистолеты) до 16 (при 100 Нагрева); затем Нагрев падает до 0. Перезарядка 12 с.",
    "Z — Пробуждение «Янтарный Дождь»: Сессил поднимает Райса и держит в воздухе 8 с; заедание снимается, пистолеты "
    "стреляют на 50% быстрее и дают вдвое меньше Нагрева, а Реактивный Сдвиг продлевает зависание на 2 с.",
]

ENGLISH_C_OLD = "C — special hero action; heroes without one (Hans, Gwil, Gark, Lancer) keep their third active ability here;"
ENGLISH_C_NEW = ("C — special hero action (Nemo: Protocol, the switch of his weapons; Rice: Amber Burst); heroes without one "
                 "(Hans, Gwil, Gark, Lancer) keep their third active ability here;")
RUSSIAN_C_OLD = "C — особое действие героя; у героев без него (Ханс, Гвил, Гарк, Лансер) здесь третья активная способность;"
RUSSIAN_C_NEW = ("C — особое действие героя (Немо: Протокол, смена оружия; Райс: Янтарная Очередь); у героев без него "
                 "(Ханс, Гвил, Гарк, Лансер) здесь третья активная способность;")


def insert_chain(document, anchor, paragraphs):
    """Inserts the paragraphs one after another below the anchor, each styled like the anchor."""
    previous = anchor
    for text in paragraphs:
        document.insert_after(previous, text, like_text=anchor)
        previous = text


if __name__ == "__main__":
    for file_name, nemo_anchor, nemo, rice_anchor, rice in (
            ("Eng/Everlost_GDD_15-19_Eng.docx", "Resource: Energy Cells.", ENGLISH_NEMO, "Resource: Heat.", ENGLISH_RICE),
            ("Rus/Everlost_GDD_15-19_Rus.docx", "Ресурс: Энергетические ячейки.", RUSSIAN_NEMO, "Ресурс: Нагрев.", RUSSIAN_RICE)):
        document = GddDocument(os.path.join(DOCUMENTS, file_name.replace("/", "/Word/", 1)))
        insert_chain(document, nemo_anchor, nemo)
        insert_chain(document, rice_anchor, rice)
        for change in document.save():
            print(file_name, "|", change[:90])

    for file_name, old, new in (("Eng/Everlost_GDD_20-24_Eng.docx", ENGLISH_C_OLD, ENGLISH_C_NEW),
                                ("Rus/Everlost_GDD_20-24_Rus.docx", RUSSIAN_C_OLD, RUSSIAN_C_NEW)):
        document = GddDocument(os.path.join(DOCUMENTS, file_name.replace("/", "/Word/", 1)))
        if document.has(old):
            document.replace(old, new)
        for change in document.save():
            print(file_name, "|", change[:90])
