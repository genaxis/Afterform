"""
GDD update of 2026-11-09, fourth round, both languages (python -X utf8 Utilities/GddUpdates/HeroesAbyss_2026_11_09.py). Safe to run
again: pillars of light and compass marks for the portals of the Abyss, the drifting far blocks, a gait of its own for every
weapon style, the hero audit and its fixes.
"""

import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditGdd import GddDocument  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(HERE)), "Documents")
FIELD = open(os.path.join(HERE, "AbyssField_2026_11_09.py"), encoding="utf-8").read()
LOOK = {name: re.search(r'^%s = "(.*)"$' % name, FIELD, re.MULTILINE).group(1) for name in ("ENG_LOOK", "RUS_LOOK")}

ENG_ABYSS = "Finding the way in the Abyss (2026-11-09): every open portal has a thin pillar of light of its world's color, so the field of blocks can be crossed by sight; the compass shows the five nearest open portals and the way home in their colors, with the distance of the two nearest. Some far blocks drift slowly up and down: the void is alive, but nothing in it moves under a hero's feet."
RUS_ABYSS = "Ориентирование в Бездне (2026-11-09): у каждого открытого портала тонкий столб света цвета его мира, так что поле блоков можно пересечь на глаз; компас показывает пять ближайших открытых порталов и путь домой их цветами, с расстоянием до двух ближайших. Некоторые дальние блоки медленно плавают вверх и вниз: пустота живая, но под ногами героя ничего не движется."
ENG_GAIT = "Prototype (2026-11-09): every weapon style walks and stands its own way. The heavy blade (Hans, Gark) is wide and planted with a heavy drop at each step; the bow (Gwil) light and narrow; the spear (Lancer) reaches with long strides; Nemo is machine-even; Rice swaggers chest-up; Spite bounces; Umas moves low and hunched; Callisto upright and measured; Zart calm and even; Okin heavy and lopsided; Frida glides. A balance sheet from an audit of every key of every hero is in Afterform_Balance."
RUS_GAIT = "Прототип (2026-11-09): каждый стиль оружия ходит и стоит по-своему. Тяжёлый клинок (Ханс, Гарк) — широкая основательная стойка, тяжёлый шаг; лук (Гвил) — лёгкий и узкий шаг; копьё (Лансер) — длинные шаги; Немо — ровный, как механизм; Райс — развязный, грудь вперёд; Спайт пружинит; Умас движется низко и сгорбленно; Калисто — прямо и размеренно; Зарт — спокойно и ровно; Окин — тяжело и неровно; Фрида скользит. Лист баланса по разбору каждой клавиши каждого героя — в Afterform_Balance."


def update(path, inserts):
    doc = GddDocument(path)
    for anchor, text in inserts:
        if not doc.has(text):
            doc.insert_after(anchor, text, anchor)
    for change in doc.save():
        print(change[:110])


update(os.path.join(DOCUMENTS, "Eng", "Word", "Afterform_GDD_Eng.docx"), [(LOOK["ENG_LOOK"], ENG_ABYSS),
       ("Each hero is recognized by height, body shape, weapons, stance, gait, color accent, resource indicator, Soul Form and ability trails, before the character card is opened.", ENG_GAIT)])
update(os.path.join(DOCUMENTS, "Rus", "Word", "Afterform_GDD_Rus.docx"), [(LOOK["RUS_LOOK"], RUS_ABYSS),
       ("Героя узнают по росту, телосложению, оружию, стойке, походке, цветовому акценту, индикатору ресурса, форме души и следам способностей — ещё до открытия карточки.", RUS_GAIT)])
