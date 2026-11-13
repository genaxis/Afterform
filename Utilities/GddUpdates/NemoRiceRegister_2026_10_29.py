"""
Content register update of 2026-10-29 (python -X utf8 Utilities/GddUpdates/NemoRiceRegister_2026_10_29.py). Safe to run again.
Nemo (CHARACTER_5) and Rice (CHARACTER_8) got their prototype numbers: max health (F) and move speed (G, human scale,
like Hans 560 and Gwil 640). Only the numbers change; the status stays "Concept".
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditRegister import set_numbers  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
if __name__ == "__main__":
    for language in ("Eng", "Rus"):
        path = os.path.join(DOCUMENTS, language, "Excel", "Everlost_ContentRegisterId_%s.xlsx" % language)
        for code, health, speed in (("CHARACTER_5", 105, 600), ("CHARACTER_8", 85, 660)):
            sheet = set_numbers(path, code, {"F": health, "G": speed})
            print(language, code, "->", sheet)
