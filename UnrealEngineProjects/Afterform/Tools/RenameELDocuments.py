"""
The EL prefix in the Word and Excel documents (owner, 2026-11-08): asset names lose it (SM_ELOrdis -> SM_Ordis), C++ names
get the suffix _AF (AELDimensionGoal -> ADimensionGoal_AF), as Tools/RenameEL.py does for the code. Content register codes
(ELITEENEMY_...) stay. Run: python -I Tools/RenameELDocuments.py
"""

import os
import re
import sys
import zipfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import RenameEL  # noqa: E402

DOCUMENTS = os.path.join(RenameEL.PROJECT, "Documents")


def change(xml):
    # Inside XML the names stand between tags or spaces; the same rules as in the code.
    return RenameEL.change_text(xml)


def main():
    changed = 0
    for folder, _, files in os.walk(DOCUMENTS):
        for name in files:
            if not name.endswith((".docx", ".xlsx")) or name.startswith("~$"):
                continue
            path = os.path.join(folder, name)
            with zipfile.ZipFile(path) as source:
                items = [(info, source.read(info.filename)) for info in source.infolist()]
            new_items, touched = [], False
            for info, data in items:
                if info.filename.endswith(".xml"):
                    text = data.decode("utf-8")
                    new = change(text)
                    if new != text:
                        touched = True
                        data = new.encode("utf-8")
                new_items.append((info, data))
            if touched:
                temp = path + ".tmp"
                with zipfile.ZipFile(temp, "w", zipfile.ZIP_DEFLATED) as target:
                    for info, data in new_items:
                        target.writestr(info, data)
                os.replace(temp, path)
                changed += 1
                print("changed", os.path.relpath(path, DOCUMENTS))
    print("documents changed:", changed)


if __name__ == "__main__":
    main()
