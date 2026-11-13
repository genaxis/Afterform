"""
Content register update of 2026-10-31 (python -X utf8 Utilities/GddUpdates/SpiteUmasRegister_2026_10_31.py). Safe to run again.
Spite and Umas got their prototype numbers: max health and move speed (human scale, like Hans 560 and Gwil 640). Only the
numbers change; the status stays "Concept". The two files have different layouts: the Russian one was reorganized in Excel
on 2026-10-30 (code CHARACTER_30009, health in E, speed in G next to the other heroes), the English one keeps CHARACTER_9,
health in F, speed in G.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditRegister import set_numbers  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
if __name__ == "__main__":
    for language, health_column, spite_code, umas_code in (("Eng", "F", "CHARACTER_9", "CHARACTER_10"),
                                                           ("Rus", "E", "CHARACTER_30009", "CHARACTER_30010")):
        path = os.path.join(DOCUMENTS, language, "Excel", "Everlost_ContentRegisterId_%s.xlsx" % language)
        for code, health, speed in ((spite_code, 90, 640), (umas_code, 90, 580)):
            sheet = set_numbers(path, code, {health_column: health, "G": speed})
            print(language, code, "->", sheet)
