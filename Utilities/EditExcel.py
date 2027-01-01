"""
Small editor for the text of the Excel workbooks (.xlsx), pure Python, no extra libraries: sets a text cell or adds a
row at the end of a sheet, keeping the cell styles. The rest of the workbook is copied unchanged (EditRegister.py does
the same for numbers in the content registers).

Usage from another script:
    from EditExcel import Workbook
    book = Workbook(path)
    book.set_text("ARTIFACTS", "A143", "Vessel of Echoes")
    book.add_row("DECISIONS", ["D-40", "2026-11-07", "..."])
    book.save()
"""

import html
import os
import re
import shutil
import tempfile
import zipfile
import xml.etree.ElementTree as ET

ROW = re.compile(r"<(?P<p>\w+:)?row [^>]*>.*?</(?P=p)?row>", re.DOTALL)
CELL_REF = re.compile(r"([A-Z]+)(\d+)")


def _column_letter(index):
    """0 -> A, 25 -> Z, 26 -> AA."""
    letters = ""
    index += 1
    while index:
        index, rest = divmod(index - 1, 26)
        letters = chr(65 + rest) + letters
    return letters


def _column_index(letters):
    value = 0
    for character in letters:
        value = value * 26 + ord(character) - 64
    return value - 1


class Workbook:
    def __init__(self, path):
        self.path = path
        with zipfile.ZipFile(path) as archive:
            self.files = {name: archive.read(name) for name in archive.namelist()}
        self.changed = set()
        self.changes = []

    def _sheet_file(self, sheet):
        """Path inside the archive of the sheet named `sheet`."""
        workbook = self.files["xl/workbook.xml"].decode("utf-8")
        found = re.search(r'<(?:\w+:)?sheet [^>]*name="%s"[^>]*r:id="([^"]+)"' % re.escape(html.escape(sheet, quote=True)), workbook)
        if not found:
            raise ValueError("%s: no sheet %s" % (self.path, sheet))
        rels = self.files["xl/_rels/workbook.xml.rels"].decode("utf-8")
        target = re.search(r'<Relationship [^>]*Id="%s"[^>]*Target="([^"]+)"' % found.group(1), rels)
        if not target:
            target = re.search(r'<Relationship [^>]*Target="([^"]+)"[^>]*Id="%s"' % found.group(1), rels)
        name = target.group(1).lstrip("/")
        return name if name.startswith("xl/") else "xl/" + name

    def _cell_xml(self, prefix, ref, text, style):
        style_text = ' s="%s"' % style if style else ""
        escaped = html.escape(text, quote=False)
        return '<%sc r="%s"%s t="inlineStr"><%sis><%st xml:space="preserve">%s</%st></%sis></%sc>' % (
            prefix, ref, style_text, prefix, prefix, escaped, prefix, prefix, prefix)

    def set_text(self, sheet, ref, text):
        """Sets one cell to a text, keeping its style (a missing cell takes the style of the cell to its left)."""
        name = self._sheet_file(sheet)
        xml = self.files[name].decode("utf-8")
        column, row_number = CELL_REF.match(ref).groups()
        for match in ROW.finditer(xml):
            row_xml = match.group(0)
            if not re.search(r'\br="%s"' % row_number, row_xml[:row_xml.index(">")]):
                continue
            prefix = match.group("p") or ""
            cell = re.search(r'<%sc r="%s"(?P<attrs>[^>]*?)(?:/>|>.*?</%sc>)' % (prefix, ref, prefix), row_xml, re.DOTALL)
            if cell:
                style = re.search(r'\bs="(\d+)"', cell.group("attrs"))
                new_row = row_xml[:cell.start()] + self._cell_xml(prefix, ref, text, style.group(1) if style else None) + row_xml[cell.end():]
            else:
                styles = re.findall(r'<%sc r="[A-Z]+%s"[^>]*?\bs="(\d+)"' % (prefix, row_number), row_xml)
                new_cell = self._cell_xml(prefix, ref, text, styles[-1] if styles else None)
                new_row = None
                for other in re.finditer(r'<%sc r="([A-Z]+)\d+"' % prefix, row_xml):
                    if _column_index(other.group(1)) > _column_index(column):
                        new_row = row_xml[:other.start()] + new_cell + row_xml[other.start():]
                        break
                if new_row is None:
                    close = row_xml.rindex("</%srow>" % prefix)
                    new_row = row_xml[:close] + new_cell + row_xml[close:]
            xml = xml[:match.start()] + new_row + xml[match.end():]
            self.files[name] = xml.encode("utf-8")
            self.changed.add(name)
            self.changes.append("%s %s: %s" % (sheet, ref, text))
            return
        raise ValueError("%s: no row %s in %s" % (self.path, row_number, sheet))

    def find_text(self, sheet, part):
        """The reference of the first cell whose inline or shared text contains `part`, or None."""
        name = self._sheet_file(sheet)
        xml = self.files[name].decode("utf-8")
        shared = self._shared_strings()
        for match in re.finditer(r'<(?:\w+:)?c r="([A-Z]+\d+)"([^>]*?)(?:/>|>(.*?)</(?:\w+:)?c>)', xml, re.DOTALL):
            body = match.group(3) or ""
            if 't="s"' in match.group(2):
                index = re.search(r"<(?:\w+:)?v>(\d+)</", body)
                text = shared[int(index.group(1))] if index else ""
            else:
                text = html.unescape("".join(re.findall(r"<(?:\w+:)?t[^>]*>(.*?)</(?:\w+:)?t>", body, re.DOTALL)))
            if part in text:
                return match.group(1)
        return None

    def _shared_strings(self):
        data = self.files.get("xl/sharedStrings.xml")
        if not data:
            return []
        xml = data.decode("utf-8")
        items = re.findall(r"<(?:\w+:)?si>(.*?)</(?:\w+:)?si>", xml, re.DOTALL)
        return [html.unescape("".join(re.findall(r"<(?:\w+:)?t[^>]*>(.*?)</(?:\w+:)?t>", item, re.DOTALL))) for item in items]

    def _row_texts(self, sheet):
        """The texts of every row of a sheet, as sets (inline and shared strings)."""
        name = self._sheet_file(sheet)
        xml = self.files[name].decode("utf-8")
        shared = self._shared_strings()
        rows = []
        for row in ROW.finditer(xml):
            texts = set()
            for match in re.finditer(r'<(?:\w+:)?c r="([A-Z]+\d+)"([^>]*?)(?:/>|>(.*?)</(?:\w+:)?c>)', row.group(0), re.DOTALL):
                body = match.group(3) or ""
                if 't="s"' in match.group(2):
                    index = re.search(r"<(?:\w+:)?v>(\d+)</", body)
                    texts.add(shared[int(index.group(1))] if index else "")
                else:
                    texts.add(html.unescape("".join(re.findall(r"<(?:\w+:)?t[^>]*>(.*?)</(?:\w+:)?t>", body, re.DOTALL))))
            rows.append(texts)
        return rows

    def add_row(self, sheet, values, skip_if_present=True):
        """Adds a row of texts after the last row of the sheet, styled like that last row. Skips a row already there:
        one row of the sheet must hold every non-empty text of the new row (single texts repeat on many rows)."""
        if skip_if_present and values:
            wanted = {v for v in values if v}
            if any(wanted <= texts for texts in self._row_texts(sheet)):
                return
        name = self._sheet_file(sheet)
        xml = self.files[name].decode("utf-8")
        rows = list(ROW.finditer(xml))
        last = rows[-1]
        prefix = last.group("p") or ""
        last_number = int(re.search(r'\br="(\d+)"', last.group(0)).group(1))
        number = last_number + 1
        styles = {col: style for col, style in re.findall(r'<%sc r="([A-Z]+)%d"[^>]*?\bs="(\d+)"' % (prefix, last_number), last.group(0))}
        cells = "".join(self._cell_xml(prefix, "%s%d" % (_column_letter(index), number), value, styles.get(_column_letter(index)))
                        for index, value in enumerate(values) if value is not None)
        new_row = '<%srow r="%d">%s</%srow>' % (prefix, number, cells, prefix)
        xml = xml[:last.end()] + new_row + xml[last.end():]
        # The sheet's size note, if any, grows with it.
        xml = re.sub(r'(<(?:\w+:)?dimension ref="[A-Z]+\d+:[A-Z]+)(\d+)"', lambda m: m.group(1) + str(max(int(m.group(2)), number)) + '"', xml, count=1)
        self.files[name] = xml.encode("utf-8")
        self.changed.add(name)
        self.changes.append("%s row %d: %s" % (sheet, number, " | ".join(v or "" for v in values)[:90]))

    def getCells(self, sheet):
        """Read cell values without changing formulas, styles or XML parts."""
        root = ET.fromstring(self.files[self._sheet_file(sheet)])
        namespace = {"s": "http://schemas.openxmlformats.org/spreadsheetml/2006/main"}
        shared = self._shared_strings()
        cells = {}
        for cell in root.findall(".//s:sheetData/s:row/s:c", namespace):
            formula = cell.find("s:f", namespace)
            value = cell.find("s:v", namespace)
            if formula is not None:
                text = "=" + (formula.text or "")
            elif cell.get("t") == "s":
                text = shared[int(value.text)] if value is not None else ""
            elif cell.get("t") == "inlineStr":
                text = "".join(item.text or "" for item in cell.findall("s:is//s:t", namespace))
            else:
                text = value.text if value is not None else ""
            cells[cell.get("r")] = text
        return cells

    def setHyperlink(self, sheet, ref, target):
        """Set a real external hyperlink, preserving cell contents and styles."""
        name = self._sheet_file(sheet)
        xml = self.files[name].decode("utf-8")
        if ref not in self.getCells(sheet):
            raise ValueError("%s: missing hyperlink cell %s" % (sheet, ref))
        prefix = re.search(r"<(\w+:)?worksheet\b", xml).group(1) or ""
        relationsName = name.rsplit("/", 1)[0] + "/_rels/" + name.rsplit("/", 1)[1] + ".rels"
        relationNamespace = "http://schemas.openxmlformats.org/package/2006/relationships"
        relations = self.files.get(relationsName, (
            '<?xml version="1.0" encoding="utf-8"?>'
            '<Relationships xmlns="%s"></Relationships>' % relationNamespace).encode("utf-8")).decode("utf-8")
        relationPrefix = re.search(r"<(\w+:)?Relationships\b", relations).group(1) or ""
        officeNamespace = "http://schemas.openxmlformats.org/officeDocument/2006/relationships"
        existing = re.search(r'<%shyperlink\b[^>]*\bref="%s"[^>]*/>' % (prefix, ref), xml)
        relationId = None
        if existing:
            identifier = re.search(r'(?:\w+:)id="([^"]+)"', existing[0])
            relationId = identifier[1] if identifier else None
            if relationId:
                for relation in ET.fromstring(relations):
                    if relation.get("Id") == relationId and relation.get("Target") == target:
                        return
        if not relationId:
            used = set(re.findall(r'\bId="([^"]+)"', relations))
            number = 1
            while "rId%d" % number in used:
                number += 1
            relationId = "rId%d" % number
        newRelation = '<%sRelationship Id="%s" Type="%s/hyperlink" Target="%s" TargetMode="External"/>' % (
            relationPrefix, relationId, officeNamespace, html.escape(target, quote=True))
        relationMatch = re.search(r'<%sRelationship\b[^>]*\bId="%s"[^>]*/>' % (relationPrefix, re.escape(relationId)), relations)
        if relationMatch:
            relations = relations[:relationMatch.start()] + newRelation + relations[relationMatch.end():]
        elif re.search(r'<%sRelationships\b[^>]*/>' % relationPrefix, relations):
            relations = re.sub(r'(<%sRelationships\b[^>]*)/>' % relationPrefix,
                               lambda match: match[1] + '>' + newRelation + '</%sRelationships>' % relationPrefix, relations, count=1)
        else:
            relations = relations.replace('</%sRelationships>' % relationPrefix, newRelation + '</%sRelationships>' % relationPrefix)
        # Declare the relationship prefix locally, avoiding edits to the root.
        link = '<%shyperlink xmlns:r="%s" ref="%s" r:id="%s"/>' % (prefix, officeNamespace, ref, relationId)
        if existing:
            xml = xml[:existing.start()] + link + xml[existing.end():]
        elif '</%shyperlinks>' % prefix in xml:
            xml = xml.replace('</%shyperlinks>' % prefix, link + '</%shyperlinks>' % prefix, 1)
        elif re.search(r'<%shyperlinks\b[^>]*/>' % prefix, xml):
            xml = re.sub(r'<%shyperlinks\b[^>]*/>' % prefix,
                         lambda match: '<%shyperlinks>' % prefix + link + '</%shyperlinks>' % prefix, xml, count=1)
        else:
            block = '<%shyperlinks>' % prefix + link + '</%shyperlinks>' % prefix
            after = re.search(r'<%s(?:printOptions|pageMargins|pageSetup|headerFooter|rowBreaks|colBreaks|customProperties|cellWatches|ignoredErrors|smartTags|drawing|legacyDrawing|legacyDrawingHF|picture|oleObjects|controls|webPublishItems|tableParts|extLst)\b' % prefix, xml)
            position = after.start() if after else xml.index('</%sworksheet>' % prefix)
            xml = xml[:position] + block + xml[position:]
        self.files[name] = xml.encode("utf-8")
        self.files[relationsName] = relations.encode("utf-8")
        self.changed.update((name, relationsName))
        self.changes.append("%s %s: hyperlink -> %s" % (sheet, ref, target))

    def save(self):
        if not self.changed:
            return self.changes
        handle, temp = tempfile.mkstemp(suffix=".xlsx", dir=os.path.dirname(self.path))
        os.close(handle)
        with zipfile.ZipFile(self.path) as source, zipfile.ZipFile(temp, "w", zipfile.ZIP_DEFLATED) as target:
            originalNames = set(source.namelist())
            for item in source.infolist():
                target.writestr(item, self.files[item.filename])
            for name in sorted(self.files.keys() - originalNames):
                target.writestr(name, self.files[name])
        shutil.move(temp, self.path)
        return self.changes
