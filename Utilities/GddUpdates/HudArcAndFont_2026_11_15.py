"""GDD 21 (vault notes, Rus and Eng): the HUD of the owner's sketch of 2026-11-15 and the new pixel font.

Run once with: python -X utf8 Utilities/GddUpdates/HudArcAndFont_2026_11_15.py
Adds one paragraph to 21.2, 21.3, 21.4, 21.6, 21.12 and rewrites the sentence of 21.28 about the signs of the font.
Existing paragraphs and the later health arc revision are preserved. The decisions go to the tracker, sheet DECISIONS (a row that
is already there is skipped by add_row).
"""

import io
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import ProjectPaths  # noqa: E402
from EditExcel import Workbook  # noqa: E402

DECISIONS = {
    "Eng": [
        ("2026-11-15", "The game's pixel font is GLYPH:STATE Micro; its Russian letters are drawn for Afterform in its manner (Utilities/PixelFontCyrillic.py). The old font Omegapixel is no longer used and is deleted later by the owner", "Owner: the HUD sketch and the font of 2026-11-15"),
        ("2026-11-15", "HUD by the owner's sketch, a working look and not the final one: the emblem of health at the bottom left with health and posture as arcs and the states along the outer arc; the resource as a strip over one plinth of abilities under the hero; allies on the left; the goal at the top right; a team chat on the right (Enter writes, alone there is none)", "Owner: the HUD sketch of 2026-11-15"),
    ],
    "Rus": [
        ("2026-11-15", "Пиксельный шрифт игры - GLYPH:STATE Micro; русские буквы дорисованы для Afterform в его манере (Utilities/PixelFontCyrillic.py). Старый шрифт Omegapixel больше не используется, автор удалит его позже", "Автор: эскиз HUD и шрифт от 2026-11-15"),
        ("2026-11-15", "HUD по эскизу автора, рабочий вид, не окончательный: знак здоровья слева внизу, здоровье и стойкость дугами, состояния по внешней дуге; ресурс полосой над общей панелью способностей под героем; союзники слева; цель справа вверху; чат команды справа (Enter пишет, в одиночку чата нет)", "Автор: эскиз HUD от 2026-11-15"),
    ],
}

RUS = ProjectPaths.gdd_chapter("Rus", 21)
ENG = ProjectPaths.gdd_chapter("Eng", 21)

# Heading of the section that follows -> the paragraph that goes to the end of the section before it.
RUS_ADD = [
    ("## 21.3 ", "Раскладка HUD (эскиз автора от 2026-11-15, рабочий вид, не окончательный): слева внизу знак здоровья героя в круглом гнезде с дугами стойкости и здоровья и плитками статусов по внешней дуге; внизу по середине, под героем, полоса личного ресурса и под ней общая панель способностей; слева по середине союзники; справа вверху цель измерения; справа по середине чат команды. Центр экрана остаётся свободным."),
    ("## 21.4 ", "Прототип (2026-11-15): здоровье показано широкой дугой над знаком героя. Дуга разрезана на части с круглым числом очков, не больше шести частей (при 500 здоровья части по 100), в каждой части её число; дуга пустеет к правому концу, потерянная часть на миг бледнеет и уходит. У клинков разрезы косые, у машин и печатей прямые. Под дугой здоровья тонкая дуга стойкости. Под концами дуг слева имя героя, справа точное здоровье. Щит — бледная полоса по внешнему краю дуги. Печать второго шанса висит под гнездом знака. Ниже половины здоровья знак бьётся, ниже четверти бьётся часто, а обод гнезда горит красным."),
    ("## 21.5 ", "Прототип (2026-11-15): ресурс — полоса над панелью способностей во всю её ширину: слева имя ресурса, по середине его знаки (у каждого героя своей формы), справа значение."),
    ("## 21.7 ", "Прототип (2026-11-15): плитки стоят по дуге вокруг знака здоровья: первая слева от него, следующие через верх направо; когда дуга заполнена, начинается вторая, шире."),
    ("## 21.13 ", "Чат команды (2026-11-15): Enter начинает строку и отправляет её, Esc отменяет. Пока строка пишется, клавиши идут в неё, а не герою; мышь и геймпад продолжают игру. Строки видны 12 секунд справа по середине экрана, имя автора в его цвете; пока никто не пишет, панели нет. В игре в одиночку чата нет."),
]
ENG_ADD = [
    ("## 21.3 ", "HUD layout (the owner's sketch of 2026-11-15, a working look, not the final one): at the bottom left the hero's emblem of health in a round socket with the arcs of posture and health and the status tiles along the outer arc; at the bottom middle, under the hero, the strip of the personal resource and under it one plinth with the abilities; allies at the middle of the left edge; the goal of the dimension at the top right; the team chat at the middle of the right edge. The center of the screen stays free."),
    ("## 21.4 ", "Prototype (2026-11-15): health is a wide arc over the hero's emblem. The arc is cut into parts of a round number of points, six parts at most (parts of 100 at 500 health), each part with its number; the arc empties toward its right end, a lost part turns pale for a moment and drains. Blades are cut slanted, machines and seals straight. Under the arc of health lies the thin arc of posture. Under the ends of the arcs stand the hero's name on the left and the exact health on the right. A shield is a pale band on the outer edge of the arc. The seal of the second chance hangs under the socket. Below half health the emblem beats, below a quarter it beats fast and the rim of the socket burns red."),
    ("## 21.5 ", "Prototype (2026-11-15): the resource is a strip over the ability plinth, as wide as the plinth: its name on the left, its pips in the middle (each hero's own shape), its value on the right."),
    ("## 21.7 ", "Prototype (2026-11-15): the tiles stand along an arc around the emblem of health: the first at its left, the next ones over the top to the right; when the arc is full a second, wider one starts."),
    ("## 21.13 ", "Team chat (2026-11-15): Enter starts a line and sends it, Esc drops it. While a line is typed the keys go to it, not to the hero; the mouse and the gamepad keep playing. Lines stay for 12 seconds at the middle of the right edge, the writer's name in the writer's color; while nobody writes there is no panel. A game alone has no chat."),
]
RUS_SWAP = ("В текстах нет знаков, которых нет в пиксельном шрифте: кавычек-ёлочек, длинного тире, знака многоточия.",
            "Шрифт игры с 2026-11-15 — пиксельный GLYPH:STATE Micro (R-EqualsMe Studios, лицензия разрешает коммерческую игру и правку шрифта); русских букв в нём нет, они дорисованы для Afterform в его манере. В шрифте есть кавычки-ёлочки, длинное тире и знак многоточия, прежний запрет на них снят.")
ENG_SWAP = ("Texts avoid the letters the pixel font lacks: guillemets, the long dash, the ellipsis sign.",
            "Since 2026-11-15 the game's font is the pixel face GLYPH:STATE Micro (R-EqualsMe Studios; its licence allows a commercial game and changes to the font); it has no Russian letters, they are drawn for Afterform in its manner. The font has guillemets, the long dash and the ellipsis sign, so the old ban on them is lifted.")


def update(path, additions, swap, current_health_display):
    """Adds the paragraphs before their following headings and swaps the sentence about the font."""
    with io.open(path, encoding="utf-8", newline="") as handle:
        raw = handle.read()
    line_end = "\r\n" if "\r\n" in raw else "\n"
    text = raw.replace("\r\n", "\n")
    for heading, paragraph in additions:
        if paragraph in text or (heading == "## 21.4 " and current_health_display in text):
            continue
        place = text.index("\n" + heading)
        text = text[:place].rstrip("\n") + "\n\n" + paragraph + "\n" + text[place:]
    if swap[0] in text:
        text = text.replace(swap[0], swap[1])
    updated = text.replace("\n", line_end)
    if updated != raw:
        with io.open(path, "w", encoding="utf-8", newline="") as handle:
            handle.write(updated)
        print("updated", os.path.basename(path))


if __name__ == "__main__":
    update(RUS, RUS_ADD, RUS_SWAP, "текущее/максимальное")
    update(ENG, ENG_ADD, ENG_SWAP, "current/maximum")
    for language in ("Eng", "Rus"):
        book = Workbook(ProjectPaths.document(language, "Excel", "Afterform_ProjectTracker_%s.xlsx" % language))
        for row in DECISIONS[language]:
            book.add_row("DECISIONS", list(row))
        for change in book.save():
            print(change[:110])
