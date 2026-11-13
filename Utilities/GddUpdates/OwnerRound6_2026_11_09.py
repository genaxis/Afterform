"""
GDD update of 2026-11-09, sixth round, both languages (python -X utf8 Utilities/GddUpdates/OwnerRound6_2026_11_09.py). Safe to run
again. The owner's thirteen points after Build 170: the drifting far blocks of the Abyss can be stood on too; the weapon trail is
one smooth ribbon; the menu has one text size, tabs in one row, settings changed only by their arrows, sliders moved by 1% with
the mouse, a window that slides between pages; profiles are chosen, made and removed on the Profiles page, and making one does not
start a game.
"""

import ast
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditGdd import GddDocument  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(HERE)), "Documents")
def read_round5():
    """The texts of the fifth round as data (running that script again would put its old trail paragraph back)."""
    tree = ast.parse(open(os.path.join(HERE, "OwnerRound5_2026_11_09.py"), encoding="utf-8").read())
    texts = {}
    for node in tree.body:
        if isinstance(node, ast.Assign) and isinstance(node.targets[0], ast.Name) and node.targets[0].id in ("ENG", "RUS"):
            texts[node.targets[0].id] = ast.literal_eval(node.value)
    return texts


ROUND5 = read_round5()

ENG = {
    "abyss_old": "Every block that stands still can be stood on, the far ones too; only the few that drift up and down have no ground.",
    "abyss_new": "Every block can be stood on, the far ones too, even the few that drift slowly up and down (a hero rides them).",
    "trail_new": "Prototype (2026-11-09): the trail of a swing follows the real weapon through any motion, for heroes and enemies alike: one smooth ribbon of light along the path of the blade from 40% of its length to the tip, bent along a curve between frames so a fast blow draws an arc. It is brightest at the tip and where it is newest, with a light rim along the tip's path; pale steel for a plain blow and gold for a heavy one, gone in a fifth of a second. An unarmed body leaves it from the fist.",
    "menu_new": "Prototype (2026-11-09): the main menu stands over the Interworld itself: Continue (plays the chosen profile; its nickname is written under it), Profiles, Co-op, Settings, Controls, Quit. The Profiles page lists every profile by its nickname with its hero, attempts, defeated enemies and depth, and marks the chosen one; Create a profile asks for a nickname and only makes the profile (no game starts, the chosen profile stays chosen; the very first profile becomes the chosen one). A profile's page chooses it (the Interworld is built again from it under the main menu), shows its statistics and achievements, the leaderboard, changes the nickname or removes it after a question. Settings have five tabs in one row: Graphics (screen, resolution, vertical sync, quality, field of view, outline), Controls (button prompts, stick dead zone 0 to 100%, stick camera speed 0 to 200%, inverted stick), Interface (language with its flag, interface size, damage numbers), Gameplay (see-through obstacles, freeze on hit), Accessibility (camera shake). A setting changes only through its arrows (a click on an arrow, or left / right); a click on the rest of its line only picks it. The mouse drags a slider by 1%, an arrow steps it by 5% (10% for the camera speed, 5 degrees for the field of view). Every text of the menu has one size; only the page titles and the name of the game are larger; a line too long is wrapped, never written smaller. The window keeps one width; between pages it slides to its new height and the new lines fade in, and a page with tabs keeps the height of its fullest tab. The mouse wheel scrolls a long list and never changes a setting. Esc in the game opens the pause menu: Resume, Invite friends (a host with Steam), Controls, Settings, Main Menu (an attempt waits at its last checkpoint), Quit. Keyboard, mouse and gamepad all work; Left Alt shows the cursor while held and keeps it after a short tap, and the game reads the real key, so no press order can leave the cursor out. The build number shows small in the bottom right corner of every screen.",
}

RUS = {
    "abyss_old": "На каждый неподвижный блок можно встать, на дальние тоже; опоры нет только у немногих плавающих вверх-вниз.",
    "abyss_new": "На каждый блок можно встать, на дальние тоже, даже на немногие, что медленно плавают вверх-вниз (герой едет на них).",
    "trail_new": "Прототип (2026-11-09): след удара повторяет настоящее оружие в любом движении, у героев и у врагов: одна гладкая лента света вдоль пути клинка от 40% его длины до острия, изогнутая по кривой между кадрами, поэтому быстрый удар рисует дугу. Ярче всего она у острия и там, где новее, со светлой каймой по пути острия; бледная сталь для обычного удара и золото для тяжёлого, исчезает за пятую долю секунды. У безоружного тела след идёт от кулака.",
    "menu_new": "Прототип (2026-11-09): главное меню стоит поверх самого Междумирья: Продолжить (играет выбранным профилем, под строкой написан его никнейм), Профили, Совместная игра, Настройки, Управление, Выйти из игры. Страница Профили перечисляет все профили под их никнеймами с героем, числом попыток, побеждённых врагов и глубиной и отмечает выбранный; \"Создать профиль\" просит никнейм и только создаёт профиль (игра не начинается, выбранный профиль остаётся выбранным; самый первый профиль становится выбранным). Страница профиля выбирает его (Междумирье собирается заново из него под главным меню), показывает статистику и достижения, таблицу лидеров, меняет никнейм или удаляет профиль после вопроса. У настроек пять вкладок в одну строку: Графика (экран, разрешение, вертикальная синхронизация, качество, поле зрения, контур), Управление (подсказки кнопок, мёртвая зона стиков от 0 до 100%, скорость камеры стиком от 0 до 200%, инверсия стика), Интерфейс (язык с флагом, размер интерфейса, числа урона), Игра (прозрачные преграды, стоп-кадр удара), Доступность (тряска камеры). Настройка меняется только стрелками (щелчок по стрелке или влево / вправо); щелчок по остальной строке только выбирает её. Мышь двигает слайдер по 1%, стрелка — на 5% (10% для скорости камеры, 5 градусов для поля зрения). Весь текст меню одного размера; крупнее только заголовки страниц и название игры; слишком длинная строка переносится, а не пишется мельче. Окно одной ширины; между страницами оно плавно меняет высоту, а новые строки проявляются, страница с вкладками держит высоту самой полной вкладки. Колесо мыши прокручивает длинный список и никогда не меняет настройку. Esc в игре открывает меню паузы: Вернуться в игру, Пригласить друзей (хост со Steam), Управление, Настройки, Главное меню (попытка ждёт на последней контрольной точке), Выйти из игры. Работают клавиатура, мышь и геймпад; левый Alt показывает курсор, пока зажат, и оставляет его после короткого нажатия, а игра читает настоящее состояние клавиши, поэтому никакой порядок нажатий не оставит курсор на экране. Номер билда мелко виден в правом нижнем углу любого экрана.",
}


def update(path, texts, round5):
    doc = GddDocument(path)
    if doc.has("2.23, 2026-11-09"):
        doc.replace("2.23, 2026-11-09", "2.24, 2026-11-09")
    found = doc.find_containing(texts["abyss_old"])
    if found:
        doc.replace(found, found.replace(texts["abyss_old"], texts["abyss_new"]))
    if doc.has(round5["trail"]):
        doc.replace(round5["trail"], texts["trail_new"])
    if doc.has(round5["menu_new"]):
        doc.replace(round5["menu_new"], texts["menu_new"])
    for change in doc.save():
        print(change[:120])


update(os.path.join(DOCUMENTS, "Eng", "Word", "Afterform_GDD_Eng.docx"), ENG, ROUND5["ENG"])
update(os.path.join(DOCUMENTS, "Rus", "Word", "Afterform_GDD_Rus.docx"), RUS, ROUND5["RUS"])
