"""
GDD update of 2026-10-28, both languages (python -X utf8 Utilities/GddUpdates/HeroCamera_2026_10_28.py). Safe to run again.
4.2: the "gold standard" of Hans and Gwil, stage 2 (asked by the user: camera behavior) - the camera distance and
framing of bosses, field of view, pitch limits, what the camera ignores and the off-screen threat markers, prototype
values as in AHeroCharacter_AF::UpdateCameraFraming, APlayerController_AF (CameraPitchMin / CameraPitchMax) and
AHUD_AF::DrawOffscreenThreats.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditGdd import GddDocument  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
ENGLISH_ANCHOR = ("Combat should look fast and intense, but not chaotic. The player must understand why they took damage, "
                  "what mistake they made, and which threat they should have read in advance.")
ENGLISH = [
    "Camera, prototype: the camera sits 14.4 m behind the hero and a little to the right and above, so the hero never "
    "covers the middle of the screen; it can look down at most 70 degrees and up at most 40. Bodies of heroes and enemies "
    "never pull the camera in, only the level does. In the arena of a mini-boss or boss (the same boss the boss bar shows) "
    "the camera slowly pulls back 1.4 times and rises 1.8 m, for a Dimension Guardian 1.6 times, and comes back the same "
    "way after leaving the arena; aiming always takes priority (a closer camera with a narrow view). The view widens by "
    "6 degrees while sprinting and for a moment by 12 when an Awakening starts.",
    "Threats off screen, prototype: a real enemy warning within 45 m of the hero that the camera does not show gets a red "
    "marker at the screen edge pointing toward it; the marker pulses faster as the strike comes. False warnings of "
    "mirages and the hero's own areas get no marker.",
]
RUSSIAN_ANCHOR = ("Бой должен выглядеть быстро и плотно, но не хаотично. Игрок должен понимать, почему получил урон, какую "
                  "ошибку совершил и какую угрозу нужно было прочитать заранее.")
RUSSIAN = [
    "Камера, прототип: камера стоит в 14,4 м за героем, чуть правее и выше, поэтому герой никогда не закрывает середину "
    "экрана; вниз она смотрит не больше чем на 70 градусов, вверх — не больше чем на 40. Тела героев и врагов никогда не "
    "приближают камеру, это делает только уровень. На арене мини-босса или босса (того же, что показывает полоса босса) "
    "камера плавно отъезжает в 1,4 раза и поднимается на 1,8 м, у Стража измерения — в 1,6 раза, и так же плавно "
    "возвращается после выхода с арены; прицеливание всегда важнее (камера ближе, обзор уже). Обзор расширяется на 6 "
    "градусов во время бега и на мгновение на 12 при начале Пробуждения.",
    "Угрозы за кадром, прототип: настоящее предупреждение врага в пределах 45 м от героя, которое камера не показывает, "
    "получает красный маркер у края экрана в его сторону; чем ближе удар, тем быстрее маркер пульсирует. Ложные "
    "предупреждения миражей и собственные зоны героя маркера не получают.",
]


if __name__ == "__main__":
    for file_name, anchor, paragraphs in (("Eng/Everlost_GDD_1-4_Eng.docx", ENGLISH_ANCHOR, ENGLISH),
                                          ("Rus/Everlost_GDD_1-4_Rus.docx", RUSSIAN_ANCHOR, RUSSIAN)):
        document = GddDocument(os.path.join(DOCUMENTS, file_name.replace("/", "/Word/", 1)))
        previous = anchor
        for text in paragraphs:
            document.insert_after(previous, text, like_text=anchor)
            previous = text
        for change in document.save():
            print(file_name, "|", change[:90])
