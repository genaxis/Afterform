"""
GDD update of 2026-11-09, third round, both languages (python -X utf8 Utilities/GddUpdates/AbyssField_2026_11_09.py). Safe to run
again. The owner's picture of the Abyss: a field of stone blocks of different heights packed edge to edge, walked from top to
top, with many portals of every kind standing on blocks of their own.
"""

import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditGdd import GddDocument  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(HERE)), "Documents")
# The texts of the second round of the same day, replaced here.
SECOND = open(os.path.join(HERE, "AbyssDark_2026_11_09.py"), encoding="utf-8").read()
OLD = {name: re.search(r'^%s = "(.*)"$' % name, SECOND, re.MULTILINE).group(1) for name in ("ENG_ABYSS", "ENG_LOOK", "RUS_ABYSS", "RUS_LOOK")}

ENG_ABYSS = "Prototype: the map L_Abyss. Heroes fall 300 m in about 8 seconds with full steering while the field of the Abyss rises under them from the seed, then the portals open. The fall goes on from the jump at the Edge without a cut: the view sinks into the dark of the void for a moment, the hero arrives already falling and the dark clears. The Abyss is a field of stone blocks 5-15 m wide packed edge to edge, about 640 m across, its tops at different heights (gentle hills and valleys, a few holes into the dark): heroes walk, jump and climb from top to top. Every block can be reached from the landing block and back, never more than 3.5 m up from the block before it. 11-15 portals of every kind stand on blocks of their own, 60-290 m from the landing and at least 50 m apart. A hero who falls into a hole drops about 200 m before the void sets them back on the last ground. Portals are about 14 m across; the color of their world fills them in their own shape. Numbers: Afterform_GameData, sheet PORTAL DATA."
ENG_LOOK = "The look of the Abyss (2026-11-09, the owner's reference picture): cold grey concrete blocks under a hard light from above, their sides in shadow, the void black. The landing block (35 m) and the portal bases (15 m) are a lighter stone, so the places that matter read at a glance. The same blocks go on beyond the field to the horizon. The only strong colors are the portals of the three worlds. A portal the team has gone through breaks: pieces of its outline are gone, the rest hang askew or lie at its foot, its light dies."
RUS_ABYSS = "Прототип: карта L_Abyss. Герои падают 300 м примерно за 8 секунд с полным управлением, пока поле Бездны поднимается под ними по сиду; затем открываются порталы. Падение продолжается от прыжка с Края без обрыва: взгляд на мгновение тонет во тьме пустоты, герой прибывает уже в падении, и тьма рассеивается. Бездна — поле каменных блоков шириной 5–15 м, стоящих вплотную, около 640 м в поперечнике; их верхушки на разной высоте (пологие холмы и низины, редкие провалы во тьму): герои ходят, прыгают и забираются с верхушки на верхушку. До каждого блока можно дойти от посадочного и вернуться, никогда не поднимаясь больше чем на 3,5 м от предыдущего. 11–15 порталов всех видов стоят на своих блоках, в 60–290 м от посадки и не ближе 50 м друг к другу. Герой, упавший в провал, пролетает около 200 м, прежде чем пустота вернёт его на последнюю опору. Порталы около 14 м в поперечнике; цвет их мира заполняет их по их собственной форме. Числа: Afterform_GameData, лист PORTAL DATA."
RUS_LOOK = "Облик Бездны (2026-11-09, образец автора): холодные серые бетонные блоки под жёстким светом сверху, их бока в тени, пустота чёрная. Посадочный блок (35 м) и основания порталов (15 м) из более светлого камня, чтобы важные места читались сразу. Те же блоки продолжаются за полем до горизонта. Единственные яркие цвета — порталы трёх миров. Портал, через который команда уже прошла, разрушается: части контура исчезают, остальные висят криво или лежат у его подножия, свет гаснет."


def update(path, replaces):
    doc = GddDocument(path)
    for old, new in replaces:
        if doc.has(old):
            doc.replace(old, new)
    for change in doc.save():
        print(change[:110])


update(os.path.join(DOCUMENTS, "Eng", "Word", "Afterform_GDD_Eng.docx"), [(OLD["ENG_ABYSS"], ENG_ABYSS), (OLD["ENG_LOOK"], ENG_LOOK)])
update(os.path.join(DOCUMENTS, "Rus", "Word", "Afterform_GDD_Rus.docx"), [(OLD["RUS_ABYSS"], RUS_ABYSS), (OLD["RUS_LOOK"], RUS_LOOK)])
