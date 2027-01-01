"""
GDD and Excel update of 2026-11-14, both languages (python -X utf8 Utilities/GddUpdates/OwnerRound8_2026_11_14.py).
Safe to run again. The owner's five points after Build 175: the code follows the architecture rules of the vault, chapter 1.1
tells where the documents live now, Word is not updated any more, co-op over Steam (the guest follows the host to the next
map), the first start fits the quality level to the computer, residents rest in their poses.

The rules go into the chapter notes of the Obsidian vault (ProjectPaths.OBSIDIAN_VAULT), the decisions into the tracker.
Word is not touched.
"""

import io
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import ProjectPaths  # noqa: E402
from EditExcel import Workbook  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")

# (chapter number, next heading, paragraph, marker from a later revision)
NOTES = {
    "Rus": [
        (22, "## 22.19 ",
         "Прототип (2026-11-14): в Междумирье попытку начинает прыжок в Колодец, когда вся команда стоит у Колодца или уже летит в него. "
         "Когда хост ведёт команду на другую карту, гость идёт за ним сам: если хост ещё не готов принять подключение, гость ждёт в тумане "
         "с сообщением \"Хост открывает путь: подключаемся снова...\" и повторяет попытку каждые 2 секунды, до полутора минут.",
         "отверстие Колодца закрыто печатью"),
        (21, "## 21.25 ",
         "Прототип (2026-11-14): при первом запуске игра один раз измеряет компьютер и сама ставит уровень качества графики, "
         "чтобы слабый компьютер не начинал с самого тяжёлого уровня; разрешение картинки остаётся полным. Дальше уровень меняет только игрок в настройках.",
         "игра один раз измеряет компьютер"),
    ],
    "Eng": [
        (22, "## 22.19 ",
         "Prototype (2026-11-14): in the Interworld a jump into the Well begins the attempt once the whole team stands by the Well or is already falling into it. "
         "When the host leads the team to another map, a guest follows by itself: if the host is not ready to take the connection yet, the guest waits in the mist "
         "with the message \"The host is opening the way: joining again...\" and tries again every 2 seconds, for up to a minute and a half.",
         "the opening of the Well is closed by a seal"),
        (21, "## 21.25 ",
         "Prototype (2026-11-14): at the first start the game measures the computer once and sets the graphics quality level itself, "
         "so a weak computer does not begin at the heaviest level; the picture keeps its full resolution. After that only the player changes the level in the settings.",
         "the game measures the computer once"),
    ],
}

DECISIONS = {
    "Eng": [
        ("2026-11-14", "Architecture rules of the vault (Architecture): layers Data, Game Logic, View, Input, UI, Save/Load, Utils; content only in config structures, no system that repeats another. The existing code is moved in steps", "Owner: point 1 of 2026-11-14"),
        ("2026-11-14", "Word files are not updated any more: the GDD lives in the Obsidian vault, lists and numbers in Excel; the old Word copies stay as they are", "Owner: point 3 of 2026-11-14"),
        ("2026-11-14", "A guest follows the host to the next map by itself (Steam refused the early reconnection); the first start fits the quality level to the computer", "Owner: point 4 of 2026-11-14, the co-op test with two Steam accounts"),
    ],
    "Rus": [
        ("2026-11-14", "Правила архитектуры из хранилища (Architecture): слои Data, Game Logic, View, Input, UI, Save/Load, Utils; контент только в структурах конфигов, никакой системы, повторяющей другую. Существующий код переносится по шагам", "Автор: пункт 1 от 2026-11-14"),
        ("2026-11-14", "Word-файлы больше не обновляются: GDD живёт в хранилище Obsidian, списки и числа - в Excel; старые Word-копии остаются как есть", "Автор: пункт 3 от 2026-11-14"),
        ("2026-11-14", "Гость сам идёт за хостом на следующую карту (Steam отклонял раннее переподключение); первый запуск подбирает уровень качества под компьютер", "Автор: пункт 4 от 2026-11-14, проверка кооператива с двумя учётными записями Steam"),
    ],
}


def add_paragraph(path, heading, paragraph, superseded_by):
    """Puts the paragraph in front of the heading that starts with `heading`, once."""
    text = io.open(path, encoding="utf-8", newline="").read()
    ending = "\r\n" if "\r\n" in text else "\n"
    text = text.replace("\r\n", "\n")
    if paragraph in text or superseded_by in text:
        return "unchanged: " + os.path.basename(path)
    place = text.index("\n" + heading)
    text = text[:place].rstrip("\n") + "\n\n" + paragraph + "\n" + text[place:]
    io.open(path, "w", encoding="utf-8", newline="").write(text.replace("\n", ending))
    return "added: " + os.path.basename(path)


def main():
    for language in ("Eng", "Rus"):
        for chapter, heading, paragraph, superseded_by in NOTES[language]:
            print(add_paragraph(ProjectPaths.gdd_chapter(language, chapter), heading, paragraph, superseded_by))
        book = Workbook(os.path.join(DOCUMENTS, language, "Excel", "Afterform_ProjectTracker_%s.xlsx" % language))
        for row in DECISIONS[language]:
            book.add_row("DECISIONS", list(row))
        for change in book.save():
            print(change[:110])


if __name__ == "__main__":
    main()
