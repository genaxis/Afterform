"""
GDD update of 2026-10-28: prototype of the Dimension Guardian Aspect of Tarvel: Unbreakable Chain (section 15),
both languages (python -X utf8 Utilities/GddUpdates/GuardianTarvel_2026_10_28.py). Safe to run again.
The numbers match Utilities/CreateTestContent.py (DA_EnemyTarvel, DA_EnemyTarvelLink) and the hero posture values
in Source/Everlost (AHeroCharacter_AF, ACharacterBase_AF::ChainWeightRegenScale / ChainWeightDelayScale).
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditGdd import GddDocument  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
ENGLISH_ANCHOR = ("Tests endurance, blocking, dodging, and the ability to withstand pressure. This Guardian breaks the "
                  "player not through instant damage, but by continuously forcing mistakes.")
ENGLISH_TEXT = (
    "Aspect of Tarvel, prototype: a colossus 18.8 m tall woven from chain, whose links are bound people (the defenders "
    "Talos Varlo reforged into the Unbreakable Chain); a gold chain halo behind its faceless head, 1500 health. It is "
    "chained to its platform beyond the north edge of the area and only turns; a pillar of light 120 m tall rises from "
    "it and is seen from the whole area (15.12: a landmark). Weak point: the glowing celestial link in its chest. "
    "Stamina is the heroes' posture: blocking spends it, a break opens the hero. Weight of the Chain: on its platform "
    "posture starts to recover twice as late and three times slower. Its attacks deal little damage and heavy posture "
    "damage and come in rhythms: a series of strikes, each aimed again at the hero with a short warning (0.6–1 s), "
    "too fast to dodge every one, so the heroes alternate dodges and blocks and must not run out of posture. "
    "The Chain Holds (100–66%): a rhythm of four chain lashes along a line, a binding chain that pulls a hero to it, "
    "a heavy slam of the chain weight around it. Re-forged Links (66–33%): four Chain Links bind it (invulnerable); when "
    "they are broken it is exposed for 4 s, and if the phase still holds when the window ends, the links re-forge and "
    "bind it again, so the team must push it to the next phase inside the windows; falling links (three markers, "
    "three times in a row). Unbreakable (33–0%): no links, a rhythm of six lashes, five radial chain lines three times "
    "in a row, the slam and the binding chain. When it falls, the weight is lifted and the pillar goes out.")

RUSSIAN_ANCHOR = ("Проверяет выносливость, блок, уклонение и умение выдерживать давление. Этот хранитель ломает игрока "
                  "не мгновенным уроном, а постоянным принуждением к ошибке.")
RUSSIAN_TEXT = (
    "Аспект Тарвель, прототип: колосс ростом 18,8 м, сплетённый из цепи, звенья которой — связанные люди (защитники, "
    "которых Талос Варло перековал в Неразрывную Цепь); за безликой головой — золотой цепной нимб; 1500 здоровья. "
    "Прикован к своей площадке за северным краем области и только поворачивается; из него поднимается столп света "
    "высотой 120 м, видимый со всей области (15.12: ориентир). Слабая точка — светящееся небесное звено в груди. "
    "Выносливость — это стойка героев: блок тратит её, при поломке герой открыт. Тяжесть Цепи: на его площадке стойка "
    "начинает восстанавливаться вдвое позже и втрое медленнее. Атаки наносят мало урона и много урона стойке и идут "
    "ритмами: серия ударов, каждый заново нацелен в героя с коротким предупреждением (0,6–1 с), слишком частых, "
    "чтобы уклониться от всех, поэтому герои чередуют уклонение и блок и не должны остаться без стойки. "
    "Цепь держит (100–66%): ритм из четырёх ударов цепью по линии, связывающая цепь, подтягивающая героя к нему, "
    "тяжёлый удар цепным грузом вокруг себя. Перекованные звенья (66–33%): четыре Цепных звена сковывают его "
    "(неуязвим); когда они разбиты, он открыт 4 с, и если по окончании окна фаза ещё держится, звенья перековываются "
    "и снова сковывают его, поэтому команда должна дожать его до следующей фазы в окнах; падающие звенья (три метки, "
    "три раза подряд). Неразрывная (33–0%): звеньев нет, ритм из шести ударов, пять цепных линий-спиц три раза подряд, "
    "удар грузом и связывающая цепь. Когда он падает, тяжесть снимается и столп гаснет.")


if __name__ == "__main__":
    for file_name, anchor, text in (("Eng/Everlost_GDD_15-19_Eng.docx", ENGLISH_ANCHOR, ENGLISH_TEXT),
                                    ("Rus/Everlost_GDD_15-19_Rus.docx", RUSSIAN_ANCHOR, RUSSIAN_TEXT)):
        document = GddDocument(os.path.join(DOCUMENTS, file_name.replace("/", "/Word/", 1)))
        document.insert_after(anchor, text, like_text=anchor)
        for change in document.save():
            print(file_name, "|", change[:90])
