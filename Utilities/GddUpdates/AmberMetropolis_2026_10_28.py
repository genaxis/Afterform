"""
GDD update of 2026-10-28, both languages (python -X utf8 Utilities/GddUpdates/AmberMetropolis_2026_10_28.py). Safe to run again.
- 14.12: prototype values of Shock (match Source/Everlost/Private/Characters/StatusEffectsComponent_AF.cpp);
- 15, Amber Metropolis: the prototype area L_AmberMetropolis and the prototypes of the common and elite enemies
  (match Utilities/CreateTestContent.py, create_amber_enemies and create_amber_map).
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from EditGdd import GddDocument  # noqa: E402
import ForgeRoster_2026_10_28 as Forge  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
# ---------- 14.12: Shock (after the prototype paragraph of Bleeding) ----------
ENGLISH_SHOCK = (
    "Shock, prototype values: it comes in jolts - every 2 s at tier I, every 1.5 s at tiers II and III - and during a "
    "jolt (0.15 / 0.25 s) no action can start; the screen edges flash blue-white so the blocked input reads as the "
    "effect, not as lag. From tier II every jolt has a 35% chance to interrupt a heavy attack or a drawn shot being "
    "prepared. Reaching tier III stuns for 1 s (bosses: only a 0.3 s stagger), then gives 3 s of immunity to another "
    "Shock stun (no stunlock) and makes ability cooldowns 30% longer for 10 s (the cap of cooldown penalties). Resource "
    "gain -10% at any tier. Durations 6 / 8 / 10 s follow the table; Shock deals no damage over time. Countermeasure: "
    "grounding rods drain 120 Shock buildup per second from everyone standing at them. Interactions: an interruption by "
    "Shock opens the wounds (one Bleeding tick, at most every 2 s) and pushes poison through the body (one Poison tick, "
    "at most every 3 s). Water and metal speeding up the buildup are not in the prototype yet.")
RUSSIAN_SHOCK = (
    "Шок, значения прототипа: действует разрядами - раз в 2 с на уровне I, раз в 1,5 с на уровнях II и III, и во время "
    "разряда (0,15 / 0,25 с) никакое действие не начинается; края экрана вспыхивают сине-белым, чтобы заблокированный "
    "ввод читался как эффект, а не как задержка. С уровня II каждый разряд с шансом 35% прерывает подготовку тяжёлой "
    "атаки или натянутый выстрел. Достижение уровня III оглушает на 1 с (боссы: только пошатывание на 0,3 с), затем даёт "
    "3 с иммунитета к повторному оглушению Шоком (без станлока) и удлиняет перезарядку способностей на 30% на 10 с "
    "(предел штрафа перезарядки). Получение ресурса -10% на любом уровне. Длительности 6 / 8 / 10 с - по таблице; "
    "периодического урона Шок не наносит. Контрмера: заземляющие стержни снимают 120 накопления Шока в секунду со всех, "
    "кто стоит у них. Взаимодействия: прерывание Шоком вскрывает раны (один тик Кровотечения, не чаще раза в 2 с) и "
    "разгоняет яд (один тик Отравления, не чаще раза в 3 с). Ускорение накопления водой и металлом в прототипе пока нет.")

# ---------- 15, Amber Metropolis: the prototype area (after the combat principle) ----------
ENGLISH_PRINCIPLE = ("Combat principle: the player must read signals, move between lines, and avoid remaining under the "
                     "control of the city system.")
ENGLISH_AREA = (
    "Prototype area (L_AmberMetropolis): a city plaza 210 x 210 m between amber blocks and graphite towers that give "
    "cover from the long lines, turquoise conductive veins on the floor, a live-wire puddle that builds up Shock and two "
    "grounding rods that drain it. The Glass-Line Sniper holds a perch 9 m high at the far end.")
RUSSIAN_PRINCIPLE = ("Боевой принцип: игрок должен читать сигналы, двигаться между линиями и не стоять под управлением "
                     "городской системы.")
RUSSIAN_AREA = (
    "Прототип области (L_AmberMetropolis): городская площадь 210 x 210 м среди янтарных блоков и графитовых башен, "
    "которые укрывают от длинных линий, бирюзовые проводящие жилы на полу, лужа под током, накапливающая Шок, и два "
    "заземляющих стержня, которые его снимают. Снайпер Стеклянной Линии держит позицию на площадке высотой 9 м в дальнем "
    "конце.")

# ---------- 15, Amber Metropolis: enemy prototypes (after each key-enemy line) ----------
ENEMIES = [
    ("Amber Bruiser — frontal pressure. Advances directly, performs a short charge, and strikes with its body.",
     "Amber Bruiser, prototype: 70 health, 6 m, very wide, an amber block across the shoulders; weak point: the glowing "
     "amber core in the chest. Charge: a line 12.6 m long (1.1 s warning), 12 damage, and the Bruiser rushes along it to "
     "the far end; up close a shoulder slam, 9 damage.",
     "Янтарный Громила — фронтальное давление. Идёт прямо вперёд, делает короткий рывок и удар корпусом.",
     "Янтарный Громила, прототип: 70 здоровья, рост 6 м, очень широкий, янтарный блок на плечах; слабая точка - светящееся "
     "янтарное ядро в груди. Рывок: линия 12,6 м (предупреждение 1,1 с), 12 урона, и Громила проносится по ней до конца; "
     "вблизи удар плечом, 9 урона."),
    ("Volt Spearman — ranged pressure. Charges a straight electrical line.",
     "Volt Spearman, prototype: 40 health, 7.5 m, thin, a spear-antenna with a glowing tip; weak point: the capacitor coil "
     "in the chest. It keeps about 30 m away and charges a straight line 39 m long (1.4 s warning): 9 damage and Shock.",
     "Вольтовый Копейщик — дистанционное давление. Заряжает прямую электрическую линию.",
     "Вольтовый Копейщик, прототип: 40 здоровья, рост 7,5 м, тонкий, копьё-антенна со светящимся наконечником; слабая "
     "точка - катушка конденсатора в груди. Держится примерно в 30 м и заряжает прямую линию длиной 39 м (предупреждение "
     "1,4 с): 9 урона и Шок."),
    ("Signal Moth — support. Marks the player and increases ranged enemies' accuracy.",
     "Signal Moth, prototype: 25 health, a small body hanging 2 m in the air on glass wings with lit screen pixels; weak "
     "point: the screen core of its body. A scan beam 30 m long (1 s warning, 3 damage) signals the hero for 6 s "
     "(SIGNALED in the HUD): shots lead a signaled hero and ranged windups are 25% shorter. A dodge slips out of the beam.",
     "Сигнальная Моль — поддержка. Отмечает игрока и повышает точность стрелков.",
     "Сигнальная Моль, прототип: 25 здоровья, маленькое тело висит в 2 м над землёй на стеклянных крыльях со светящимися "
     "пикселями экранов; слабая точка - экранное ядро тела. Луч сканирования длиной 30 м (предупреждение 1 с, 3 урона) "
     "отмечает героя на 6 с (в HUD: SIGNALED): выстрелы бьют с упреждением, а подготовка дальних атак короче на 25%. "
     "Уклонение выводит из луча."),
    ("Street Spark Hound — status threat. Closes distance quickly and builds Shock.",
     "Street Spark Hound, prototype: 30 health, a low four-legged form 3.2 m high, the fastest enemy of the area; weak "
     "point: the spark battery on its back. A quick bite (0.5 s warning): 6 damage and Shock.",
     "Уличная Искровая Гончая — статусная угроза. Быстро сближается и накапливает Шок.",
     "Уличная Искровая Гончая, прототип: 30 здоровья, низкая четвероногая форма высотой 3,2 м, самый быстрый враг области; "
     "слабая точка - искровая батарея на спине. Быстрый укус (предупреждение 0,5 с): 6 урона и Шок."),
    ("Terminal Warden — space control. Places terminals that create dangerous electrical lines between them.",
     "Terminal Warden, prototype: elite, 180 health, 15% less damage (shield), 7.8 m, a bronze shield slab and a screen "
     "instead of a face (the weak point). Up close a shield bash, 15 damage. From range it raises two terminals - one under "
     "the hero, one 8-13 m beside it - linked by a glowing cable; every few seconds the current runs between them "
     "(1.3 s warning): 10 damage and Shock. A terminal has 30 health, at most four stand at once, they shut down after "
     "18 s or when the Warden dies.",
     "Страж Терминалов — контроль пространства. Ставит терминалы, между которыми появляются опасные электрические линии.",
     "Страж Терминалов, прототип: элита, 180 здоровья, на 15% меньше урона (щит), рост 7,8 м, бронзовая плита щита и экран "
     "вместо лица (слабая точка). Вблизи удар щитом, 15 урона. На дистанции поднимает два терминала - один под героем, "
     "второй в 8-13 м рядом, - связанных светящимся кабелем; каждые несколько секунд между ними проходит ток "
     "(предупреждение 1,3 с): 10 урона и Шок. У терминала 30 здоровья, одновременно стоят не больше четырёх, они "
     "отключаются через 18 с или со смертью Стража."),
    ("Glass-Line Sniper — elite ranged pressure. Aims for a long time, but its shot pierces cover along a thin line.",
     "Glass-Line Sniper, prototype: elite, 120 health, 9.6 m, a rail rifle and one big turquoise lens on the head (the weak "
     "point); it holds its perch and only turns. Shot: a line 0.9 m wide and 66 m long that passes through cover; for "
     "1.8 s it follows the target, then it locks for 0.8 s - the moment to step out; 24 damage and Shock. A rifle-butt "
     "sweep around it, 10 damage, punishes heroes who climb up to it.",
     "Снайпер Стеклянной Линии — элитное дальнее давление. Долго целится, но выстрел пробивает укрытие тонкой линией.",
     "Снайпер Стеклянной Линии, прототип: элита, 120 здоровья, рост 9,6 м, рельсовая винтовка и одна большая бирюзовая "
     "линза на голове (слабая точка); держит свою позицию и только поворачивается. Выстрел: линия шириной 0,9 м и длиной "
     "66 м, проходящая сквозь укрытия; 1,8 с она следует за целью, затем фиксируется на 0,8 с - момент, чтобы шагнуть в "
     "сторону; 24 урона и Шок. Удар прикладом вокруг себя, 10 урона, наказывает героев, забравшихся к нему."),
]


if __name__ == "__main__":
    english_15 = [(ENGLISH_PRINCIPLE, ENGLISH_AREA)] + [(anchor, text) for anchor, text, _, _ in ENEMIES]
    russian_15 = [(RUSSIAN_PRINCIPLE, RUSSIAN_AREA)] + [(anchor, text) for _, _, anchor, text in ENEMIES]
    edits = (
        ("Eng/Everlost_GDD_10-14_Eng.docx", [(Forge.ENGLISH_BLEEDING, ENGLISH_SHOCK)]),
        ("Rus/Everlost_GDD_10-14_Rus.docx", [(Forge.RUSSIAN_BLEEDING, RUSSIAN_SHOCK)]),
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
