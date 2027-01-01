"""Check bilingual notes and local links; optionally normalize Obsidian links.

Run from any folder: python -I -X utf8 Utilities/AuditDocuments.py
Use --fix-links to convert unambiguous wiki links to relative Markdown links.
The default is read-only. External URLs are not fetched.
"""

import argparse
import json
import os
import re
import sys
from pathlib import Path
from urllib.parse import quote, unquote, urlsplit

sys.path.insert(0, str(Path(__file__).resolve().parent))
from ProjectPaths import ROOT, OBSIDIAN_VAULT


projectRoot = Path(ROOT)
vaultRoot = Path(OBSIDIAN_VAULT)
wikiPattern = re.compile(r"\[\[([^\]\n]+)\]\]")
markdownPattern = re.compile(r"(?<!!)\[([^\]\n]*)\]\(([^\s)]+)\)")
headingPattern = re.compile(r"^#{1,6}\s+(.+?)\s*#*\s*$", re.MULTILINE)
sectionPattern = re.compile(r"^#{1,6}\s+(\d+(?:\.\d+)*)(?:[. ]|$)", re.MULTILINE)


def readNote(path):
    """Read a note, accepting an optional UTF-8 BOM."""
    return path.read_text(encoding="utf-8-sig")


def visibleLines(text):
    """Yield lines outside fenced code blocks, retaining source line numbers."""
    fence = None
    for number, line in enumerate(text.splitlines(), 1):
        match = re.match(r"^\s*(`{3,}|~{3,})", line)
        if match:
            marker = match[1][0]
            if fence is None:
                fence = marker
            elif marker == fence:
                fence = None
            continue
        if fence is None:
            yield number, line


def headingKey(value):
    """Normalize a heading only for unique recovery of old fragments."""
    value = re.sub(r"^\d+(?:\.\d+)*\.?\s+", "", value)
    return re.sub(r"[^\w]+", "", value.casefold())


def headings(text):
    """Return real Markdown headings, excluding fenced examples."""
    return [match[1] for _, line in visibleLines(text)
            if (match := headingPattern.match(line))]


def resolveNote(source, target, notes):
    """Resolve an existing note by relative/vault path or unique basename."""
    if not target:
        return source
    target = unquote(target).replace("\\", "/")
    if not target.endswith(".md"):
        target += ".md"
    for candidate in (source.parent / target, vaultRoot / target):
        if candidate.resolve() in notes:
            return candidate.resolve()
    matches = [path for path in notes if path.name == Path(target).name]
    return matches[0] if len(matches) == 1 else None


def resolveHeading(path, fragment, notes):
    """Resolve exact headings or unique old names; do not invent sections."""
    if not fragment:
        return ""
    fragment = unquote(fragment)
    values = headings(notes[path])
    if fragment in values:
        return fragment
    aliases = {"197-poi": "19.7", "197-tochki-interesa": "19.7",
               "199-shops": "19.9", "199-magaziny": "19.9",
               "129-return-tree": "12.9", "198-currencies": "19.8"}
    if fragment in aliases:
        matches = [value for value in values if value.startswith(aliases[fragment] + " ")]
        return matches[0] if len(matches) == 1 else None
    special = {"Обелиск Возвращения": "8.1", "Obelisk of Return": "8.1",
               "Рюкзак Зарта": "19.6", "Темп": "9.7", "Tempo": "9.7",
               "Нестабильность": "9.8", "Instability": "9.8"}
    if fragment in special:
        matches = [value for value in values if value.startswith(special[fragment] + " ")]
        return matches[0] if len(matches) == 1 else None
    matches = [value for value in values if headingKey(value) == headingKey(fragment)]
    return matches[0] if len(matches) == 1 else None


def markdownLink(source, target, fragment, label):
    """Build a relative link without whitespace or table pipe characters."""
    relative = "" if source == target and fragment else os.path.relpath(target, source.parent).replace("\\", "/")
    url = quote(relative, safe="/.-_")
    if fragment:
        url += "#" + quote(fragment, safe=".-_")
    return f"[{label}]({url})"


def normalizeLinks(notes):
    """Convert only links whose note and heading have unique real targets."""
    changed = []
    for path, text in list(notes.items()):
        # Obsidian does not implement Pandoc's {#id} heading attributes.
        text = re.sub(r"^(#{1,6} .+?)\s+\{#[^}]+\}\s*$", r"\1", text, flags=re.MULTILINE)
        notes[path] = text
    for path, text in list(notes.items()):
        result = []
        visible = {number for number, _ in visibleLines(text)}
        for number, line in enumerate(text.splitlines(keepends=True), 1):
            if number not in visible:
                result.append(line)
                continue
            def replace(match):
                """Replace one wiki link only when its destination is known."""
                parts = match[1].replace("\\|", "|").split("|", 1)
                destination = parts[0]
                target, _, fragment = destination.partition("#")
                note = resolveNote(path, target, notes)
                heading = resolveHeading(note, fragment, notes) if note else None
                if note is None or heading is None:
                    return match[0]
                label = parts[1] if len(parts) == 2 else (fragment or Path(target).name)
                return markdownLink(path, note, heading, label)
            result.append(wikiPattern.sub(replace, line))
        newText = "".join(result)
        if newText != readNote(path):
            path.write_text(newText, encoding="utf-8", newline="\n")
            changed.append(str(path.relative_to(projectRoot)))
        notes[path] = newText
    return changed


def checkNotes(notes):
    """Validate local link destinations, table widths and bilingual sections."""
    issues = []
    linkCount = 0
    for path, text in notes.items():
        file = str(path.relative_to(projectRoot))
        tableWidth = None
        for number, line in visibleLines(text):
            if line.lstrip().startswith("|"):
                cells = re.split(r"(?<!\\)\|", line.strip())
                if cells[0] == "":
                    cells = cells[1:]
                if cells[-1] == "":
                    cells = cells[:-1]
                width = len(cells)
                if tableWidth is None:
                    tableWidth = width
                elif width != tableWidth:
                    issues.append({"file": file, "line": number, "kind": "table-width",
                                   "detail": f"{width} columns, expected {tableWidth}"})
            else:
                tableWidth = None
            for match in wikiPattern.finditer(line):
                linkCount += 1
                destination = match[1].replace("\\|", "|").split("|", 1)[0]
                target, _, fragment = destination.partition("#")
                note = resolveNote(path, target, notes)
                if note is None or (fragment and fragment not in headings(notes[note])):
                    issues.append({"file": file, "line": number, "kind": "wiki-target", "detail": destination})
            # Hide wiki links so their aliases are not parsed as Markdown links.
            plain = wikiPattern.sub("", line)
            for match in markdownPattern.finditer(plain):
                url = unquote(match[2])
                if urlsplit(url).scheme:
                    continue
                linkCount += 1
                target, _, fragment = url.partition("#")
                note = path.resolve() if not target else (path.parent / target).resolve()
                if not note.exists():
                    issues.append({"file": file, "line": number, "kind": "missing-file", "detail": match[2]})
                elif fragment and note.suffix == ".md":
                    noteText = notes.get(note, readNote(note))
                    if fragment not in headings(noteText):
                        issues.append({"file": file, "line": number, "kind": "missing-heading", "detail": match[2]})
        if path.is_relative_to(vaultRoot / "Rus"):
            twin = vaultRoot / "Eng" / path.relative_to(vaultRoot / "Rus")
            twin = twin.with_name(twin.name.replace("-Rus.md", "-Eng.md"))
            if twin not in notes:
                issues.append({"file": file, "line": 1, "kind": "missing-English", "detail": str(twin.relative_to(vaultRoot))})
            elif path.parent.name == "GDD":
                rus = sectionPattern.findall(text)
                eng = sectionPattern.findall(notes[twin])
                if rus != eng:
                    issues.append({"file": file, "line": 1, "kind": "section-mismatch", "detail": {"Rus": rus, "Eng": eng}})
    return linkCount, issues


def main():
    """Run a read-only audit or explicitly requested link normalization."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fix-links", action="store_true", help="normalize resolvable wiki links to relative Markdown")
    parser.add_argument("--report", type=Path, help="write the machine-readable audit to this file")
    args = parser.parse_args()
    notes = {path.resolve(): readNote(path) for path in vaultRoot.rglob("*.md")}
    changed = normalizeLinks(notes) if args.fix_links else []
    linkCount, issues = checkNotes(notes)
    report = {"notes": len(notes), "localLinks": linkCount, "changed": changed, "issues": issues,
              "externalUrlsChecked": False}
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(report, ensure_ascii=False, indent=2))
    return 1 if issues else 0


if __name__ == "__main__":
    raise SystemExit(main())
