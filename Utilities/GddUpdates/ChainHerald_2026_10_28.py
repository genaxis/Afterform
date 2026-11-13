"""
GDD update of 2026-10-28: prototype of the Forge elite Chain Herald (section 15, Forge of Celestial Chains), both languages
(python -X utf8 Utilities/GddUpdates/ChainHerald_2026_10_28.py). Safe to run again.
The numbers match Utilities/CreateTestContent.py (DA_EnemyChainHerald) and the old DTELEnemyData row ELITE_001.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditGdd import GddDocument  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
ENGLISH_ANCHOR = "Chain Herald — elite control. Performs a circular sweep and places markers on the ground."
ENGLISH_TEXT = (
    "Chain Herald, prototype: 150 health, 7.8 m tall, with a gold crown, a gold-framed nameplate and wider bars, so the elite "
    "reads without text. Chain sweep: a full circle around the Herald (radius 7.8 m, 1.2 s warning), 18 damage and Weakening. "
    "Ground markers: three circles (radius 3.3 m), one under the hero and two around them, striking 1.5 s later for 12 damage "
    "and Burning; stepping out of the circle avoids the strike. The Herald alternates the two attacks: markers from range, "
    "the sweep up close. Weak point: the glowing lock-seal on the chest.")

RUSSIAN_ANCHOR = "Цепной Вестник — элитный контроль. Делает круговой взмах и ставит маркеры на земле."
RUSSIAN_TEXT = (
    "Цепной Вестник, прототип: 150 здоровья, рост 7,8 м, золотая корона, табличка с именем в золотой рамке и более широкие "
    "полосы — элиту видно без текста. Круговой взмах цепью: полный круг вокруг Вестника (радиус 7,8 м, предупреждение 1,2 с), "
    "18 урона и Ослабление. Маркеры на земле: три круга (радиус 3,3 м), один под героем и два рядом, удар через 1,5 с — "
    "12 урона и Горение; выйти из круга значит избежать удара. Вестник чередует атаки: маркеры издалека, взмах вблизи. "
    "Слабая точка — светящаяся печать-замок на груди.")


if __name__ == "__main__":
    for file_name, anchor, text in (("Eng/Everlost_GDD_15-19_Eng.docx", ENGLISH_ANCHOR, ENGLISH_TEXT),
                                    ("Rus/Everlost_GDD_15-19_Rus.docx", RUSSIAN_ANCHOR, RUSSIAN_TEXT)):
        document = GddDocument(os.path.join(DOCUMENTS, file_name.replace("/", "/Word/", 1)))
        document.insert_after(anchor, text)
        for change in document.save():
            print(file_name, "|", change[:90])
