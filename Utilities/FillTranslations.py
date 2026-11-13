"""
Fills Content/Localization/Game/ru/Game.po (LOC-03): Utilities/Localize.ps1 runs it between gathering and compiling.
Sources, in order: a translation already in the file stays; the nodes of the Return Tree come from Afterform_GameData_Rus, sheet RETURN TREE;
everything else comes from Utilities/Localization/GameText_ru.json (English text -> Russian), and names missing there from the glossary.
Prints what is left untranslated; with --list it writes those texts to Saved/Localization_Missing.txt.
"""

import json
import os
import re
import sys

import openpyxl

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ProjectPaths  # noqa: E402
ROOT = ProjectPaths.PROJECT
PO = os.path.join(ROOT, "Content", "Localization", "Game", "ru", "Game.po")
TABLE = os.path.join(ProjectPaths.UTILITIES, "Localization", "GameText_ru.json")
GLOSSARY = ProjectPaths.GLOSSARY
SHEET = ProjectPaths.document("Rus", "Excel", "Afterform_GameData_Rus.xlsx")

# Letters the pixel font does not have, and what stands in for them.
PLAIN = {"\u2019": "'", "\u2018": "'", "\u201c": '"', "\u201d": '"', "\u00ab": '"', "\u00bb": '"', "\u2013": "-", "\u2014": "-", "\u2026": "...", "\u00a0": " "}


def plain(text):
    text = str(text or "").strip()
    for old, new in PLAIN.items():
        text = text.replace(old, new)
    return text


def po_escape(text):
    return text.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n")


def po_unescape(text):
    return re.sub(r'\\(.)', lambda m: {"n": "\n", "t": "\t"}.get(m.group(1), m.group(1)), text)


def read_entries(lines):
    """Entries of a PO file: (first line, last line, context, source, translation)."""
    entries = []
    start = None
    fields = {}
    current = None
    for index, line in enumerate(lines + [""]):
        if not line.strip():
            if "msgid" in fields:
                entries.append((start, index, fields.get("msgctxt", ""), fields["msgid"], fields.get("msgstr", "")))
            start, fields, current = None, {}, None
            continue
        if start is None:
            start = index
        m = re.match(r'^(msgctxt|msgid|msgstr) "(.*)"$', line)
        if m:
            current = m.group(1)
            fields[current] = po_unescape(m.group(2))
        elif line.startswith('"') and current:
            fields[current] += po_unescape(line[1:-1])
    return entries


def tree_names():
    """Russian names and effects of the Return Tree by node id."""
    sheet = openpyxl.load_workbook(SHEET, data_only=True)["RETURN TREE"]
    found = {}
    for row in sheet.iter_rows(min_row=2, values_only=True):
        node = str(row[2] or "")
        if node.startswith("RT_"):
            found[node + "_Name"] = plain(row[3])
            found[node + "_Effect"] = plain(row[7])
    return found


def sheet_pairs(name):
    """English cell -> Russian cell of a sheet that has the same rows in both GameData books (hero cards come from HEROES)."""
    english = openpyxl.load_workbook(SHEET.replace("Rus", "Eng"), data_only=True)[name]
    russian = openpyxl.load_workbook(SHEET, data_only=True)[name]
    found = {}
    for eng_row, rus_row in zip(english.iter_rows(min_row=2, values_only=True), russian.iter_rows(min_row=2, values_only=True)):
        for eng, rus in zip(eng_row, rus_row):
            if eng and rus:
                found.setdefault(plain(eng), plain(rus))
    return found


def glossary():
    sheet = openpyxl.load_workbook(GLOSSARY, data_only=True).worksheets[0]
    found = {}
    for row in sheet.iter_rows(min_row=2, values_only=True):
        if row[2] and row[3]:
            found.setdefault(plain(row[2]), plain(row[3]))
    return found


def main():
    lines = open(PO, encoding="utf-8").read().split("\n")
    table = json.load(open(TABLE, encoding="utf-8")) if os.path.exists(TABLE) else {}
    names = glossary()
    names.update({key: value for key, value in sheet_pairs("HEROES").items() if key not in names})
    # Boss phases are lines "Name - what happens" of the sheet BOSSES: the names are the part before the dash.
    for eng, rus in sheet_pairs("BOSSES").items():
        if " - " in eng and " - " in rus:
            names.setdefault(eng.split(" - ")[0], rus.split(" - ")[0])
    nodes = tree_names()
    missing = []
    filled = 0
    out = list(lines)
    for start, end, context, source, translation in reversed(read_entries(lines)):
        # A filled line stays, unless the table names it by "Namespace,Key": then the table is the truth and a changed
        # translation replaces the old one (2026-11-09: shorter Russian names of the settings tabs).
        if not source or (translation.strip() and context not in table):
            continue
        key = context.split(",")[-1] if "," in context else context
        # A "Namespace,Key" entry in the table wins over the same English text elsewhere (one word, two meanings).
        russian = nodes.get(key) or table.get(context) or table.get(source) or names.get(source)
        if not russian:
            missing.append(source)
            continue
        # Spaces at the ends belong to the sentence the code glues together: keep them as the English has them.
        russian = source[:len(source) - len(source.lstrip())] + plain(russian) + source[len(source.rstrip()):]
        for index in range(start, end):
            if out[index].startswith("msgstr "):
                out[index] = 'msgstr "%s"' % po_escape(russian)
                # A multi-line msgstr continues on the next lines: drop them.
                follow = index + 1
                while follow < end and out[follow].startswith('"'):
                    out[follow] = None
                    follow += 1
                filled += 1
                break
    open(PO, "w", encoding="utf-8", newline="\n").write("\n".join(line for line in out if line is not None))
    unique = sorted(set(missing))
    print("filled %d, left %d (%d different)" % (filled, len(missing), len(unique)))
    if "--list" in sys.argv:
        path = os.path.join(ROOT, "Saved", "Localization_Missing.txt")
        open(path, "w", encoding="utf-8").write("\n".join(unique))
        print("written", path)


if __name__ == "__main__":
    main()
