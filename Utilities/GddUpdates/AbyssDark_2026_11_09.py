"""
GDD update of 2026-11-09, second round, both languages (python -X utf8 Utilities/GddUpdates/AbyssDark_2026_11_09.py). Safe to run
again. The owner's remarks on the first round: the Abyss is dark and huge, portals smaller still and filled in their own shape,
a passed portal breaks, the move between places fades into darkness instead of a white flash, below the Edge of the hub the
void of the Abyss already begins, the fall is caught deep down.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditGdd import GddDocument  # noqa: E402

# The texts of the first round of the same day, replaced here.
FIRST_ENG_ABYSS = "Prototype: the map L_Abyss. Heroes fall 300 m in about 8 seconds with full steering while the floor flies together from the seed, then the portals open around the landing platform. The fall goes on from the jump at the Edge without a cut: the view fills with the pale mist of the rift, the hero arrives already falling and the mist clears. A hero low over the void drifts softly toward the nearest edge of the floor; one who still misses it is carried back up by a current of the void, never moved in a jump. The fall is a spectacle and a choice of direction, not a test. Portals are about 19 m across (since 2026-11-09). Numbers: Afterform_GameData, sheet PORTAL DATA."
FIRST_ENG_LOOK = "The look of the Abyss (2026-11-09): a pale, silent void. The floor is a cluster of stone columns of uneven depth; around it, out to the horizon, stand hundreds of stone blocks and pillars of every size, most below the floor like a city seen from above, some rising far off like walls. They rise out of the depth while the heroes fall, never stand on or beside a walkable cell, and fade into a bright haze. Bone-grey stone, dark seams, white-turquoise light only along the rims of the floor; the color comes from the portals of the three worlds."
FIRST_RUS_ABYSS = "Прототип: карта L_Abyss. Герои падают 300 м примерно за 8 секунд с полным управлением, пока пол слетается из блоков по сиду; затем вокруг посадочной платформы открываются порталы. Падение продолжается от прыжка с Края без обрыва: взгляд заполняет бледный туман разлома, герой прибывает уже в падении, и туман рассеивается. Герой низко над пустотой мягко смещается к ближайшему краю пола; того, кто всё же промахнулся, поток пустоты поднимает обратно — без мгновенного переноса. Падение здесь зрелище и выбор направления, а не испытание. Порталы около 19 м в поперечнике (с 2026-11-09). Числа: Afterform_GameData, лист PORTAL DATA."
FIRST_RUS_LOOK = "Облик Бездны (2026-11-09): бледная безмолвная пустота. Пол — скопление каменных столбов разной глубины; вокруг него до горизонта стоят сотни каменных блоков и столбов любого размера: большинство ниже пола, как город с высоты, некоторые вдали поднимаются стенами. Они поднимаются из глубины, пока герои падают, никогда не стоят на клетке пола или рядом с ней и растворяются в светлой дымке. Камень цвета кости, тёмные швы, бело-бирюзовый свет только по краям пола; цвет дают порталы трёх миров."

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
ENG_ABYSS = "Prototype: the map L_Abyss. Heroes fall 300 m in about 8 seconds with full steering while the floor flies together from the seed, then the portals open. The fall goes on from the jump at the Edge without a cut: the view sinks into the dark of the void for a moment, the hero arrives already falling and the dark clears. A hero low over the void drifts softly toward the nearest edge of the floor; one who still misses it is carried back up by a current of the void, never moved in a jump. A hero who walks off the way falls about 200 m before the void sets them back on the last ground. The Abyss is huge: each portal stands 150-310 m from the landing platform at the end of a long way of bridges and stepping islands. Portals are about 14 m across; the color of their world fills them in their own shape (a star stays a star). Numbers: Afterform_GameData, sheet PORTAL DATA."
ENG_LOOK = "The look of the Abyss (2026-11-09): a dark, silent void. The floor is a cluster of dark stone columns of uneven depth, its rims lit by thin white-turquoise seams; around it, out to the horizon, stand a thousand plain dark stone blocks and pillars of every size, most below the floor, some rising far off like walls. They rise out of the depth while the heroes fall and fade into a dark haze. The only strong colors are the portals of the three worlds. A portal the team has gone through breaks: pieces of its outline are gone, the rest hang askew or lie at its foot, its light dies."
RUS_ABYSS = "Прототип: карта L_Abyss. Герои падают 300 м примерно за 8 секунд с полным управлением, пока пол слетается из блоков по сиду; затем открываются порталы. Падение продолжается от прыжка с Края без обрыва: взгляд на мгновение тонет во тьме пустоты, герой прибывает уже в падении, и тьма рассеивается. Герой низко над пустотой мягко смещается к ближайшему краю пола; того, кто всё же промахнулся, поток пустоты поднимает обратно — без мгновенного переноса. Герой, сошедший с пути, падает около 200 м, прежде чем пустота вернёт его на последнюю опору. Бездна огромна: каждый портал стоит в 150–310 м от посадочной платформы, в конце длинного пути из мостов и островков. Порталы около 14 м в поперечнике; цвет их мира заполняет их по их собственной форме (звезда остаётся звездой). Числа: Afterform_GameData, лист PORTAL DATA."
RUS_LOOK = "Облик Бездны (2026-11-09): тёмная безмолвная пустота. Пол — скопление тёмных каменных столбов разной глубины, его края подсвечены тонкими бело-бирюзовыми швами; вокруг до горизонта стоят тысяча простых тёмных каменных блоков и столбов любого размера: большинство ниже пола, некоторые вдали поднимаются стенами. Они поднимаются из глубины, пока герои падают, и растворяются в тёмной дымке. Единственные яркие цвета — порталы трёх миров. Портал, через который команда уже прошла, разрушается: части контура исчезают, остальные висят криво или лежат у его подножия, свет гаснет."

ENG_EDGE = "Below the Immersion Edge of the Interworld (2026-11-09) the void of the Abyss already begins: dark stone blocks of every height going down into the dark, threads of light leading down. The jump from the Edge is one fall into that void, and the Abyss continues it."
RUS_EDGE = "Под Краем Погружения в Междумирье (2026-11-09) уже начинается пустота Бездны: тёмные каменные блоки любой высоты уходят вниз во тьму, вниз ведут нити света. Прыжок с Края — одно падение в эту пустоту, и Бездна его продолжает."


def update(path, replaces, inserts):
    doc = GddDocument(path)
    for old, new in replaces:
        if doc.has(old):
            doc.replace(old, new)
    for anchor, text in inserts:
        if not doc.has(text):
            doc.insert_after(anchor, text, anchor)
    for change in doc.save():
        print(change[:110])


update(os.path.join(DOCUMENTS, "Eng", "Word", "Afterform_GDD_Eng.docx"),
       [(FIRST_ENG_ABYSS, ENG_ABYSS), (FIRST_ENG_LOOK, ENG_LOOK)],
       [(ENG_LOOK, ENG_EDGE)])
update(os.path.join(DOCUMENTS, "Rus", "Word", "Afterform_GDD_Rus.docx"),
       [(FIRST_RUS_ABYSS, RUS_ABYSS), (FIRST_RUS_LOOK, RUS_LOOK)],
       [(RUS_LOOK, RUS_EDGE)])
