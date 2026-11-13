"""
GDD update of 2026-11-07 (second round), both languages (python -X utf8 Utilities/GddUpdates/Dimensions_2026_11_07.py). Safe to
run again. The owner's remarks on Build 163: enemies walked into the abyss, Forge bosses stood inside props and the
Guardian's beam ran through its body; the other dimensions as open zones; better jump animations.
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


ENG_DIMENSIONS = "Prototype (2026-11-07): the Amber Metropolis and the Silicon Terraces are open dimensions too. The Amber Metropolis (about 360 by 370 m) is a city of districts on islands with rifts between them: Terminal Square (the start), Signal Avenue between amber towers with the Glass-Line Sniper on its perch, the Spark Market with Shock puddles and a grounding rod, the Thirteenth Line of the mini-boss Conductor under an elevated line, the Terminal Hub with the goal (the Terminal Warden) and the exits, the Central Intersection of the Mother Traffic Core and the Amber Domain of the Aspect of Lumar. The Silicon Terraces (about 410 by 385 m) step up to the north: the Sand Floor with a mirage field, the Glass Gardens of the Obsidian Refractor, the Middle Terrace of the Needlecasters, the Prism Steps (a route by jumps over floating stones), the Upper Terrace with the goal (the Cartographer of Mirages) and the exits, the Workshop of the Architect of False Steps and the Hall of Saint Parallax. Bosses fight on open floors; landmarks and props stand outside the arenas; a Guardian's pillar of light rises from above its head."
RUS_DIMENSIONS = "Прототип (2026-11-07): Янтарный Метрополис и Кремниевые Террасы тоже открытые измерения. Янтарный Метрополис (примерно 360 на 370 м) — город районов на островах с разломами между ними: Терминальная площадь (старт), Сигнальный проспект между янтарными башнями со Снайпером Стеклянной Линии на вышке, Искровой рынок с лужами Шока и заземлителем, Тринадцатая линия мини-босса Проводника под эстакадой, Терминальный узел с целью (Страж Терминалов) и выходами, Центральный перекрёсток Материнского Ядра Трафика и Янтарный Домен Аспекта Лумара. Кремниевые Террасы (примерно 410 на 385 м) поднимаются к северу: Песчаное дно с полем миража, Стеклянные сады Обсидианового Рефрактора, Средняя терраса Игломётов, Призматические ступени (путь прыжками по парящим камням), Верхняя терраса с целью (Картограф Миражей) и выходами, Мастерская Архитектора Ложных Шагов и Зал Святого Параллакса. Боссы сражаются на открытом полу; ориентиры и предметы стоят вне арен; столп света Хранителя поднимается над его головой."

ENG_LEDGE = "Enemies keep to the ground (2026-11-07): a walking enemy looks for ground a little ahead and never steps into a rift or off a terrace by itself; it turns along the edge toward its target or waits there. Blows, pulls, the hook and leaps can still throw enemies over the edge: pushing an enemy into the abyss stays a tactic."
RUS_LEDGE = "Враги держатся земли (2026-11-07): идущий враг ищет землю чуть впереди и сам никогда не шагает в разлом или с террасы; он идёт вдоль края к цели или ждёт у края. Удары, притягивания, крюк и прыжки по-прежнему сбрасывают врагов: столкнуть врага в бездну остаётся тактикой."

ENG_JUMP = "The jump reads through the body (2026-11-07): the push drives one knee up and throws the arms up, at the top the body gathers, on the way down the legs reach for the ground and the arms open for balance, and the pose follows the vertical speed through the whole arc. The second jump has its own motion: the legs cycle once, the arms swing from low to high and the body tucks around the push. A landing takes the weight in the knees, the arms come forward, the body straightens with a small rebound."
RUS_JUMP = "Прыжок читается телом (2026-11-07): на толчке одно колено идёт вверх и руки взлетают, в верхней точке тело собирается, на спуске ноги тянутся к земле, а руки раскрываются для равновесия; поза следует за вертикальной скоростью по всей дуге. У второго прыжка своё движение: ноги делают один оборот, руки идут махом снизу вверх, тело группируется вокруг толчка. Приземление гасится коленями, руки уходят вперёд, тело выпрямляется с небольшой отдачей."

update(
    os.path.join(DOCUMENTS, "Eng", "Word", "Afterform_GDD_Eng.docx"),
    [("2.17, 2026-11-07", "2.18, 2026-11-07")],
    [
        ("Prototype (2026-11-07): the Forge of Heavenly Chains is a dimension of its own", ENG_DIMENSIONS),
        ("Enemies are placed at hotspots, points of interest, hazards, events, elite camps, objectives and patrols.", ENG_LEDGE),
        ("A dodge avoids a readable attack, is limited", ENG_JUMP),
    ],
)
update(
    os.path.join(DOCUMENTS, "Rus", "Word", "Afterform_GDD_Rus.docx"),
    [("2.17, 2026-11-07", "2.18, 2026-11-07")],
    [
        ("Прототип (2026-11-07): Кузня Небесных Цепей — отдельное измерение", RUS_DIMENSIONS),
        ("Враги размещаются в очагах, точках интереса, опасных зонах, событиях, лагерях элиты, у целей и на патрулях.", RUS_LEDGE),
        ("Уклонение спасает от читаемой атаки, ограничено", RUS_JUMP),
    ],
)
