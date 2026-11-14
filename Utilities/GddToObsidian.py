"""
Copies the GDD from Word into the Obsidian vault as Markdown notes, one note per chapter, in both languages.

Since 2026-11-14 the Obsidian vault is the main home of the GDD (the owner's decision); the Word files stay as copies.
This script made the first notes from Word. Run it again only when the vault must be rebuilt from Word: it overwrites
the chapter notes it wrote (files in GDD/Rus and GDD/Eng) and the index note, and touches nothing else in the vault.

  python -I -X utf8 Utilities/GddToObsidian.py            write both languages
  python -I -X utf8 Utilities/GddToObsidian.py Rus        write one language

Layout in the vault (ProjectPaths.OBSIDIAN_VAULT):
  GDD/Rus/01 Краткий обзор.md ... 26        chapters in Russian (Heading 1 -> note, Heading 2 -> ##, Heading 3 -> ###)
  GDD/Eng/01 Overview.md ... 26             the same chapters in English
  GDD.md                                    index: links to every chapter in both languages
Tables become Markdown tables, lists become "-" or "1." lists, bold and italic stay.
Needs only the standard library (the .docx is read as zip + XML).
"""

import os
import re
import sys
import zipfile
import xml.etree.ElementTree as ET

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ProjectPaths  # noqa: E402

# Namespace of WordprocessingML, the XML inside a .docx
W = "{http://schemas.openxmlformats.org/wordprocessingml/2006/main}"

# Word style ids of the GDD files (the same in both languages): heading levels, title, list paragraph, table of contents
HEADING_STYLES = {"1": 1, "2": 2, "3": 3}
TITLE_STYLE = "a9"
TOC_STYLE = "14"

# Folder of the GDD notes inside the vault
GDD_FOLDER = "GDD"


def read_xml(docx, name):
    """Parses one XML part of the .docx (for example word/document.xml); None when the part is missing."""
    with zipfile.ZipFile(docx) as archive:
        if name not in archive.namelist():
            return None
        return ET.fromstring(archive.read(name))


def read_list_formats(docx):
    """Returns {numId: "bullet" or "decimal"} from word/numbering.xml (format of the first level of each list)."""
    root = read_xml(docx, "word/numbering.xml")
    if root is None:
        return {}
    abstract = {}
    for item in root.findall(W + "abstractNum"):
        level = item.find(W + "lvl")
        fmt = level.find(W + "numFmt") if level is not None else None
        abstract[item.get(W + "abstractNumId")] = fmt.get(W + "val") if fmt is not None else "bullet"
    formats = {}
    for num in root.findall(W + "num"):
        link = num.find(W + "abstractNumId")
        formats[num.get(W + "numId")] = abstract.get(link.get(W + "val"), "bullet") if link is not None else "bullet"
    return formats


def escape_markdown(text):
    """Escapes characters that Markdown would read as formatting inside plain text."""
    return text.replace("\\", "\\\\").replace("*", "\\*").replace("_", "\\_")


def run_text(run):
    """Text of one run (w:r) with its bold and italic as Markdown marks."""
    pieces = []
    for child in run:
        if child.tag == W + "t":
            pieces.append(escape_markdown(child.text or ""))
        elif child.tag == W + "tab":
            pieces.append(" ")
        elif child.tag in (W + "br", W + "cr"):
            pieces.append("<br>")
    text = "".join(pieces)
    if not text.strip():
        return text
    props = run.find(W + "rPr")
    bold = props is not None and is_on(props.find(W + "b"))
    italic = props is not None and is_on(props.find(W + "i"))
    # Marks go around the words, spaces stay outside, or Markdown would not see them
    lead = text[: len(text) - len(text.lstrip())]
    tail = text[len(text.rstrip()):]
    core = text.strip()
    if bold and italic:
        core = "***" + core + "***"
    elif bold:
        core = "**" + core + "**"
    elif italic:
        core = "*" + core + "*"
    return lead + core + tail


def is_on(flag):
    """True when a toggle property (w:b, w:i) is present and not switched off."""
    return flag is not None and flag.get(W + "val") not in ("0", "false")


def paragraph_text(paragraph, keep_marks=True):
    """All text of a paragraph, hyperlinks included; with keep_marks=False plain text without bold or italic."""
    pieces = []
    for node in paragraph.iter():
        if node.tag == W + "r":
            if keep_marks:
                pieces.append(run_text(node))
            else:
                pieces.append("".join((t.text or "") for t in node.iter(W + "t")))
    text = "".join(pieces)
    # Two neighbouring runs of the same weight give "****" or "**" between them: join them back
    text = text.replace("******", "").replace("****", "")
    return text


def paragraph_style(paragraph):
    """Style id of a paragraph, or "" when it has none."""
    props = paragraph.find(W + "pPr")
    style = props.find(W + "pStyle") if props is not None else None
    return style.get(W + "val") if style is not None else ""


def paragraph_list(paragraph, formats):
    """(level, format) when the paragraph belongs to a numbered or bulleted list, else None."""
    props = paragraph.find(W + "pPr")
    numbering = props.find(W + "numPr") if props is not None else None
    if numbering is None:
        return None
    level = numbering.find(W + "ilvl")
    num_id = numbering.find(W + "numId")
    depth = int(level.get(W + "val")) if level is not None else 0
    fmt = formats.get(num_id.get(W + "val") if num_id is not None else "", "bullet")
    return depth, fmt


def table_markdown(table):
    """A Word table as a Markdown table; the first row is the header. Line breaks inside a cell become <br>."""
    rows = []
    for row in table.findall(W + "tr"):
        cells = []
        for cell in row.findall(W + "tc"):
            lines = [paragraph_text(p) for p in cell.findall(W + "p")]
            text = "<br>".join(line.strip() for line in lines if line.strip())
            cells.append(text.replace("|", "\\|"))
        rows.append(cells)
    if not rows:
        return ""
    width = max(len(r) for r in rows)
    rows = [r + [""] * (width - len(r)) for r in rows]
    out = ["| " + " | ".join(rows[0]) + " |", "|" + "---|" * width]
    out += ["| " + " | ".join(r) + " |" for r in rows[1:]]
    return "\n".join(out)


def split_chapters(docx):
    """Reads the GDD and returns (title lines, chapters); a chapter = (number, title, Markdown body)."""
    formats = read_list_formats(docx)
    body = read_xml(docx, "word/document.xml").find(W + "body")
    front = []  # what stands before chapter 1: title, the table of the document's data
    chapters = []
    current = None  # lines of the chapter being written
    numbers = {}  # counter of each numbered list, by its level

    def target():
        return current[2] if current is not None else front

    for element in body:
        if element.tag == W + "tbl":
            numbers.clear()
            target().append(table_markdown(element))
            target().append("")
            continue
        if element.tag != W + "p":
            continue
        style = paragraph_style(element)
        if style == TOC_STYLE:
            continue
        plain = paragraph_text(element, keep_marks=False).strip()
        level = HEADING_STYLES.get(style)
        if level == 1:
            match = re.match(r"(\d+)\.\s*(.*)", plain)
            number = int(match.group(1)) if match else len(chapters) + 1
            title = match.group(2) if match else plain
            current = [number, title, []]
            chapters.append(current)
            numbers.clear()
            continue
        if level:
            numbers.clear()
            target().append("#" * level + " " + plain)
            target().append("")
            continue
        if style == TITLE_STYLE:
            front.append("# " + plain if not front else "*" + plain + "*")
            front.append("")
            continue
        text = paragraph_text(element).strip()
        if not text:
            continue
        listing = paragraph_list(element, formats)
        if listing:
            depth, fmt = listing
            indent = "    " * depth
            if fmt == "decimal":
                numbers[depth] = numbers.get(depth, 0) + 1
                for deeper in [d for d in numbers if d > depth]:
                    del numbers[deeper]
                target().append(f"{indent}{numbers[depth]}. {text}")
            else:
                target().append(f"{indent}- {text}")
            continue
        numbers.clear()
        if target() and target()[-1].lstrip().startswith(("- ", "1", "2", "3", "4", "5", "6", "7", "8", "9")):
            target().append("")
        target().append(text)
        target().append("")
    return front, [(n, t, tidy(lines)) for n, t, lines in chapters]


def tidy(lines):
    """Joins lines into Markdown, with one blank line at most between blocks and a blank line before a list."""
    out = []
    for line in lines:
        is_item = bool(re.match(r"\s*(- |\d+\. )", line))
        if is_item and out and out[-1] != "" and not re.match(r"\s*(- |\d+\. )", out[-1]):
            out.append("")
        # A heading or a table right after a list needs a blank line, or Markdown glues it to the list
        if line.startswith(("#", "|")) and out and out[-1] != "" and not out[-1].startswith("|"):
            out.append("")
        if line == "" and out and out[-1] == "":
            continue
        out.append(line)
    return "\n".join(out).strip() + "\n"


def note_name(number, title):
    """File name of a chapter note: "05 Арт-библия". Characters that a file name cannot hold are removed."""
    clean = re.sub(r'[\\/:*?"<>|#^\[\]]', "", title).strip()
    return f"{number:02d} {clean}"


def write_language(language):
    """Writes the chapter notes of one language; returns [(number, note name)] for the index."""
    docx = ProjectPaths.document(language, "Word", f"Afterform_GDD_{language}.docx")
    front, chapters = split_chapters(docx)
    folder = os.path.join(ProjectPaths.OBSIDIAN_VAULT, GDD_FOLDER, language)
    os.makedirs(folder, exist_ok=True)
    # Notes of an older run whose title has changed would stay behind: remove the chapter notes first
    for name in os.listdir(folder):
        if re.match(r"\d\d .*\.md$", name):
            os.remove(os.path.join(folder, name))
    names = []
    back = "Назад к оглавлению" if language == "Rus" else "Back to contents"
    for number, title, text in chapters:
        name = note_name(number, title)
        header = f"---\nchapter: {number}\nlanguage: {language}\ntags: [gdd]\n---\n\n# {number}. {title}\n\n"
        footer = f"\n---\n[[GDD|{back}]]\n"
        with open(os.path.join(folder, name + ".md"), "w", encoding="utf-8", newline="\n") as file:
            file.write(header + text + footer)
        names.append((number, name))
    with open(os.path.join(folder, "00 Title.md" if language == "Eng" else "00 Титул.md"), "w",
              encoding="utf-8", newline="\n") as file:
        file.write(tidy(front))
    return names


def write_index(names_by_language):
    """Writes GDD.md: the contents of both languages side by side, with the rules of working with the vault."""
    rus = dict(names_by_language.get("Rus", []))
    eng = dict(names_by_language.get("Eng", []))
    lines = [
        "# Afterform GDD",
        "",
        "Основа дизайн-документа — заметки этого хранилища. Word-файлы `Documents/{Eng,Rus}/Word/Afterform_GDD_*` — копии,",
        "таблицы Excel (`Afterform_GameData`, `_ArtData`, `_TechData`) остаются в проекте. Номера глав 1-26 и разделов",
        "не меняются: на них ссылается код. Каждое изменение пишется сразу на двух языках.",
        "",
        "The main home of the design document is this vault. The Word files are copies; the Excel workbooks stay in the",
        "project. Chapter numbers 1-26 and section numbers never change: the code cites them. Every change goes into both",
        "languages at once.",
        "",
        "| № | Русский | English |",
        "|---|---|---|",
    ]
    for number in sorted(set(rus) | set(eng)):
        cell_rus = f"[[{GDD_FOLDER}/Rus/{rus[number]}\\|{rus[number][3:]}]]" if number in rus else ""
        cell_eng = f"[[{GDD_FOLDER}/Eng/{eng[number]}\\|{eng[number][3:]}]]" if number in eng else ""
        lines.append(f"| {number} | {cell_rus} | {cell_eng} |")
    with open(os.path.join(ProjectPaths.OBSIDIAN_VAULT, "GDD.md"), "w", encoding="utf-8", newline="\n") as file:
        file.write("\n".join(lines) + "\n")


def main():
    languages = sys.argv[1:] or ["Rus", "Eng"]
    names = {language: write_language(language) for language in languages}
    if len(names) < 2:
        # Keep the other language's links in the index: read its notes from the vault
        for language in ("Rus", "Eng"):
            if language not in names:
                folder = os.path.join(ProjectPaths.OBSIDIAN_VAULT, GDD_FOLDER, language)
                found = sorted(n[:-3] for n in os.listdir(folder) if re.match(r"\d\d .*\.md$", n)) \
                    if os.path.isdir(folder) else []
                names[language] = [(int(n[:2]), n) for n in found if int(n[:2]) > 0]
    write_index(names)
    for language, items in names.items():
        print(f"{language}: {len(items)} chapters")


if __name__ == "__main__":
    main()
