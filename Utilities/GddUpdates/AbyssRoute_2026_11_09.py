"""
GDD update of 2026-11-09, both languages (python -X utf8 Utilities/GddUpdates/AbyssRoute_2026_11_09.py). Safe to run again.
The owner's decisions: every dimension leads back to the Abyss, where the team picks the next portal or the way home; the fall
into the Abyss and every move between places is one motion (no cut); the Abyss is a pale void of stone blocks; portals are
1.5 times smaller; voxel parts stay rigid; the version.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditGdd import GddDocument  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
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


ENG_ABYSS_OLD = "Prototype: the map L_Abyss. Heroes fall 300 m in about 8 seconds with full steering while the floor flies together from the seed, then the portals open around the landing platform. A hero who misses every platform is set down on it at no cost: the fall is a spectacle and a choice of direction, not a test. Portals of worlds that have no dimensions yet stand as closed silhouettes. Portal types differ in shape and card; their effect on rewards and threats comes later. Numbers: Afterform_GameData, sheet PORTAL DATA."
ENG_ABYSS_NEW = "Prototype: the map L_Abyss. Heroes fall 300 m in about 8 seconds with full steering while the floor flies together from the seed, then the portals open around the landing platform. The fall goes on from the jump at the Edge without a cut: the view fills with the pale mist of the rift, the hero arrives already falling and the mist clears. A hero low over the void drifts softly toward the nearest edge of the floor; one who still misses it is carried back up by a current of the void, never moved in a jump. The fall is a spectacle and a choice of direction, not a test. Portals are about 19 m across (since 2026-11-09). Numbers: Afterform_GameData, sheet PORTAL DATA."
ENG_ABYSS_LOOK = "The look of the Abyss (2026-11-09): a pale, silent void. The floor is a cluster of stone columns of uneven depth; around it, out to the horizon, stand hundreds of stone blocks and pillars of every size, most below the floor like a city seen from above, some rising far off like walls. They rise out of the depth while the heroes fall, never stand on or beside a walkable cell, and fade into a bright haze. Bone-grey stone, dark seams, white-turquoise light only along the rims of the floor; the color comes from the portals of the three worlds."
RUS_ABYSS_OLD = "Прототип: карта L_Abyss. Герои падают 300 м примерно за 8 секунд с полным управлением, пока пол слетается из блоков по сиду; затем вокруг посадочной платформы открываются порталы. Герой, промахнувшийся мимо всех платформ, бесплатно ставится на посадочную: падение здесь зрелище и выбор направления, а не испытание. Порталы миров, у которых ещё нет измерений, стоят закрытыми силуэтами. Типы порталов различаются формой и карточкой; их влияние на награды и угрозы придёт позже. Числа: Afterform_GameData, лист PORTAL DATA."
RUS_ABYSS_NEW = "Прототип: карта L_Abyss. Герои падают 300 м примерно за 8 секунд с полным управлением, пока пол слетается из блоков по сиду; затем вокруг посадочной платформы открываются порталы. Падение продолжается от прыжка с Края без обрыва: взгляд заполняет бледный туман разлома, герой прибывает уже в падении, и туман рассеивается. Герой низко над пустотой мягко смещается к ближайшему краю пола; того, кто всё же промахнулся, поток пустоты поднимает обратно — без мгновенного переноса. Падение здесь зрелище и выбор направления, а не испытание. Порталы около 19 м в поперечнике (с 2026-11-09). Числа: Afterform_GameData, лист PORTAL DATA."
RUS_ABYSS_LOOK = "Облик Бездны (2026-11-09): бледная безмолвная пустота. Пол — скопление каменных столбов разной глубины; вокруг него до горизонта стоят сотни каменных блоков и столбов любого размера: большинство ниже пола, как город с высоты, некоторые вдали поднимаются стенами. Они поднимаются из глубины, пока герои падают, никогда не стоят на клетке пола или рядом с ней и растворяются в светлой дымке. Камень цвета кости, тёмные швы, бело-бирюзовый свет только по краям пола; цвет дают порталы трёх миров."

ENG_LOOP_OLD = "Prototype: the goal of a dimension is to defeat its elite; in the third dimension of an attempt it is the boss, the culmination. After the goal the exit gathers for 10 seconds, then two portals stand: home and deeper; after the culmination only home. Deeper leads straight to the next dimension, never one already played. A defeat also leads to the Interworld. Health, resource, ultimate charge, currencies and artifacts carry between dimensions; during a run spawners do not refill a cleared place."
ENG_LOOP_NEW = "Prototype: the goal of a dimension is to defeat its elite; in the third dimension of an attempt it is the boss, the culmination. After the goal the exit gathers for 10 seconds, then one portal stands: back to the Abyss (owner, 2026-11-09). There the team steps out of the portal it took, which now stays dark (Passed), a portal home stands in the middle of the landing platform, and the other portals offer the next dimension, never one already played. After the culmination every portal of the Abyss is dark and only the way home is left. A defeat leads to the Interworld. An attempt saved between two dimensions resumes in the Abyss. Health, resource, ultimate charge, currencies and artifacts carry between places; during a run spawners do not refill a cleared place."
RUS_LOOP_OLD = "Прототип: цель измерения — победить его элиту; в третьем измерении попытки цель — босс, это кульминация. После цели выход собирается 10 секунд, затем стоят два портала: домой и глубже; после кульминации только домой. Глубже ведёт сразу в следующее измерение, никогда не в уже пройденное. Поражение тоже возвращает в Междумирье. Здоровье, ресурс, заряд ульты, валюты и артефакты переходят между измерениями; во время забега зачищенное место не заселяется заново."
RUS_LOOP_NEW = "Прототип: цель измерения — победить его элиту; в третьем измерении попытки цель — босс, это кульминация. После цели выход собирается 10 секунд, затем стоит один портал — обратно в Бездну (решение автора от 2026-11-09). Там команда выходит из портала, через который ушла, — он теперь тёмный (Пройден), в центре посадочной платформы стоит портал домой, а остальные порталы предлагают следующее измерение, никогда не уже пройденное. После кульминации все порталы Бездны темнеют, остаётся только путь домой. Поражение возвращает в Междумирье. Попытка, сохранённая между измерениями, продолжается в Бездне. Здоровье, ресурс, заряд ульты, валюты и артефакты переходят между местами; во время забега зачищенное место не заселяется заново."

ENG_MEANING_HEAD = "Portals with meaning (2026-11-08): every portal of the Abyss opens, and its type changes the dimension behind it; the card says how. Combat: a plain fight. Elite: its enemies have half again their health and strike 25% harder, the reward table is richer. Merchant: the shop after the goal sells 30% cheaper and has a fourth artifact shelf. Treasure: Echoes are worth half again, the goal offers one more artifact. Event: a Fallen Obelisk lies in the dimension; the team holds its circle against waves for 20 s, then Instability drops by 5 and every player gets a free artifact. Cursed: Blood Debt for the whole dimension (blows +20%, healing halved), a rich reward table. Unstable: one rule of Nar-Kael (heavy gravity, acceleration, fast or slow time) holds the whole dimension."
ENG_MEANING_OLD = ENG_MEANING_HEAD + " The way deeper draws its type from the run's seed (Combat, Elite, Treasure, Merchant or Event) and shows it on its card."
RUS_MEANING_HEAD = "Порталы со смыслом (2026-11-08): каждый портал Бездны открывается, а его тип меняет измерение за ним; карточка говорит как. Бой: обычная схватка. Элита: у врагов в полтора раза больше здоровья и удары на 25% сильнее, таблица награды богаче. Торговец: лавка после цели на 30% дешевле и с четвёртой полкой артефактов. Сокровище: Отголоски в полтора раза ценнее, цель даёт ещё один артефакт на выбор. Событие: в измерении лежит Падший обелиск; команда удерживает его круг против волн 20 с, затем Нестабильность падает на 5, а каждый игрок получает бесплатный артефакт. Проклятый: Кровавый долг на всё измерение (удары +20%, лечение вдвое слабее), богатая таблица награды. Нестабильный: одно правило Нар-Каэля (тяжёлая гравитация, ускорение, быстрое или медленное время) держит всё измерение."
RUS_MEANING_OLD = RUS_MEANING_HEAD + " Путь глубже берёт тип из зерна забега (Бой, Элита, Сокровище, Торговец или Событие) и показывает его на карточке."

update(
    os.path.join(DOCUMENTS, "Eng", "Word", "Afterform_GDD_Eng.docx"),
    [
        ("2.21, 2026-11-08", "2.22, 2026-11-09"),
        (ENG_ABYSS_OLD, ENG_ABYSS_NEW),
        (ENG_LOOP_OLD, ENG_LOOP_NEW),
        (ENG_MEANING_OLD, ENG_MEANING_HEAD),
        ("next portal without the hub, better rewards, more risk, a new second chance in the next dimension",
         "back through the Abyss: the next portal is chosen there; better rewards, more risk, a new second chance in the next dimension"),
        ("safe, ends the attempt, secures rewards and banks run currency",
         "from the Abyss after a dimension: safe, ends the attempt, secures rewards and banks run currency"),
    ],
    [(ENG_ABYSS_NEW, ENG_ABYSS_LOOK)],
)

update(
    os.path.join(DOCUMENTS, "Rus", "Word", "Afterform_GDD_Rus.docx"),
    [
        ("2.21, 2026-11-08", "2.22, 2026-11-09"),
        (RUS_ABYSS_OLD, RUS_ABYSS_NEW),
        (RUS_LOOP_OLD, RUS_LOOP_NEW),
        (RUS_MEANING_OLD, RUS_MEANING_HEAD),
        ("следующий портал без хаба, лучше награды, больше риска, новый второй шанс в следующем измерении",
         "обратно через Бездну: следующий портал выбирается там; лучше награды, больше риска, новый второй шанс в следующем измерении"),
        ("безопасно, попытка завершается, награды и валюта забега закрепляются",
         "из Бездны после измерения: безопасно, попытка завершается, награды и валюта забега закрепляются"),
    ],
    [(RUS_ABYSS_NEW, RUS_ABYSS_LOOK)],
)
