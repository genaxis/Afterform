"""
GDD and Excel update of 2026-11-12, seventh round, both languages (python -X utf8 Utilities/GddUpdates/OwnerRound7_2026_11_12.py).
Safe to run again. The owner's seventeen points after Build 171: the Abyss stands ready and has no end, the fall starts higher,
cubes hang and drift everywhere, a mist lies under every place, the Interworld is one island with the Well in its middle and the
heroes resting about it, the Return Tree is a tree in three dimensions, sliders are whole lines dragged by the mouse, every
setting explains itself, the picture keeps its full sharpness, a wider outline, the free-fall pose, the model's own turn speed,
one rule for the axes of gear.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditExcel import Workbook  # noqa: E402
from EditGdd import GddDocument  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")

GDD = {
    "Eng": {
        "anchor": "Every block can be stood on, the far ones too, even the few that drift slowly up and down (a hero rides them).",
        "new": "Prototype (2026-11-12): the Abyss stands ready when the heroes arrive, nothing flies together under them; they fall into it from 750 m, lying flat on the wind. Around the field of the portals the far field has no end: it is made square by square around the players. Cubes hang in the air everywhere and drift slowly; they pass through nothing and can be stood on. A hero who goes under the place is set back on the nearest block. Under every place - the Abyss, the Interworld, the dimensions - lies a mist of square cells in the color of that world. The Interworld is one island of stone slabs: the Well, the way down into the Abyss, is in its middle; around it lie the Arrival, the Grove of Return, the Trial Ground and the Camp. There are no pedestals: the heroes rest about the island in their own bodies (sitting, kneeling, leaning, on watch); a player comes up, presses the use key and goes into the hero, and the hero left behind returns to its place. A hero somebody wears is away, so no two players wear one hero. The Return Tree is a tree of stone in three dimensions, of its own shape for every hero: it stands as the tree of the hero worn, is looked at through its own camera, the crystal in the middle of the view is read and returned, the trees of the other heroes can be seen and bought from, and one step back shows the whole tree.",
    },
    "Rus": {
        "anchor": "На каждый блок можно встать, на дальние тоже, даже на немногие, что медленно плавают вверх-вниз (герой едет на них).",
        "new": "Прототип (2026-11-12): Бездна стоит готовой к приходу героев, под ними ничего не слетается; они падают в неё с 750 м, лёжа плашмя на ветру. Вокруг поля порталов дальнее поле не имеет конца: оно строится квадрат за квадратом вокруг игроков. Повсюду в воздухе висят и медленно плывут кубы; они ни сквозь что не проходят, и на них можно встать. Героя, ушедшего под место, пустота ставит на ближайший блок. Под каждым местом - Бездной, Междумирьем, измерениями - лежит туман из квадратных ячеек в цвете этого мира. Междумирье - один остров из каменных плит: в его середине Колодец, спуск в Бездну; вокруг - Прибытие, Роща Возврата, Площадка испытаний и Лагерь. Пьедесталов нет: герои отдыхают на острове в своих телах (сидят, стоят на колене, прислонившись, в дозоре); игрок подходит, нажимает клавишу действия и вселяется в героя, а оставленный герой возвращается на своё место. Героя, в котором кто-то есть, на месте нет, поэтому двое не носят одного героя. Древо Возврата - каменное дерево в трёх измерениях, своей формы у каждого героя: оно стоит как дерево того героя, в котором игрок, его смотрят через собственную камеру, кристалл в середине вида читают и возвращают, деревья других героев можно смотреть и улучшать, а шаг назад показывает дерево целиком.",
    },
}

NOTES = {
    "Eng": [
        ["8.2", "Abyss, seventh round (2026-11-12): no assembly; fall from 750 m at up to 46 m/s; far field in squares of 120 m, 8 squares of view and up to 8 more from high above, solid 1 square around a hero, shadows 1 square around the camera; 3-5 hanging cubes a square (2-9 m, circles of 3-11 m, 70-160 s a circle), 9 m clear over everything under them; a hero 65 m under the land is set back; mist at -46 m."],
        ["8.1", "Interworld, seventh round (2026-11-12): island of 6 m slabs, the Well 18 m in radius in the middle, ring to 62 m, four grounds; heroes rest at their spots (use radius 5.2 m); Return Tree: view from 30 m, the whole tree from 62 m, a crystal is read within 7.5 degrees of the middle of the view."],
        ["20.3", "Menu (2026-11-12): a slider is its whole line (name left, value right), dragged while the mouse button is held; hold Left Alt (LT) over a setting for what it does. The quality level never lowers the resolution of the picture."],
        ["5.6", "Look (2026-11-12): outline 1.8x wider; the model turns at 560 degrees a second while the character turns at once; free fall after 0.9 s of falling faster than 22 m/s with 26 m of air below. Gear axes: +X along a weapon to its point, +Z its upper side, the origin at the grip; things held upright keep +Z up and face +X."],
    ],
    "Rus": [
        ["8.2", "Бездна, седьмой круг (2026-11-12): без сборки; падение с 750 м со скоростью до 46 м/с; дальнее поле квадратами по 120 м, 8 квадратов обзора и до 8 сверх того с высоты, твёрдое на 1 квадрат вокруг героя, тени на 1 квадрат вокруг камеры; 3-5 висящих кубов на квадрат (2-9 м, круги 3-11 м, 70-160 с на круг), 9 м над всем, что под ними; героя на 65 м ниже земли пустота ставит обратно; туман на -46 м."],
        ["8.1", "Междумирье, седьмой круг (2026-11-12): остров из плит по 6 м, Колодец радиусом 18 м в середине, кольцо до 62 м, четыре площадки; герои отдыхают на своих местах (радиус действия 5,2 м); Древо Возврата: вид с 30 м, всё дерево с 62 м, кристалл читается в пределах 7,5 градуса от середины вида."],
        ["20.3", "Меню (2026-11-12): ползунок - вся строка (название слева, значение справа), его тянут зажатой кнопкой мыши; зажать левый Alt (LT) над настройкой - что она делает. Уровень качества не снижает разрешение картинки."],
        ["5.6", "Вид (2026-11-12): контур шире в 1,8 раза; модель поворачивается на 560 градусов в секунду, сам персонаж - сразу; свободное падение после 0,9 с падения быстрее 22 м/с при 26 м воздуха внизу. Оси снаряжения: +X вдоль оружия к острию, +Z - его верх, начало в хвате; то, что держат стоймя, сохраняет +Z вверх и смотрит на +X."],
    ],
}

DECISIONS = {
    "Eng": [
        ("2026-11-12", "The Abyss stands ready, has no end, is fallen into from higher; cubes hang and drift everywhere and pass through nothing", "Owner: points 3, 6-9 of the seventh round"),
        ("2026-11-12", "A mist lies under every place: the Abyss, the Interworld, the dimensions", "Owner: points 11, 13, 14 of the seventh round"),
        ("2026-11-12", "The Interworld has no pedestals: heroes rest about the island and are entered; the Well in the middle leads down; the Return Tree is a tree in three dimensions for any hero; a ground for training", "Owner: point 11 of the seventh round"),
        ("2026-11-12", "A slider is one control dragged by the mouse; every setting explains itself under Left Alt", "Owner: points 1, 2 of the seventh round"),
        ("2026-11-12", "A wider outline, a sharper and lighter picture, the free-fall pose, no body snapping round in one frame, one rule for the axes of gear", "Owner: points 4, 5, 10, 15, 16 of the seventh round"),
    ],
    "Rus": [
        ("2026-11-12", "Бездна стоит готовой, не имеет конца, падение в неё с большей высоты; кубы висят и плывут повсюду и ни сквозь что не проходят", "Автор: пункты 3, 6-9 седьмого круга"),
        ("2026-11-12", "Под каждым местом лежит туман: Бездна, Междумирье, измерения", "Автор: пункты 11, 13, 14 седьмого круга"),
        ("2026-11-12", "В Междумирье нет пьедесталов: герои отдыхают на острове, в них вселяются; Колодец в середине ведёт вниз; Древо Возврата - дерево в трёх измерениях для любого героя; площадка для тренировки", "Автор: пункт 11 седьмого круга"),
        ("2026-11-12", "Ползунок - один элемент, его тянут мышью; каждая настройка объясняет себя по левому Alt", "Автор: пункты 1, 2 седьмого круга"),
        ("2026-11-12", "Контур шире, картинка чётче и светлее, поза свободного падения, тело не разворачивается за один кадр, одно правило осей снаряжения", "Автор: пункты 4, 5, 10, 15, 16 седьмого круга"),
    ],
}

for language in ("Eng", "Rus"):
    doc = GddDocument(os.path.join(DOCUMENTS, language, "Word", "Afterform_GDD_%s.docx" % language))
    if doc.has("2.24, 2026-11-09"):
        doc.replace("2.24, 2026-11-09", "2.25, 2026-11-12")
    texts = GDD[language]
    anchor = doc.find_containing(texts["anchor"])
    if anchor and not doc.has(texts["new"]):
        doc.insert_after(anchor, texts["new"])
    for change in doc.save():
        print(change[:110])
    for name, sheet, rows in (("Afterform_GameData_%s.xlsx", "PROTOTYPE NOTES", NOTES[language]), ("Afterform_ProjectTracker_%s.xlsx", "DECISIONS", DECISIONS[language])):
        book = Workbook(os.path.join(DOCUMENTS, language, "Excel", name % language))
        for row in rows:
            book.add_row(sheet, list(row))
        for change in book.save():
            print(change[:110])
