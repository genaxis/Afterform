"""
GDD update of 2026-11-08 (Build 167), both languages (python -X utf8 Utilities/GddUpdates/RiverHeart_2026_11_08.py). Safe to
run again. The owner's list: a heavier Ordis, no broken or closed portals, the next dimension (the River of Captured
Faces), the Heart of the Rift, portals with meaning, a sturdier co-op, better-looking maps.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import EditGdd  # noqa: E402
from EditGdd import GddDocument  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
TEXTS = {
    "Eng": {
        "portals": "Portals with meaning (2026-11-08): every portal of the Abyss opens, and its type changes the dimension behind it; the card says how. Combat: a plain fight. Elite: its enemies have half again their health and strike 25% harder, the reward table is richer. Merchant: the shop after the goal sells 30% cheaper and has a fourth artifact shelf. Treasure: Echoes are worth half again, the goal offers one more artifact. Event: a Fallen Obelisk lies in the dimension; the team holds its circle against waves for 20 s, then Instability drops by 5 and every player gets a free artifact. Cursed: Blood Debt for the whole dimension (blows +20%, healing halved), a rich reward table. Unstable: one rule of Nar-Kael (heavy gravity, acceleration, fast or slow time) holds the whole dimension. The way deeper draws its type from the run's seed (Combat, Elite, Treasure, Merchant or Event) and shows it on its card.",
        "broken": "Prototype (2026-11-08): broken portals are no longer generated - they promised nothing (owner); the damaged slot is always the Unstable portal, and no portal of the Abyss is ever closed.",
        "rejoin": "Prototype (2026-11-08): the Co-op page offers \"Rejoin the last game\" (the address of the last game joined is kept with the settings of the machine). A player who comes back is greeted, and the hero returns as it left: health, resource, wallet and artifacts are the ones written when the thread was severed, never fresher.",
        "dropout": "Prototype (2026-11-08): when a guest leaves, everyone reads \"<name>: the thread is severed\"; the hero is written down at that moment.",
        "hostdrop": "Prototype (2026-11-08): a guest whose host is gone returns to the hub and reads \"The host thread has been severed\" with the way back: rejoin from the Co-op page when the host is back.",
        "unlock": "Prototype (2026-11-08): the Heart of the Rift opens when three different Guardians have fallen in attempts (every machine counts its own player's Guardians in the profile). Its portal then stands on the Link of Connection in the Interworld (not while an unfinished attempt waits). The finale is an attempt of its own whose only dimension is the Heart; closing it is written into the profile, and the hub tells how the Rift was closed. Testers: console Afterform.Finale.Open 1.",
        "heart": "Prototype (2026-11-08): the Heart of the Rift is a dark crystal heart split between the three worlds, on a round platform in the Rift. Eydora: Growth - four roots seal it and grow back, its ground is poisoned. Mnemora: Echoes - three echoes of the Heart stand around it, a memory seal protects it among two false ones (the real one is bound to it by a line), its blows erase the heroes' markers. Nar-Kael: Changing Laws - two rules of the area at once, new ones every 8 s. The Interworld: The Obelisk - three shards of the Obelisk of Return rise 27 m around it; while a hero stands beside every shard they fill, and then the Heart is open for 8 s (the team splits up and defends the chosen outcome).",
        "river": "Prototype (2026-11-08): the River of Captured Faces is the second open dimension of Mnemora; a Mnemora portal leads to the Archive or to the River. A red river runs under narrow bridges between islands of wet stone, masks of the fallen hang on posts: the Landing Pier, the two Butcher's Bridges, the long Ferry Crossing, the Market of Masks with the goal (the Collector of Faces) and the exits, the Duelist's Pier, the Toll Bridge, the Execution Platform and the Accusing Pool. Enemies: Face Thief (its grab robs the hero - slower steps for 8 s and 15% of the resource - and the loot makes it bolder; everything comes back if it dies), Bridge Butcher (a hook raking a long line, Bleeding), Masked Eel (spits a mask: no Awakening for 6 s), Sorrowful Ferryman (sweeps a hero toward the nearest edge and leaves a pool of river water), Collector of Faces (every enemy falling within 45 m gives it a face: blows +12%, armour, health; five at most), Duelist of the Red River (its first striker is its opponent; blows of others do 30% and bleed them; more than five blows in 2 s bleed).",
        "bosses": "The bosses of the River (2026-11-08). Masked Toll Collector: Passage Toll - four masks, each makes its blows 20% stronger and the damage it takes 15% smaller (they do not seal it), the bridge under it bleeds; Foreign Faces - the masks left standing become its faces; Right of Passage - the bridge steadies. Reflection of Gark: Borrowed Executioner: Stolen Strike - every 8 s it copies the blow or the shot of the hero who acted last and uses it; Foreign Sentence - the dash and the guard too (a copied guard takes 60% off every blow for 5 s); Executioner's Face - its own form punishes chaotic repetition (more than five blows in 2 s) with Bleeding. Aspect of Ordis: The River That Accuses judges with laws while sealed: a broken law sinks the ground under the offender into the river (a Bleeding pool) and costs the team its opening; a whole interval without a broken law opens it for 6 s.",
        "look": "Look of the open maps (2026-11-08): strata and hanging rock under every island, a thin line of the dimension's light under every rim, low rubble near the rims (never on arenas or at bridge ends), floating debris, huge silhouettes on the horizon and pools of coloured light over the key places. The Aspect of Ordis: Nameless Judgment got a heavier body (a stepped plinth, a pillar 1.6 m thick, broad pans).",
        "headings": {"11.4": "11.4 Portals in the Abyss and Inside Dimensions", "11.6": "11.6 Broken and Unstable Portals", "22.13": "22.13 Reconnection",
                     "22.14": "22.14 Player Dropout", "22.15": "22.15 Host Drop", "26.4": "26.4 Unlocking the Finale", "26.6": "26.6 Final Opponent"},
        "after_rules": "Rules of the area (2026-11-08).",
        "built": ("Archive of the Nameless, Entropy Engine. Attacks, phases", "Archive of the Nameless, Entropy Engine, River of Captured Faces, Heart of the Rift. Attacks, phases"),
    },
    "Rus": {
        "portals": "Порталы со смыслом (2026-11-08): каждый портал Бездны открывается, а его тип меняет измерение за ним; карточка говорит как. Бой: обычная схватка. Элита: у врагов в полтора раза больше здоровья и удары на 25% сильнее, таблица награды богаче. Торговец: лавка после цели на 30% дешевле и с четвёртой полкой артефактов. Сокровище: Отголоски в полтора раза ценнее, цель даёт ещё один артефакт на выбор. Событие: в измерении лежит Падший обелиск; команда удерживает его круг против волн 20 с, затем Нестабильность падает на 5, а каждый игрок получает бесплатный артефакт. Проклятый: Кровавый долг на всё измерение (удары +20%, лечение вдвое слабее), богатая таблица награды. Нестабильный: одно правило Нар-Каэля (тяжёлая гравитация, ускорение, быстрое или медленное время) держит всё измерение. Путь глубже берёт тип из зерна забега (Бой, Элита, Сокровище, Торговец или Событие) и показывает его на карточке.",
        "broken": "Прототип (2026-11-08): сломанные порталы больше не появляются - они ничего не обещали (решение автора); повреждённое место всегда занимает нестабильный портал, и ни один портал Бездны не бывает закрытым.",
        "rejoin": "Прототип (2026-11-08): страница \"Совместная игра\" предлагает \"Вернуться в последнюю игру\" (адрес последней игры хранится с настройками машины). Вернувшегося игрока приветствуют, а герой возвращается таким, каким ушёл: здоровье, ресурс, кошелёк и артефакты - те, что записаны в момент разрыва нити, никогда не свежее.",
        "dropout": "Прототип (2026-11-08): когда гость уходит, все видят \"<имя>: нить разорвана\"; герой записывается в этот момент.",
        "hostdrop": "Прототип (2026-11-08): гость, у которого пропал хост, возвращается в хаб и видит \"Нить хоста разорвана\" с путём назад: войти снова со страницы \"Совместная игра\", когда хост вернётся.",
        "unlock": "Прототип (2026-11-08): Сердце Разлома открывается, когда в попытках пали три разных Хранителя (каждая машина считает Хранителей своего игрока в профиле). Тогда его портал стоит на Звене Связи в Междумирье (не пока ждёт незавершённая попытка). Финал - отдельная попытка, единственное измерение которой - Сердце; его закрытие записывается в профиль, а хаб рассказывает, как был закрыт Разлом. Тестерам: консоль Afterform.Finale.Open 1.",
        "heart": "Прототип (2026-11-08): Сердце Разлома - тёмное кристаллическое сердце, разделённое между тремя мирами, на круглой платформе в Разломе. Эйдора: Рост - четыре корня запечатывают его и отрастают, его земля отравлена. Мнемора: Эхо - три эха Сердца стоят вокруг, печать памяти защищает его среди двух ложных (настоящая связана с ним линией), его удары стирают метки героев. Нар-Каэль: Меняющиеся законы - два правила зоны сразу, новые каждые 8 с. Междумирье: Обелиск - вокруг в 27 м поднимаются три осколка Обелиска Возвращения; пока у каждого осколка стоит герой, они наполняются, и тогда Сердце открыто 8 с (команда разделяется и защищает выбранный исход).",
        "river": "Прототип (2026-11-08): Река Украденных Лиц - второе открытое измерение Мнеморы; портал Мнеморы ведёт в Архив или к Реке. Красная река течёт под узкими мостами между островами мокрого камня, маски павших висят на шестах: Причал прибытия, два Моста Мясника, длинная Паромная переправа, Рынок Масок с целью (Собиратель Лиц) и выходами, Причал Дуэлянта, Мост Пошлины, Помост Казни и Обвиняющий Омут. Враги: Похититель Лиц (его хватка обворовывает героя - шаги медленнее 8 с и 15% ресурса, - а добыча делает его смелее; всё возвращается, если он погибнет), Мостовой Мясник (крюк бьёт длинной линией, Кровотечение), Масочный Угорь (плюётся маской: 6 с без Пробуждения), Скорбный Паромщик (сметает героя к ближайшему краю и оставляет лужу речной воды), Собиратель Лиц (каждый враг, павший в 45 м, даёт ему лицо: удары +12%, броня, здоровье; не больше пяти), Дуэлянт Красной Реки (первый ударивший - его противник; удары остальных наносят 30% и пускают им кровь; больше пяти ударов за 2 с - Кровотечение).",
        "bosses": "Боссы Реки (2026-11-08). Масочный Сборщик Пошлины: Пошлина прохода - четыре маски, каждая усиливает его удары на 20% и снижает получаемый урон на 15% (но не запечатывает его), мост под ним кровоточит; Чужие лица - уцелевшие маски становятся его лицами; Право пройти - мост успокаивается. Отражение Гарка: Заимствованный Палач: Украденный удар - каждые 8 с копирует удар или выстрел героя, действовавшего последним, и пользуется им; Чужой приговор - ещё рывок и блок (скопированный блок снимает 60% каждого удара на 5 с); Лицо палача - его собственная форма наказывает хаотичное повторение (больше пяти ударов за 2 с) Кровотечением. Аспект Ордис: Река, Которая Обвиняет, судит законами, будучи запечатанной: нарушенный закон опускает землю под нарушителем в реку (лужа Кровотечения) и лишает команду окна; целый интервал без нарушений открывает её на 6 с.",
        "look": "Вид открытых карт (2026-11-08): пласты и висящие скалы под каждым островом, тонкая линия света измерения под каждой кромкой, низкие обломки у кромок (никогда на аренах и у концов мостов), парящие обломки, огромные силуэты на горизонте и пятна цветного света над ключевыми местами. Аспект Ордис: Безымянный Приговор стал массивнее (ступенчатый постамент, колонна толщиной 1,6 м, широкие чаши).",
        "headings": {"11.4": "11.4 Порталы в Бездне и внутри измерений", "11.6": "11.6 Сломанные и нестабильные порталы", "22.13": "22.13 Переподключение",
                     "22.14": "22.14 Выпадение игрока", "22.15": "22.15 Падение хоста", "26.4": "26.4 Открытие финала", "26.6": "26.6 Финальный противник"},
        "after_rules": "Правила зоны (2026-11-08).",
        "built": ("Архив Безымянных, Двигатель Энтропии. Атаки, фазы", "Архив Безымянных, Двигатель Энтропии, Река Украденных Лиц, Сердце Разлома. Атаки, фазы"),
    },
}

# Which text goes after which heading's first paragraph.
UNDER = (("11.4", "portals"), ("11.6", "broken"), ("22.13", "rejoin"), ("22.14", "dropout"), ("22.15", "hostdrop"), ("26.4", "unlock"), ("26.6", "heart"))


def first_paragraph_after(doc, heading):
    """Text of the first non-empty paragraph after the heading (the section's opening body paragraph)."""
    found = False
    for match in EditGdd.PARAGRAPH.finditer(doc.xml):
        text = EditGdd.paragraph_text(match.group(0)).strip()
        if found and text:
            return text
        if text == heading:
            found = True
    return None


def update(language):
    texts = TEXTS[language]
    doc = GddDocument(os.path.join(DOCUMENTS, language, "Word", "Afterform_GDD_%s.docx" % language))
    if doc.has("2.20, 2026-11-08"):
        doc.replace("2.20, 2026-11-08", "2.21, 2026-11-08")
    for key, text_key in UNDER:
        text = texts[text_key]
        if doc.has(text):
            continue
        anchor = first_paragraph_after(doc, texts["headings"][key])
        if anchor:
            doc.insert_after(anchor, text, anchor)
        else:
            print("No paragraph under", texts["headings"][key])
    # The River, its bosses and the look of the maps follow the rules of the area.
    previous = doc.find_containing(texts["after_rules"])
    for text_key in ("river", "bosses", "look"):
        text = texts[text_key]
        if not doc.has(text) and previous:
            doc.insert_after(previous, text, previous)
        previous = text
    part, new = texts["built"]
    paragraph = doc.find_containing(part)
    if paragraph:
        doc.replace(paragraph, paragraph.replace(part, new))
    for change in doc.save():
        print(change[:110])


update("Eng")
update("Rus")
