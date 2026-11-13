"""
Excel update of 2026-11-09, fifth round (Build 170), both languages. Safe to run again: the Abyss of stones with heights and no
pillars of light, portal marks of the players, the weapon trail, the camera, the outline, the settings tabs and sliders, profiles
with nicknames, statistics and achievements, Steam lobbies, invites and leaderboards with the local network kept.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditExcel import Workbook  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
GAME_DATA = {
    "Eng": {
        "PORTAL DATA": [
            ["Marks (2026-11-09, fifth round)", "No pillars of light and no compass marks for the portals of the Abyss. The ping key on a portal: 1st press = a mark for the team (the player's color, name, distance, on the compass and on screen), 2nd = only for that player, 3rd = none."],
        ],
        "PROTOTYPE NOTES": [
            ["8.2", "The Abyss of the fifth round (2026-11-09): hills +-30 m over about 150 m, raised tables +32 m where the second noise is high (period 110 m); every block reached from the one before it within 3.5 m up and 3.5 m down. Block height = 1.1 x its larger side +-35%, clamped 7-26 m; sides differ at most x2. Far blocks are solid, one in twelve drifts (no collision)."],
            ["4.2", "Camera (2026-11-09): arm 12.5 m, shoulder offset 1.5 m right / 2.1 m up, aiming arm 7 m; follow 11/s sideways, 6.5/s in height, at most 3.2 m behind; only static geometry pulls it in, in at once, out at 4/s; obstacles under 4.5 m thick are dithered (cone 2.3 m around the hero's chest, 25% of pixels kept). Field of view 70-110 (90)."],
            ["5.5", "Outline (2026-11-09): a silhouette line in the object's own color x0.4, one pixel per 720 lines (2 at 1080p), depth step 6% (at least 0.6 m), fading from 45 to 100 m. Weapon trail: from 30% of the weapon to its tip, strips of two boxes, 0.18 s, plain blow (0.8, 0.88, 1.0), heavy (1.0, 0.78, 0.38)."],
        ],
    },
    "Rus": {
        "PORTAL DATA": [
            ["Метки (2026-11-09, пятый круг)", "У порталов Бездны нет столбов света и меток на компасе. Клавиша метки на портале: 1-е нажатие - метка для команды (цвет игрока, имя, расстояние, на компасе и на экране), 2-е - только для этого игрока, 3-е - снять."],
        ],
        "PROTOTYPE NOTES": [
            ["8.2", "Бездна пятого круга (2026-11-09): холмы +-30 м на ~150 м, плато +32 м там, где высок второй шум (период 110 м); каждый блок достижим с предыдущего в пределах 3,5 м вверх и 3,5 м вниз. Высота блока = 1,1 x большая сторона +-35%, в пределах 7-26 м; стороны отличаются не больше чем вдвое. Дальние блоки твёрдые, каждый двенадцатый плавает (без коллизии)."],
            ["4.2", "Камера (2026-11-09): плечо 12,5 м, смещение 1,5 м вправо / 2,1 м вверх, при прицеле 7 м; следование 11/с по сторонам, 6,5/с по высоте, отставание не больше 3,2 м; приближает только статика, сразу, отпускает со скоростью 4/с; преграды тоньше 4,5 м растворяются дизерингом (конус 2,3 м вокруг груди героя, остаётся 25% пикселей). Поле зрения 70-110 (90)."],
            ["5.5", "Контур (2026-11-09): линия силуэта собственным цветом объекта x0,4, один пиксель на 720 строк (2 при 1080p), порог глубины 6% (не меньше 0,6 м), угасает от 45 до 100 м. След оружия: от 30% длины оружия до острия, полосы из двух коробок, 0,18 с, обычный удар (0,8, 0,88, 1,0), тяжёлый (1,0, 0,78, 0,38)."],
        ],
    },
}

TECH_DATA = {
    "Eng": {
        "SAVE DATA": [
            ["Profile, schema 4 (2026-11-09)", "Nickname (string, at most 20 letters, digits, single spaces, - _ .), Stats (EnemiesDefeated, ElitesDefeated, BossesDefeated, Deaths, DimensionsCleared, PortalsEntered, ArtifactsTaken, EchoesEarned, SecondsPlayed), Achievements (11 ids). The index line keeps Nickname and EnemiesDefeated. The server sends each event to the player's own machine (ClientNoteStat); changed statistics are written at a map change, at the end of an attempt, when the game closes or after 60 s."],
        ],
        "NETWORK": [
            ["Steam (2026-11-09)", "DefaultPlatformService=Steam (falls back to Null without Steam, with -nosteam, in the editor). Net driver SteamSockets with IpNetDriver fallback. Host a game = Steam lobby (presence, invites, relay); Host on this network = listen?bIsLanMatch=1 + LAN session; joining by address adds bIsLanMatch. Lobby search filters by the key AFTERFORM_AF. Leaderboard BestDepth (friends, keep best). SteamDevAppId 480 until the store page exists."],
        ],
    },
    "Rus": {
        "SAVE DATA": [
            ["Профиль, схема 4 (2026-11-09)", "Nickname (строка, не больше 20 букв, цифр, одиночных пробелов, - _ .), Stats (EnemiesDefeated, ElitesDefeated, BossesDefeated, Deaths, DimensionsCleared, PortalsEntered, ArtifactsTaken, EchoesEarned, SecondsPlayed), Achievements (11 id). Строка индекса хранит Nickname и EnemiesDefeated. Сервер отправляет каждое событие на машину игрока (ClientNoteStat); изменённая статистика пишется при смене карты, в конце попытки, при закрытии игры или через 60 с."],
        ],
        "NETWORK": [
            ["Steam (2026-11-09)", "DefaultPlatformService=Steam (без Steam, с -nosteam и в редакторе - откат на Null). Сетевой драйвер SteamSockets с запасным IpNetDriver. \"Создать игру\" = лобби Steam (присутствие, приглашения, ретранслятор); \"Игра в локальной сети\" = listen?bIsLanMatch=1 + LAN-сессия; подключение по адресу добавляет bIsLanMatch. Поиск лобби фильтрует по ключу AFTERFORM_AF. Таблица лидеров BestDepth (друзья, лучший результат). SteamDevAppId 480 до появления страницы в магазине."],
        ],
    },
}

TRACKER = {
    "Eng": {
        "DECISIONS": [
            ("2026-11-09", "The Abyss: no pillars of light, no compass marks for portals; heights so portals are searched for; blocks are stones, not columns; every still block walkable", "Owner: points 1, 3, 4, 5, 7"),
            ("2026-11-09", "Players mark portals with the ping key: for the team or only for themselves", "Owner: point 6"),
            ("2026-11-09", "The weapon trail follows the real blade of heroes and enemies in any animation", "Owner: point 2"),
            ("2026-11-09", "A better camera: soft follow, own time through hit stops, only the still world pulls it in, dithering of thin obstacles, closer, field of view setting", "Owner: points 8, 9"),
            ("2026-11-09", "Outline of objects in a darker shade of their own color, fading with distance; voxels stay without Nanite", "Owner: point 10"),
            ("2026-11-09", "Menu: Left Alt read from the real key; one text size per page; the wheel scrolls lists only; dead zone and stick speed are sliders; settings in five tabs; a flag beside the language", "Owner: points 11-18"),
            ("2026-11-09", "Profiles instead of saves: a nickname others see, any number, removable, statistics of everything and achievements", "Owner: point 19"),
            ("2026-11-09", "Steam online subsystem for lobbies, invites and leaderboards; the local network and joining by address stay", "Owner: point 20"),
        ],
    },
    "Rus": {
        "DECISIONS": [
            ("2026-11-09", "Бездна: без столбов света и меток порталов на компасе; высоты, чтобы порталы искали; блоки - камни, а не колонны; на каждый неподвижный блок можно встать", "Автор: пункты 1, 3, 4, 5, 7"),
            ("2026-11-09", "Игроки отмечают порталы клавишей метки: для команды или только для себя", "Автор: пункт 6"),
            ("2026-11-09", "След оружия повторяет настоящий клинок героев и врагов в любой анимации", "Автор: пункт 2"),
            ("2026-11-09", "Улучшенная камера: мягкое следование, своё время при стоп-кадрах, приближает только неподвижный мир, дизеринг тонких преград, ближе к герою, настройка поля зрения", "Автор: пункты 8, 9"),
            ("2026-11-09", "Контур объектов более тёмным оттенком их цвета, угасает с расстоянием; воксели остаются без Nanite", "Автор: пункт 10"),
            ("2026-11-09", "Меню: левый Alt по настоящему состоянию клавиши; один размер текста на странице; колесо только прокручивает списки; мёртвая зона и скорость стика - слайдеры; настройки в пяти вкладках; флаг рядом с языком", "Автор: пункты 11-18"),
            ("2026-11-09", "Профили вместо сохранений: никнейм видят другие, сколько угодно, удаляются, статистика всего и достижения", "Автор: пункт 19"),
            ("2026-11-09", "Онлайн-подсистема Steam для лобби, приглашений и таблиц лидеров; локальная сеть и подключение по адресу остаются", "Автор: пункт 20"),
        ],
    },
}

for language in ("Eng", "Rus"):
    for name, sheets in (("Afterform_GameData_%s.xlsx", GAME_DATA[language]), ("Afterform_TechData_%s.xlsx", TECH_DATA[language]),
                         ("Afterform_ProjectTracker_%s.xlsx", TRACKER[language])):
        book = Workbook(os.path.join(DOCUMENTS, language, "Excel", name % language))
        for sheet, rows in sheets.items():
            for row in rows:
                book.add_row(sheet, list(row))
        for change in book.save():
            print(change[:110])
