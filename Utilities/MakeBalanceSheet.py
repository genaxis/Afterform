"""
The balance sheet of the twelve heroes (2026-11-09), from the hero audit (test Deep.Heroes.Audit -> Saved/Audit/HeroAudit.csv).
Every hero pressed every key in front of the same elite of the test arena. Writes Documents/{Eng,Rus}/Excel/Afterform_Balance_*.xlsx.
Needs openpyxl:  python -X utf8 Utilities/MakeBalanceSheet.py   (run the audit first)
"""

import csv
import os
import sys

from openpyxl import Workbook
from openpyxl.styles import Alignment, Font, PatternFill

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ProjectPaths  # noqa: E402
ROOT = ProjectPaths.PROJECT
AUDIT = os.path.join(ROOT, "Saved", "Audit", "HeroAudit.csv")

NAMES_RU = {"Hans": "Ханс", "Gwil": "Гвил", "Gark": "Гарк", "Lancer": "Лансер", "Nemo": "Немо", "Rice": "Райс", "Spite": "Спайт",
            "Umas": "Умас", "Callisto": "Калисто", "Zart": "Зарт", "Okin": "Окин", "Frida": "Фрида"}

TEXT = {
    "Eng": {
        "title": "Hero balance (prototype, 2026-11-09): every key pressed in front of the same elite (90% of the damage gets through)",
        "head": ["Hero", "Light x3 (1.5 s)", "Light per second", "Heavy (charged 1.2 s)", "Skills Q+X+C", "Awakening", "Whole kit", "Moves (m, E/Q)", "Keys that did not start", "Note"],
        "notes_title": "Reading the sheet",
        "notes": [
            "Light x3 = three clicks 0.5 s apart. Holding the attack key does not repeat a light attack for any hero: every blow is a click.",
            "Skills: many skills do no damage on their own (stances, marks, traps, orders); they change the next blows, so their worth is not in this column.",
            "Rice: one shot is weak (6) by design, his strength is fire rate (8 shots a second when clicking fast or holding the stream); clicks every 0.5 s understate him.",
            "Okin: the heavy key is the grip (marks an elite, damage only to ordinary enemies and bosses); Umas: no heavy key.",
            "Fixed during the audit: the Awakening of ten heroes was treated as not active (charge kept growing during it, the HUD showed a refusal after a cast); point-blank shots of long barrels (Umas) passed through the target; a stance now names itself when it holds a key back.",
            "Outliers to look at with the owner: Rice's light attack, Umas's slow light shot without the scope (half damage), Callisto's and Zart's heavy blows (16) against Hans's (43).",
        ],
        "none": "none",
    },
    "Rus": {
        "title": "Баланс героев (прототип, 2026-11-09): каждая клавиша нажата перед одной и той же элитой (проходит 90% урона)",
        "head": ["Герой", "Лёгкая x3 (1,5 с)", "Лёгкая в секунду", "Тяжёлая (заряд 1,2 с)", "Умения Q+X+C", "Пробуждение", "Весь набор", "Смещение (м, E/Q)", "Клавиши, что не сработали", "Заметка"],
        "notes_title": "Как читать лист",
        "notes": [
            "Лёгкая x3 = три клика через 0,5 с. Удержание клавиши атаки ни у кого не повторяет лёгкую атаку: каждый удар - клик.",
            "Умения: многие умения сами урона не наносят (стойки, метки, ловушки, приказы); они меняют следующие удары, поэтому их ценность не в этой колонке.",
            "Райс: один выстрел слабый (6) по задумке, его сила в скорострельности (8 выстрелов в секунду при частых кликах или удержании очереди); клики раз в 0,5 с его занижают.",
            "Окин: тяжёлая клавиша - захват (метит элиту, урон только обычным врагам и боссам); у Умаса тяжёлой клавиши нет.",
            "Исправлено во время разбора: Пробуждение десяти героев считалось неактивным (заряд копился во время него, после применения HUD показывал отказ); выстрелы в упор из длинного ствола (Умас) проходили сквозь цель; стойка теперь называет себя, когда не даёт нажать клавишу.",
            "Выбросы, которые стоит обсудить с автором: лёгкая атака Райса, медленный лёгкий выстрел Умаса без прицела (половина урона), тяжёлые удары Калисто и Зарта (16) против удара Ханса (43).",
        ],
        "none": "нет",
    },
}


def main():
    rows = list(csv.DictReader(open(AUDIT, encoding="utf-8")))
    heroes = []
    for row in rows:
        if row["Hero"] not in heroes:
            heroes.append(row["Hero"])
    for lang, text in TEXT.items():
        book = Workbook()
        sheet = book.active
        sheet.title = "HERO BALANCE"
        sheet.append([text["title"]])
        sheet["A1"].font = Font(bold=True, size=12)
        sheet.append(text["head"])
        for cell in sheet[2]:
            cell.font = Font(bold=True, color="FFFFFF")
            cell.fill = PatternFill("solid", fgColor="2E3440")
            cell.alignment = Alignment(wrap_text=True, vertical="top")
        for hero in heroes:
            mine = {r["Key"]: r for r in rows if r["Hero"] == hero}
            dmg = lambda key: float(mine[key]["Damage"]) if key in mine else 0.0
            light = dmg("LMB x3")
            skills = dmg("Q") + dmg("X") + dmg("C")
            moves = max(float(mine[k]["Moved m"]) for k in ("E", "Q") if k in mine)
            failed = [k for k, r in mine.items() if r["Has ability"] == "yes" and r["Started"] == "no" and not k.startswith("RMB") and "held" not in k]
            name = hero if lang == "Eng" else NAMES_RU.get(hero, hero)
            whole = sum(dmg(k) for k in ("LMB x3", "Heavy held 1.2s", "Q", "X", "C", "Z"))
            sheet.append([name, light, round(light / 1.5, 1), dmg("Heavy held 1.2s"), skills, dmg("Z"), whole, moves, ", ".join(failed) or text["none"], ""])
        sheet.append([])
        sheet.append([text["notes_title"]])
        sheet.cell(row=sheet.max_row, column=1).font = Font(bold=True)
        for note in text["notes"]:
            sheet.append([note])
        widths = [12, 14, 14, 16, 14, 13, 12, 14, 26, 30]
        for index, width in enumerate(widths):
            sheet.column_dimensions[chr(65 + index)].width = width
        path = ProjectPaths.document(lang, "Excel", "Afterform_Balance_%s.xlsx" % lang)
        book.save(path)
        print("written", path)


if __name__ == "__main__":
    main()
