"""
Content register update of 2026-10-28 (Documents/Excel/*/Everlost_ContentRegisterId_*.xlsx, both languages):
health (column F) and strongest hit (column G) of the prototype bosses, as in Utilities/CreateTestContent.py.
Run: python -X utf8 Utilities/GddUpdates/BossRegister_2026_10_28.py (safe to run again).
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditRegister import set_numbers  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
VALUES = {
    "MINIBOSSENEMY_2": {"F": 600, "G": 22},   # Warden of the Celestial Chain
    "BOSSENEMY_2": {"F": 1200, "G": 34},      # Talos Varlo
    "GUARDIANENEMY_2": {"F": 1500, "G": 18},  # Aspect of Tarvel: Unbreakable Chain
    "ELITEENEMY_4": {"F": 170, "G": 16},      # Celestial Hook-Executioner
    "COMMONENEMY_8": {"F": 45, "G": 6},       # Anchor Acolyte (already in the register; the prototype uses these)
}

if __name__ == "__main__":
    for language in ("Eng", "Rus"):
        path = os.path.join(DOCUMENTS, language, "Excel", "Everlost_ContentRegisterId_%s.xlsx" % language)
        for code, values in VALUES.items():
            print(language, code, "->", set_numbers(path, code, values))
