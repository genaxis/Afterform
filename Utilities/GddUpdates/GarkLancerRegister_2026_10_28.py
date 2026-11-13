"""
Content register update of 2026-10-28 (python -X utf8 Utilities/GddUpdates/GarkLancerRegister_2026_10_28.py). Safe to run again.
Gark (CHARACTER_4) and Lancer (CHARACTER_7) got their prototype numbers: max health (F) and move speed (G, human scale,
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
        for code, health, speed in (("CHARACTER_4", 130, 520), ("CHARACTER_7", 100, 600)):
            sheet = set_numbers(path, code, {"F": health, "G": speed})
            print(language, code, "->", sheet)
