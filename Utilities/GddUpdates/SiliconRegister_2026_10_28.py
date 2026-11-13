"""
Content register update of 2026-10-28 (Documents/Excel/*/Everlost_ContentRegisterId_*.xlsx, both languages):
health (column F) and strongest hit (column G) of the Silicon Terraces prototype enemies, as in
Utilities/CreateTestContent.py (create_silicon_enemies). The status column stays as it is.
Run: python -X utf8 Utilities/GddUpdates/SiliconRegister_2026_10_28.py (safe to run again).
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditRegister import set_numbers  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
VALUES = {
    "COMMONENEMY_10": {"F": 60, "G": 11},   # Prismatic Walker
    "COMMONENEMY_11": {"F": 40, "G": 5},    # Terrace Needlecaster (per needle; a volley is three)
    "COMMONENEMY_12": {"F": 25, "G": 3},    # Mirror Seed
    "COMMONENEMY_13": {"F": 30, "G": 7},    # Silicon Leaper
    "ELITEENEMY_5": {"F": 150, "G": 14},    # Cartographer of Mirages
    "ELITEENEMY_6": {"F": 200, "G": 24},    # Obsidian Refractor (three caught shots x 8)
    "MINIBOSSENEMY_3": {"F": 700, "G": 16},  # Architect of False Steps (hammer blow)
    "BOSSENEMY_3": {"F": 1400, "G": 20},    # Saint Parallax (halo ring)
}

if __name__ == "__main__":
    for language in ("Eng", "Rus"):
        path = os.path.join(DOCUMENTS, language, "Excel", "Everlost_ContentRegisterId_%s.xlsx" % language)
        for code, values in VALUES.items():
            print(language, code, "->", set_numbers(path, code, values))
