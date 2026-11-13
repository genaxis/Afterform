"""
Content register update of 2026-10-31 (python -X utf8 Utilities/GddUpdates/CallistoZartRegister_2026_10_31.py). Safe to run again.
Callisto and Zart got their prototype numbers: max health and move speed (human scale, like Hans 560 and Gwil 640). Only the
numbers change; the status stays "Concept". The Russian file has its own layout (see SpiteUmasRegister_2026_10_31.py).
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditRegister import set_numbers  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
if __name__ == "__main__":
    for language, health_column, callisto_code, zart_code in (("Eng", "F", "CHARACTER_3", "CHARACTER_16"),
                                                              ("Rus", "E", "CHARACTER_30003", "CHARACTER_30016")):
        path = os.path.join(DOCUMENTS, language, "Excel", "Everlost_ContentRegisterId_%s.xlsx" % language)
        for code, health, speed in ((callisto_code, 110, 580), (zart_code, 115, 540)):
            sheet = set_numbers(path, code, {health_column: health, "G": speed})
            print(language, code, "->", sheet)
