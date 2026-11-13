"""
GDD update of 2026-10-28, both languages (python -X utf8 Utilities/GddUpdates/HitFeel_2026_10_28.py). Safe to run again.
14.7: the "gold standard" of Hans and Gwil, stage 1 (asked by the user: quality hitboxes and impact from blows) -
melee hit sectors, soft targeting and the hit feel, prototype values as in UGameplayAbility_AF::FindTargetsInArc,
UAbilityMeleeCombo_AF, ACharacterBase_AF::PlayHitImpact, UAbilitySystemComponent_AF::ClassifyImpact / ApplyKnockback,
AImpactBurst_AF, AHeroCharacter_AF::AddCameraTrauma and the HUD's damage numbers.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditGdd import GddDocument  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
ENGLISH_ANCHOR = ("Every attack must have a source, direction, telegraph, and result. Damage must not occur without a clear "
                  "source except during rare story or system events explained to the player in advance.")
ENGLISH = [
    "Melee hit areas, prototype: a strike hits a sector in front of the hero that matches the swing - Hans's Nesk "
    "6.6 m deep and 140 degrees wide (the third strike 170), the heavy strike 7.4 m and 80 degrees, Anvil Strike 8 m and "
    "the whole front half, Gwil's kick 5.6 m and 100 degrees; a target 4 m above or below is out of reach. A sweeping "
    "strike checks its sector in three slices along the swing within 0.08-0.1 s, so the side the blade starts from is hit "
    "first, and every target once. Soft targeting: when a strike starts, the hero turns onto the enemy nearest to the line "
    "of the attack within 50 degrees and 1.4 reaches; without one, the player's own aim stays.",
    "Hit feel, prototype: the server confirms a hit and every machine plays it (GDD 22.8). Its weight comes from the "
    "health removed - light under 10, medium from 10, heavy from 22 or any heavy attack, crushing from 40 or when the "
    "posture breaks; a block shows steel-blue sparks, a dodge shows nothing. Freeze frames: the target and a melee "
    "attacker almost stop for 0.045 / 0.07 / 0.11 / 0.15 s. The body flashes for 0.09 s - white, aquamarine on a weak "
    "point, red on a hurt hero. Voxel sparks fly along the blow (8 to 26 cubes). The camera of the player who struck "
    "kicks lightly, of the player who was struck harder; the setting Everlost.CameraShake (0..1) is the reduced camera "
    "shake of GDD 21.18. Medium and heavier hits push enemies back (4.5 / 11 / 15 m/s, half from far away); heroes, "
    "bosses and stationary enemies are never pushed. Damage numbers of the player's own hits rise beside the blow for "
    "0.9 s: white, gold on a broken guard, aquamarine with \"!\" on a weak point, double size from 22; the setting "
    "Everlost.DamageNumbers turns them off (GDD 21.22). Sounds are not in the prototype yet.",
]
RUSSIAN_ANCHOR = ("Каждая атака должна иметь источник, направление, телеграф и результат. Нельзя наносить урон без понятного "
                  "источника, кроме редких сюжетных или системных событий, которые заранее объяснены игроку.")
RUSSIAN = [
    "Зоны ударов ближнего боя, прототип: удар поражает сектор перед героем, совпадающий с взмахом, — Неск Ханса глубиной "
    "6,6 м и шириной 140 градусов (третий удар 170), тяжёлый удар 7,4 м и 80 градусов, Удар-Наковальня 8 м и вся передняя "
    "половина, пинок Гвила 5,6 м и 100 градусов; цель на 4 м выше или ниже недосягаема. Размашистый удар проверяет свой "
    "сектор тремя срезами по ходу взмаха за 0,08-0,1 с, поэтому первой попадает сторона, с которой начинается клинок, и "
    "каждая цель — один раз. Мягкое наведение: в начале удара герой доворачивается на врага, ближайшего к линии атаки, в "
    "пределах 50 градусов и 1,4 дальности; если такого нет, остаётся прицел игрока.",
    "Ощущение удара, прототип: попадание подтверждает сервер, а прочувствовать его даёт каждая машина (GDD 22.8). Вес "
    "удара — по снятому здоровью: лёгкий меньше 10, средний от 10, тяжёлый от 22 или любой тяжёлой атакой, сокрушающий от "
    "40 или при сломе стойки; блок даёт стально-синие искры, рывок — ничего. Стоп-кадр: цель и атакующий вблизи почти "
    "замирают на 0,045 / 0,07 / 0,11 / 0,15 с. Тело вспыхивает на 0,09 с — белым, аквамарином по слабой точке, красным у "
    "раненого героя. Вокселные искры летят по ходу удара (от 8 до 26 кубиков). Камера ударившего игрока слегка "
    "вздрагивает, получившего удар — сильнее; настройка Everlost.CameraShake (0..1) — это уменьшенная тряска камеры из "
    "GDD 21.18. Средние и более сильные удары отбрасывают врагов (4,5 / 11 / 15 м/с, издалека вдвое слабее); героев, "
    "боссов и неподвижных врагов не отбрасывает. Цифры урона своих ударов поднимаются рядом с местом удара 0,9 с: белые, "
    "золотые при сломе стойки, аквамариновые с «!» по слабой точке, вдвое крупнее от 22; настройка Everlost.DamageNumbers "
    "их выключает (GDD 21.22). Звуков в прототипе пока нет.",
]


if __name__ == "__main__":
    for file_name, anchor, paragraphs in (("Eng/Everlost_GDD_10-14_Eng.docx", ENGLISH_ANCHOR, ENGLISH),
                                          ("Rus/Everlost_GDD_10-14_Rus.docx", RUSSIAN_ANCHOR, RUSSIAN)):
        document = GddDocument(os.path.join(DOCUMENTS, file_name.replace("/", "/Word/", 1)))
        previous = anchor
        for text in paragraphs:
            document.insert_after(previous, text, like_text=anchor)
            previous = text
        for change in document.save():
            print(file_name, "|", change[:90])
