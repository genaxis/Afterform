"""
GDD update of 2026-10-28, both languages (python -X utf8 Utilities/GddUpdates/HeroUiAnimation_2026_10_28.py). Safe to run again.
The "gold standard" of Hans and Gwil, stage 3 (asked by the user: a clear UI and animation):
- 21.5: what a press of an ability key answers (the name, or the in-world reason), as UAbilitySystemComponent_AF::NoteAbilityPress;
- 21.22: hits on one target add up into one number (APlayerController_AF::ClientNotifyHit), enemy plates never overlap
  (AHUD_AF::DrawEnemyPlates);
- 14.7: every skill has its own motion, hit reactions and the landing crouch (VoxelPose_AF, UVoxelAnimator_AF).
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from EditGdd import GddDocument, PARAGRAPH, paragraph_text  # noqa: E402
import HitFeel_2026_10_28 as HitFeel  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
ENGLISH_ULTIMATE_PREFIX = "The ultimate must have a separate indicator"
ENGLISH_ABILITIES = [
    "Feedback on a press, prototype: pressing an ability key (E, Q, X, C, Z) always answers above its slot for 1.4 s. "
    "When the ability starts, its name appears in gold (the dodge on E is not named: it is used too often). When it does "
    "not, the slot flashes red and the reason is written in red, in the words of the world (21.26): \"Anvil Strike: "
    "ready in 6 s\", \"Not enough Resolve\", \"Awakening 45%\", \"Stunned\", \"No enemy for Dexo\".",
]
ENGLISH_NUMBERS_ANCHOR = ("Combat text must not cover the enemy. For large bosses, numbers may be moved toward the edge of the "
                          "silhouette or grouped into short accumulated values.")
ENGLISH_NUMBERS = [
    "Damage numbers, prototype: quick hits on one target (less than 0.6 s apart) add up into one number that grows and "
    "pops a size up with each hit, instead of piling up on top of each other; numbers of different targets sit at "
    "alternating sides of their blows.",
    "Enemy plates, prototype: the nearest enemy's plate keeps its place, and a farther plate that would cover it moves up "
    "above it, so plates never overlap. Names are shown only for elites, the enemy nearest the crosshair and enemies "
    "closer than 28 m; farther plates are bars only and fainter. A coming attack (\"!\") and an opening (OPEN) always read "
    "at full strength.",
]
ENGLISH_MOTION = [
    "Animation, prototype: every skill has a motion of its own that reads from far away. Hans: Anvil Strike - crouch, Nesk "
    "over the head, a tucked leap and a lunge as the blade comes down at the moment of the hit; Stand on the Bridge - Nesk "
    "planted point-down in front, both hands on the hilt, feet wide, for the whole stance; Sundering - Nesk raised straight "
    "up, then driven into the ground in a deep squat. Gwil: Ebb - knees tucked in the backward leap, the string released "
    "in the air; Dexo Volley - the hand reaches back to the quiver and points at the target (only the arms: Gwil keeps "
    "moving); Coral Snare - down on one knee, the ring set on the ground. The Awakening raises the weapon to the sky. "
    "Every character reacts to hits: a flinch of the upper body, a stagger with a step back after a heavy or crushing "
    "hit; bosses only flinch at crushing blows, and an enemy never flinches out of its attack windup (the telegraph "
    "stays readable). After a real fall the knees give and the body sinks for a moment, deeper after a harder fall.",
]

RUSSIAN_ULTIMATE_PREFIX = "Ульта должна иметь отдельный индикатор"
RUSSIAN_ABILITIES = [
    "Ответ на нажатие, прототип: нажатие клавиши способности (E, Q, X, C, Z) всегда получает ответ над её ячейкой на 1,4 "
    "с. Если способность сработала, золотом появляется её название (рывок на E не называется: им пользуются слишком "
    "часто). Если нет — ячейка вспыхивает красным, и красным пишется причина словами мира (21.26): «Anvil Strike: ready in "
    "6 s» (готово через 6 с), «Not enough Resolve» (не хватает Решимости), «Awakening 45%» (Пробуждение 45%), «Stunned» "
    "(оглушён), «No enemy for Dexo» (Дексо некого стрелять).",
]
RUSSIAN_NUMBERS_ANCHOR = ("Боевой текст не должен закрывать врага. Для крупных боссов числа можно смещать к краю силуэта или "
                          "группировать в короткие накопительные значения.")
RUSSIAN_NUMBERS = [
    "Числа урона, прототип: быстрые попадания по одной цели (чаще чем раз в 0,6 с) складываются в одно число, которое "
    "растёт и на миг увеличивается с каждым ударом, а не громоздятся друг на друга; числа разных целей стоят по очереди с "
    "разных сторон от места удара.",
    "Плашки врагов, прототип: плашка ближайшего врага остаётся на месте, а более дальняя, которая бы её закрыла, "
    "поднимается выше, поэтому плашки никогда не перекрываются. Имена показываются только у элиты, у врага ближе всех к "
    "прицелу и у врагов ближе 28 м; у дальних — только полоски, и они бледнее. Готовящаяся атака («!») и раскрытие (OPEN) "
    "всегда видны в полную силу.",
]
RUSSIAN_MOTION = [
    "Анимация, прототип: у каждой способности своё движение, которое читается издалека. Ханс: Удар-Наковальня — присед, "
    "Неск над головой, прыжок с поджатыми коленями и выпад, клинок опускается в момент удара; Стоять на мосту — Неск "
    "воткнут остриём в землю перед ним, обе руки на рукояти, ноги широко, всю стойку; Сокрушение — Неск поднят прямо "
    "вверх, затем вбит в землю в глубоком приседе. Гвил: Отлив — колени поджаты в прыжке назад, тетива спущена в воздухе; "
    "Залп Дексо — рука тянется назад к колчану и указывает на цель (только руки: Гвил продолжает двигаться); Коралловый "
    "силок — на одно колено, кольцо ставится на землю. Пробуждение поднимает оружие к небу. Каждый персонаж реагирует на "
    "попадания: вздрагивает верхом тела, а после тяжёлого или сокрушающего удара отшатывается с шагом назад; боссы "
    "вздрагивают только от сокрушающих ударов, а враг никогда не вздрагивает из замаха атаки (телеграф остаётся читаемым). "
    "После настоящего падения колени пружинят и тело на миг проседает — тем глубже, чем сильнее падение.",
]


def find_starting(document, prefix):
    """Full text of the one paragraph that starts with prefix."""
    found = [paragraph_text(m.group(0)).strip() for m in PARAGRAPH.finditer(document.xml)
             if paragraph_text(m.group(0)).strip().startswith(prefix)]
    if len(found) != 1:
        raise ValueError("expected one paragraph starting with '%s', found %d" % (prefix, len(found)))
    return found[0]


def insert_all(document, anchor, paragraphs):
    """Inserts the paragraphs one after another after anchor, in the anchor's style."""
    previous = anchor
    for text in paragraphs:
        document.insert_after(previous, text, like_text=anchor)
        previous = text


if __name__ == "__main__":
    for language, ultimate_prefix, abilities, numbers_anchor, numbers in (
            ("Eng", ENGLISH_ULTIMATE_PREFIX, ENGLISH_ABILITIES, ENGLISH_NUMBERS_ANCHOR, ENGLISH_NUMBERS),
            ("Rus", RUSSIAN_ULTIMATE_PREFIX, RUSSIAN_ABILITIES, RUSSIAN_NUMBERS_ANCHOR, RUSSIAN_NUMBERS)):
        file_name = "%s/Everlost_GDD_20-24_%s.docx" % (language, language)
        document = GddDocument(os.path.join(DOCUMENTS, file_name.replace("/", "/Word/", 1)))
        insert_all(document, find_starting(document, ultimate_prefix), abilities)
        insert_all(document, numbers_anchor, numbers)
        for change in document.save():
            print(file_name, "|", change[:90])

    # 14.7: after the hit feel paragraph of stage 1.
    for language, anchor, paragraphs in (("Eng", HitFeel.ENGLISH[-1], ENGLISH_MOTION), ("Rus", HitFeel.RUSSIAN[-1], RUSSIAN_MOTION)):
        file_name = "%s/Everlost_GDD_10-14_%s.docx" % (language, language)
        document = GddDocument(os.path.join(DOCUMENTS, file_name.replace("/", "/Word/", 1)))
        insert_all(document, anchor, paragraphs)
        for change in document.save():
            print(file_name, "|", change[:90])
