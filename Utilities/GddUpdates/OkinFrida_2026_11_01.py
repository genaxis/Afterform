"""
GDD update of 2026-11-01, both languages (python -X utf8 Utilities/GddUpdates/OkinFrida_2026_11_01.py). Safe to run again.
The prototype kits of Okin and Frida approved by the user (Heroes/Okin, Heroes/Frida; the numbers live in Afterform_GameData,
sheet HERO KITS):
- 12.4: all twelve heroes of version 1.0 are playable now;
- 18.1: Okin and Frida are playable prototypes, the Russian names of Frida's weapons follow the register (Орисс, Ашел);
- the version on the title page.
"""

import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditGdd import GddDocument  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
SECTION_ROW = re.compile(r"<w:tr(?: [^>]*)?>.*?</w:tr>", re.DOTALL)


def edit_row(doc, section, pairs):
    """Replaces text inside the table row of the section number (18.7...)."""
    for match in SECTION_ROW.finditer(doc.xml):
        row = match.group(0)
        if ">%s<" % section in row:
            new_row = row
            for old, new in pairs:
                new_row = new_row.replace(">%s<" % old, ">%s<" % new)
            if new_row != row:
                doc.xml = doc.xml[:match.start()] + new_row + doc.xml[match.end():]
                doc.changes.append("row %s" % section)
            return
    raise ValueError("No row " + section)


def update(path, heroes_old, heroes_new, version_old, version_new, frida_row, okin_row):
    doc = GddDocument(path)
    doc.replace(heroes_old, heroes_new)
    doc.replace(version_old, version_new)
    edit_row(doc, "18.7", frida_row)
    edit_row(doc, "18.27", okin_row)
    for change in doc.save():
        print(change[:90])


update(
    os.path.join(DOCUMENTS, "Eng", "Word", "Afterform_GDD_Eng.docx"),
    "Version 1.0 has 12 heroes: the ten playable ones (Hans, Gwil, Callisto, Gark, Lancer, Nemo, Rice, Spite, Umas, Zart) plus Okin and Frida. The others arrive in updates. Gwil and Frida get their Native Resonance when the Coral Theater and the Necropolis arrive.",
    "Version 1.0 has 12 heroes, all playable in the prototype: Hans, Gwil, Callisto, Gark, Lancer, Nemo, Rice, Spite, Umas, Zart, Okin and Frida. The others arrive in updates. Gwil and Frida get their Native Resonance when the Coral Theater and the Necropolis arrive.",
    "2.3, 2026-11-01", "2.4, 2026-11-01",
    [("Concept", "Playable prototype")],
    [("Concept", "Playable prototype")],
)
update(
    os.path.join(DOCUMENTS, "Rus", "Word", "Afterform_GDD_Rus.docx"),
    "В версии 1.0 будет 12 героев: десять играбельных (Ханс, Гвил, Калисто, Гарк, Лансер, Немо, Райс, Спайт, Умас, Зарт) плюс Окин и Фрида. Остальные выйдут обновлениями. Гвил и Фрида получат Родной отклик, когда появятся Коралловый Театр и Некрополь.",
    "В версии 1.0 будет 12 героев, все уже играбельны в прототипе: Ханс, Гвил, Калисто, Гарк, Лансер, Немо, Райс, Спайт, Умас, Зарт, Окин и Фрида. Остальные выйдут обновлениями. Гвил и Фрида получат Родной отклик, когда появятся Коралловый Театр и Некрополь.",
    "2.3, 2026-11-01", "2.4, 2026-11-01",
    [("Концепт", "Играбельный прототип"), ("Орисон, Эшбелл, Вела", "Орисс, Ашел, Вела")],
    [("Концепт", "Играбельный прототип")],
)
