"""
GDD update of 2026-10-28, both languages (python -X utf8 Utilities/GddUpdates/SiliconTerraces_2026_10_28.py). Safe to run again.
- 14.12: prototype values of Distortion (match Source/Everlost/Private/Characters/StatusEffectsComponent_AF.cpp, the dodge in
  AbilityMovement_AF.cpp and the delayed presses in AbilitySystemComponent_AF.cpp);
- 15, Silicon Terraces: the prototype area L_SiliconTerraces and the prototypes of the common and elite enemies
  (match Utilities/CreateTestContent.py, create_silicon_enemies and create_silicon_map). My interpretation of GDD 15.9.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from EditGdd import GddDocument  # noqa: E402
import AmberMetropolis_2026_10_28 as Amber  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
# ---------- 14.12: Distortion (after the prototype paragraph of Shock) ----------
ENGLISH_DISTORTION = (
    "Distortion, prototype values: no damage over time; durations 6 / 8 / 10 s. Every dodge veers off the chosen "
    "direction - 20 degrees at tier I, 30 at tier II, 45 at tier III - to the right, or to the left if there is no ground "
    "where the veered dodge would end; without ground there either the dodge keeps its direction (a distorted dodge never "
    "throws the hero into a pit). From tier II ability presses start late: 0.2 s at tier II, 0.35 s at tier III (the press "
    "is heard, the action waits). Perception: the screen edges stutter in mirage violet with shifted slices; at tier III "
    "enemy plates drift away from their bodies. Bosses take half the buildup. Countermeasures: a rift stabilizer drains "
    "120 Distortion buildup per second from everyone standing at it; leaving the mirage zone lets it fade. Distortion "
    "stays rare: on the Silicon Terraces only the Silicon Leaper, the Cartographer of Mirages and mirage fields apply it.")
RUSSIAN_DISTORTION = (
    "Искажение, значения прототипа: периодического урона нет; длительности 6 / 8 / 10 с. Каждый рывок уходит в сторону "
    "от выбранного направления - на 20 градусов на уровне I, на 30 на уровне II, на 45 на уровне III - вправо, а если там, "
    "где закончится смещённый рывок, нет земли, то влево; если земли нет и там, рывок сохраняет направление (искажённый "
    "рывок никогда не бросает героя в пропасть). С уровня II нажатия способностей срабатывают с задержкой: 0,2 с на "
    "уровне II, 0,35 с на уровне III (нажатие принято, действие ждёт). Восприятие: края экрана дрожат фиолетовым цветом "
    "миража со смещёнными полосами; на уровне III таблички врагов смещаются от их тел. Боссы получают половину "
    "накопления. Контрмеры: стабилизатор разлома снимает 120 накопления Искажения в секунду со всех, кто стоит у него; "
    "выход из зоны миража даёт ему угаснуть. Искажение остаётся редким: на Кремниевых Террасах его накладывают только "
    "Кремниевый Прыгун, Картограф Миражей и поля миражей.")

# ---------- 15, Silicon Terraces: the prototype area (after the combat principle) ----------
ENGLISH_PRINCIPLE = ("Combat principle: the player must distinguish real threats from false silhouettes and maintain "
                     "orientation across multi-level terrain.")
ENGLISH_AREA = (
    "Prototype area (L_SiliconTerraces): three terraces 210 m wide stepping up to the north - the sand floor, a middle "
    "terrace 6 m higher and an upper terrace 12 m higher, joined by ramps; their faces are cover from the level needles "
    "of the Needlecasters. Glass plates and prism pillars with mirage-violet tips, a mirage field that builds up "
    "Distortion and two rift stabilizers (white-cyan crystal posts) that drain it.")
RUSSIAN_PRINCIPLE = ("Боевой принцип: игрок должен отличать настоящие угрозы от ложных силуэтов и сохранять ориентацию "
                     "на многоуровневой местности.")
RUSSIAN_AREA = (
    "Прототип области (L_SiliconTerraces): три террасы шириной 210 м, поднимающиеся к северу, - песчаный пол, средняя "
    "терраса на 6 м выше и верхняя на 12 м выше, соединённые пандусами; их стенки укрывают от горизонтальных игл "
    "Игломётов. Стеклянные пластины и призматические столбы с фиолетовыми вершинами, поле миража, накапливающее "
    "Искажение, и два стабилизатора разлома (бело-циановые кристаллические столбы), которые его снимают.")

# ---------- 15, Silicon Terraces: enemy prototypes (after each key-enemy line) ----------
ENEMIES = [
    ("Prismatic Walker — frontal pressure with a false silhouette.",
     "Prismatic Walker, prototype: 60 health, 6 m, an angular sandstone body with glass facets and prism blades on the "
     "forearms; weak point: the cyan core inside its glass pyramid head. It approaches in a zigzag; a prism sweep in "
     "front (radius 3.6 m, 0.9 s warning), 11 damage. Every 3 s of a fight it leaves a false silhouette where it stood "
     "(5 s, at most two): the same body, washed out in violet and flickering; its warnings are pale violet and flicker "
     "and deal nothing, and any hit shatters it. The real warning is always the cleaner one.",
     "Призматический Ходок — фронтальное давление с ложным силуэтом.",
     "Призматический Ходок, прототип: 60 здоровья, рост 6 м, угловатое тело из песчаника со стеклянными гранями и "
     "призматическими лезвиями на предплечьях; слабая точка - циановое ядро внутри стеклянной головы-пирамиды. Подходит "
     "зигзагом; удар призмой перед собой (радиус 3,6 м, предупреждение 0,9 с), 11 урона. Каждые 3 с боя оставляет на месте, "
     "где стоял, ложный силуэт (5 с, не больше двух): то же тело, выцветшее в фиолетовый и мерцающее; его предупреждения "
     "бледно-фиолетовые и мерцают, урона не наносят, а любой удар разбивает силуэт. Настоящее предупреждение всегда "
     "чище."),
    ("Terrace Needlecaster — ranged pressure. Fires straight-line volleys and forces the player to change elevation.",
     "Terrace Needlecaster, prototype: 40 health, 7.8 m, more than half of it stilt legs, a launcher tube in the hand; "
     "weak point: the glass magazine of lit needles on the chest. It keeps about 33 m away and fires a volley of three "
     "needles 0.25 s apart along one line 42 m long (1.1 s warning): 5 damage and Shock each. The needles fly level from "
     "its chest, so a hero on another terrace is above or below them and the terrace faces stop them.",
     "Террасный Игломёт — дальнее давление. Стреляет сериями по прямой и заставляет менять высоту.",
     "Террасный Игломёт, прототип: 40 здоровья, рост 7,8 м, больше половины - ноги-ходули, в руке трубка-пускатель; "
     "слабая точка - стеклянный магазин светящихся игл на груди. Держится примерно в 33 м и выпускает серию из трёх игл "
     "с интервалом 0,25 с по одной линии длиной 42 м (предупреждение 1,1 с): 5 урона и Шок каждая. Иглы летят "
     "горизонтально от его груди, поэтому герой на другой террасе оказывается выше или ниже них, а стенки террас их "
     "останавливают."),
    ("Mirror Seed — support. Creates a weak copy of the nearest enemy.",
     "Mirror Seed, prototype: 25 health, 3.9 m, an octahedron of mirror glass on short legs; weak point: the violet core. "
     "It keeps away from the heroes; every 7 s its crystal flashes (1.2 s) and a glassy copy of the nearest ally rises "
     "beside that ally: 35% of its health, half its damage, 15 s, at most two at once (MIRROR in its name). A Seed is not "
     "copied, and the copies break when the Seed dies.",
     "Зеркальное Семя — поддержка. Создаёт слабую копию ближайшего врага.",
     "Зеркальное Семя, прототип: 25 здоровья, рост 3,9 м, октаэдр зеркального стекла на коротких ногах; слабая точка - "
     "фиолетовое ядро. Держится подальше от героев; каждые 7 с его кристалл вспыхивает (1,2 с), и рядом с ближайшим "
     "союзником встаёт его стеклянная копия: 35% здоровья, половина урона, 15 с, одновременно не больше двух (в имени - "
     "MIRROR). Семя не копируется, а копии разбиваются со смертью Семени."),
    ("Silicon Leaper — status threat. Applies minor Distortion with its leap.",
     "Silicon Leaper, prototype: 30 health, a flat four-legged form 2.6 m high with a broad back plate; weak point: the "
     "lit seams of its back. A landing marker (radius 3.3 m) appears under the hero; the Leaper takes off 0.5 s before it "
     "fills and lands on it: 7 damage and 40 Distortion buildup (three landings for tier I).",
     "Кремниевый Прыгун — статусная угроза. Прыжком накладывает слабое Искажение.",
     "Кремниевый Прыгун, прототип: 30 здоровья, плоская четвероногая форма высотой 2,6 м с широкой спинной плитой; слабая "
     "точка - светящиеся швы на спине. Под героем появляется метка приземления (радиус 3,3 м); Прыгун взлетает за 0,5 с "
     "до её заполнения и приземляется на неё: 7 урона и 40 накопления Искажения (три приземления до уровня I)."),
    ("Cartographer of Mirages — space control. Draws false safe zones and real traps.",
     "Cartographer of Mirages, prototype: elite, 150 health, 10% less damage, 8.9 m, a long robe, a hooded head with one "
     "cyan lens (the weak point) and a holographic map of terraces on its back. Mirage map: a field 27 m in radius on the "
     "hero (2.2 s warning) with two safe islands 6.6 m in radius - one true (a steady cyan ring), one false (a flickering "
     "ring); everyone in the field outside the true island takes 14 damage and 70 Distortion buildup. Real traps: two "
     "markers (1.4 s, 6 damage) that leave mirage zones (4.8 m, 8 s, Distortion).",
     "Картограф Миражей — контроль пространства. Рисует ложные безопасные зоны и настоящие ловушки.",
     "Картограф Миражей, прототип: элита, 150 здоровья, на 10% меньше урона, рост 8,9 м, длинная мантия, голова под "
     "капюшоном с одной циановой линзой (слабая точка) и голографическая карта террас на спине. Карта миражей: поле "
     "радиусом 27 м на герое (предупреждение 2,2 с) с двумя безопасными островками радиусом 6,6 м - один настоящий "
     "(ровное циановое кольцо), другой ложный (мерцающее кольцо); все в поле вне настоящего островка получают 14 урона и "
     "70 накопления Искажения. Настоящие ловушки: две метки (1,4 с, 6 урона), оставляющие зоны миража (4,8 м, 8 с, "
     "Искажение)."),
    ("Obsidian Refractor — frontal pressure plus a ranged response. Reflects some ranged attacks and redirects them from "
     "the side.",
     "Obsidian Refractor, prototype: elite, 200 health, 15% less damage, 7.5 m, a massive obsidian body with a tall faceted "
     "glass shield; weak point: the violet crystals on its back (flank it). Up close a shield bash along a line 9 m long "
     "(1.2 s warning), 16 damage. Hero shots that hit the front of the shield (140 degrees) are caught instead of dealing "
     "damage, up to three (REFRACTED in the HUD); then a line 42 m long comes from a point 21 m to the side of the hero "
     "and runs across it (1.3 s warning): 8 damage per caught shot and Shock. Melee hits and shots into its flank or back "
     "are not caught.",
     "Обсидиановый Рефрактор — фронт + дальний ответ. Отражает часть дальних атак и заводит их сбоку.",
     "Обсидиановый Рефрактор, прототип: элита, 200 здоровья, на 15% меньше урона, рост 7,5 м, массивное обсидиановое тело "
     "с высоким гранёным стеклянным щитом; слабая точка - фиолетовые кристаллы на спине (заходите с фланга). Вблизи удар "
     "щитом по линии длиной 9 м (предупреждение 1,2 с), 16 урона. Выстрелы героев, попавшие во фронт щита (140 градусов), "
     "ловятся вместо урона, до трёх (в HUD: REFRACTED); затем линия длиной 42 м приходит из точки в 21 м сбоку от героя и "
     "проходит через него (предупреждение 1,3 с): 8 урона за каждый пойманный выстрел и Шок. Удары вблизи и выстрелы во "
     "фланг или в спину не ловятся."),
]


if __name__ == "__main__":
    english_15 = [(ENGLISH_PRINCIPLE, ENGLISH_AREA)] + [(anchor, text) for anchor, text, _, _ in ENEMIES]
    russian_15 = [(RUSSIAN_PRINCIPLE, RUSSIAN_AREA)] + [(anchor, text) for _, _, anchor, text in ENEMIES]
    edits = (
        ("Eng/Everlost_GDD_10-14_Eng.docx", [(Amber.ENGLISH_SHOCK, ENGLISH_DISTORTION)]),
        ("Rus/Everlost_GDD_10-14_Rus.docx", [(Amber.RUSSIAN_SHOCK, RUSSIAN_DISTORTION)]),
        ("Eng/Everlost_GDD_15-19_Eng.docx", english_15),
        ("Rus/Everlost_GDD_15-19_Rus.docx", russian_15),
    )
    for file_name, pairs in edits:
        document = GddDocument(os.path.join(DOCUMENTS, file_name.replace("/", "/Word/", 1)))
        for anchor, text in pairs:
            # Each new paragraph is styled like its anchor (as the earlier prototype paragraphs).
            document.insert_after(anchor, text)
        for change in document.save():
            print(file_name, "|", change[:90])
