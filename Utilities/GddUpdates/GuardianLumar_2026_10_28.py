"""
GDD update of 2026-10-28, both languages (python -X utf8 Utilities/GddUpdates/GuardianLumar_2026_10_28.py). Safe to run again.
15, Amber Metropolis: prototype of the Dimension Guardian Aspect of Lumar: Amber Chain (the Amber Domain - key overload
in AHeroCharacter_AF, cascade and nodes in AEnemyCharacter_AF) - my interpretation of GDD 15.9 / 15.12, numbers as in
Utilities/CreateTestContent.py (create_lumar) and AHeroCharacter_AF.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditGdd import GddDocument  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
ENGLISH_ANCHOR = ("Tests management of the hero resource. It overloads abilities, punishes mindless repetition, and forces "
                  "the team to choose when to use ultimate abilities, dashes, and resource expenditures.")
ENGLISH = [
    "Aspect of Lumar, prototype: 1600 health, 10% less damage; an amber heart 5 m across with glowing veins hangs 9 m "
    "above a round amber floor (66 m, ringed by network pylons) beyond the north edge of the city, held by chains of "
    "amber links; a pillar of amber light 120 m tall marks it from anywhere in the area. Weak point: the turquoise core "
    "of the heart. Attacks: an amber lash along a line (14 damage, Shock), a pulse ring around the heart, chain markers "
    "under the heroes, and in the last phase six radial lines.",
    "The Amber Domain (the law of this Guardian): inside the floor every action a hero starts loads its key - a quick "
    "strike 10, a block 12, a kick 15, a heavy attack 25, a dash 30, an active ability 35 (the ultimate never loads); "
    "the load of a key fades (15 per second) once it rests for 1.2 s. A key loaded to 100 shorts out: an amber backlash "
    "(10 damage and Shock that no dodge or guard avoids) and the key is locked for 3.5 s. Each key shows its load as an "
    "amber strip in the HUD. Varying actions keeps every key usable; repeating one breaks it.",
    "Phases: Amber Pulse - the domain at normal speed; Network Drain (below 66%) - three amber nodes seal the heart, "
    "keys load 1.3 times faster and the domain drinks 6 personal resource per second (spend it or lose it); Amber Chain "
    "(below 33%) - keys load 1.6 times faster and the heart charges the Amber Cascade over 16 s (damage to the heart "
    "slows the charge); at full charge a 2 s warning covers the whole floor, then 30 unblockable damage strikes every "
    "hero who does not dodge at that moment. An Awakening used in the domain breaks the cascade at once and exposes "
    "the heart for 4 s - the team chooses when to spend its ultimates.",
]
RUSSIAN_ANCHOR = ("Проверяет управление ресурсом героя. Перегружает способности, наказывает бездумное повторение действий и "
                  "заставляет команду выбирать моменты для предельных способностей, рывков и затрат ресурса.")
RUSSIAN = [
    "Аспект Люмар, прототип: 1600 здоровья, на 10% меньше урона; янтарное сердце диаметром 5 м со светящимися жилами "
    "висит в 9 м над круглым янтарным полом (66 м, по краю пилоны сети) за северным краем города, удерживаемое цепями "
    "из янтарных звеньев; столп янтарного света высотой 120 м виден из любой точки области. Слабая точка — бирюзовое "
    "ядро сердца. Атаки: янтарный хлыст по линии (14 урона, Шок), кольцо пульса вокруг сердца, метки цепей под героями, "
    "в последней фазе шесть радиальных линий.",
    "Янтарный Домен (закон этого Хранителя): на его полу каждое действие героя нагружает свою клавишу — быстрый удар 10, "
    "блок 12, пинок 15, тяжёлая атака 25, рывок 30, активная способность 35 (ульта не нагружается); нагрузка клавиши "
    "спадает (15 в секунду), когда она отдыхает 1,2 с. Клавиша, нагруженная до 100, замыкает: янтарный обратный удар "
    "(10 урона и Шок, от которых не спасают ни рывок, ни блок), и клавиша блокируется на 3,5 с. Нагрузку каждой клавиши "
    "показывает янтарная полоска в HUD. Разнообразие действий держит клавиши рабочими, повторение одного их ломает.",
    "Фазы: Янтарный Пульс — домен с обычной скоростью; Осушение Сети (ниже 66%) — три янтарных узла запечатывают "
    "сердце, клавиши нагружаются в 1,3 раза быстрее, и домен выпивает 6 личного ресурса в секунду (потрать или "
    "потеряешь); Янтарная Цепь (ниже 33%) — клавиши нагружаются в 1,6 раза быстрее, и сердце 16 с копит Янтарный "
    "Каскад (урон по сердцу замедляет заряд); на полном заряде предупреждение на 2 с накрывает весь пол, затем 30 "
    "неблокируемого урона бьёт каждого героя, который в этот момент не сделал рывок. Пробуждение, использованное в "
    "домене, сразу ломает каскад и открывает сердце на 4 с — команда выбирает, когда тратить ульты.",
]


if __name__ == "__main__":
    for file_name, anchor, paragraphs in (("Eng/Everlost_GDD_15-19_Eng.docx", ENGLISH_ANCHOR, ENGLISH),
                                          ("Rus/Everlost_GDD_15-19_Rus.docx", RUSSIAN_ANCHOR, RUSSIAN)):
        document = GddDocument(os.path.join(DOCUMENTS, file_name.replace("/", "/Word/", 1)))
        previous = anchor
        for text in paragraphs:
            document.insert_after(previous, text, like_text=anchor)
            previous = text
        for change in document.save():
            print(file_name, "|", change[:90])
