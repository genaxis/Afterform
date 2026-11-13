"""
GDD update of 2026-11-08, both languages (python -X utf8 Utilities/GddUpdates/Entropy_2026_11_08.py). Safe to run again.
The owner's order: the Guardian of the Silicon Terraces, then the Entropy Engine (the first open dimension of Nar-Kael).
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
    # The list of built dimensions (a part of a longer paragraph).
    for part, new in (("Archive of the Nameless. Attacks, phases", "Archive of the Nameless, Entropy Engine. Attacks, phases"),
                      ("Архив Безымянных. Атаки, фазы", "Архив Безымянных, Двигатель Энтропии. Атаки, фазы")):
        paragraph = doc.find_containing(part)
        if paragraph:
            doc.replace(paragraph, paragraph.replace(part, new))
    for change in doc.save():
        print(change[:110])


ENG_LENS = "Guardian of the Silicon Terraces (2026-11-08): the Aspect of Lumar: Lens Without a Center, an enormous living glass eye on the north floor of the Terraces. Its iris is a ring with no centre: the pupil, its weak point, wanders between spots on the eye and is lit for everybody. Refraction: light rays in spokes and a tracking focus beam, the pupil jumps every 5 s. Many Lenses: two false eyes mirror its attacks (a quarter of the damage), mirage fields, the pupil every 4 s. No Center: three false eyes that look real, its domain cuts out the heroes' markers (enemy plates, compass, target marks), the pupil every 3 s."
RUS_LENS = "Хранитель Кремниевых Террас (2026-11-08): Аспект Люмар: Линза Без Центра, огромный живой стеклянный глаз на северной площадке Террас. Его радужка - кольцо без центра: зрачок, слабое место, блуждает между точками на глазу и подсвечен для всех. Преломление: лучи света спицами и следящий фокусный луч, зрачок прыгает каждые 5 с. Множество линз: два ложных глаза повторяют его атаки (четверть урона), поля миражей, зрачок каждые 4 с. Без центра: три ложных глаза, неотличимых от настоящего, его домен вырезает метки героев (плашки врагов, компас, метки целей), зрачок каждые 3 с."

ENG_ENTROPY = "Prototype (2026-11-08): the Entropy Engine is the first open dimension of Nar-Kael; the Nar-Kael portal leads there, so every world of the Abyss now opens (about 420 by 400 m). The Arrival Platform under hanging torn slabs, the Shifted Halls where columns hang upside down from nothing, the Fault Steps (a route by jumps over broken slabs), the Assembly Deck of the Paradox Engineer, the Upper Deck with the goal (the Rulebreaker's Gear) and the exits, the Inverted Workshop, the Core Hall and the Void Stage of the Guardian. Enemies: Piston of Lawlessness (its ram pulls the hero in and leaves Distortion), Glitch Archer (its shot jerks aside once on the way), Recursive Bit (left unhurt for 5 s it splits off a weak copy, at most three), Error Leech (leaps on the hero; Jammed: no personal resource for 4 s), Paradox Engineer (mends the most hurt ally along a green beam; a hero standing in the beam turns the repair into a blow on the Engineer)."
RUS_ENTROPY = "Прототип (2026-11-08): Двигатель Энтропии - первое открытое измерение Нар-Каэля; туда ведёт портал Нар-Каэля, так что теперь открываются все миры Бездны (примерно 420 на 400 м). Платформа прибытия под висящими рваными плитами, Сдвинутые залы, где колонны висят вверх ногами из ниоткуда, Ступени разлома (путь прыжками по обломкам плит), Сборочная палуба Парадоксального Инженера, Верхняя палуба с целью (Шестерня Нарушителя Правил) и выходами, Перевёрнутая мастерская, Зал Ядра и Сцена Пустоты Хранителя. Враги: Поршень Бесправия (таран притягивает героя и оставляет Искажение), Глитч-Лучник (его выстрел один раз дёргается в сторону), Рекурсивный Бит (если его 5 с не трогать, отделяет слабую копию, не больше трёх), Пиявка Ошибки (прыгает на героя; Заклинило: 4 с не растёт личный ресурс), Парадоксальный Инженер (чинит самого раненого союзника зелёным лучом; герой, стоящий в луче, превращает ремонт в удар по Инженеру)."

ENG_RULES = "Rules of the area (2026-11-08). A rule holder announces each new set and shows it under its health bar: HEAVY GRAVITY (heroes fall faster, jump lower), ACCELERATION (heroes faster), FAST TIME and SLOW TIME (enemy warnings in range shorter or longer), SHIFTING FORM (circles become lines, lines become circles, always exactly as warned), INVERSION (markers fall on the mirror side, spokes turn half a step, a slam around itself becomes safe inside and dangerous outside). The Rulebreaker's Gear changes them every 10 s for everything within 66 m. The Inverted Mechanic stands upside down; Line Inversion and Changing Sides flip its patterns on and off; Repair Paradox brings three repair pylons that mend it, a hero in their beams turns the repair against it. The Entropy Engine Core: Law of Speed (fast and slow time), Law of Form (shifting form), Law of Cause (three hearts protect it and must stop in their order: first, second, third; a wrong one lashes out and all three beat again). The Law That Never Existed changes its shape with every new law: one rule from all of them, then two at once, then two every 6 s with two false silhouettes."
RUS_RULES = "Правила зоны (2026-11-08). Носитель правил объявляет каждый новый набор и показывает его под своей полосой здоровья: ТЯЖЁЛАЯ ГРАВИТАЦИЯ (герои падают быстрее, прыгают ниже), УСКОРЕНИЕ (герои быстрее), БЫСТРОЕ ВРЕМЯ и МЕДЛЕННОЕ ВРЕМЯ (предупреждения врагов рядом короче или длиннее), ТЕКУЧАЯ ФОРМА (круги становятся линиями, линии - кругами, всегда ровно как предупреждено), ИНВЕРСИЯ (метки падают с зеркальной стороны, спицы поворачиваются на полшага, удар вокруг себя становится безопасным внутри и опасным снаружи). Шестерня Нарушителя Правил меняет их каждые 10 с для всех в 66 м. Перевёрнутый Механик стоит вверх ногами; Инверсия линии и Смена сторон включают и выключают переворот его схем; в Парадоксе ремонта три ремонтных пилона чинят его, герой в их лучах обращает ремонт против него. Ядро Двигателя Энтропии: Закон скорости (быстрое и медленное время), Закон формы (текучая форма), Закон причины (три сердца защищают его и должны остановиться по порядку: первое, второе, третье; неверное бьёт в ответ, и все три снова бьются). Закон, Который Никогда Не Существовал, меняет облик с каждым новым законом: одно правило из всех, затем два сразу, затем два каждые 6 с и два ложных силуэта."

update(
    os.path.join(DOCUMENTS, "Eng", "Word", "Afterform_GDD_Eng.docx"),
    [("2.19, 2026-11-07", "2.20, 2026-11-08"),
],
    [
        ("Contracts and laws (2026-11-07).", ENG_LENS),
        ("Guardian of the Silicon Terraces (2026-11-08)", ENG_ENTROPY),
        ("Prototype (2026-11-08): the Entropy Engine", ENG_RULES),
    ],
)
update(
    os.path.join(DOCUMENTS, "Rus", "Word", "Afterform_GDD_Rus.docx"),
    [("2.19, 2026-11-07", "2.20, 2026-11-08"),
],
    [
        ("Контракты и законы (2026-11-07).", RUS_LENS),
        ("Хранитель Кремниевых Террас (2026-11-08)", RUS_ENTROPY),
        ("Прототип (2026-11-08): Двигатель Энтропии", RUS_RULES),
    ],
)
