"""
GDD update of 2026-10-28: prototype of the dimension boss Talos Varlo (section 15), both languages
(python -X utf8 Utilities/GddUpdates/TalosVarlo_2026_10_28.py). Safe to run again.
The numbers match Utilities/CreateTestContent.py (DA_EnemyTalosVarlo).
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditGdd import GddDocument  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
ENGLISH_ANCHOR = "Overheated Armor — weak points open after the furnaces on its body overheat."
ENGLISH_STYLE = "A gigantic suit of smith's armor with chains instead of muscles. Alternates heavy strikes, fire zones, and chain grabs."
ENGLISH_TEXT = (
    "Talos Varlo, prototype: 14.6 m, 1200 health, a forge hammer that continues his right arm; he walks slowly toward the "
    "hero (his own round arena, 66 m). Weak point: the furnace in the chest. Forge Hammer (100–65% health): a hammer blow "
    "along a line in front of him (1.8 s warning, 34 damage, Burning) and a forge slam (circle in front, 2 s warning) that "
    "leaves fire on the ground for 8 s; both are followed by a long recovery. Chain Grip (65–35%): a chain lashes 30 m "
    "along a line at the hero and yanks whoever it catches to Talos (a dodge escapes it); three radial chain lines leave "
    "burning lines on the ground for 7 s; the hammer blow continues. Overheated Armor (35–0%): the armor stops 65% of the "
    "damage and the furnace is closed; every strike Talos makes heats his furnaces by a third, and after three strikes "
    "they overheat: for 5 s the armor is off, the furnace weak point is open and shown to the whole team, and Talos stands "
    "still. The boss bar shows the furnace heat.")

RUSSIAN_ANCHOR = "Перегретая броня — слабые места открываются после перегрева печей на теле."
RUSSIAN_STYLE = "Гигантская броня кузнеца с цепями вместо мышц. Чередует тяжёлые удары, огненные зоны и цепные захваты."
RUSSIAN_TEXT = (
    "Талос Варло, прототип: рост 14,6 м, 1200 здоровья, кузнечный молот продолжает его правую руку; медленно идёт к герою "
    "(своя круглая арена 66 м). Слабая точка — печь в груди. Кузнечный молот (100–65% здоровья): удар молотом по линии "
    "перед собой (предупреждение 1,8 с, 34 урона, Горение) и удар по наковальне-земле (круг перед собой, предупреждение 2 с), "
    "после которого 8 с горит огонь; после обоих — долгое окно восстановления. Цепная хватка (65–35%): цепь бьёт на 30 м "
    "по линии в героя и подтягивает пойманного к Талосу (уклонение спасает); три цепные линии-спицы оставляют на 7 с "
    "горящие полосы; удар молотом остаётся. Перегретая броня (35–0%): броня гасит 65% урона, печь закрыта; каждый удар "
    "Талоса нагревает печи на треть, после трёх ударов они перегреваются: на 5 с брони нет, слабая точка-печь открыта "
    "и видна всей команде, Талос стоит. Нагрев печей виден на полосе босса.")


if __name__ == "__main__":
    for file_name, anchor, style, text in (("Eng/Everlost_GDD_15-19_Eng.docx", ENGLISH_ANCHOR, ENGLISH_STYLE, ENGLISH_TEXT),
                                           ("Rus/Everlost_GDD_15-19_Rus.docx", RUSSIAN_ANCHOR, RUSSIAN_STYLE, RUSSIAN_TEXT)):
        document = GddDocument(os.path.join(DOCUMENTS, file_name.replace("/", "/Word/", 1)))
        document.insert_after(anchor, text, like_text=style)
        for change in document.save():
            print(file_name, "|", change[:90])
