"""Audit XLSX packages; --fix applies documented editorial repairs and links.

The editor preserves unrelated ZIP parts, formulas, numeric cells and styles.
It never uses openpyxl.save or changes gameplay balance values.
"""

import argparse
import html
import json
import os
import re
import sys
import xml.etree.ElementTree as ET
from pathlib import Path
from urllib.parse import quote, unquote, urlsplit

sys.path.insert(0, str(Path(__file__).resolve().parent))
from EditExcel import Workbook
from ProjectPaths import ROOT, DOCUMENTS, OBSIDIAN_VAULT, gdd_chapter


root = Path(ROOT)
documents = Path(DOCUMENTS)
vault = Path(OBSIDIAN_VAULT)
spreadsheetNamespace = {"s": "http://schemas.openxmlformats.org/spreadsheetml/2006/main"}


def sheetNames(book):
    """Read worksheet names in their original order."""
    return [sheet.get("name") for sheet in ET.fromstring(book.files["xl/workbook.xml"]).findall("s:sheets/s:sheet", spreadsheetNamespace)]


def changeXml(book, sheet, pattern, replacement):
    """Change one known XML attribute/block without rewriting its neighbors."""
    name = book._sheet_file(sheet)
    old = book.files[name].decode("utf-8")
    new, count = re.subn(pattern, replacement, old, flags=re.DOTALL)
    if count != 1:
        raise ValueError(f"Expected one XML match in {book.path}, {sheet}: {pattern}, got {count}")
    if new != old:
        book.files[name] = new.encode("utf-8")
        book.changed.add(name)
        book.changes.append(f"{sheet}: repaired filter/validation metadata")


def setText(book, sheet, ref, text):
    """Avoid rewriting an already-correct text cell."""
    if book.getCells(sheet).get(ref) != text:
        book.set_text(sheet, ref, text)


def repairBook(book, language):
    """Apply only verified editorial fixes; retain approved design parameters."""
    name = Path(book.path).stem
    rus = language == "Rus"
    if "GameData_" in name:
        for ref, text in book.getCells("ENEMIES").items():
            if rus and re.fullmatch(r"C\d+", ref) and ", прототип:" in text:
                setText(book, "ENEMIES", ref, text.split(", прототип:", 1)[0])
        for sheet, last in (("ENEMIES", 151), ("BOSSES", 145), ("PROTOTYPE NOTES", 81)):
            changeXml(book, sheet, r'(<(?:\w+:)?autoFilter\b[^>]*\bref="A1:[A-Z]+)\d+("[^>]*>)', lambda match: match[1] + str(last) + match[2])
        readme = book.getCells("README").get("B4", "")
        if "SOUND MIX" not in readme:
            setText(book, "README", "B4", readme + "; SOUND MIX")
        locations = {"SOUND MIX": ["A2", "C34", "C36", "C37", "C40", "C41"], "PORTAL DATA": ["B65"]}
    elif "ArtData_" in name:
        readme = book.getCells("README").get("B4", "")
        if "LIGHT" not in readme:
            setText(book, "README", "B4", readme + "; LIGHT")
        locations = {}
    elif "TechData_" in name:
        text = ("Шрифт GLYPH:STATE Micro; кириллица дорисована в PixelFontCyrillic.py. Поддерживаются Ёё, №, ёлочки, длинное тире и многоточие. Клавиши в коде английские, переводятся при рисовании (HudText_AF::KeyCap). У чисел нет разделителя разрядов (HudText_AF::Num)." if rus else
                "GLYPH:STATE Micro font; Cyrillic is supplied by PixelFontCyrillic.py. Supports Ёё, №, guillemets, the long dash and the ellipsis. Keys stay English in code and are translated when drawn (HudText_AF::KeyCap). Numbers have no group separator (HudText_AF::Num).")
        setText(book, "LANGUAGES", "A7", text)
        setText(book, "SAVE DATA", "A235", "RunSave хранит незакреплённую валюту. Доля, которая переходит в профиль, задана в Afterform_GameData, ECONOMY 19.18:" if rus else "RunSave stores unbanked currency. The share transferred to the profile is defined in Afterform_GameData, ECONOMY 19.18:")
        setText(book, "SAVE DATA", "A239", "Незакреплённый остаток хранится в RunSave, если активную попытку можно продолжить. Закреплённые балансы хранятся в ProfileSave." if rus else "The unbanked remainder is stored in RunSave if the active attempt can be resumed. Banked balances are stored in ProfileSave.")
        locations = {"NETWORK": ["A848", "A849", "A851"], "SAVE DATA": ["A683"]}
    elif "ProjectTracker_" in name:
        if rus and book.getCells("TASKS").get("I82") == "Review":
            setText(book, "TASKS", "I82", "Проверка")
        changeXml(book, "TASKS", r'(<(?:\w+:)?dataValidation\b[^>]*\bsqref=")[^"]+("[^>]*>)', r'\g<1>I2:I143\2')
        coop = book.getCells("TASKS").get("K29", "")
        extra = (" Переподключение и сообщение о потере хоста реализованы с 2026-11-08. Повторная проверка переходов после исправления Steam на двух аккаунтах не подтверждена." if rus else " Reconnection and the host-disconnection message have been implemented since 2026-11-08. A two-account Steam travel retest after the fix is not confirmed.")
        if ("Переподключение и сообщение" if rus else "Reconnection and the host-disconnection") not in coop:
            setText(book, "TASKS", "K29", coop + extra)
        for sheet, last in (("DECISIONS", 175), ("ART REPLACEMENT", 174)):
            changeXml(book, sheet, r'(<(?:\w+:)?autoFilter\b[^>]*\bref="A1:[A-Z]+)\d+("[^>]*>)', lambda match: match[1] + str(last) + match[2])
        locations = {"ART REPLACEMENT": ["B115", "B116", "B117", "B119"]}
    elif "NegativeEffectsAndInteraction_" in name:
        cells = book.getCells("INTERACTIONS")
        categories = sorted({cells.get(f"C{number}", "") for number in range(2, 30)} - {""})
        setText(book, "INTERACTIONS", "L1", "Допустимые категории" if rus else "Allowed categories")
        for number, category in enumerate(categories, 2):
            setText(book, "INTERACTIONS", f"L{number}", category)
        for column, formula in (("C", f"$L$2:$L${len(categories) + 1}"), ("I", '"Высокий,Средний,Низкий"' if rus else '"High,Medium,Low"')):
            pattern = r'(<(?:\w+:)?dataValidation\b[^>]*\bsqref="' + column + r'2:' + column + r'29"[^>]*>\s*<(?:\w+:)?formula1>).*?(</(?:\w+:)?formula1>)'
            changeXml(book, "INTERACTIONS", pattern, lambda match: match[1] + html.escape(formula, quote=False) + match[2])
        # The existing sheet dimension must include the validation dictionary.
        changeXml(book, "INTERACTIONS", r'(<(?:\w+:)?dimension\b[^>]*\bref="A1:)[A-Z]+(\d+")', r'\g<1>L\2')
        locations = {}
    else:
        locations = {}
    for sheet, refs in locations.items():
        for ref in refs:
            old = book.getCells(sheet).get(ref, "")
            new = re.sub(r"\b([AUF])EL([A-Z][A-Za-z0-9]*)(?![\w])", lambda match: match[1] + match[2] + "_AF", old)
            if old != new:
                setText(book, sheet, ref, new)


def syncTaskPacks(books):
    """Copy status and notes from the master by task ID, never by row order."""
    for language in ("Rus", "Eng"):
        masterPath = documents / language / "Excel" / f"Afterform_ProjectTracker_{language}.xlsx"
        master = books[masterPath]
        cells = master.getCells("TASKS")
        tasks = {value: (cells.get(f"I{ref[1:]}", ""), cells.get(f"K{ref[1:]}", ""))
                 for ref, value in cells.items() if re.fullmatch(r"A\d+", ref) and re.fullmatch(r"[A-Z]+-\d+", value)}
        for path, book in books.items():
            if path.parent != documents / language / "Excel/Tasks":
                continue
            for ref, value in book.getCells("TASKS").items():
                if re.fullmatch(r"A\d+", ref) and value in tasks:
                    status, note = tasks[value]
                    setText(book, "TASKS", f"H{ref[1:]}", status)
                    setText(book, "TASKS", f"I{ref[1:]}", note)
            if "Tasks_Programmer_" in path.name:
                changeXml(book, "TASKS", r'(<(?:\w+:)?dataValidation\b[^>]*\bsqref=")[^"]+("[^>]*>)', r'\g<1>H2:H16\2')
                changeXml(book, "TASKS", r'(<(?:\w+:)?autoFilter\b[^>]*\bref=")[^"]+("[^>]*>)', r'\g<1>A1:I16\2')


def linkCandidates(text, language, paths):
    """Return exact existing file references; ambiguous cells remain unlinked."""
    candidates = set()
    normalized = text.replace("\\_", "_")
    for path in paths:
        if language not in path.parts and path.name != "Afterform_Glossary.xlsx":
            continue
        name = re.sub(r"_(?:Eng|Rus)$", "", path.stem)
        if re.search(r"(?<!\w)" + re.escape(name) + r"(?:_(?:Eng|Rus))?(?!\w)", normalized):
            candidates.add(path)
    for number in re.findall(r"\bGDD\s+([0-9]{1,2})(?:\.|\b)", normalized):
        if 1 <= int(number) <= 26:
            candidates.add(Path(gdd_chapter(language, int(number))))
    for token, note in (("Afterform_CoopTest", "Coop-Test"), ("Afterform_ReadMe", "Read-Me")):
        if token in normalized:
            candidates.add(vault / language / f"{note}-{language}.md")
    if "Afterform_BugReport" in normalized:
        candidates.add(documents / language / "Text" / f"Afterform_BugReport_{language}.txt")
    return {path for path in candidates if path.exists()}


def auditBook(path, book):
    """Check XML validity, formula errors, relationships and hyperlink targets."""
    errors = []
    formulas = []
    links = 0
    for name, data in book.files.items():
        if not name.endswith((".xml", ".rels")):
            continue
        try:
            xml = ET.fromstring(data)
        except ET.ParseError as error:
            errors.append(f"{name}: {error}")
            continue
        if name.startswith("xl/worksheets/") and name.endswith(".xml"):
            for cell in xml.findall(".//s:c", spreadsheetNamespace):
                formula = cell.find("s:f", spreadsheetNamespace)
                if formula is not None:
                    formulas.append((name, cell.get("r"), formula.text))
                if cell.get("t") == "e" or (formula is not None and "#REF!" in (formula.text or "")):
                    errors.append(f"{name}, {cell.get('r')}: Excel error")
        if name.endswith(".rels"):
            for relation in xml:
                if relation.get("Type", "").endswith("/hyperlink"):
                    links += 1
                    target = unquote(relation.get("Target", ""))
                    if not urlsplit(target).scheme and not (path.parent / target.split("#", 1)[0]).resolve().exists():
                        errors.append(f"{name}: missing hyperlink {target}")
    return {"file": str(path.relative_to(root)), "sheets": len(sheetNames(book)), "formulas": len(formulas), "hyperlinks": links, "errors": errors}, formulas


def main():
    """Audit all workbooks, optionally saving a narrow, repeatable repair."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fix", action="store_true")
    parser.add_argument("--report", type=Path)
    args = parser.parse_args()
    books = {path: Workbook(path) for path in sorted(documents.rglob("*.xlsx"))}
    before = {path: auditBook(path, book)[1] for path, book in books.items()}
    manifest = []
    if args.fix:
        for path, book in books.items():
            language = "Rus" if "Rus" in path.parts else "Eng"
            repairBook(book, language)
        syncTaskPacks(books)
        targets = [path for path in documents.rglob("*") if path.suffix == ".xlsx"]
        for path, book in books.items():
            if "Rus" not in path.parts and "Eng" not in path.parts:
                continue
            language = "Rus" if "Rus" in path.parts else "Eng"
            for sheet in sheetNames(book):
                for ref, text in book.getCells(sheet).items():
                    if not text or text.startswith("="):
                        continue
                    candidates = linkCandidates(text, language, targets) - {path}
                    if len(candidates) == 1:
                        destination = candidates.pop()
                        target = quote(os.path.relpath(destination, path.parent).replace("\\", "/"), safe="/._-")
                        book.setHyperlink(sheet, ref, target)
                        manifest.append({"file": str(path.relative_to(root)), "sheet": sheet, "cell": ref, "target": target})
            if before[path] != auditBook(path, book)[1]:
                raise ValueError(f"Formula preservation failed: {path}")
            book.save()
    result = {"workbooks": [auditBook(path, book)[0] for path, book in books.items()],
              "changes": {str(path.relative_to(root)): book.changes for path, book in books.items() if book.changes}, "links": manifest}
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(result, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({"books": len(books), "sheets": sum(item["sheets"] for item in result["workbooks"]),
                      "formulas": sum(item["formulas"] for item in result["workbooks"]),
                      "hyperlinks": sum(item["hyperlinks"] for item in result["workbooks"]),
                      "changedBooks": len(result["changes"]),
                      "errors": [error for item in result["workbooks"] for error in item["errors"]]}, ensure_ascii=False, indent=2))
    return 1 if any(item["errors"] for item in result["workbooks"]) else 0


if __name__ == "__main__":
    raise SystemExit(main())
