"""
Excel update of 2026-11-08, both languages. Safe to run again: the Guardian of the Silicon Terraces and the built
Entropy Engine (map L_ELEntropy, Tools/EntropyRoster.py, Tools/EntropyMap.py), rules of the area.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditExcel import Workbook  # noqa: E402

EXCEL = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents", "Excel")
E, R = "Entropy Engine", "Двигатель Энтропии"
SE, SR = "Silicon Terraces", "Кремниевые Террасы"

GAME_DATA = {
    "Eng": {
        "ENEMIES": [
            [E, "Common", "", "Prototype area (L_ELEntropy, 2026-11-08, about 420 x 400 m): Arrival Platform (start, glitch pools of Distortion), Shifted Halls (columns hanging upside down), Fault Steps (jumps), Assembly Deck (6 m), Upper Deck (12 m, goal and exits), Inverted Workshop, Core Hall, Void Stage (18 m)."],
            [E, "Common", "Piston of Lawlessness", "Piston of Lawlessness, prototype: 80 health, 5 m; the piston ram (a line 9.6 m long, 13 damage) pulls the hero in and leaves a Distortion zone for 6 s. Weak point: the red pressure valve on its chest."],
            [E, "Common", "Glitch Archer", "Glitch Archer, prototype: 40 health, keeps 27 m away; a slow shot (1.5 s warning) that jerks 28 degrees aside once, a quarter to a half of the way. Weak point: the cyan core between its shoulders."],
            [E, "Common", "Recursive Bit", "Recursive Bit, prototype: 30 health, 2.7 m; left unhurt for 5 s near a hero it splits off a copy with half the health and damage, at most three alive. Weak point: the core on its front."],
            [E, "Common", "Error Leech", "Error Leech, prototype: 25 health, fast; leaps onto the hero (landing marker), Distortion and Jammed: no personal resource for 4 s. Weak point: the mouth."],
            [E, "Common", "Rulebreaker's Gear", "Rulebreaker's Gear, prototype: elite, 260 health, 15% less damage, 10.4 m; every 10 s one rule for everything within 66 m: heavy gravity, acceleration, fast time or slow time; gear-tooth lines in six spokes. Weak point: the hub of the gear on its back."],
            [E, "Common", "Paradox Engineer", "Paradox Engineer, prototype: elite, 180 health, 10% less damage, 8.7 m; every 3 s mends the most hurt ally within 30 m by 25 (green beam); a hero standing in the beam turns it into 50 damage on the Engineer. Weak point: the emitter lens on its chest."],
        ],
        "BOSSES": [
            [SE, "Guardian", "Aspect of Lumar: Lens Without a Center", "Aspect of Lumar: Lens Without a Center, prototype: 2200 health, 15% less damage, an 11.6 m glass eye, stands still, pillar of light; its pupil (the weak point) wanders between six spots and is lit for everybody. Phases: Refraction (rays in six spokes, a tracking focus beam, pupil every 5 s), Many Lenses (two false eyes at a quarter of the damage, mirage fields, every 4 s), No Center (three false eyes that look real, its domain cuts out the heroes' markers, every 3 s)."],
            [E, "Mini-Boss", "Inverted Mechanic", "Inverted Mechanic, prototype: 750 health, 10.2 m, stands upside down and still. Phases: Line Inversion (spokes and markers; inversion on and off every 7 s: markers fall on the mirror side, spokes turn half a step), Changing Sides (a slam around itself that, inverted, is safe inside and dangerous outside; every 6 s), Repair Paradox (three repair pylons mend it by 30 every 3 s without protecting it; a hero in a beam turns it into 60 damage; broken pylons are built again after 12 s)."],
            [E, "Boss", "Entropy Engine Core", "Entropy Engine Core, prototype: 1600 health, 10% less damage, an 11.9 m engine, stands still. Phases: Law of Speed (fast or slow time every 8 s), Law of Form (shifting form: circles become lines, lines become circles), Law of Cause (three hearts 24 m around it protect it and must stop in their order; a wrong one deals 14 through the guard nearby and all three beat again)."],
            [E, "Guardian", "The Law That Never Existed", "The Law That Never Existed, prototype: 2200 health, 15% less damage, 11 m, stands still, pillar of light, changes between three shapes with every new law. Phases: Unwritten (one rule of all six every 10 s), Contradicting Laws (two at once every 9 s), Nothing Holds (two every 6 s, two false silhouettes that look real)."],
        ],
        "PROTOTYPE NOTES": [
            ["15.9", "Entropy Engine, prototype (2026-11-08): map L_ELEntropy, the Nar-Kael portal leads there (all three worlds now open); goal: the Rulebreaker's Gear, culmination: the Entropy Engine Core. Scripts: Tools/EntropyRoster.py, Tools/EntropyMap.py."],
            ["15.9", "Rules of the area, prototype: heavy gravity (gravity x1.6, jump x0.75), acceleration (move x1.3), fast time (enemy warnings x0.65), slow time (x1.5), shifting form, inversion; shown under the boss bar as RULE lines and announced."],
        ],
    },
    "Rus": {
        "ENEMIES": [
            [R, "Обычные и элита", "", "Зона прототипа (L_ELEntropy, 2026-11-08, примерно 420 x 400 м): Платформа прибытия (старт, глитч-лужи Искажения), Сдвинутые залы (колонны висят вверх ногами), Ступени разлома (прыжки), Сборочная палуба (6 м), Верхняя палуба (12 м, цель и выходы), Перевёрнутая мастерская, Зал Ядра, Сцена Пустоты (18 м)."],
            [R, "Обычные и элита", "Поршень Бесправия", "Поршень Бесправия, прототип: 80 здоровья, 5 м; таран (линия 9,6 м, 13 урона) притягивает героя и оставляет зону Искажения на 6 с. Слабое место: красный клапан давления на груди."],
            [R, "Обычные и элита", "Глитч-Лучник", "Глитч-Лучник, прототип: 40 здоровья, держится в 27 м; медленный выстрел (предупреждение 1,5 с), который один раз дёргается на 28 градусов на четверти-половине пути. Слабое место: голубое ядро между плечами."],
            [R, "Обычные и элита", "Рекурсивный Бит", "Рекурсивный Бит, прототип: 30 здоровья, 2,7 м; если рядом с героем его 5 с не трогать, отделяет копию с половиной здоровья и урона, не больше трёх. Слабое место: ядро спереди."],
            [R, "Обычные и элита", "Пиявка Ошибки", "Пиявка Ошибки, прототип: 25 здоровья, быстрая; прыгает на героя (метка приземления), Искажение и Заклинило: 4 с не растёт личный ресурс. Слабое место: рот."],
            [R, "Обычные и элита", "Шестерня Нарушителя Правил", "Шестерня Нарушителя Правил, прототип: элита, 260 здоровья, урон по ней на 15% меньше, 10,4 м; каждые 10 с одно правило для всех в 66 м: тяжёлая гравитация, ускорение, быстрое или медленное время; зубцы шестерни шестью лучами. Слабое место: ступица шестерни на спине."],
            [R, "Обычные и элита", "Парадоксальный Инженер", "Парадоксальный Инженер, прототип: элита, 180 здоровья, урон по нему на 10% меньше, 8,7 м; каждые 3 с чинит самого раненого союзника в 30 м на 25 (зелёный луч); герой в луче превращает ремонт в 50 урона по Инженеру. Слабое место: линза излучателя на груди."],
        ],
        "BOSSES": [
            [SR, "Хранитель", "Аспект Люмар: Линза Без Центра", "Аспект Люмар: Линза Без Центра, прототип: 2200 здоровья, урон по нему на 15% меньше, стеклянный глаз 11,6 м, стоит на месте, столп света; зрачок (слабое место) блуждает между шестью точками и подсвечен для всех. Фазы: Преломление (лучи шестью спицами, следящий фокусный луч, зрачок каждые 5 с), Множество линз (два ложных глаза, четверть урона, поля миражей, каждые 4 с), Без центра (три ложных глаза, неотличимых от настоящего, домен вырезает метки героев, каждые 3 с)."],
            [R, "Мини-босс", "Перевёрнутый Механик", "Перевёрнутый Механик, прототип: 750 здоровья, 10,2 м, стоит вверх ногами на месте. Фазы: Инверсия линии (спицы и метки; инверсия включается и выключается каждые 7 с: метки падают с зеркальной стороны, спицы поворачиваются на полшага), Смена сторон (удар вокруг себя, при инверсии безопасный внутри и опасный снаружи; каждые 6 с), Парадокс ремонта (три ремонтных пилона чинят его на 30 каждые 3 с, не защищая; герой в луче превращает ремонт в 60 урона; разбитые пилоны строятся заново через 12 с)."],
            [R, "Босс", "Ядро Двигателя Энтропии", "Ядро Двигателя Энтропии, прототип: 1600 здоровья, урон по нему на 10% меньше, двигатель 11,9 м, стоит на месте. Фазы: Закон скорости (быстрое или медленное время каждые 8 с), Закон формы (текучая форма: круги становятся линиями, линии - кругами), Закон причины (три сердца в 24 м вокруг защищают его и должны остановиться по порядку; неверное бьёт на 14 сквозь блок рядом, и все три снова бьются)."],
            [R, "Хранитель", "Закон, Который Никогда Не Существовал", "Закон, Который Никогда Не Существовал, прототип: 2200 здоровья, урон по нему на 15% меньше, 11 м, стоит на месте, столп света, меняет один из трёх обликов с каждым новым законом. Фазы: Ненаписанный (одно правило из шести каждые 10 с), Противоречащие законы (два сразу каждые 9 с), Ничто не держится (два каждые 6 с и два ложных силуэта, неотличимых от настоящего)."],
        ],
        "PROTOTYPE NOTES": [
            ["15.9", "Двигатель Энтропии, прототип (2026-11-08): карта L_ELEntropy, туда ведёт портал Нар-Каэля (теперь открыты все три мира); цель - Шестерня Нарушителя Правил, кульминация - Ядро Двигателя Энтропии. Скрипты: Tools/EntropyRoster.py, Tools/EntropyMap.py."],
            ["15.9", "Правила зоны, прототип: тяжёлая гравитация (гравитация x1,6, прыжок x0,75), ускорение (движение x1,3), быстрое время (предупреждения врагов x0,65), медленное время (x1,5), текучая форма, инверсия; видны под полосой босса строками ПРАВИЛО и объявляются."],
        ],
    },
}

TRACKER = {
    "Eng": {
        "DECISIONS": [
            ("2026-11-08", "The Guardian of the Silicon Terraces (Lens Without a Center) stands on the north floor of L_ELSilicon: a wandering pupil, false eyes, a domain without markers", "Owner: make the Guardian of the Terraces"),
            ("2026-11-08", "The Entropy Engine is the first open dimension of Nar-Kael (L_ELEntropy): every world of the Abyss opens; rules of the area are always announced and shown", "Owner: make the Entropy Engine; GDD 15.9: every rule announced visually and audibly"),
        ],
        "ART REPLACEMENT": [
            ["Environment", "L_ELEntropy (arrival platform, shifted halls, fault steps, decks, workshop, core hall, void stage, torn geometry)", "Script Tools/EntropyMap.py, engine cubes", "Replace with the Entropy Engine environment kit", "Modeler3D", "M3", "To do"],
        ],
    },
    "Rus": {
        "DECISIONS": [
            ("2026-11-08", "Хранитель Кремниевых Террас (Линза Без Центра) стоит на северной площадке L_ELSilicon: блуждающий зрачок, ложные глаза, домен без меток", "Автор: сделать Хранителя Террас"),
            ("2026-11-08", "Двигатель Энтропии - первое открытое измерение Нар-Каэля (L_ELEntropy): открываются все миры Бездны; правила зоны всегда объявляются и показываются", "Автор: сделать Двигатель Энтропии; GDD 15.9: каждое правило объявляется визуально и звуком"),
        ],
        "ART REPLACEMENT": [
            ["Окружение", "L_ELEntropy (платформа прибытия, сдвинутые залы, ступени разлома, палубы, мастерская, зал ядра, сцена пустоты, рваная геометрия)", "Скрипт Tools/EntropyMap.py, кубы движка", "Заменить набором окружения Двигателя Энтропии", "Modeler3D", "M3", "К работе"],
        ],
    },
}

MODELS = ["SM_ELLensEye", "SM_ELLensBeacon", "SK_ELPistonOfLawlessness", "SK_ELGlitchArcher", "SK_ELRecursiveBit", "SK_ELErrorLeech",
          "SK_ELRulebreakersGear", "SK_ELParadoxEngineer", "SK_ELInvertedMechanic", "SM_ELEntropyCore", "SM_ELEngineHeart1",
          "SM_ELEngineHeart2", "SM_ELEngineHeart3", "SM_ELRepairPylon", "SM_ELLawForm1", "SM_ELLawForm2", "SM_ELLawForm3", "SM_ELLawBeacon"]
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
