"""
Small editor for the Excel content registers (.xlsx), pure Python: finds the row with a given code in any sheet and
sets numeric cells in it, keeping the cell style. The rest of the workbook is copied unchanged.

Usage from another script:
    from EditRegister import set_numbers
    set_numbers(path, "MINIBOSSENEMY_2", {"F": 600, "G": 22})
"""

import os
import re
import shutil
import tempfile
import zipfile

ROW = re.compile(r"<(?P<p>\w+:)?row [^>]*>.*?</(?P=p)?row>", re.DOTALL)


def _set_cell(row_xml, column, value, style=None):
    """Returns the row with column's cell set to a number (a missing cell gets created with the style index given)."""
    row_number = re.search(r'\br="(\d+)"', row_xml).group(1)
    ref = "%s%s" % (column, row_number)
    prefix = re.match(r"<(\w+:)?row", row_xml).group(1) or ""
    cell = re.search(r'<%sc r="%s"(?P<attrs>[^>]*?)(?:/>|>.*?</%sc>)' % (prefix, ref, prefix), row_xml, re.DOTALL)
    number = ("%g" % value)
    if cell:
        style = re.search(r'\bs="(\d+)"', cell.group("attrs"))
        style_text = ' s="%s"' % style.group(1) if style else ""
        new_cell = '<%sc r="%s"%s t="n"><%sv>%s</%sv></%sc>' % (prefix, ref, style_text, prefix, number, prefix, prefix)
        return row_xml[:cell.start()] + new_cell + row_xml[cell.end():]

    # Excel leaves empty cells out of a row: the new one goes in its place among the others, with the style given.
    style_text = ' s="%s"' % style if style else ""
    new_cell = '<%sc r="%s"%s t="n"><%sv>%s</%sv></%sc>' % (prefix, ref, style_text, prefix, number, prefix, prefix)
    for other in re.finditer(r'<%sc r="([A-Z]+)\d+"' % prefix, row_xml):
        if (len(other.group(1)), other.group(1)) > (len(column), column):
            return row_xml[:other.start()] + new_cell + row_xml[other.start():]
    close = row_xml.rindex("</%srow>" % prefix)
    return row_xml[:close] + new_cell + row_xml[close:]


def set_numbers(path, code, values):
    """Sets numeric cells (column letter -> number) in the row whose cells contain exactly `code`. Returns the sheet file."""
    with zipfile.ZipFile(path) as source:
        parts = {item.filename: source.read(item.filename) for item in source.infolist()}
        infos = source.infolist()

    # Text is stored either in the cell itself (t="str") or in the shared string table (t="s", value = index).
    patterns = [r"<(\w+:)?v>%s</(\w+:)?v>" % re.escape(code)]
    shared = parts.get("xl/sharedStrings.xml")
    if shared:
        items = re.findall(r"<(?:\w+:)?si>(.*?)</(?:\w+:)?si>", shared.decode("utf-8"), re.DOTALL)
        for index, item in enumerate(items):
            if "".join(re.findall(r"<(?:\w+:)?t[^>]*>(.*?)</(?:\w+:)?t>", item, re.DOTALL)) == code:
                patterns.append(r'<(\w+:)?c [^>]*t="s"[^>]*><(\w+:)?v>%d</(\w+:)?v>' % index)

    for name, data in parts.items():
        if not (name.startswith("xl/worksheets/sheet") and name.endswith(".xml")):
            continue
        xml = data.decode("utf-8")
        for match in ROW.finditer(xml):
            row = match.group(0)
            if any(re.search(pattern, row) for pattern in patterns):
                row_number = int(re.search(r'\br="(\d+)"', row).group(1))
                for column, value in values.items():
                    # A cell created here takes the style of the same column one row above.
                    above = re.search(r'<(?:\w+:)?c r="%s%d"[^>]*?\bs="(\d+)"' % (column, row_number - 1), xml)
                    row = _set_cell(row, column, value, above.group(1) if above else None)
                xml = xml[:match.start()] + row + xml[match.end():]
                parts[name] = xml.encode("utf-8")
                handle, temporary = tempfile.mkstemp(suffix=".xlsx")
                os.close(handle)
                with zipfile.ZipFile(temporary, "w", zipfile.ZIP_DEFLATED) as target:
                    for info in infos:
                        target.writestr(info, parts[info.filename])
                shutil.move(temporary, path)
                return name
    raise ValueError("%s: code %s not found" % (path, code))
