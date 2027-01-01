# -*- coding: utf-8 -*-
"""
Update Zart's kit in HERO KITS sheet (2026-11-23).
Run: python -X utf8 Utilities/GddUpdates/UpdateZartKit.py
Safe to run again.

The owner approved Zart's new kit: anomaly shots with charges, healing anomalies, artifact backpack,
immunity-granting Awakening.

The rules were written into Documents/Obsidian_Vaults/Game_Afterform/{Rus,Eng}/GDD/018-Return-Tree-*.md
by hand on the same day; this script updates the Excel sheets.
"""

import sys
import os

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditExcel import Workbook  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")


def main():
    # Russian kit
    rus_book = Workbook(os.path.join(DOCUMENTS, "Rus", "Excel", "Afterform_GameData_Rus.xlsx"))

    # Clear old rows and set new text
    rus_book.set_text("HERO KITS", "C112", "Роль: смотритель аномалий, поддержка, артефактный рюкзак, лечение.")
    rus_book.set_text("HERO KITS", "C113", "Оружие: Нори (посох).")
    rus_book.set_text("HERO KITS", "C114", "Ресурс: Пульс (личная энергия).")
    rus_book.set_text("HERO KITS", "C115", "Прототип набора Зарта: Нори бьёт в ближнем бою, комбо из трёх ударов. Зажатие кнопки позволяет выстрелить аномалией. Всего 3 заряда аномалий. Одна аномалия = 1 заряд. Попадание аномалией восполняет Пульс.")
    rus_book.set_text("HERO KITS", "C116", "E — Восполнение зарядов: Зарт выпивает колбу, восполняя заряды аномалий. Перезарядка 6 с. Усиленная способность: после того как Зарт выпил колбу, следующая аномалия усиливается и увеличивается в размерах. Усиленная аномалия сначала большого размера, затем уменьшается с расстоянием. Урон пропорционален размеру. Попадание усиленной аномалией не восполняет Пульс.")
    rus_book.set_text("HERO KITS", "C117", "C — Мелкие аномалии: запускает различные мелкие аномалии на врагов. Аномалии наносят мелкий урон и возвращаются обратно к Зарту. При возвращении восстанавливают здоровье пропорционально нанесённому урону. Время действия: пока цель не умрёт или 10 с. Перезарядка 12 с.")
    rus_book.set_text("HERO KITS", "C118", "X — Артефактный рюкзак (особое действие Зарта): ставит рюкзак, роется в нём. Игрок выбирает интересующий артефакт, выбрасывает на землю или меняется со своим (свой в свою очередь перемещается в рюкзак). Дебаф: +10% входящего урона по Зарту во время рытья, -10% скорости после надевания рюкзака. Время действия: пока игрок не решит выйти из рюкзака. Перезарядка 30 с.")
    rus_book.set_text("HERO KITS", "C119", "X (усиленная способность): дебафа на входящий урон нет. При рытье в рюкзаке действует барьер, дающий 20% защиты. -10% скорости после надевания рюкзака остаётся.")
    rus_book.set_text("HERO KITS", "C120", "R — Пробуждение «Призыв аномалий»: призывает 2 аномалии на себя или выбирает любого союзника, на которого хочет применить. Аномалии дают невосприимчивость к Ослаблению и Искажению. Увеличивают высоту прыжка и замедляют скорость падения. Время действия 40 с.")
    rus_book.set_text("HERO KITS", "C121", "")

    for change in rus_book.save():
        print(change[:110])

    # English kit
    eng_book = Workbook(os.path.join(DOCUMENTS, "Eng", "Excel", "Afterform_GameData_Eng.xlsx"))

    eng_book.set_text("HERO KITS", "C112", "Role: anomaly keeper, support, artifact backpack, healing.")
    eng_book.set_text("HERO KITS", "C113", "Weapon: Nori (staff).")
    eng_book.set_text("HERO KITS", "C114", "Resource: Pulse (personal energy).")
    eng_book.set_text("HERO KITS", "C115", "Zart kit prototype: Nori strikes in melee combat, three-hit combo. Holding the button fires an anomaly. Total of 3 anomaly charges. One anomaly = 1 charge. Hitting with an anomaly restores Pulse.")
    eng_book.set_text("HERO KITS", "C116", "E — Charge Replenishment: Zart drinks a flask, replenishing anomaly charges. Cooldown 6 s. Empowered ability: after Zart drinks the flask, the next anomaly is empowered and increased in size. The empowered anomaly starts large and shrinks with distance. Damage is proportional to size. Hitting with an empowered anomaly does not restore Pulse.")
    eng_book.set_text("HERO KITS", "C117", "C — Minor Anomalies: launches various minor anomalies at enemies. The anomalies deal minor damage and return to Zart. Upon return they restore health proportional to the damage dealt. Duration: until the target dies or 10 s. Cooldown 12 s.")
    eng_book.set_text("HERO KITS", "C118", "X — Artifact Backpack (Zart's special action): sets down the backpack and rummages through it. The player selects the artifact of interest, throws it on the ground or swaps it with their own (their own then moves into the backpack). Debuff: +10% incoming damage to Zart while rummaging, -10% speed after putting on the backpack. Duration: until the player decides to exit the backpack. Cooldown 30 s.")
    eng_book.set_text("HERO KITS", "C119", "X (empowered ability): no debuff on incoming damage. While rummaging through the backpack a barrier grants 20% protection. -10% speed after putting on the backpack remains.")
    eng_book.set_text("HERO KITS", "C120", "R — Awakening 'Summon Anomalies': summons 2 anomalies on self or selects any ally to apply them to. The anomalies grant immunity to Weakening and Distortion. They increase jump height and slow fall speed. Duration 40 s.")
    eng_book.set_text("HERO KITS", "C121", "")

    for change in eng_book.save():
        print(change[:110])


if __name__ == "__main__":
    main()
