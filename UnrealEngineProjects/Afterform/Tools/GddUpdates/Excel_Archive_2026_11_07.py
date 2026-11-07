"""
Excel update of 2026-11-07 (third round), both languages. Safe to run again: the built Archive of the Nameless (map
L_ELArchive), its enemies with prototype values (Tools/ArchiveRoster.py), the new states, contracts and laws.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditExcel import Workbook  # noqa: E402

EXCEL = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents", "Excel")

ARCHIVE_ENG = "Archive of the Nameless"
ARCHIVE_RUS = "Архив Безымянных"

GAME_DATA = {
    "Eng": {
        "ENEMIES": [
            [ARCHIVE_ENG, "Common", "", "Prototype area (L_ELArchive, 2026-11-07, about 420 x 400 m): Reading Hall (start, ink pools of Weakening), the Stacks (aisles between shelf walls), Hidden Pages (jumps), Index Terrace (6 m), Upper Gallery (12 m, goal and exits), the Crypt, the Courtroom, the Scales (18 m)."],
            [ARCHIVE_ENG, "Common", "Contract Bailiff", "Contract Bailiff, prototype: 70 health, 6.4 m; a stamp blow in front (12 damage) puts the debt seal on the hero: enemy blows +30% for 6 s, Weakening. Weak point: the wax seal on the forehead."],
            [ARCHIVE_ENG, "Common", "Ink Scribe", "Ink Scribe, prototype: 40 health, keeps 27 m away; writes a line 39 m long that cuts after 1 s (11 damage). Weak point: the ink pot on the chest."],
            [ARCHIVE_ENG, "Common", "Page Leech", "Page Leech, prototype: 20 health, fast; leaps onto the hero (landing marker under it, 4 damage, heavy Weakening). Weak point: the mouth."],
            [ARCHIVE_ENG, "Common", "Index Hand", "Index Hand, prototype: 35 health; a short grab holds the hero for 2 s: no dash, slide or dodge, steps x0.55. Weak point: the eye in the palm."],
            [ARCHIVE_ENG, "Common", "Editor of Names", "Editor of Names, prototype: elite, 160 health, 10% less damage; the scissors cut a line 21 m long: a hero caught is Cut out for 6 s (no enemy plates, compass or target marks) and gets Weakening; ink blots on the heroes leave Weakening pools for 7 s. Weak point: the blank face."],
            [ARCHIVE_ENG, "Common", "Librarian of Oaths", "Librarian of Oaths, prototype: elite, 220 health, 15% less damage; its oath binds the two nearest allies within 30 m (hits on them x0.7); the book chain sweeps around it (16 damage). Weak point: the oath book on its back."],
        ],
        "BOSSES": [
            [ARCHIVE_ENG, "Mini-Boss", "Sealed Witness", "Sealed Witness, prototype: 650 health, 10.9 m, stands still; pages fall on the heroes, testimony lines in four spokes, a seal burst around it. Weak point: the face behind the slit."],
            [ARCHIVE_ENG, "Mini-Boss", "Sealed Witness", "Phases: False Testimony - 1 real contract and 3 false ones 22 m around it; a false one lashes back (12 damage through the guard, Weakening within 15 m) and is written again after 6 s; the real one opens the Witness for 4 s. Blind Name (below 66%) - the false ones look real, only the real one has a line of ink to the Witness. Breaking the Seal (below 33%) - two real contracts that re-forge."],
            [ARCHIVE_ENG, "Boss", "Judge of Unwritten Names", "Judge of Unwritten Names, prototype: 1500 health, 10% less damage, 12.9 m, walks slowly; laws: DO NOT JUMP, DO NOT HEAL, DO NOT STAND CLOSE (16.5 m), DO NOT DASH, DO NOT STAND STILL (2.5 s); a breach costs 14 damage through the guard and Weakening, once per law in 1.5 s. Weak point: the blank face."],
            [ARCHIVE_ENG, "Boss", "Judge of Unwritten Names", "Phases: Minor Laws - one law, a new one every 12 s. Contradiction (below 66%) - two laws, every 14 s; 3 law seals: breaking one suspends a law for 10 s, all broken are written again after 12 s. Verdict (below 33%) - sealed; breaking exactly one of two laws opens it for 5 s, breaking both costs double."],
            [ARCHIVE_ENG, "Guardian", "Aspect of Ordis: Nameless Judgment", "Aspect of Ordis, prototype: 2200 health, 15% less damage, 15.8 m scales of masks and documents, stands still, pillar of light; masks in five spokes, a weighing blow around it, documents that cut out the interface. Phases: Scales of Deeds (one law), Nameless Sentence (two laws, 4 masks of judgment suspend laws), Judgment (Verdict)."],
        ],
        "PROTOTYPE NOTES": [
            ["15.9", "Archive of the Nameless, prototype (2026-11-07): map L_ELArchive, the Mnemora portal leads there; goal: the Editor of Names, culmination: the Judge of Unwritten Names. Scripts: Tools/ArchiveRoster.py (enemies), Tools/ArchiveMap.py (map)."],
            ["14.12", "Archive states, prototype: Held 2 s (no dash, slide, dodge; steps x0.55), Cut out 6 s (no enemy plates, compass, target marks), debt seal 6 s (enemy blows x1.3). They show as icons on the status row."],
        ],
    },
    "Rus": {
        "ENEMIES": [
            [ARCHIVE_RUS, "Обычные и элита", "", "Зона прототипа (L_ELArchive, 2026-11-07, примерно 420 x 400 м): Читальный зал (старт, чернильные лужи Ослабления), Стеллажи (проходы между стенами полок), Скрытые страницы (прыжки), Индексная терраса (6 м), Верхняя галерея (12 м, цель и выходы), Склеп, Зал Суда, Весы (18 м)."],
            [ARCHIVE_RUS, "Обычные и элита", "Контрактный Пристав", "Контрактный Пристав, прототип: 70 здоровья, 6,4 м; удар печатью вперёд (12 урона) ставит герою печать долга: удары врагов +30% на 6 с, Ослабление. Слабое место: восковая печать на лбу."],
            [ARCHIVE_RUS, "Обычные и элита", "Чернильный Писарь", "Чернильный Писарь, прототип: 40 здоровья, держится в 27 м; пишет линию длиной 39 м, она режет через 1 с (11 урона). Слабое место: чернильница на груди."],
            [ARCHIVE_RUS, "Обычные и элита", "Страничная Пиявка", "Страничная Пиявка, прототип: 20 здоровья, быстрая; прыгает на героя (метка приземления под ней, 4 урона, сильное Ослабление). Слабое место: рот."],
            [ARCHIVE_RUS, "Обычные и элита", "Индексная Рука", "Индексная Рука, прототип: 35 здоровья; короткий захват держит героя 2 с: нет рывка, скольжения и уклонения, шаги x0,55. Слабое место: глаз на ладони."],
            [ARCHIVE_RUS, "Обычные и элита", "Редактор Имён", "Редактор Имён, прототип: элита, 160 здоровья, урон по нему на 10% меньше; ножницы режут линию длиной 21 м: задетый герой Вырезан на 6 с (нет плашек врагов, компаса и меток целей) и получает Ослабление; чернильные кляксы на героях оставляют лужи Ослабления на 7 с. Слабое место: пустое лицо."],
            [ARCHIVE_RUS, "Обычные и элита", "Библиотекарь Клятв", "Библиотекарь Клятв, прототип: элита, 220 здоровья, урон по нему на 15% меньше; клятва связывает двух ближайших союзников в 30 м (удары по ним x0,7); цепь с книгой бьёт вокруг (16 урона). Слабое место: книга клятв на спине."],
        ],
        "BOSSES": [
            [ARCHIVE_RUS, "Мини-босс", "Запечатанный Свидетель", "Запечатанный Свидетель, прототип: 650 здоровья, 10,9 м, стоит на месте; страницы падают на героев, линии показаний четырьмя лучами, взрыв печати вокруг. Слабое место: лицо за прорезью."],
            [ARCHIVE_RUS, "Мини-босс", "Запечатанный Свидетель", "Фазы: Ложные показания — 1 настоящий контракт и 3 ложных в 22 м вокруг; ложный бьёт в ответ (12 урона сквозь блок, Ослабление в 15 м) и пишется заново через 6 с; настоящий открывает Свидетеля на 4 с. Слепое имя (ниже 66%) — ложные выглядят как настоящий, только у настоящего есть чернильная линия к Свидетелю. Разрыв печати (ниже 33%) — два настоящих контракта, они восстанавливаются."],
            [ARCHIVE_RUS, "Босс", "Судья Ненаписанных Имён", "Судья Ненаписанных Имён, прототип: 1500 здоровья, урон по нему на 10% меньше, 12,9 м, ходит медленно; законы: НЕ ПРЫГАТЬ, НЕ ЛЕЧИТЬСЯ, НЕ ПОДХОДИТЬ БЛИЗКО (16,5 м), НЕ ДЕЛАТЬ РЫВКОВ, НЕ СТОЯТЬ НА МЕСТЕ (2,5 с); нарушение стоит 14 урона сквозь блок и Ослабления, не чаще раза в 1,5 с на закон. Слабое место: пустое лицо."],
            [ARCHIVE_RUS, "Босс", "Судья Ненаписанных Имён", "Фазы: Малые законы — один закон, новый каждые 12 с. Противоречие (ниже 66%) — два закона, каждые 14 с; 3 печати законов: разбитая снимает закон на 10 с, все разбитые пишутся заново через 12 с. Вердикт (ниже 33%) — запечатан; нарушение ровно одного из двух законов открывает его на 5 с, нарушение обоих стоит вдвое."],
            [ARCHIVE_RUS, "Хранитель", "Аспект Ордис: Безымянный Приговор", "Аспект Ордис, прототип: 2200 здоровья, урон по нему на 15% меньше, весы из масок и документов 15,8 м, стоит на месте, столп света; маски пятью лучами, удар взвешивания вокруг, документы, вырезающие интерфейс. Фазы: Весы деяний (один закон), Безымянный приговор (два закона, 4 маски суда снимают законы), Суд (Вердикт)."],
        ],
        "PROTOTYPE NOTES": [
            ["15.9", "Архив Безымянных, прототип (2026-11-07): карта L_ELArchive, туда ведёт портал Мнеморы; цель — Редактор Имён, кульминация — Судья Ненаписанных Имён. Скрипты: Tools/ArchiveRoster.py (враги), Tools/ArchiveMap.py (карта)."],
            ["14.12", "Состояния Архива, прототип: Схвачен 2 с (нет рывка, скольжения, уклонения; шаги x0,55), Вырезан 6 с (нет плашек врагов, компаса, меток целей), печать долга 6 с (удары врагов x1,3). Показываются значками в ряду состояний."],
        ],
    },
}

TRACKER = {
    "Eng": {
        "DECISIONS": [
            ("2026-11-07", "The Archive of the Nameless is the first open dimension of Mnemora (L_ELArchive): the Mnemora portal opens; Nar-Kael stays sealed", "Owner: build the Archive of the Nameless"),
            ("2026-11-07", "Boss laws always have a readable alternative; the Verdict opens the Judge when exactly one of two laws is broken", "GDD 15.9: violations are punished, but a readable alternative exists"),
        ],
        "ART REPLACEMENT": [
            ["Environment", "L_ELArchive (reading hall, stacks, hidden pages, gallery, crypt, courtroom, scales)", "Script Tools/ArchiveMap.py, engine cubes", "Replace with the Archive of the Nameless environment kit", "Modeler3D", "M3", "To do"],
        ],
    },
    "Rus": {
        "DECISIONS": [
            ("2026-11-07", "Архив Безымянных — первое открытое измерение Мнеморы (L_ELArchive): портал Мнеморы открывается; Нар-Каэль остаётся запечатан", "Автор: сделать Архив Безымянных"),
            ("2026-11-07", "У законов босса всегда есть читаемая альтернатива; Приговор открывает Судью, когда нарушен ровно один из двух законов", "GDD 15.9: нарушения наказываются, но есть читаемая альтернатива"),
        ],
        "ART REPLACEMENT": [
            ["Окружение", "L_ELArchive (читальный зал, стеллажи, скрытые страницы, галерея, склеп, зал суда, весы)", "Скрипт Tools/ArchiveMap.py, кубы движка", "Заменить набором окружения Архива Безымянных", "Modeler3D", "M3", "К работе"],
        ],
    },
}

# One row per placeholder model, like the other enemies (made by Tools/MakeEnemyModels.py).
MODELS = ["SK_ELContractBailiff", "SK_ELInkScribe", "SK_ELPageLeech", "SK_ELIndexHand", "SK_ELEditorOfNames", "SK_ELLibrarianOfOaths",
          "SK_ELSealedWitness", "SK_ELJudge", "SM_ELContract", "SM_ELFalseContract", "SM_ELLawSeal", "SM_ELOrdis", "SM_ELOrdisBeacon"]
for model in MODELS:
    skeletal = model.startswith("SK_")
    TRACKER["Eng"]["ART REPLACEMENT"].append(["Enemy model" if skeletal else "Enemy or effect model", model, "Script, placeholder", "Replace with a final model", "Modeler3D", "M2", "To do"])
    TRACKER["Rus"]["ART REPLACEMENT"].append(["Модель врага" if skeletal else "Модель врага или эффекта", model, "Скрипт, заглушка", "Заменить финальной моделью", "Modeler3D", "M2", "К работе"])

for language in ("Eng", "Rus"):
    for name, sheets in (("Afterform_GameData_%s.xlsx", GAME_DATA[language]), ("Afterform_ProjectTracker_%s.xlsx", TRACKER[language])):
        book = Workbook(os.path.join(EXCEL, language, name % language))
        for sheet, rows in sheets.items():
            for row in rows:
                book.add_row(sheet, list(row))
        for change in book.save():
            print(change[:110])
