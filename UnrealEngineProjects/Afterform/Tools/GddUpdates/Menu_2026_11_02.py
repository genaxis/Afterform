"""
GDD update of 2026-11-02, both languages (python -X utf8 Tools/GddUpdates/Menu_2026_11_02.py). Safe to run again.
The owner's decisions of 2026-11-02: the game's menu (6.2), movement the Deadlock way (14.6, 21.15, 21.16), an emblem of
health for every hero (21.3), ability descriptions with marked words (21.5), saves without a limit (23.2); the version.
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
    # The action cell of Shift: its word ("run") repeats elsewhere, so it is found after its key cell.
    english = "Eng" in os.path.basename(path)
    doc.replace_next("Shift", "run" if english else "бег", "dash (1 stamina); hold to run" if english else "рывок (1 выносливость); удержание — бег")
    for anchor, text in inserts:
        if not doc.has(text):
            doc.insert_after(anchor, text, anchor)
    for change in doc.save():
        print(change[:110])


update(
    os.path.join(WORD, "Eng", "Afterform_GDD_Eng.docx"),
    [
        ("2.14, 2026-11-02", "2.15, 2026-11-02"),
        ("A dodge avoids a readable attack, is limited, does not erase every mistake, opens a counterattack and reads through animation. Default pace is a jog; holding Run speeds up; Walk is a toggle. Every hero climbs obstacles up to about 5 m and vaults thin ones with the jump button. Verticality serves combat too.",
         "A dodge avoids a readable attack, is limited, does not erase every mistake, opens a counterattack and reads through animation. Movement follows Deadlock (the owner's decision of 2026-11-02): the default pace is a jog, and a run kept in one direction builds up speed by itself; Shift dashes and keeps the run while held; Space jumps, and in the air jumps a second time; a jump during a dash is a long dash jump; Ctrl slides out of a run. The dash and the second jump cost stamina: three charges that refill by themselves (prototype: one in 2.4 s, the run builds up to +18% in 1.6 s). The dash gives no invulnerability, the dodge (E) does. Walk is a toggle. Every hero climbs obstacles up to about 5 m and vaults thin ones with the jump button. Verticality serves combat too."),
        ("Shift (hold)", "Shift"),
        ("jump; climb or vault in front of an obstacle", "jump; again in the air a second jump (1 stamina); climb or vault in front of an obstacle"),
        ("ability 1, by default dash or dodge; movement abilities sit on ability keys, not on Shift",
         "ability 1, by default the dodge; hero movement abilities sit on ability keys"),
        ("Heroes may change individual actions without breaking muscle memory. Left Ctrl stays free for crouching or cover. M is not used because there is no map.",
         "Heroes may change individual actions without breaking muscle memory. Left Ctrl slides out of a run. M is not used because there is no map."),
        ("movement; press and hold to run", "movement; press for a dash, hold to run"),
        ("Three manual profiles, one autosave inside the profile, one backup and one temporary write file. A profile holds heroes, campaign, Return Tree, Codex, currencies and first-launch settings. Every file has a header with versions, IDs, counters and hashes.",
         "Saves without a limit (the owner's decision of 2026-11-02): a new game takes the next free number, a removed save's number is not given out again at once. Each save has one autosave inside, one backup and one temporary write file. A save holds heroes, campaign, Return Tree, Codex, currencies and first-launch settings. Every file has a header with versions, IDs, counters and hashes."),
        ("First version: SaveIndex, 3 profiles, ProfileSave, solo RunSave, settings, schema version, one backup, simple migration, cloud consent, manual conflict screen.",
         "First version: SaveIndex, saves without a limit, ProfileSave, solo RunSave, settings, schema version, one backup, simple migration, cloud consent, manual conflict screen."),
    ],
    [

        ("On first launch only Start, Settings and Quit are shown. After the first return to the Interworld the menu adds Continue, Select Save, New Game, Co-op, Codex and Credits. A profile card shows name, play time, last hero, progress, unlocked dimensions, last save date and cloud status. The Codex opens entries on first encounter.",
         "Prototype (2026-11-02): the main menu stands over the Interworld itself: Continue (the save played last), New Game, Load Game (every save with its date, hero, attempts, depth and banked Echoes; Delete or RMB removes one after a question), Co-op (host, or join by address), Settings (language, screen, resolution, vertical sync, interface size, camera shake, damage numbers), Controls, Quit. Esc in the game opens the pause menu: Resume, Controls, Settings, Main Menu (an attempt waits at its last checkpoint), Quit. Keyboard, mouse and gamepad all work. The build number shows small in the bottom right corner of every screen."),
        ("Health is prominent. At low health the frame cracks and pulses without hiding telegraphs. Three levels: warning, danger, near death. In co-op the player sees who is hurt, who is a soul and where the Shell is, without a menu.",
         "Every hero shows health in its own way (the owner's decision of 2026-11-02): an emblem of 32 by 32 pixels that beats faster as health falls, and shards in the hero's color. Hans has a detailed heart wrapped in a chain, Gwil a coral heart pierced by an arrow, Gark an iron heart with a verdict, Lancer dragon scales, Nemo a power core, Rice a revolver cylinder, Spite a card heart, Umas lungs, Zart the seal of stability, Callisto the crown of command, Okin a heart in a gear, Frida a lamp. Machines and seals (Nemo, Okin, Zart) have straight segments instead of slanted blades. The emblems are placeholders: the 2D artist finishes them from Assets/Source/Aseprite/Vitals."),
        ("Each ability shows an icon, key, cooldown and state: ready, cooling down, no resource, blocked, enhanced, modified, active. The ultimate has a separate indicator with visual accumulation. Every press of an ability key answers above its slot: the name in gold, or a red reason in the words of the world (21.26).",
         "Pointing at an ability (Left Alt) tells what it is for in one or two sentences, and the words that carry its point are colored: key terms gold, damage red, protection and healing green, control violet, numbers and time pale blue (2026-11-02)."),
    ],
)

update(
    os.path.join(WORD, "Rus", "Afterform_GDD_Rus.docx"),
    [
        ("2.14, 2026-11-02", "2.15, 2026-11-02"),
        ("Уклонение спасает от читаемой атаки, ограничено, не отменяет любую ошибку, открывает контратаку и читается по анимации. Обычный темп — лёгкий бег; удержание Бега ускоряет; Шаг включается отдельно. Каждый герой забирается на препятствия примерно до 5 м и перемахивает тонкие кнопкой прыжка. Вертикаль служит и бою.",
         "Уклонение спасает от читаемой атаки, ограничено, не отменяет любую ошибку, открывает контратаку и читается по анимации. Движение как в Deadlock (решение автора от 2026-11-02): обычный темп — лёгкий бег, а бег в одном направлении сам немного разгоняется; Shift делает рывок и, если его держать, сохраняет бег; Пробел — прыжок, в воздухе второй прыжок; прыжок во время рывка — длинный прыжок с рывка; Ctrl из бега — подкат. Рывок и второй прыжок тратят выносливость: три заряда, которые восполняются сами (прототип: один за 2,4 с, разгон до +18% за 1,6 с). Рывок не даёт неуязвимости, её даёт уклонение (E). Шаг включается отдельно. Каждый герой забирается на препятствия примерно до 5 м и перемахивает тонкие кнопкой прыжка. Вертикаль служит и бою."),
        ("Shift (удержание)", "Shift"),
        ("прыжок; перед препятствием забраться или перемахнуть", "прыжок; в воздухе второй прыжок (1 выносливость); перед препятствием забраться или перемахнуть"),
        ("способность 1, по умолчанию рывок или уклонение; способности движения стоят на клавишах способностей, а не на Shift",
         "способность 1, по умолчанию уклонение; способности движения героев стоят на клавишах способностей"),
        ("Герои могут менять отдельные действия, не ломая мышечную память. Левый Ctrl свободен для приседа или укрытия. M не используется, потому что карты нет.",
         "Герои могут менять отдельные действия, не ломая мышечную память. Левый Ctrl — подкат из бега. M не используется, потому что карты нет."),
        ("движение; нажать и удерживать для бега", "движение; нажать для рывка, удерживать для бега"),
        ("Три ручных профиля, одно автосохранение внутри профиля, одна резервная копия и один временный файл записи. Профиль хранит героев, кампанию, Древо Возвращения, Кодекс, валюты и настройки первого запуска. В каждом файле есть заголовок с версиями, ID, счётчиками и хешами.",
         "Сохранений сколько угодно (решение автора от 2026-11-02): новая игра берёт следующий свободный номер, номер удалённого сохранения сразу заново не выдаётся. У каждого сохранения одно автосохранение внутри, одна резервная копия и один временный файл записи. Сохранение хранит героев, кампанию, Древо Возвращения, Кодекс, валюты и настройки первого запуска. В каждом файле есть заголовок с версиями, ID, счётчиками и хешами."),
        ("Первая версия: SaveIndex, 3 профиля, ProfileSave, соло RunSave, настройки, версия схемы, одна копия, простая миграция, согласие на облако, ручной экран конфликта.",
         "Первая версия: SaveIndex, сохранения без ограничения, ProfileSave, соло RunSave, настройки, версия схемы, одна копия, простая миграция, согласие на облако, ручной экран конфликта."),
    ],
    [

        ("При первом запуске видны только Старт, Настройки и Выход. После первого возвращения в Междумирье добавляются Продолжить, Выбор сохранения, Новая игра, Кооператив, Кодекс и Титры. Карточка профиля показывает имя, время игры, последнего героя, прогресс, открытые измерения, дату сохранения и статус облака. Записи Кодекса открываются при первой встрече.",
         "Прототип (2026-11-02): главное меню стоит поверх самого Междумирья: Продолжить (последнее сохранение), Новая игра, Загрузить игру (все сохранения с датой, героем, числом попыток, глубиной и закреплёнными Отголосками; Delete или ПКМ удаляет после вопроса), Совместная игра (создать или подключиться по адресу), Настройки (язык, экран, разрешение, вертикальная синхронизация, размер интерфейса, тряска камеры, числа урона), Управление, Выйти из игры. Esc в игре открывает меню паузы: Вернуться в игру, Управление, Настройки, Главное меню (попытка ждёт на последней контрольной точке), Выйти из игры. Работают клавиатура, мышь и геймпад. Номер билда мелко виден в правом нижнем углу любого экрана."),
        ("Здоровье заметно. При низком здоровье рамка трескается и пульсирует, не скрывая телеграфы. Три уровня: предупреждение, опасность, грань смерти. В кооперативе без меню видно, кто ранен, кто в форме души и где Оболочка.",
         "Каждый герой показывает здоровье по-своему (решение автора от 2026-11-02): знак 32 на 32 пикселя, который бьётся чаще по мере потери здоровья, и деления в цвете героя. У Ханса детальное сердце, обвитое цепью, у Гвила коралловое сердце, пробитое стрелой, у Гарка железное сердце с вердиктом, у Лансера драконья чешуя, у Немо энергоядро, у Райса барабан револьвера, у Спайта червовая карта, у Умаса лёгкие, у Зарта печать стабильности, у Калисто корона приказа, у Окина сердце в шестерне, у Фриды лампада. У машин и печатей (Немо, Окин, Зарт) прямые деления вместо косых лезвий. Знаки — заглушки: 2D-художник доводит их по исходникам в Assets/Source/Aseprite/Vitals."),
        ("У способности есть значок, клавиша, перезарядка и состояние: готова, перезаряжается, нет ресурса, заблокирована, усилена, изменена, активна. У ульты отдельный индикатор с визуальным накоплением. Каждое нажатие клавиши способности отвечает над слотом: имя золотом или красная причина словами мира (21.26).",
         "Наведение на способность (Левый Alt) в одном-двух предложениях объясняет, для чего она, а слова, несущие суть, выделены цветом: ключевые термины золотым, урон красным, защита и лечение зелёным, контроль фиолетовым, числа и время бледно-голубым (2026-11-02)."),
    ],
)
