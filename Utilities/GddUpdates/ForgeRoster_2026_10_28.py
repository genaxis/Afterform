"""
GDD update of 2026-10-28, both languages (python -X utf8 Utilities/GddUpdates/ForgeRoster_2026_10_28.py). Safe to run again.
- 14.12: prototype values of Bleeding (match Source/Everlost/Private/Characters/StatusEffectsComponent_AF.cpp);
- 15, Forge of Celestial Chains: the fall rule (AFallZone_AF, ACharacterBase_AF::HandleFallIntoAbyss), the Anchor Acolyte
  and the Celestial Hook-Executioner prototypes (match Utilities/CreateTestContent.py).
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from EditGdd import GddDocument  # noqa: E402
import StatusEffects_2026_10_27 as MvpEffects  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
# ---------- 14.12: Bleeding (after the prototype paragraph of the MVP effects) ----------
ENGLISH_EFFECTS_ANCHOR = MvpEffects.ENGLISH_TEXT
ENGLISH_BLEEDING = (
    "Bleeding, prototype values: it hurts only while the character is active — running (faster than walking), sprinting, "
    "dashing, attacking or climbing: 1.5 / 3 / 4.5 damage per second; standing still or walking costs nothing. A dash or a "
    "hit taken opens the wounds: one extra tick (at most every 0.5 s); at tier III it is a burst of 8 damage instead (at "
    "most once every 2 s). Healing −20% at tier II, −35% at tier III (shared cap 55%). Calm state: 3 seconds without "
    "activity lower Bleeding by one tier, but never below tier I — a bandage is still needed. Open wounds take Poison "
    "buildup 20% faster. Durations 10 / 12 / 14 s follow the table. Prototype sources: the Celestial Hook-Executioner's "
    "harpoon and cleaver.")
RUSSIAN_EFFECTS_ANCHOR = MvpEffects.RUSSIAN_TEXT
RUSSIAN_BLEEDING = (
    "Кровотечение, значения прототипа: ранит только пока персонаж активен — бежит (быстрее шага), ускоряется (Shift), "
    "делает рывок, атакует или залезает: 1,5 / 3 / 4,5 урона в секунду; стоять или идти шагом безопасно. Рывок или полученный "
    "удар вскрывают раны: один дополнительный тик (не чаще раза в 0,5 с); на уровне III вместо этого всплеск 8 урона "
    "(не чаще раза в 2 с). Лечение −20% на уровне II, −35% на уровне III (общий предел 55%). Спокойное состояние: "
    "3 секунды без активности снижают Кровотечение на один уровень, но не ниже I — бинт всё равно нужен. Открытые раны "
    "набирают Отравление на 20% быстрее. Длительности 10 / 12 / 14 с — по таблице. Источники в прототипе: гарпун и "
    "тесак Небесного Палача-Крюка.")

# ---------- 15: the fall rule (after the Forge combat principle) ----------
ENGLISH_PRINCIPLE = ("Combat principle: the player must control positioning, prevent chains from dragging them into danger, "
                     "and read heavy attacks correctly.")
ENGLISH_FALL = (
    "Falling, prototype rule: a hero who falls off a platform loses 15% of maximum health (a fall alone never kills) and "
    "returns to the last ground they stood on, invulnerable for 1.5 s; an enemy that falls dies. Falls are a positioning "
    "cost, not an instant death.")
RUSSIAN_PRINCIPLE = ("Боевой принцип: игрок должен контролировать позицию, не давать цепям вытянуть себя в опасную зону "
                     "и правильно читать тяжёлые удары.")
RUSSIAN_FALL = (
    "Падение, правило прототипа: герой, упавший с платформы, теряет 15% максимального здоровья (само падение никогда не "
    "убивает) и возвращается на последнюю землю, на которой стоял, с неуязвимостью на 1,5 с; упавший враг погибает. "
    "Падение — цена ошибки позиции, а не мгновенная смерть.")

# ---------- 15: Anchor Acolyte and Celestial Hook-Executioner ----------
ENGLISH_ACOLYTE_ANCHOR = "Anchor Acolyte — support. Protects a chain anchor or strengthens nearby enemies."
ENGLISH_ACOLYTE = (
    "Anchor Acolyte, prototype: 45 health, a grey robed figure 5.4 m tall with a small anchor floating above its head "
    "(the weak point, high up). Glowing chains bind it to up to three closest allies within 21 m (other supports "
    "excluded); while chained they take 30% less damage from hits. It keeps behind its allies and throws small anchor "
    "bolts (6 damage). Killing it breaks every chain at once: the priority target.")
RUSSIAN_ACOLYTE_ANCHOR = "Аколит Якоря — поддержка. Защищает цепной якорь или усиливает ближайших врагов."
RUSSIAN_ACOLYTE = (
    "Аколит Якоря, прототип: 45 здоровья, серая фигура в балахоне ростом 5,4 м с маленьким якорем, парящим над головой "
    "(слабая точка, высоко). Светящиеся цепи связывают его максимум с тремя ближайшими союзниками в радиусе 21 м (кроме "
    "других поддержек); пока цепь держит, они получают на 30% меньше урона от ударов. Держится за спинами союзников "
    "и бросает маленькие якоря (6 урона). Его смерть разом рвёт все цепи — приоритетная цель.")

ENGLISH_HOOK_ANCHOR = ("Celestial Hook-Executioner — position control. Grabs a player or ally and drags them toward the "
                       "edge of a platform.")
ENGLISH_HOOK = (
    "Celestial Hook-Executioner, prototype: elite, 170 health, 8.6 m tall, a hooded executioner with a chain winch on its "
    "chest (the weak point) and a harpoon hook. Harpoon: a line 33 m long (1.5 s warning), 10 damage and Bleeding; the "
    "hooked hero is dragged up to 21 m toward the nearest edge of the ground and goes over it if the edge is closer "
    "(a fall); with no edge nearby the hook pulls the hero to the Executioner. A dodge escapes the hook. Cleaver: a "
    "sweep around it when heroes come close, 16 damage and Bleeding. In the test area it waits 12 m from the west edge.")
RUSSIAN_HOOK_ANCHOR = "Небесный Палач-Крюк — контроль позиции. Хватает игрока или союзника и тянет к краю платформы."
RUSSIAN_HOOK = (
    "Небесный Палач-Крюк, прототип: элита, 170 здоровья, рост 8,6 м, палач в капюшоне с цепной лебёдкой на груди "
    "(слабая точка) и гарпуном-крюком. Гарпун: линия 33 м (предупреждение 1,5 с), 10 урона и Кровотечение; пойманного "
    "героя тащит до 21 м к ближайшему краю земли и сбрасывает с него, если край ближе (падение); если края рядом нет, "
    "крюк подтягивает героя к Палачу. Уклонение спасает от крюка. Тесак: взмах вокруг себя, когда герои подходят "
    "близко, 16 урона и Кровотечение. В тестовой области стоит в 12 м от западного края.")


if __name__ == "__main__":
    edits = (
        ("Eng/Everlost_GDD_10-14_Eng.docx", [(ENGLISH_EFFECTS_ANCHOR, ENGLISH_BLEEDING)]),
        ("Rus/Everlost_GDD_10-14_Rus.docx", [(RUSSIAN_EFFECTS_ANCHOR, RUSSIAN_BLEEDING)]),
        ("Eng/Everlost_GDD_15-19_Eng.docx", [(ENGLISH_PRINCIPLE, ENGLISH_FALL), (ENGLISH_ACOLYTE_ANCHOR, ENGLISH_ACOLYTE),
                                            (ENGLISH_HOOK_ANCHOR, ENGLISH_HOOK)]),
        ("Rus/Everlost_GDD_15-19_Rus.docx", [(RUSSIAN_PRINCIPLE, RUSSIAN_FALL), (RUSSIAN_ACOLYTE_ANCHOR, RUSSIAN_ACOLYTE),
                                            (RUSSIAN_HOOK_ANCHOR, RUSSIAN_HOOK)]),
    )
    for file_name, pairs in edits:
        document = GddDocument(os.path.join(DOCUMENTS, file_name.replace("/", "/Word/", 1)))
        for anchor, text in pairs:
            # Each new paragraph is styled like its anchor (as the earlier prototype paragraphs).
            document.insert_after(anchor, text)
        for change in document.save():
            print(file_name, "|", change[:90])
