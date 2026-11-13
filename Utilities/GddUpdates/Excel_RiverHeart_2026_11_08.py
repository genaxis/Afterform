"""
Excel update of 2026-11-08 (Build 167), both languages. Safe to run again: the River of Captured Faces (L_River,
Utilities/RiverRoster.py, Utilities/RiverMap.py), the Heart of the Rift (L_Heart, Utilities/HeartRoster.py, Utilities/HeartMap.py),
portals with meaning, no broken or closed portals, rejoining a co-op game, the dressing of the open maps, the heavier Ordis.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditExcel import Workbook  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
E, R = "River of Captured Faces", "Река Украденных Лиц"
HE, HR = "Heart of the Rift", "Сердце Разлома"

GAME_DATA = {
    "Eng": {
        "ENEMIES": [
            [E, "Common", "", "Prototype area (L_River, 2026-11-08, about 420 x 400 m): Landing Pier (start), two Butcher's Bridges 7 m wide, Ferry Crossing (85 m long, 6 m wide), Market of Masks (4 m, goal and exits), Duelist's Pier, Toll Bridge and Execution Platform (8 m), Accusing Pool (12 m); a red river under everything (a fall)."],
            [E, "Common", "Face Thief", "Face Thief, prototype: 30 health, fast; a grab in front: Robbed for 8 s (steps x0.8) and 15% of the resource taken; the thief is Empowered (blows +25%) as long; everything comes back if it dies. Weak point: the stolen mask over its face."],
            [E, "Common", "Bridge Butcher", "Bridge Butcher, prototype: 90 health, 7 m; the hook rakes a line 9 m long (14 damage, Bleeding 45). Weak point: the face behind the sack."],
            [E, "Common", "Masked Eel", "Masked Eel, prototype: 35 health, keeps 27 m away; spits a mask (projectile): Masked for 6 s, no Awakening. Weak point: the mask."],
            [E, "Common", "Sorrowful Ferryman", "Sorrowful Ferryman, prototype: 60 health; the pole sweeps the hero toward the nearest edge (18 m) and leaves a pool of river water (Weakening, 7 s). Weak point: the face in the hood."],
            [E, "Common", "Collector of Faces", "Collector of Faces, prototype: elite, 200 health, 10% less damage, 8.6 m; every enemy falling within 45 m gives it a face: blows +12%, armour +4% (60% at most), 15% of its health back; five faces at most; masks in five spokes (Bleeding). Weak point: the pale mask in the middle of the fan on its back."],
            [E, "Common", "Duelist of the Red River", "Duelist of the Red River, prototype: elite, 220 health, 10% less damage, 7.6 m; its first striker is its opponent, blows of anyone else do 30% and give them Bleeding 40; more than five blows within 2 s give Bleeding 60. Weak point: the heart behind its breastplate."],
        ],
        "BOSSES": [
            [E, "Mini-Boss", "Masked Toll Collector", "Masked Toll Collector, prototype: 800 health, 10% less damage, 12 m. Phases: Passage Toll (four masks 21 m around it: each one makes its blows 20% stronger and the damage it takes 15% smaller, none seals it; the bridge under it bleeds), Foreign Faces (below 60%: the masks left standing become its faces; mask markers on the heroes), Right of Passage (below 30%: the bleeding bridge is gone)."],
            [E, "Boss", "Reflection of Gark: Borrowed Executioner", "Reflection of Gark: Borrowed Executioner, prototype: 1600 health, 10% less damage, 13 m. Phases: Stolen Strike (every 8 s it copies the blow or the shot of the hero who acted last: a stolen strike 9 m around, a stolen shot 48 m long), Foreign Sentence (below 66%: every 7 s, the dash too - a charge 36 m long - and the guard: 60% less damage for 5 s), Executioner's Face (below 33%: no copies; more than five blows of one hero in 2 s give Bleeding 60; radial verdicts)."],
            [E, "Guardian", "Aspect of Ordis: The River That Accuses", "Aspect of Ordis: The River That Accuses, prototype: 2000 health, 15% less damage, a 15 m column of water, stands still, pillar of light. It judges with laws and is sealed while it judges; a broken law: 12 damage, Weakening and the ground under the offender sinks (Bleeding pool 13.5 m, 7 s); a whole interval with no law broken opens it for 6 s. Phases: Accusation (no dash, keep moving, no jump; one law every 10 s), Shared Guilt (and no close; two every 12 s), Sentence of the River (and no heal; two every 10 s)."],
            [HE, "Finale", "Heart of the Rift", "Heart of the Rift, prototype: 2600 health, 15% less damage, a 12.6 m crystal heart, stands still, pillar of light; opened by three Guardians. Phases: Eydora: Growth (four roots 24 m around it seal it and grow back, poisoned ground, thorn markers leave Poison), Mnemora: Echoes (below 75%: three echoes at a quarter of the damage, a memory seal among two false ones, its blows erase markers), Nar-Kael: Changing Laws (below 50%: two rules at once every 8 s), The Interworld: The Obelisk (below 25%: three shards 27 m around it fill in 6 s while a hero stands beside each; all full: open for 8 s)."],
        ],
        "PORTAL DATA": [
            ["Effects of the types (prototype 2026-11-08)", "Every portal opens; Broken is no longer generated (the damaged slot is always Unstable)."],
            ["Elite", "Enemies with a body (not bosses, decoys or copies): health x1.5, blows +25% (State.Empowered, a red edge of light); reward table Elite."],
            ["Merchant", "Shop prices x0.7, four artifact shelves."],
            ["Treasure", "Echoes x1.5 in the dimension, one more artifact in the goal's free choice."],
            ["Event", "The Fallen Obelisk (ARiftEvent_AF) wakes: hold its 15 m circle for 20 s against waves (2 every 6 s, 6 at most); Instability -5 and a free artifact for every player."],
            ["Cursed", "Blood Debt on every hero: blows +20%, healing x0.5; reward table Cursed."],
            ["Unstable", "One rule holds the dimension (seeded): heavy gravity, acceleration, fast time or slow time."],
            ["Deeper exit", "Its type comes from the run's seed: Combat (2 in 6), Elite, Treasure, Merchant or Event; risk and reward from the depth."],
        ],
        "PROTOTYPE NOTES": [
            ["15.9", "River of Captured Faces, prototype (2026-11-08): map L_River; a Mnemora portal leads to the Archive or the River (by the portal's own seed); goal: the Collector of Faces, culmination: the Borrowed Executioner. Scripts: Utilities/RiverRoster.py, Utilities/RiverMap.py."],
            ["26.4", "Heart of the Rift, prototype (2026-11-08): map L_Heart; opened by three different Guardians defeated in attempts (profile GuardiansDefeated) or the console Afterform.Finale.Open 1; its portal stands on the Link of Connection; the finale is an attempt of its own, closing it is counted in FinalesWon. Scripts: Utilities/HeartRoster.py, Utilities/HeartMap.py."],
            ["25.7", "Dressing of the open maps (2026-11-08, Utilities/MapDressing.py): strata and hanging rock under the islands, light trims under the rims, rubble, floating debris, silhouettes on the horizon, pools of light; every map also has a Fallen Obelisk for Event portals."],
        ],
    },
    "Rus": {
        "ENEMIES": [
            [R, "Обычные и элита", "", "Зона прототипа (L_River, 2026-11-08, примерно 420 x 400 м): Причал прибытия (старт), два Моста Мясника шириной 7 м, Паромная переправа (85 м в длину, 6 м в ширину), Рынок Масок (4 м, цель и выходы), Причал Дуэлянта, Мост Пошлины и Помост Казни (8 м), Обвиняющий Омут (12 м); под всем - красная река (падение)."],
            [R, "Обычные и элита", "Похититель Лиц", "Похититель Лиц, прототип: 30 здоровья, быстрый; хватка спереди: Обворован на 8 с (шаги x0,8) и 15% ресурса отнято; столько же вор Усилен (удары +25%); всё возвращается, если он погибнет. Слабое место: украденная маска на лице."],
            [R, "Обычные и элита", "Мостовой Мясник", "Мостовой Мясник, прототип: 90 здоровья, 7 м; крюк бьёт линией 9 м (14 урона, Кровотечение 45). Слабое место: лицо под мешком."],
            [R, "Обычные и элита", "Масочный Угорь", "Масочный Угорь, прототип: 35 здоровья, держится в 27 м; плюётся маской (снаряд): Под маской 6 с, без Пробуждения. Слабое место: маска."],
            [R, "Обычные и элита", "Скорбный Паромщик", "Скорбный Паромщик, прототип: 60 здоровья; шест сметает героя к ближайшему краю (18 м) и оставляет лужу речной воды (Ослабление, 7 с). Слабое место: лицо в капюшоне."],
            [R, "Обычные и элита", "Собиратель Лиц", "Собиратель Лиц, прототип: элита, 200 здоровья, урон по нему на 10% меньше, 8,6 м; каждый враг, павший в 45 м, даёт ему лицо: удары +12%, броня +4% (не больше 60%), 15% здоровья обратно; не больше пяти лиц; маски пятью лучами (Кровотечение). Слабое место: бледная маска в середине веера на спине."],
            [R, "Обычные и элита", "Дуэлянт Красной Реки", "Дуэлянт Красной Реки, прототип: элита, 220 здоровья, урон по нему на 10% меньше, 7,6 м; первый ударивший - его противник, удары остальных наносят 30% и дают им Кровотечение 40; больше пяти ударов за 2 с дают Кровотечение 60. Слабое место: сердце за нагрудником."],
        ],
        "BOSSES": [
            [R, "Мини-босс", "Масочный Сборщик Пошлины", "Масочный Сборщик Пошлины, прототип: 800 здоровья, урон по нему на 10% меньше, 12 м. Фазы: Пошлина прохода (четыре маски в 21 м вокруг: каждая усиливает его удары на 20% и снижает получаемый урон на 15%, ни одна не запечатывает его; мост под ним кровоточит), Чужие лица (ниже 60%: уцелевшие маски становятся его лицами; метки масок на героях), Право пройти (ниже 30%: кровоточащего моста больше нет)."],
            [R, "Босс", "Отражение Гарка: Заимствованный Палач", "Отражение Гарка: Заимствованный Палач, прототип: 1600 здоровья, урон по нему на 10% меньше, 13 м. Фазы: Украденный удар (каждые 8 с копирует удар или выстрел героя, действовавшего последним: украденный удар в 9 м вокруг, украденный выстрел длиной 48 м), Чужой приговор (ниже 66%: каждые 7 с, ещё рывок - бросок на 36 м - и блок: урон по нему на 60% меньше 5 с), Лицо палача (ниже 33%: без копий; больше пяти ударов одного героя за 2 с дают Кровотечение 60; приговоры лучами)."],
            [R, "Хранитель", "Аспект Ордис: Река, Которая Обвиняет", "Аспект Ордис: Река, Которая Обвиняет, прототип: 2000 здоровья, урон по ней на 15% меньше, водяной столп 15 м, стоит на месте, столп света. Судит законами и запечатана, пока судит; нарушенный закон: 12 урона, Ослабление и земля под нарушителем уходит в реку (лужа Кровотечения 13,5 м, 7 с); целый интервал без нарушений открывает её на 6 с. Фазы: Обвинение (без рывка, двигайся, без прыжка; один закон каждые 10 с), Общая вина (и не подходить; два каждые 12 с), Приговор Реки (и без лечения; два каждые 10 с)."],
            [HR, "Финал", "Сердце Разлома", "Сердце Разлома, прототип: 2600 здоровья, урон по нему на 15% меньше, кристаллическое сердце 12,6 м, стоит на месте, столп света; открывается тремя Хранителями. Фазы: Эйдора: Рост (четыре корня в 24 м вокруг запечатывают его и отрастают, отравленная земля, метки шипов оставляют Отравление), Мнемора: Эхо (ниже 75%: три эха с четвертью урона, печать памяти среди двух ложных, его удары стирают метки), Нар-Каэль: Меняющиеся законы (ниже 50%: два правила сразу каждые 8 с), Междумирье: Обелиск (ниже 25%: три осколка в 27 м вокруг наполняются за 6 с, пока у каждого стоит герой; все полны - открыто 8 с)."],
        ],
        "PORTAL DATA": [
            ["Эффекты типов (прототип 2026-11-08)", "Каждый портал открывается; Сломанный больше не появляется (повреждённое место всегда занимает Нестабильный)."],
            ["Элита", "Враги с телом (не боссы, не обманки и не копии): здоровье x1,5, удары +25% (State.Empowered, красная кромка света); таблица награды Элиты."],
            ["Торговец", "Цены лавки x0,7, четыре полки артефактов."],
            ["Сокровище", "Отголоски x1,5 в измерении, ещё один артефакт в бесплатном выборе цели."],
            ["Событие", "Просыпается Падший обелиск (ARiftEvent_AF): удержать его круг 15 м 20 с против волн (по 2 каждые 6 с, не больше 6); Нестабильность -5 и бесплатный артефакт каждому игроку."],
            ["Проклятый", "Кровавый долг на каждом герое: удары +20%, лечение x0,5; таблица награды Проклятого."],
            ["Нестабильный", "Одно правило держит измерение (по зерну): тяжёлая гравитация, ускорение, быстрое или медленное время."],
            ["Выход глубже", "Тип берётся из зерна забега: Бой (2 из 6), Элита, Сокровище, Торговец или Событие; риск и награда - от глубины."],
        ],
        "PROTOTYPE NOTES": [
            ["15.9", "Река Украденных Лиц, прототип (2026-11-08): карта L_River; портал Мнеморы ведёт в Архив или к Реке (по собственному зерну портала); цель - Собиратель Лиц, кульминация - Заимствованный Палач. Скрипты: Utilities/RiverRoster.py, Utilities/RiverMap.py."],
            ["26.4", "Сердце Разлома, прототип (2026-11-08): карта L_Heart; открывается тремя разными Хранителями, побеждёнными в попытках (GuardiansDefeated в профиле), или консолью Afterform.Finale.Open 1; его портал стоит на Звене Связи; финал - отдельная попытка, закрытие считается в FinalesWon. Скрипты: Utilities/HeartRoster.py, Utilities/HeartMap.py."],
            ["25.7", "Оформление открытых карт (2026-11-08, Utilities/MapDressing.py): пласты и висящие скалы под островами, световые кромки, обломки, парящие камни, силуэты на горизонте, пятна света; на каждой карте есть Падший обелиск для порталов Событий."],
        ],
    },
}

TECH_DATA = {
    "Eng": {
        "NETWORK": [["Done (2026-11-08): a guest's departure is announced (\"<name>: the thread is severed\") and its hero is written down as it left (APlayerController_AF::PawnLeavingGame); the Co-op page has \"Rejoin the last game\" (USaveSubsystem_AF::GetLastHost, kept with the local settings); a returning player is greeted and restored from the attempt by its player key; a guest whose host is gone reads \"The host thread has been severed\" (ConnectionLost / ConnectionTimeout of a client)."]],
        "SAVE DATA": [["Schema 3 (2026-11-08): the profile keeps GuardiansDefeated (codes of the Guardians defeated in attempts) and FinalesWon; the migration step 2 -> 3 starts them empty. The local settings keep LastHost (the address of the last game joined)."]],
    },
    "Rus": {
        "NETWORK": [["Сделано (2026-11-08): уход гостя объявляется (\"<имя>: нить разорвана\"), его герой записывается таким, каким ушёл (APlayerController_AF::PawnLeavingGame); на странице \"Совместная игра\" есть \"Вернуться в последнюю игру\" (USaveSubsystem_AF::GetLastHost, хранится с локальными настройками); вернувшегося игрока приветствуют и восстанавливают из попытки по ключу игрока; гость, у которого пропал хост, видит \"Нить хоста разорвана\" (ConnectionLost / ConnectionTimeout у клиента)."]],
        "SAVE DATA": [["Схема 3 (2026-11-08): профиль хранит GuardiansDefeated (коды Хранителей, побеждённых в попытках) и FinalesWon; шаг миграции 2 -> 3 начинает их пустыми. Локальные настройки хранят LastHost (адрес последней игры, к которой подключались)."]],
    },
}

TRACKER = {
    "Eng": {
        "DECISIONS": [
            ("2026-11-08", "No broken and no closed portals in the Abyss: the damaged slot is always Unstable, every portal opens", "Owner: remove inactive portals and useless broken portals"),
            ("2026-11-08", "Every portal type changes its dimension (Elite, Merchant, Treasure, Event, Cursed, Unstable), shown on its card and the goal panel; the way deeper has a type too", "Owner: portals with meaning"),
            ("2026-11-08", "The River of Captured Faces is the second dimension of Mnemora (L_River)", "Owner: make the next dimension"),
            ("2026-11-08", "The Heart of the Rift opens after three Guardians; four phases, one per world; its portal stands on the Link of Connection", "Owner: the Heart of the Rift; GDD 26.4-26.6"),
            ("2026-11-08", "Co-op: rejoin from the menu, departure and return announced, the hero comes back as it left, a clear host-drop message", "Owner: co-op reliability; GDD 22.13-22.15"),
            ("2026-11-08", "Open maps get strata, light trims, debris, horizon silhouettes and light pools; Ordis gets a heavier body", "Owner: the Ordis model looks very thin; make the maps look better"),
        ],
        "ART REPLACEMENT": [
            ["Environment", "L_River (piers, narrow bridges, the red river, market of masks, toll bridge, execution platform, accusing pool)", "Script Utilities/RiverMap.py, engine cubes", "Replace with the River of Captured Faces environment kit", "Modeler3D", "M3", "To do"],
            ["Environment", "L_Heart (round platform, bands of the three worlds, the Interworld ring, drifting pieces)", "Script Utilities/HeartMap.py, engine shapes", "Replace with the Heart of the Rift environment kit", "Modeler3D", "M3", "To do"],
        ],
    },
    "Rus": {
        "DECISIONS": [
            ("2026-11-08", "В Бездне нет сломанных и закрытых порталов: повреждённое место всегда занимает Нестабильный, каждый портал открывается", "Автор: убрать недействующие порталы и бесполезные сломанные"),
            ("2026-11-08", "Каждый тип портала меняет своё измерение (Элита, Торговец, Сокровище, Событие, Проклятый, Нестабильный), это видно на карточке и панели цели; у пути глубже тоже есть тип", "Автор: порталы со смыслом"),
            ("2026-11-08", "Река Украденных Лиц - второе измерение Мнеморы (L_River)", "Автор: сделать следующее измерение"),
            ("2026-11-08", "Сердце Разлома открывается после трёх Хранителей; четыре фазы, по одной на мир; его портал стоит на Звене Связи", "Автор: Сердце Разлома; GDD 26.4-26.6"),
            ("2026-11-08", "Кооператив: возвращение в игру из меню, уход и возвращение объявляются, герой возвращается таким, каким ушёл, понятное сообщение о падении хоста", "Автор: надёжность кооператива; GDD 22.13-22.15"),
            ("2026-11-08", "Открытые карты получили пласты, световые кромки, обломки, силуэты горизонта и пятна света; Ордис стал массивнее", "Автор: модель Ордиса очень тонкая; сделать вид карт лучше"),
        ],
        "ART REPLACEMENT": [
            ["Окружение", "L_River (причалы, узкие мосты, красная река, рынок масок, мост пошлины, помост казни, обвиняющий омут)", "Скрипт Utilities/RiverMap.py, кубы движка", "Заменить набором окружения Реки Украденных Лиц", "Modeler3D", "M3", "К работе"],
            ["Окружение", "L_Heart (круглая платформа, полосы трёх миров, кольцо Междумирья, парящие обломки)", "Скрипт Utilities/HeartMap.py, фигуры движка", "Заменить набором окружения Сердца Разлома", "Modeler3D", "M3", "К работе"],
        ],
    },
}

MODELS = ["SK_FaceThief", "SK_BridgeButcher", "SK_MaskedEel", "SK_SorrowfulFerryman", "SK_CollectorOfFaces", "SK_DuelistOfTheRedRiver",
          "SK_TollCollector", "SK_BorrowedExecutioner", "SM_TollMask", "SM_OrdisRiver", "SM_RiverBeacon", "SM_RiftHeart",
          "SM_HeartRoot", "SM_HeartBeacon"]
for model in MODELS:
    skeletal = model.startswith("SK_")
    TRACKER["Eng"]["ART REPLACEMENT"].append(["Enemy model" if skeletal else "Enemy or effect model", model, "Script, placeholder", "Replace with a final model", "Modeler3D", "M2", "To do"])
    TRACKER["Rus"]["ART REPLACEMENT"].append(["Модель врага" if skeletal else "Модель врага или эффекта", model, "Скрипт, заглушка", "Заменить финальной моделью", "Modeler3D", "M2", "К работе"])

for language in ("Eng", "Rus"):
    for name, sheets in (("Afterform_GameData_%s.xlsx", GAME_DATA[language]), ("Afterform_TechData_%s.xlsx", TECH_DATA[language]),
                         ("Afterform_ProjectTracker_%s.xlsx", TRACKER[language])):
        book = Workbook(os.path.join(DOCUMENTS, language, "Excel", name % language))
        for sheet, rows in sheets.items():
            for row in rows:
                book.add_row(sheet, list(row))
        for change in book.save():
            print(change[:110])
