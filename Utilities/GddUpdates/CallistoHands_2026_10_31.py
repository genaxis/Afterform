"""
GDD update of 2026-10-31, both languages (python -X utf8 Utilities/GddUpdates/CallistoHands_2026_10_31.py). Safe to run again.
18.4: how Callisto's model carries his five items (the model has no head and four floating hands behind the back).
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditGdd import GddDocument  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
ENGLISH_ANCHOR = "Firo: Repeated Decision: the sphere keeps the last order; the next order of the same form is free, once."
RUSSIAN_ANCHOR = "Фиро: Повтор Решения: сфера хранит последний приказ; следующий приказ той же формы один раз бесплатен."
ENGLISH_HANDS = ("How he carries them (prototype, from the model): Callisto has no head, and four floating hands hang behind his "
                 "back. The two real hands hold Lasta and Dirp; the floating ones hold Jata, Firo and Morf. For the rapier lunge "
                 "Jata passes to the right hand and Lasta is hidden.")
RUSSIAN_HANDS = ("Как он это носит (прототип, по модели): у Калисто нет головы, а за спиной парят четыре руки. Две настоящие руки "
                 "держат Ласту и Дирп, парящие держат Джату, Фиро и Морф. На выпад рапирой Джата переходит в правую руку, "
                 "а Ласта скрывается.")


if __name__ == "__main__":
    for file_name, anchor, text in (("Eng/Everlost_GDD_15-19_Eng.docx", ENGLISH_ANCHOR, ENGLISH_HANDS),
                                    ("Rus/Everlost_GDD_15-19_Rus.docx", RUSSIAN_ANCHOR, RUSSIAN_HANDS)):
        document = GddDocument(os.path.join(DOCUMENTS, file_name.replace("/", "/Word/", 1)))
        document.insert_after(anchor, text, like_text=anchor)
        for change in document.save():
            print(file_name, "|", change[:90])
