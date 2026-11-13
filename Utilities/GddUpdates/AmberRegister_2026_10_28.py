"""
Content register update of 2026-10-28 (Documents/Excel/*/Everlost_ContentRegisterId_*.xlsx, both languages):
health (column F) and strongest hit (column G) of the Amber Metropolis prototype enemies, as in
Utilities/CreateTestContent.py (create_amber_enemies). The status column stays as it is.
Run: python -X utf8 Utilities/GddUpdates/AmberRegister_2026_10_28.py (safe to run again).
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditRegister import set_numbers  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
VALUES = {
    "COMMONENEMY_1": {"F": 70, "G": 12},    # Amber Bruiser
    "COMMONENEMY_2": {"F": 40, "G": 9},     # Volt Spearman
    "COMMONENEMY_3": {"F": 25, "G": 3},     # Signal Moth
    "COMMONENEMY_4": {"F": 30, "G": 6},     # Street Spark Hound
    "ELITEENEMY_1": {"F": 180, "G": 15},    # Terminal Warden (its terminals: 30 health, 10 damage)
    "ELITEENEMY_2": {"F": 120, "G": 24},    # Glass-Line Sniper
    "MINIBOSSENEMY_1": {"F": 650, "G": 16},  # Conductor of the Thirteenth Line
    "BOSSENEMY_1": {"F": 1300, "G": 20},    # Mother Traffic Core
    "GUARDIANENEMY_1": {"F": 1600, "G": 30},  # Aspect of Lumar: Amber Chain (the Amber Cascade)
}

if __name__ == "__main__":
    for language in ("Eng", "Rus"):
        path = os.path.join(DOCUMENTS, language, "Excel", "Everlost_ContentRegisterId_%s.xlsx" % language)
        for code, values in VALUES.items():
            print(language, code, "->", set_numbers(path, code, values))
