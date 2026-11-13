"""
GDD update of 2026-10-27: prototype values of the negative-effects MVP (Burning, Poison, Weakening), section 14.12,
in both languages (python -X utf8 Utilities/GddUpdates/StatusEffects_2026_10_27.py). Safe to run again.
The numbers match Source/Everlost/Private/Characters/StatusEffectsComponent_AF.cpp.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditGdd import GddDocument  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
ENGLISH_ANCHOR = ("Distortion is Everlost's signature rare effect, connected to the Interworld, portals, rifts, Nar-Kael, "
                  "and unstable artifacts. It must not be used as a common mass debuff.")
ENGLISH_TEXT = (
    "Prototype values of the combat MVP (Burning, Poison, Weakening; to be tuned in playtests). Damage over time: Burning 3 / 5 / 7 "
    "per second, Poison 1.5 / 2.5 / 4 per second (heroes have 90–120 health). Durations, healing penalties and Weakening values follow "
    "the negative-effects table. Buildup starts fading 3 seconds after the last application, at 25 per second. Counterplay: a dodge "
    "roll lowers Burning by one tier at most once every 2 seconds (Burning II+ first flares up with one extra tick); Weakening ends "
    "when the enemy that cast it dies; Poison stops growing once the hero leaves the toxic zone. Prototype sources: Forge Overseer and "
    "Furnace Shooter set heroes on fire, Spark Runner adds a little fire, Chain Worker weakens with its chains, toxic slag vents poison. "
    "A dodge or a perfect block avoids the effect of a hit, a normal block halves it.")

RUSSIAN_ANCHOR = ("Искажение — фирменный редкий эффект Everlost, связанный с Междумирьем, порталами, разломами, Нар-Каэлем "
                  "и нестабильными артефактами. Его нельзя использовать как обычный массовый дебафф.")
RUSSIAN_TEXT = (
    "Значения прототипа боевого MVP (Горение, Отравление, Ослабление; уточняются по тестам). Урон со временем: Горение 3 / 5 / 7 в секунду, "
    "Отравление 1,5 / 2,5 / 4 в секунду (у героев 90–120 здоровья). Длительности, штрафы лечения и значения Ослабления — по таблице "
    "негативных эффектов. Накопление начинает спадать через 3 секунды после последнего воздействия, на 25 в секунду. Контригра: "
    "перекат снижает Горение на один уровень не чаще раза в 2 секунды (Горение II+ сначала вспыхивает одним дополнительным тиком); "
    "Ослабление снимается, когда погибает наложивший его враг; Отравление перестаёт расти, как только герой выходит из токсичной зоны. "
    "Источники в прототипе: Надсмотрщик Кузни и Печной Стрелок поджигают, Искровой Бегун добавляет немного огня, Цепной Рабочий "
    "ослабляет цепями, токсичные шлаковые жерла отравляют. Уклонение или идеальный блок спасают от эффекта удара, обычный блок вдвое его снижает.")


if __name__ == "__main__":
    for file_name, anchor, text in (("Eng/Everlost_GDD_10-14_Eng.docx", ENGLISH_ANCHOR, ENGLISH_TEXT),
                                    ("Rus/Everlost_GDD_10-14_Rus.docx", RUSSIAN_ANCHOR, RUSSIAN_TEXT)):
        document = GddDocument(os.path.join(DOCUMENTS, file_name.replace("/", "/Word/", 1)))
        document.insert_after(anchor, text)
        for change in document.save():
            print(file_name, "|", change[:80])
