"""
GDD update of 2026-10-28, both languages (python -X utf8 Utilities/GddUpdates/TerracesBosses_2026_10_28.py). Safe to run again.
15, Silicon Terraces: prototypes of the mini-boss Architect of False Steps (the terrace field, ATerraceField_AF) and of the
boss Saint Parallax (projections, AEnemyCharacter_AF::ShuffleProjections / MirrorAttack) - my interpretation of GDD 15.9,
numbers as in Utilities/CreateTestContent.py (create_architect, create_saint).
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from EditGdd import GddDocument  # noqa: E402
from MetropolisBosses_2026_10_28 import insert_chain  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
ENGLISH_ARCHITECT_STYLE = ("A many-armed builder of terraces. Raises and lowers platforms, creates dangerous angles, and changes "
                           "engagement range.")
ENGLISH_ARCHITECT_LAST = "True Path — vulnerability opens after the player correctly reads the stable line."
ENGLISH_ARCHITECT = [
    "Architect of False Steps, prototype: 700 health, 10% less damage, 10.9 m, a heavy sandstone builder with a "
    "set-square crest, two working arms and two more pairs holding blocks and a glowing trowel; weak point: the cyan "
    "level-crystal in its chest. It stands on a dais 9 m high; south of it lies its terrace field - 5 x 4 platforms "
    "15 m wide at three heights (0, 3 and 6 m: climbable steps). Attacks: a hammer blow along a line 30 m long (16 "
    "damage), sandstone blocks thrown onto the heroes (three markers, 12 damage) and, from phase 2, dangerous angles - "
    "four lines like spokes from the dais (14 damage, Distortion).",
    "Phases: False Staircase - every 7 s three raised platforms flicker violet (false steps) while the other raised ones "
    "glow steady cyan (true); after 2.2 s every false step strikes whoever stands on it: 14 unblockable damage and 40 "
    "Distortion buildup (a dodge at that moment avoids it). Terrace Fracture (below 66%) - every 6 s two false steps, "
    "and four platforms pulse amber and then rise or sink a level (3 m) after 1.6 s; a hero on top rides along, so the "
    "engagement range changes. True Path (below 33%) - the Architect is sealed; every 8 s one column of platforms glows "
    "steady cyan up to the dais (the true path) and two others flicker cyan (false paths); after 3 s the false paths "
    "strike, and a hero standing at the end of the true path (the platform next to the dais) opens the Architect for "
    "5 s. The truth always reads as the steady signal; sound cues are not in the prototype yet.",
]
RUSSIAN_ARCHITECT_STYLE = ("Многорукий строитель террас. Поднимает и опускает платформы, создаёт опасные углы и меняет "
                           "дистанцию.")
RUSSIAN_ARCHITECT_LAST = "Настоящий путь — уязвимость открывается после правильного чтения стабильной линии."
RUSSIAN_ARCHITECT = [
    "Архитектор Ложных Шагов, прототип: 700 здоровья, на 10% меньше урона, рост 10,9 м, тяжёлый строитель из песчаника "
    "с гребнем-угольником, две рабочие руки и ещё две пары, держащие блоки и светящийся мастерок; слабая точка — "
    "циановый кристалл-уровень в груди. Стоит на помосте высотой 9 м; к югу от него лежит его поле террас — 5 x 4 "
    "платформы шириной 15 м на трёх высотах (0, 3 и 6 м: ступени, на которые можно забраться). Атаки: удар молотом по "
    "линии длиной 30 м (16 урона), блоки песчаника, брошенные на героев (три метки, 12 урона), и со второй фазы "
    "опасные углы — четыре линии лучами от помоста (14 урона, Искажение).",
    "Фазы: Ложная лестница — каждые 7 с три поднятые платформы мерцают фиолетовым (ложные ступени), остальные поднятые "
    "ровно светятся циановым (настоящие); через 2,2 с каждая ложная ступень бьёт того, кто на ней стоит: 14 "
    "неблокируемого урона и 40 накопления Искажения (рывок в этот момент спасает). Разлом террас (ниже 66%) — каждые "
    "6 с две ложные ступени, а четыре платформы пульсируют янтарём и через 1,6 с поднимаются или опускаются на уровень "
    "(3 м); герой наверху едет вместе с платформой, поэтому меняется дистанция боя. Настоящий путь (ниже 33%) — "
    "Архитектор запечатан; каждые 8 с один столбец платформ ровно светится циановым до помоста (настоящий путь), два "
    "других мерцают циановым (ложные пути); через 3 с ложные пути бьют, а герой, стоящий в конце настоящего пути "
    "(на платформе у помоста), открывает Архитектора на 5 с. Правда всегда читается как ровный сигнал; звуковых "
    "сигналов в прототипе пока нет.",
]

ENGLISH_SAINT_STYLE = ("A hovering figure composed of several displaced silhouettes. Real attacks are hidden among false "
                       "projections.")
ENGLISH_SAINT_LAST = "Perspective Decomposition — the real attack is identified by sound, shadow, and the central lens."
ENGLISH_SAINT = [
    "Saint Parallax, prototype: 1400 health, 10% less damage, 10.5 m, a robed figure of pale silicon hovering over its "
    "thin legs, a faceless mirror hood and a broken halo of glass shards; weak point: the big central lens on its chest, "
    "which shines a cold light. It hovers on a ring 27 m in radius around the middle of its round hall together with its "
    "projections - displaced silhouettes of itself. Every attack the Saint starts, each projection starts too, from its "
    "own place; a projection has 1 health (any hit breaks it), casts no shadow and has no lit lens. On every shuffle the "
    "Saint and its projections trade places on the ring and broken projections come back. Attacks: a lens beam 48 m "
    "long (18 damage, Distortion), glass shards falling on the hero (three markers, 12 damage) and, from phase 2, a halo "
    "ring 12 m around itself (20 damage).",
    "Phases: One False Silhouette - one projection; its warnings are pale violet and flicker and deal nothing; shuffle "
    "every 12 s. Multiple Projections (below 66%) - three projections; their warnings are still pale, but they deal a "
    "quarter of the real damage (no effects), so they break the pace; shuffle every 9 s. Perspective Decomposition "
    "(below 33%) - four projections that look real (no violet tint, no flicker, real-looking warnings): only the shadow "
    "and the lit central lens tell the Saint; shuffle every 6 s. Sound cues are not in the prototype yet.",
]
RUSSIAN_SAINT_STYLE = "Парящая фигура из нескольких смещённых силуэтов. Настоящие атаки скрыты среди ложных проекций."
RUSSIAN_SAINT_LAST = "Разложение перспективы — настоящая атака определяется по звуку, тени и центральной линзе."
RUSSIAN_SAINT = [
    "Святой Параллакс, прототип: 1400 здоровья, на 10% меньше урона, рост 10,5 м, фигура в мантии из бледного кремния, "
    "парящая над тонкими ногами, безликий зеркальный капюшон и разбитый нимб из стеклянных осколков; слабая точка — "
    "большая центральная линза на груди, светящаяся холодным светом. Парит на кольце радиусом 27 м вокруг центра своего "
    "круглого зала вместе со своими проекциями — смещёнными силуэтами самого себя. Каждую атаку, которую начинает "
    "Святой, начинает и каждая проекция, со своего места; у проекции 1 здоровья (любой удар её разбивает), нет тени и "
    "горящей линзы. При каждой перетасовке Святой и проекции меняются местами на кольце, а разбитые проекции "
    "возвращаются. Атаки: луч линзы длиной 48 м (18 урона, Искажение), стеклянные осколки, падающие на героя (три "
    "метки, 12 урона), и со второй фазы кольцо нимба радиусом 12 м вокруг себя (20 урона).",
    "Фазы: Один ложный силуэт — одна проекция; её предупреждения бледно-фиолетовые, мерцают и не наносят урона; "
    "перетасовка каждые 12 с. Несколько проекций (ниже 66%) — три проекции; их предупреждения всё ещё бледные, но "
    "наносят четверть настоящего урона (без эффектов) и сбивают темп; перетасовка каждые 9 с. Разложение перспективы "
    "(ниже 33%) — четыре проекции, которые выглядят настоящими (без фиолетового оттенка, без мерцания, с настоящими на "
    "вид предупреждениями): Святого выдают только тень и горящая центральная линза; перетасовка каждые 6 с. Звуковых "
    "сигналов в прототипе пока нет.",
]


if __name__ == "__main__":
    for file_name, architect, saint in (
            ("Eng/Everlost_GDD_15-19_Eng.docx", (ENGLISH_ARCHITECT_LAST, ENGLISH_ARCHITECT, ENGLISH_ARCHITECT_STYLE),
             (ENGLISH_SAINT_LAST, ENGLISH_SAINT, ENGLISH_SAINT_STYLE)),
            ("Rus/Everlost_GDD_15-19_Rus.docx", (RUSSIAN_ARCHITECT_LAST, RUSSIAN_ARCHITECT, RUSSIAN_ARCHITECT_STYLE),
             (RUSSIAN_SAINT_LAST, RUSSIAN_SAINT, RUSSIAN_SAINT_STYLE))):
        document = GddDocument(os.path.join(DOCUMENTS, file_name.replace("/", "/Word/", 1)))
        for anchor, paragraphs, style in (architect, saint):
            # Plain paragraphs (styled like the boss description), right after the phase list.
            insert_chain(document, anchor, paragraphs, style)
        for change in document.save():
            print(file_name, "|", change[:90])
