"""
GDD update of 2026-11-03, both languages (python -X utf8 Tools/GddUpdates/Movement_2026_11_03.py). Safe to run again.
The owner's corrections of 2026-11-02 evening: no run key (the run builds up, Shift only dashes), heavier gravity, every
hero's own dodge (the Risk of Rain 2 way), health emblems as the heroes' insides, melee hits by colliders, the menu's
picture and Controls page; the version.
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
    for anchor, text in inserts:
        if not doc.has(text):
            doc.insert_after(anchor, text, anchor)
    for change in doc.save():
        print(change[:110])


ENG_MOVE_OLD = "A dodge avoids a readable attack, is limited, does not erase every mistake, opens a counterattack and reads through animation. Movement follows Deadlock (the owner's decision of 2026-11-02): the default pace is a jog, and a run kept in one direction builds up speed by itself; Shift dashes and keeps the run while held; Space jumps, and in the air jumps a second time; a jump during a dash is a long dash jump; Ctrl slides out of a run. The dash and the second jump cost stamina: three charges that refill by themselves (prototype: one in 2.4 s, the run builds up to +18% in 1.6 s). The dash gives no invulnerability, the dodge (E) does. Walk is a toggle. Every hero climbs obstacles up to about 5 m and vaults thin ones with the jump button. Verticality serves combat too."
ENG_MOVE_NEW = "A dodge avoids a readable attack, is limited, does not erase every mistake, opens a counterattack and reads through animation. Movement follows Deadlock (the owner's decisions of 2026-11-02): there is no run key; a run starts a little below the jog and, kept in one direction, builds up to a sprint (prototype: from 80% to 145% of the jog in 1.2 s; a sharp turn loses half of it). Shift dashes; Space jumps, and in the air jumps a second time; a jump during a dash is a long dash jump; Ctrl slides out of a run. The dash and the second jump cost stamina: three charges that refill by themselves (one in 2.4 s). Heroes are heavy and obey the stick in the air (gravity x5 of the world's scale, a jump of about 4.3 m). The dash gives no invulnerability. E is every hero's own dodge, the Risk of Rain 2 way: Hans an Iron Roll, Gwil a Backflip, Gark a Grim Stride that shoves enemies aside, Lancer a Pole Vault, Nemo and Zart a Blink, Rice a Jet Burst (in the air too), Spite vanishes in smoke, Umas a Tactical Roll, Callisto a Shield Pivot, Okin a Toria Pull, Frida a Lamp Step glide. Walk is a toggle. Every hero climbs obstacles up to about 5 m and vaults thin ones with the jump button. Verticality serves combat too."
RUS_MOVE_OLD = "Уклонение спасает от читаемой атаки, ограничено, не отменяет любую ошибку, открывает контратаку и читается по анимации. Движение как в Deadlock (решение автора от 2026-11-02): обычный темп — лёгкий бег, а бег в одном направлении сам немного разгоняется; Shift делает рывок и, если его держать, сохраняет бег; Пробел — прыжок, в воздухе второй прыжок; прыжок во время рывка — длинный прыжок с рывка; Ctrl из бега — подкат. Рывок и второй прыжок тратят выносливость: три заряда, которые восполняются сами (прототип: один за 2,4 с, разгон до +18% за 1,6 с). Рывок не даёт неуязвимости, её даёт уклонение (E). Шаг включается отдельно. Каждый герой забирается на препятствия примерно до 5 м и перемахивает тонкие кнопкой прыжка. Вертикаль служит и бою."
RUS_MOVE_NEW = "Уклонение спасает от читаемой атаки, ограничено, не отменяет любую ошибку, открывает контратаку и читается по анимации. Движение как в Deadlock (решения автора от 2026-11-02): клавиши бега нет; бег начинается чуть медленнее лёгкого бега и, если держать направление, разгоняется до спринта (прототип: от 80% до 145% лёгкого бега за 1,2 с; резкий поворот теряет половину разгона). Shift — рывок; Пробел — прыжок, в воздухе второй прыжок; прыжок во время рывка — длинный прыжок с рывка; Ctrl из бега — подкат. Рывок и второй прыжок тратят выносливость: три заряда, которые восполняются сами (один за 2,4 с). Герои тяжёлые и слушаются управления в воздухе (гравитация x5 от масштаба мира, прыжок около 4,3 м). Рывок не даёт неуязвимости. E — своё уклонение каждого героя, как в Risk of Rain 2: у Ханса Железный кувырок, у Гвила Сальто назад, у Гарка Мрачный шаг, расталкивающий врагов, у Лансера Прыжок с шестом, у Немо и Зарта Скачок, у Райса Реактивный рывок (и в воздухе), Спайт исчезает в дыму, у Умаса Тактический перекат, у Калисто Разворот щитом, у Окина Рывок Тории, у Фриды скольжение Шаг лампады. Шаг включается отдельно. Каждый герой забирается на препятствия примерно до 5 м и перемахивает тонкие кнопкой прыжка. Вертикаль служит и бою."

ENG_HEALTH_OLD = "Every hero shows health in its own way (the owner's decision of 2026-11-02): an emblem of 32 by 32 pixels that beats faster as health falls, and shards in the hero's color. Hans has a detailed heart wrapped in a chain, Gwil a coral heart pierced by an arrow, Gark an iron heart with a verdict, Lancer dragon scales, Nemo a power core, Rice a revolver cylinder, Spite a card heart, Umas lungs, Zart the seal of stability, Callisto the crown of command, Okin a heart in a gear, Frida a lamp. Machines and seals (Nemo, Okin, Zart) have straight segments instead of slanted blades. The emblems are placeholders: the 2D artist finishes them from Assets/Source/Aseprite/Vitals."
ENG_HEALTH_NEW = "Every hero shows health in its own way (the owner's decision of 2026-11-02): an emblem of 32 by 32 pixels that shows what lives inside the hero, beats faster as health falls, and shards in the hero's color. Hans has a detailed heart wrapped in a chain, Gwil a heart grown of coral, Gark a scarred, stitched heart, Lancer a dragon's heart with veins of fire, Nemo a power core, Rice a hot heart with glowing cracks, Spite a clockwork heart with a key, Umas lungs, Zart a heart held by a seal, Callisto a gilded heart, Okin a heart in a gear, Frida a flame inside her ribs. Machines and seals (Nemo, Okin, Zart) have straight segments instead of slanted blades. The emblems are placeholders: the 2D artist finishes them from Assets/Source/Aseprite/Vitals."
RUS_HEALTH_OLD = "Каждый герой показывает здоровье по-своему (решение автора от 2026-11-02): знак 32 на 32 пикселя, который бьётся чаще по мере потери здоровья, и деления в цвете героя. У Ханса детальное сердце, обвитое цепью, у Гвила коралловое сердце, пробитое стрелой, у Гарка железное сердце с вердиктом, у Лансера драконья чешуя, у Немо энергоядро, у Райса барабан револьвера, у Спайта червовая карта, у Умаса лёгкие, у Зарта печать стабильности, у Калисто корона приказа, у Окина сердце в шестерне, у Фриды лампада. У машин и печатей (Немо, Окин, Зарт) прямые деления вместо косых лезвий. Знаки — заглушки: 2D-художник доводит их по исходникам в Assets/Source/Aseprite/Vitals."
RUS_HEALTH_NEW = "Каждый герой показывает здоровье по-своему (решение автора от 2026-11-02): знак 32 на 32 пикселя показывает то, что живёт внутри героя, бьётся чаще по мере потери здоровья, деления в цвете героя. У Ханса детальное сердце, обвитое цепью, у Гвила сердце, выросшее из коралла, у Гарка сердце в шрамах и швах, у Лансера драконье сердце с огненными жилами, у Немо энергоядро, у Райса раскалённое сердце со светящимися трещинами, у Спайта заводное сердце с ключом, у Умаса лёгкие, у Зарта сердце под печатью, у Калисто позолоченное сердце, у Окина сердце в шестерне, у Фриды пламя внутри рёбер. У машин и печатей (Немо, Окин, Зарт) прямые деления вместо косых лезвий. Знаки — заглушки: 2D-художник доводит их по исходникам в Assets/Source/Aseprite/Vitals."

update(
    os.path.join(WORD, "Eng", "Afterform_GDD_Eng.docx"),
    [
        ("2.15, 2026-11-02", "2.16, 2026-11-03"),
        (ENG_MOVE_OLD, ENG_MOVE_NEW),
        (ENG_HEALTH_OLD, ENG_HEALTH_NEW),
        ("dash (1 stamina); hold to run", "dash (1 stamina)"),
        ("ability 1, by default the dodge; hero movement abilities sit on ability keys", "the hero's own dodge (a roll, a flip, a blink...)"),
        ("movement; press for a dash, hold to run", "movement; press for a dash"),
    ],
    [
        ("Categories: weapon, heavy, posture, status buildup, damage over time, environmental, boss, rift or chaos, damage to Anchors and objective objects. Every attack has a source, direction, telegraph and result. The server decides final damage; the client may play animation, sound and flash at once.",
         "Melee hits by colliders, the Dark Souls way (2026-11-02): a hero's strike is a blade-shaped volume that sweeps its arc during the active part of the swing, and only bodies it really touches are hit, at their height. Enemy area attacks keep their telegraphs (5.12): there the marked ground is the collider, so what the player reads is what hits."),
        ("Prototype (2026-11-02): the main menu stands over the Interworld itself: Continue (the save played last), New Game, Load Game (every save with its date, hero, attempts, depth and banked Echoes; Delete or RMB removes one after a question), Co-op (host, or join by address), Settings (language, screen, resolution, vertical sync, interface size, camera shake, damage numbers), Controls, Quit. Esc in the game opens the pause menu: Resume, Controls, Settings, Main Menu (an attempt waits at its last checkpoint), Quit. Keyboard, mouse and gamepad all work. The build number shows small in the bottom right corner of every screen.",
         "Since 2026-11-03 the main menu stands on the left over a pixel-art picture of the Interworld (the island with the broken Obelisk, the rift, drifting clouds, twinkling stars; a placeholder for the 2D artist, Assets/Source/Aseprite/MainMenu). The window keeps one width whatever the words. Controls is a page of the menu, a tab per group of keys. Development keys (F1, F2) do not work in menus."),
    ],
)

update(
    os.path.join(WORD, "Rus", "Afterform_GDD_Rus.docx"),
    [
        ("2.15, 2026-11-02", "2.16, 2026-11-03"),
        (RUS_MOVE_OLD, RUS_MOVE_NEW),
        (RUS_HEALTH_OLD, RUS_HEALTH_NEW),
        ("рывок (1 выносливость); удержание — бег", "рывок (1 выносливость)"),
        ("способность 1, по умолчанию уклонение; способности движения героев стоят на клавишах способностей", "своё уклонение героя (кувырок, сальто, скачок...)"),
        ("движение; нажать для рывка, удерживать для бега", "движение; нажать для рывка"),
    ],
    [
        ("Категории: оружие, тяжёлый урон, урон стойке, накопление статуса, урон со временем, окружение, босс, разлом или хаос, урон по Якорям и объектам цели. У каждой атаки есть источник, направление, телеграф и результат. Итоговый урон решает сервер; клиент может сразу играть анимацию, звук и вспышку.",
         "Попадания в ближнем бою через коллайдеры, как в Dark Souls (2026-11-02): удар героя — объём в форме клинка, который проходит свою дугу в активной части взмаха, и попадает только по телам, которых он действительно касается, на их высоте. Атаки врагов по площади сохраняют телеграфы (5.12): там коллайдер — сама размеченная земля, поэтому бьёт ровно то, что читает игрок."),
        ("Прототип (2026-11-02): главное меню стоит поверх самого Междумирья: Продолжить (последнее сохранение), Новая игра, Загрузить игру (все сохранения с датой, героем, числом попыток, глубиной и закреплёнными Отголосками; Delete или ПКМ удаляет после вопроса), Совместная игра (создать или подключиться по адресу), Настройки (язык, экран, разрешение, вертикальная синхронизация, размер интерфейса, тряска камеры, числа урона), Управление, Выйти из игры. Esc в игре открывает меню паузы: Вернуться в игру, Управление, Настройки, Главное меню (попытка ждёт на последней контрольной точке), Выйти из игры. Работают клавиатура, мышь и геймпад. Номер билда мелко виден в правом нижнем углу любого экрана.",
         "С 2026-11-03 главное меню стоит слева поверх пиксель-арт картины Междумирья (остров с разбитым Обелиском, разлом, плывущие облака, мерцающие звёзды; заглушка для 2D-художника, Assets/Source/Aseprite/MainMenu). Окно меню не меняет ширину от длины слов. Управление — страница меню, по вкладке на группу клавиш. Клавиши разработчика (F1, F2) в меню не работают."),
    ],
)
