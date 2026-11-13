"""
GDD update of 2026-10-28, both languages (python -X utf8 Utilities/GddUpdates/MetropolisBosses_2026_10_28.py). Safe to run again.
15, Amber Metropolis: prototypes of the mini-boss Conductor of the Thirteenth Line (signal lanes, ASignalLanes_AF) and of
the boss Mother Traffic Core (traffic signals, AEnemyCharacter_AF::AdvanceSignal) - my interpretation of GDD 15.9, numbers
as in Utilities/CreateTestContent.py (create_conductor, create_traffic_core).
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditGdd import GddDocument  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
ENGLISH_CONDUCTOR_STYLE = ("Controls the electrical routes of the combat area and changes which sections are safe. Its purpose "
                           "is to test whether the player understands the Metropolis's signals.")
ENGLISH_CONDUCTOR_LAST = ("Line Fault — some signals become false, but the real dangerous route remains readable through "
                          "enhanced visual effects and sound.")
ENGLISH_CONDUCTOR = [
    "Conductor of the Thirteenth Line, prototype: 650 health, 10.8 m, a figure in a long coat and a conductor's cap with "
    "cables instead of arms; weak point: the route lantern on its chest. It stands at the north end of a street "
    "(108 x 108 m) covered by 8 signal lanes, so every approach crosses them. A schedule: some lanes light amber and "
    "both their end posts burn (2 s warning), then they go live - electric turquoise, 10 damage per second and Shock "
    "(70 buildup per second) to a hero standing in one; the other lanes are safe. Attacks: a cable lash along a line "
    "(27 m, 16 damage, Shock) and baton markers under the heroes (12 damage, Shock).",
    "Phases: Route Marking - 3 of 8 lanes per schedule (6.5 s); Schedule Change (below 66%) - 4 lanes, and every next "
    "schedule is the opposite of the last (the safe lanes go live, the live ones become safe); Line Fault (below 33%) - "
    "3 real lanes and 2 false signals: a false lane flickers dimly with dark posts and never goes live; radial route "
    "lines join the attacks. Sound cues are not in the prototype yet - the real warning is read by its steady pulse "
    "and lit posts.",
]
RUSSIAN_CONDUCTOR_STYLE = ("Управляет электрическими путями боевой зоны и меняет безопасные участки. Его задача — проверить, "
                           "понимает ли игрок сигналы Метрополиса.")
RUSSIAN_CONDUCTOR_LAST = ("Сбой линии — часть сигналов становится ложной, но настоящий опасный путь всё равно читается по "
                          "усиленным визуальным эффектам и звуку.")
RUSSIAN_CONDUCTOR = [
    "Кондуктор Тринадцатой Линии, прототип: 650 здоровья, рост 10,8 м, фигура в длинной шинели и фуражке кондуктора с "
    "кабелями вместо рук; слабая точка — фонарь маршрута на груди. Стоит в северном конце улицы (108 x 108 м), покрытой "
    "8 сигнальными полосами, — любой подход идёт через них. Расписание: часть полос загорается янтарём, и оба их "
    "концевых столба светятся (предупреждение 2 с), затем полосы оживают — электрическая бирюза, 10 урона в секунду и "
    "Шок (70 накопления в секунду) герою, стоящему на такой полосе; остальные безопасны. Атаки: удар кабелем по линии "
    "(27 м, 16 урона, Шок) и метки жезла под героями (12 урона, Шок).",
    "Фазы: Разметка путей — 3 полосы из 8 за расписание (6,5 с); Смена расписания (ниже 66%) — 4 полосы, и каждое "
    "следующее расписание противоположно прошлому (безопасные полосы оживают, живые становятся безопасными); Сбой "
    "линии (ниже 33%) — 3 настоящие полосы и 2 ложных сигнала: ложная полоса тускло мерцает при тёмных столбах и "
    "никогда не оживает; к атакам добавляются радиальные линии маршрутов. Звуковых сигналов в прототипе пока нет — "
    "настоящее предупреждение читается по ровной пульсации и горящим столбам.",
]

ENGLISH_CORE_STYLE = "A colossal hovering city node with traffic-light segments. The boss switches the arena between modes:"
ENGLISH_CORE_LAST = "Network Overload — core segments become vulnerable only after the mode is completed correctly."
ENGLISH_CORE = [
    "Mother Traffic Core, prototype: 1300 health, 10% less damage, an octagonal node 9 m tall hanging 9 m above a round "
    "intersection (66 m across, ringed by traffic-light poles), its cables dangling; a big signal lamp above it and the "
    "boss bar show the lit signal, and the signal is announced. Weak point: the turquoise core between the lenses. "
    "Red (9 s): a hero who runs, sprints or dashes takes 6 damage and Shock twice a second - walk (N); the core drops "
    "stop markers under the heroes (2 s warning, 18 damage) that must be walked out of. Yellow: five targeting lines "
    "from the core (16 damage, Shock) and reticles under the heroes. Green: the heroes run 30% faster, the core calls "
    "two Street Spark Hounds and fires a fast headlight line (20 damage).",
    "Phases: Learning the Signals - one signal at a time, in the order red, yellow, green; Intersection (below 66%) - "
    "two signals at once (red + yellow, yellow + green, green + red, 10 s each); Network Overload (below 33%) - the "
    "core is sealed (cannot be hurt) and the signals come one at a time in a random order; a signal completed cleanly "
    "- nobody ran under red, nobody was hit by a yellow line, both hounds of green destroyed - opens the core for 6 s "
    "(Open, weak point shown to all).",
]
RUSSIAN_CORE_STYLE = "Огромный парящий городской узел с сегментами светофора. Босс переключает режимы арены:"
RUSSIAN_CORE_LAST = "Перегрузка сети — сегменты ядра становятся уязвимы только после правильного прохождения режима."
RUSSIAN_CORE = [
    "Материнское Ядро Трафика, прототип: 1300 здоровья, на 10% меньше урона, восьмигранный узел высотой 9 м висит в "
    "9 м над круглым перекрёстком (66 м, по краю светофорные столбы), вниз свисают кабели; горящий сигнал показывают "
    "большая сигнальная линза над узлом и полоса босса, сигнал объявляется. Слабая точка — бирюзовое ядро между "
    "линзами. Красный (9 с): герой, который бежит, ускоряется или делает рывок, дважды в секунду получает 6 урона и "
    "Шок — идти шагом (N); ядро ставит под героями метки остановки (предупреждение 2 с, 18 урона), из которых надо "
    "выйти шагом. Жёлтый: пять прицельных линий от ядра (16 урона, Шок) и прицелы под героями. Зелёный: герои бегут "
    "на 30% быстрее, ядро вызывает двух Уличных Искровых Гончих и бьёт быстрой линией фар (20 урона).",
    "Фазы: Обучение сигналам — по одному сигналу в порядке красный, жёлтый, зелёный; Перекрёсток (ниже 66%) — два "
    "сигнала сразу (красный + жёлтый, жёлтый + зелёный, зелёный + красный, по 10 с); Перегрузка сети (ниже 33%) — ядро "
    "запечатано (неуязвимо), сигналы идут по одному в случайном порядке; сигнал, пройденный чисто — никто не бежал "
    "под красным, никого не задела жёлтая линия, обе гончие зелёного уничтожены, — открывает ядро на 6 с (Открыт, "
    "слабая точка видна всем).",
]


def insert_chain(document, anchor, paragraphs, like_text):
    """Inserts the paragraphs one after another below the anchor, styled like like_text."""
    previous = anchor
    for text in paragraphs:
        document.insert_after(previous, text, like_text=like_text)
        previous = text


if __name__ == "__main__":
    for file_name, conductor, core in (
            ("Eng/Everlost_GDD_15-19_Eng.docx", (ENGLISH_CONDUCTOR_LAST, ENGLISH_CONDUCTOR, ENGLISH_CONDUCTOR_STYLE),
             (ENGLISH_CORE_LAST, ENGLISH_CORE, ENGLISH_CORE_STYLE)),
            ("Rus/Everlost_GDD_15-19_Rus.docx", (RUSSIAN_CONDUCTOR_LAST, RUSSIAN_CONDUCTOR, RUSSIAN_CONDUCTOR_STYLE),
             (RUSSIAN_CORE_LAST, RUSSIAN_CORE, RUSSIAN_CORE_STYLE))):
        document = GddDocument(os.path.join(DOCUMENTS, file_name.replace("/", "/Word/", 1)))
        for anchor, paragraphs, style in (conductor, core):
            # Plain paragraphs (styled like the boss description), right after the phase list.
            insert_chain(document, anchor, paragraphs, style)
        for change in document.save():
            print(file_name, "|", change[:90])
