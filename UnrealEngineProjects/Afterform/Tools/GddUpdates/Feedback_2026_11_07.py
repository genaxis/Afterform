"""
GDD update of 2026-11-07, both languages (python -X utf8 Tools/GddUpdates/Feedback_2026_11_07.py). Safe to run again.
The owner's playtest of Build 162 (solo, two computers in co-op, a gamepad): a dodge only for eight heroes and a longer
cooldown, the Interworld Boots and the cleansing shelf removed, the team waits at the Edge, co-op from the menu, the
Xbox layout and prompts, the Forge as a real dimension, the controls reference in general words, nothing unfinished
shown in the game.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditGdd import GddDocument  # noqa: E402

WORD = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents", "Word")


def update(path, replaces, inserts):
    doc = GddDocument(path)
    for old, new in replaces:
        if doc.has(old):
            doc.replace(old, new)
        else:
            # A part of a paragraph: the whole paragraph that holds it, with the part changed.
            whole = doc.find_containing(old)
            if whole:
                doc.replace(whole, whole.replace(old, new))
    for entry in inserts:
        anchor, text = entry[0], entry[1]
        if anchor is None:
            # Anchored by a part of a paragraph.
            anchor = doc.find_containing(entry[2])
        if not doc.has(text):
            doc.insert_after(anchor, text, anchor)
    for change in doc.save():
        print(change[:110])


ENG_DODGE_OLD = "E is every hero's own dodge, the Risk of Rain 2 way: Hans an Iron Roll, Gwil a Backflip, Gark a Grim Stride that shoves enemies aside, Lancer a Pole Vault, Nemo and Zart a Blink, Rice a Jet Burst (in the air too), Spite vanishes in smoke, Umas a Tactical Roll, Callisto a Shield Pivot, Okin a Toria Pull, Frida a Lamp Step glide."
ENG_DODGE_NEW = "E is a hero's own dodge, the Risk of Rain 2 way, and since 2026-11-07 only eight heroes have one (the owner's decision): Hans an Iron Roll, Gwil a Backflip, Gark a Grim Stride that shoves enemies aside, Lancer a Pole Vault, Zart a Blink, Spite vanishes in smoke, Callisto a Shield Pivot, Frida a Lamp Step glide. Nemo, Rice, Umas and Okin escape with a skill of their own kit (Servo Step, Reactive Shift, Relocate Cover, Command Dash) and the shared dash. A dodge is a rare, decisive answer, not a second dash: it recovers in 3.5 to 5 s (prototype; values in Afterform_GameData, sheet HERO KITS)."
RUS_DODGE_OLD = "E — своё уклонение каждого героя, как в Risk of Rain 2: у Ханса Железный кувырок, у Гвила Сальто назад, у Гарка Мрачный шаг, расталкивающий врагов, у Лансера Прыжок с шестом, у Немо и Зарта Скачок, у Райса Реактивный рывок (и в воздухе), Спайт исчезает в дыму, у Умаса Тактический перекат, у Калисто Разворот щитом, у Окина Рывок Тории, у Фриды скольжение Шаг лампады."
RUS_DODGE_NEW = "E — своё уклонение героя, как в Risk of Rain 2, и с 2026-11-07 оно есть только у восьми героев (решение автора): у Ханса Железный кувырок, у Гвила Сальто назад, у Гарка Мрачный шаг, расталкивающий врагов, у Лансера Прыжок с шестом, у Зарта Скачок, Спайт исчезает в дыму, у Калисто Разворот щитом, у Фриды скольжение Шаг лампады. Немо, Райс, Умас и Окин уходят от удара умением своего набора (Сервошаг, Реактивный сдвиг, Смена укрытия, Командный рывок) и общим рывком. Уклонение — редкий решающий ответ, а не второй рывок: оно восстанавливается 3,5–5 с (прототип; значения в Afterform_GameData, лист HERO KITS)."

ENG_SHOP_OLD = "Prototype: a shop stands next to the exits of every dimension as six crystals in the world: healing, cleansing, two artifacts, new goods and a resource refill. The goal's free reward stands the same way: three crystals, one to take. Seven artifacts of the registry work so far. Values: Afterform_GameData, sheets ARTIFACTS and ECONOMY."
ENG_SHOP_NEW = "Prototype: a shop stands next to the exits of every dimension as six crystals in the world: healing, three artifacts, new goods and a resource refill (or lowering Instability). There is no cleansing shelf since 2026-11-07 (the owner's decision): by the time the shop opens, the effects have worn off by themselves. The goal's free reward stands the same way: three crystals, one to take. Seven artifacts of the registry work so far; the Vessel of Echoes (resource over the maximum becomes Awakening charge) replaced the Interworld Boots, whose free dodge after a portal changed nothing. Values: Afterform_GameData, sheets ARTIFACTS and ECONOMY."
RUS_SHOP_OLD = "Прототип: магазин стоит рядом с выходами каждого измерения: шесть кристаллов в мире — лечение, очищение, два артефакта, новые товары и восполнение ресурса. Свободная награда за цель стоит так же: три кристалла, взять можно один. Пока работают семь артефактов реестра. Значения: Afterform_GameData, листы ARTIFACTS и ECONOMY."
RUS_SHOP_NEW = "Прототип: магазин стоит рядом с выходами каждого измерения: шесть кристаллов в мире — лечение, три артефакта, новые товары и восполнение ресурса (или снижение Нестабильности). Полки очищения нет с 2026-11-07 (решение автора): к открытию магазина эффекты уже спадают сами. Свободная награда за цель стоит так же: три кристалла, взять можно один. Пока работают семь артефактов реестра; Сосуд Отголосков (ресурс сверх максимума становится зарядом Пробуждения) заменил Сапоги Междумирья, чьё бесплатное уклонение после портала ничего не меняло. Значения: Afterform_GameData, листы ARTIFACTS и ECONOMY."

ENG_DIM_OLD = "Version 1.0 has 6 dimensions: Forge of Heavenly Chains, Amber Metropolis, Silicon Terraces, Archive of the Nameless, River of Captured Faces and Entropy Engine. The others arrive in updates. Dimensions built in the prototype: Forge of Heavenly Chains (test arena), Amber Metropolis, Silicon Terraces. Attacks, phases and prototype values of each enemy: sheets ENEMIES and BOSSES."
ENG_DIM_NEW = ENG_DIM_OLD.replace(" (test arena)", "")
RUS_DIM_OLD = "В версии 1.0 будет 6 измерений: Кузня Небесных Цепей, Янтарный Метрополис, Кремниевые Террасы, Архив Безымянных, Река Украденных Лиц и Двигатель Энтропии. Остальные выйдут обновлениями. В прототипе собраны измерения: Кузня Небесных Цепей (тестовая арена), Янтарный Метрополис, Кремниевые Террасы. Атаки, фазы и значения прототипа для каждого врага: листы ENEMIES и BOSSES."
RUS_DIM_NEW = RUS_DIM_OLD.replace(" (тестовая арена)", "")
ENG_FORGE = "Prototype (2026-11-07): the Forge of Heavenly Chains is a dimension of its own, about 350 by 380 m: islands of forged iron over the abyss joined by bridges. Landing (the start, calm), the Anvil Plain with the Great Anchor seen from everywhere, packs and a toxic vent, the Slag Pits 6 m lower with furnaces, burning ground and the heavy camp, the Chain Bridge island of the mini-boss Warden of the Celestial Chain, the Chain Node with the goal (the Chain Herald) and the exits, the Great Furnace of Talos Varlo (the culmination) and the Guardian's Ring of the Aspect of Tarvel. A broken bridge is a shortcut to jump. The blocks are placeholders for the environment kit."
RUS_FORGE = "Прототип (2026-11-07): Кузня Небесных Цепей — отдельное измерение примерно 350 на 380 м: острова кованого железа над бездной, связанные мостами. Причал (старт, спокойно), Равнина Наковален с Великим Якорем, видным отовсюду, стаями и ядовитым выходом шлака, Шлаковые Ямы на 6 м ниже с печами, горящей землёй и тяжёлым лагерем, остров Цепного Моста с мини-боссом Стражем Небесной Цепи, Цепной Узел с целью (Глашатай Цепей) и выходами, Великое Горнило Талоса Варло (кульминация) и Кольцо Стража с Аспектом Тарвела. Сломанный мост — короткий путь прыжком. Блоки — заглушки под набор окружения."

ENG_COOP_OLD = "Not built yet: reconnection, a host-down message, ready check and leader, Soul Ether, Return Sparks. How to check: Afterform_CoopTest."
ENG_COOP_NEW = "Not built yet: reconnection, a host-down message, leader, Soul Ether, Return Sparks. How to check: Afterform_CoopTest."
RUS_COOP_OLD = "Ещё нет: переподключения, сообщения о падении хоста, проверки готовности и лидера, Эфира души, Искр Возврата. Как проверить: Afterform_CoopTest."
RUS_COOP_NEW = "Ещё нет: переподключения, сообщения о падении хоста, лидера, Эфира души, Искр Возврата. Как проверить: Afterform_CoopTest."
ENG_COOP = "Since 2026-11-07 (the owner's test on two computers): playing together needs no console. Host a game opens the hub and announces it on the local network; a friend sees it under Co-op - Games nearby and joins with one press, or types or pastes the host's address (the host sees its addresses on the Co-op page and in the pause menu; port 7777). A virtual LAN (Radmin VPN, ZeroTier) makes \"nearby\" work over the internet; an internet lobby needs Steam or Epic Online Services later. The jump from the Immersion Edge waits for the team: it starts the attempt only when every player stands at the end of the bridge or is already falling; a player who jumps early is put back on the bridge and everyone sees how many are ready. A guest no longer sees the testers' hero pedestals in dimensions, sees the boss's terrace field hints, and sees enemies and warnings as far as the host does (450 m of network relevancy for the world of three times human scale)."
RUS_COOP = "С 2026-11-07 (проверка автора на двух компьютерах): совместной игре не нужна консоль. \"Создать игру\" открывает хаб и объявляет игру в локальной сети; друг видит её в разделе Совместная игра - Игры рядом и подключается одним нажатием, либо вводит или вставляет адрес хоста (хост видит свои адреса на странице совместной игры и в меню паузы; порт 7777). Виртуальная сеть (Radmin VPN, ZeroTier) позволяет играть \"рядом\" через интернет; лобби в интернете потребует позже Steam или Epic Online Services. Прыжок с Края Погружения ждёт команду: попытка начинается, только когда каждый игрок стоит в конце моста или уже падает; прыгнувшего раньше возвращает на мост, и все видят, сколько готово. Гость больше не видит пьедесталы героев для тестов в измерениях, видит подсказки поля террас босса и видит врагов и предупреждения так же далеко, как хост (450 м сетевой видимости для мира в три человеческих масштаба)."

ENG_PAD_OLD = "Settings: sensitivity, axis inversion, vibration, aim assist, dead zones."
ENG_PAD_NEW = "Settings: sensitivity, axis inversion, vibration, aim assist, dead zones. Prototype (2026-11-07, Xbox layout): left stick moves, right stick turns the camera at a speed with a curve, L3 dash, R3 slide, A jump and climb, B dodge, X interact (hold: restore an ally), Y Awakening, RB the first skill, LB the second, RT attack (hold: heavy), LT stance or aim, D-pad up ping, down special action, left walk, right close strike, Menu pause, View the controls reference. In menus: D-pad or left stick, A to choose, B back. Settings already built: button prompts (the device used last, keyboard and mouse, or Xbox), stick dead zone (radial, 20% by default), stick camera speed, inverted up and down. With the gamepad the interface draws its buttons (A, B, X, Y in their colors; LB, RT, D-pad as small caps) under the ability slots, in hints and texts."
RUS_PAD_OLD = "Настройки: чувствительность, инверсия осей, вибрация, помощь в прицеливании, мёртвые зоны."
RUS_PAD_NEW = "Настройки: чувствительность, инверсия осей, вибрация, помощь в прицеливании, мёртвые зоны. Прототип (2026-11-07, раскладка Xbox): левый стик — движение, правый — поворот камеры со скоростью и кривой, L3 рывок, R3 подкат, A прыжок и подъём, B уклонение, X действие (удержание: поднять союзника), Y Пробуждение, RB первое умение, LB второе, RT атака (удержание: тяжёлая), LT стойка или прицел, крестовина вверх метка, вниз особое действие, влево шаг, вправо ближний удар, Menu пауза, View справка по управлению. В меню: крестовина или левый стик, A выбрать, B назад. Уже есть настройки: подсказки кнопок (последнее устройство, клавиатура и мышь или Xbox), мёртвая зона стиков (круговая, по умолчанию 20%), скорость камеры стиком, инверсия вверх и вниз. С геймпадом интерфейс рисует его кнопки (A, B, X, Y в их цветах; LB, RT, крестовину маленькими клавишами) под слотами умений, в подсказках и текстах."

ENG_SHOWN = "Nothing that is still being made is shown in the game (the owner's rule of 2026-11-07): no locked slots for keys a hero does not use, no \"not in the prototype yet\" lines, the Obelisk shows only the Return Tree nodes that work. The controls reference speaks of keys in general words (first skill, second skill, Awakening), the same for every hero; the names of a hero's skills are in the tooltips of the ability slots."
RUS_SHOWN = "В игре не показывается то, что ещё делается (правило автора от 2026-11-07): нет закрытых слотов для клавиш, которыми герой не пользуется, нет строк \"пока нет в прототипе\", Обелиск показывает только работающие узлы Древа Возвращения. Справка по управлению называет клавиши общими словами (первое умение, второе умение, Пробуждение), одинаково для всех героев; названия умений героя — в подсказках слотов умений."

update(
    os.path.join(WORD, "Eng", "Afterform_GDD_Eng.docx"),
    [
        ("2.16, 2026-11-03", "2.17, 2026-11-07"),
        (ENG_DODGE_OLD, ENG_DODGE_NEW),
        (ENG_SHOP_OLD, ENG_SHOP_NEW),
        (ENG_DIM_OLD, ENG_DIM_NEW),
        (ENG_COOP_OLD, ENG_COOP_NEW),
        (ENG_PAD_OLD, ENG_PAD_NEW),
        ("Safe or dangerous portal; quick objective or extra points of interest; stable or cursed reward; spend currency on healing, upgrade, cleansing or reroll; reduce Instability or endure it for loot; return or go deeper; in co-op, risk for a fallen ally. The player must feel \"I chose this risk\".", "Safe or dangerous portal; quick objective or extra points of interest; stable or cursed reward; spend currency on healing, upgrade or reroll; reduce Instability or endure it for loot; return or go deeper; in co-op, risk for a fallen ally. The player must feel \"I chose this risk\"."),
    ],
    [
        (ENG_DIM_NEW, ENG_FORGE),
        (None, ENG_COOP, ENG_COOP_NEW),
        ("Each ability shows an icon, key, cooldown and state: ready, cooling down, no resource, blocked, enhanced, modified, active. The ultimate has a separate indicator with visual accumulation. Every press of an ability key answers above its slot: the name in gold, or a red reason in the words of the world (21.26).", ENG_SHOWN),
    ],
)

update(
    os.path.join(WORD, "Rus", "Afterform_GDD_Rus.docx"),
    [
        ("2.16, 2026-11-03", "2.17, 2026-11-07"),
        (RUS_DODGE_OLD, RUS_DODGE_NEW),
        (RUS_SHOP_OLD, RUS_SHOP_NEW),
        (RUS_DIM_OLD, RUS_DIM_NEW),
        (RUS_COOP_OLD, RUS_COOP_NEW),
        (RUS_PAD_OLD, RUS_PAD_NEW),
        ("Безопасный или опасный портал; быстрая цель или дополнительные точки интереса; стабильная или проклятая награда; потратить валюту на лечение, улучшение, очищение или переброс; снизить Нестабильность или терпеть ради добычи; вернуться или идти глубже; в кооперативе рискнуть ради павшего союзника. Игрок должен чувствовать: «я сам выбрал этот риск».", "Безопасный или опасный портал; быстрая цель или дополнительные точки интереса; стабильная или проклятая награда; потратить валюту на лечение, улучшение или переброс; снизить Нестабильность или терпеть ради добычи; вернуться или идти глубже; в кооперативе рискнуть ради павшего союзника. Игрок должен чувствовать: «я сам выбрал этот риск»."),
    ],
    [
        (RUS_DIM_NEW, RUS_FORGE),
        (None, RUS_COOP, RUS_COOP_NEW),
        ("У способности есть значок, клавиша, перезарядка и состояние: готова, перезаряжается, нет ресурса, заблокирована, усилена, изменена, активна. У ульты отдельный индикатор с визуальным накоплением. Каждое нажатие клавиши способности отвечает над слотом: имя золотом или красная причина словами мира (21.26).", RUS_SHOWN),
    ],
)
