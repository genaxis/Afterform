# -*- coding: utf-8 -*-
"""
Add Zart kit redesign decision to tracker (2026-11-23).
Run: python -X utf8 Utilities/GddUpdates/ZartKitDecision.py
Safe to run again.
"""

import sys
import os

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditExcel import Workbook  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")

DECISIONS = {
    "Eng": [
        ("2026-11-23", "Zart's kit redesigned: anomaly shots with charges (3 total), charge replenishment via flask (E), healing anomalies that return damage as health (C), artifact backpack for mid-run swaps (X, special action), Awakening grants immunity to Weakening and Distortion with enhanced mobility (R)", "Owner-approved redesign"),
    ],
    "Rus": [
        ("2026-11-23", "Кит Зарта переработан: выстрелы аномалиями с зарядами (всего 3), восполнение зарядов через колбу (E), лечащие аномалии, которые возвращают урон в виде здоровья (C), артефактный рюкзак для замены артефактов во время попытки (X, особое действие), Пробуждение даёт невосприимчивость к Ослаблению и Искажению с усиленной мобильностью (R)", "Утверждено владельцем"),
    ],
}


def main():
    for language in ("Eng", "Rus"):
        book = Workbook(os.path.join(DOCUMENTS, language, "Excel", "Afterform_ProjectTracker_%s.xlsx" % language))
        for row in DECISIONS[language]:
            book.add_row("DECISIONS", list(row))
        for change in book.save():
            print(change[:110])


if __name__ == "__main__":
    main()
