"""
GDD update of 2026-11-07 (third round), both languages (python -X utf8 Utilities/GddUpdates/Archive_2026_11_07.py). Safe to
run again. The owner's order "Archive of the Nameless": the first open dimension of Mnemora, its enemies, the Sealed
Witness's contracts, the Judge's laws and the Aspect of Ordis.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditGdd import GddDocument  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
def update(path, version, inserts):
    doc = GddDocument(path)
    for old, new in version:
        if doc.has(old):
            doc.replace(old, new)
    for anchor_part, text in inserts:
        anchor = doc.find_containing(anchor_part)
        if anchor and not doc.has(text):
            doc.insert_after(anchor, text, anchor)
    for change in doc.save():
        print(change[:110])


ENG_ARCHIVE = "Prototype (2026-11-07): the Archive of the Nameless is the first open dimension of Mnemora; the Mnemora portal leads there (about 420 by 400 m). The Reading Hall (the start, ink pools of Weakening), the Stacks (aisles between shelf walls with glowing names), the Hidden Pages (a route by jumps over floating pages), the Index Terrace of the Librarian of Oaths, the Upper Gallery with the goal (the Editor of Names) and the exits, the Crypt of the Sealed Witness, the Courtroom of the Judge of Unwritten Names and the Scales of the Aspect of Ordis. New states: Held (Index Hand: no dash, slide or dodge, slower steps, 2 s), Cut out (Editor of Names: no enemy plates, compass or target marks, 6 s), the debt seal (Contract Bailiff: enemy blows +30%, 6 s). The Librarian's oath binds its two nearest allies: hits on them x0.7 while it stands."
RUS_ARCHIVE = "Прототип (2026-11-07): Архив Безымянных — первое открытое измерение Мнеморы, туда ведёт портал Мнеморы (примерно 420 на 400 м). Читальный зал (старт, чернильные лужи Ослабления), Стеллажи (проходы между стенами полок со светящимися именами), Скрытые страницы (путь прыжками по парящим страницам), Индексная терраса Библиотекаря Клятв, Верхняя галерея с целью (Редактор Имён) и выходами, Склеп Запечатанного Свидетеля, Зал Суда Судьи Ненаписанных Имён и Весы Аспекта Ордис. Новые состояния: Схвачен (Индексная Рука: нет рывка, скольжения и уклонения, шаги медленнее, 2 с), Вырезан (Редактор Имён: нет плашек врагов, компаса и меток целей, 6 с), печать долга (Контрактный Пристав: удары врагов +30%, 6 с). Клятва Библиотекаря связывает двух ближайших союзников: пока он стоит, удары по ним x0,7."

ENG_LAWS = "Contracts and laws (2026-11-07). The Sealed Witness stands among contracts: one is real, the others are false; breaking a false one lashes the heroes near it (an unblockable blow and Weakening) and it is written again; breaking the real one opens the Witness. In Blind Name the false contracts look real, and only the real one is tied to the Witness by a line of ink; in Breaking the Seal two real ones re-forge. The Judge of Unwritten Names decrees laws shown under its health bar: DO NOT JUMP, DO NOT HEAL, DO NOT STAND CLOSE, DO NOT DASH, DO NOT STAND STILL. A breach is punished (an unblockable blow and Weakening); every law has a readable alternative; a new set comes every 12-14 s. Contradiction: two laws at once, and breaking a law seal suspends one of them for 10 s. Verdict: the Judge is sealed until a hero breaks exactly one of the two laws and keeps the other; then it is open for 5 s. The Aspect of Ordis judges the same way on the Scales: masks of judgment in place of seals, then its own Verdict."
RUS_LAWS = "Контракты и законы (2026-11-07). Запечатанный Свидетель стоит среди контрактов: один настоящий, остальные ложные; разбитый ложный бьёт героев рядом (удар сквозь блок и Ослабление) и пишется заново; разбитый настоящий открывает Свидетеля. В фазе Слепое имя ложные выглядят как настоящий, и только настоящий связан со Свидетелем чернильной линией; в фазе Разрыв печати два настоящих восстанавливаются. Судья Ненаписанных Имён объявляет законы, они видны под его полосой здоровья: НЕ ПРЫГАТЬ, НЕ ЛЕЧИТЬСЯ, НЕ ПОДХОДИТЬ БЛИЗКО, НЕ ДЕЛАТЬ РЫВКОВ, НЕ СТОЯТЬ НА МЕСТЕ. Нарушение наказывается (удар сквозь блок и Ослабление); у каждого закона есть читаемая альтернатива; новый набор каждые 12-14 с. Противоречие: два закона сразу, а разбитая печать закона снимает один из них на 10 с. Вердикт: Судья запечатан, пока герой не нарушит ровно один из двух законов, соблюдая другой; тогда он открыт на 5 с. Аспект Ордис судит так же на Весах: маски суда вместо печатей, затем свой Вердикт."

update(
    os.path.join(DOCUMENTS, "Eng", "Word", "Afterform_GDD_Eng.docx"),
    [("2.18, 2026-11-07", "2.19, 2026-11-07"),
     ("Version 1.0 has 6 dimensions: Forge of Heavenly Chains, Amber Metropolis, Silicon Terraces, Archive of the Nameless, River of Captured Faces and Entropy Engine. The others arrive in updates. Dimensions built in the prototype: Forge of Heavenly Chains, Amber Metropolis, Silicon Terraces. Attacks, phases and prototype values of each enemy: sheets ENEMIES and BOSSES.",
      "Version 1.0 has 6 dimensions: Forge of Heavenly Chains, Amber Metropolis, Silicon Terraces, Archive of the Nameless, River of Captured Faces and Entropy Engine. The others arrive in updates. Dimensions built in the prototype: Forge of Heavenly Chains, Amber Metropolis, Silicon Terraces, Archive of the Nameless. Attacks, phases and prototype values of each enemy: sheets ENEMIES and BOSSES.")],
    [
        ("Prototype (2026-11-07): the Amber Metropolis and the Silicon Terraces are open dimensions too.", ENG_ARCHIVE),
        ("Prototype (2026-11-07): the Archive of the Nameless is the first open dimension of Mnemora", ENG_LAWS),
    ],
)
update(
    os.path.join(DOCUMENTS, "Rus", "Word", "Afterform_GDD_Rus.docx"),
    [("2.18, 2026-11-07", "2.19, 2026-11-07"),
     ("В версии 1.0 будет 6 измерений: Кузня Небесных Цепей, Янтарный Метрополис, Кремниевые Террасы, Архив Безымянных, Река Украденных Лиц и Двигатель Энтропии. Остальные выйдут обновлениями. В прототипе собраны измерения: Кузня Небесных Цепей, Янтарный Метрополис, Кремниевые Террасы. Атаки, фазы и значения прототипа для каждого врага: листы ENEMIES и BOSSES.",
      "В версии 1.0 будет 6 измерений: Кузня Небесных Цепей, Янтарный Метрополис, Кремниевые Террасы, Архив Безымянных, Река Украденных Лиц и Двигатель Энтропии. Остальные выйдут обновлениями. В прототипе собраны измерения: Кузня Небесных Цепей, Янтарный Метрополис, Кремниевые Террасы, Архив Безымянных. Атаки, фазы и значения прототипа для каждого врага: листы ENEMIES и BOSSES.")],
    [
        ("Прототип (2026-11-07): Янтарный Метрополис и Кремниевые Террасы тоже открытые измерения.", RUS_ARCHIVE),
        ("Прототип (2026-11-07): Архив Безымянных — первое открытое измерение Мнеморы", RUS_LAWS),
    ],
)
