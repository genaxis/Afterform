"""
Excel update of 2026-11-07, both languages (python -X utf8 Utilities/GddUpdates/Excel_Feedback_2026_11_07.py). Safe to run again.
Built values of the owner's playtest corrections (see Feedback_2026_11_07.py for the GDD): dodges, the Vessel of Echoes,
the shop without cleansing, the decisions, the placeholders of the Forge map, the tasks the work moved.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditExcel import Workbook  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
def book(language, name):
    return Workbook(os.path.join(DOCUMENTS, language, "Excel", "Afterform_%s_%s.xlsx" % (name, language)))


def done(workbook):
    for change in workbook.save():
        print(change[:120])


# ---------- Game data ----------
for language, text in (
    ("Eng", {
        "vessel": ("Vessel of Echoes", "Common, 120", "Resource gained over the maximum becomes Awakening charge: a whole bar over the maximum gives 25%"),
        "boots": "Removed on 2026-11-07 (owner): a free dodge after a portal changes nothing.",
        "example": "A dash through an enemy marks its weak point;",
        "shop": "Shop: healing 45, three artifacts, new goods 35 / 60 / 90, resource refill 75 (40% of resource), or lowering Instability from 10. No cleansing since 2026-11-07: the effects wear off before the shop opens.",
        "note": ("14.6", "Dodge, prototype (2026-11-07): only eight heroes have one, a rare answer, not a second dash. Cooldown: Hans (Iron Roll) 4 s, Gwil (Backflip) 3.5 s, Gark (Grim Stride) 4.5 s, Lancer (Pole Vault) 5 s, Callisto (Shield Pivot) 4 s, free right after a block, Frida (Lamp Step) 5 s, Spite (Crooked Bow) 5 s, Zart (Step Between Errors) 4.5 s. Nemo, Rice, Umas and Okin have none: Servo Step, Reactive Shift, Relocate Cover and Command Dash, plus the shared dash."),
    }),
    ("Rus", {
        "vessel": ("Сосуд Отголосков", "Обычная, 120", "Ресурс сверх максимума становится зарядом Пробуждения: целая полоса сверх максимума даёт 25%"),
        "boots": "Убраны 2026-11-07 (автор): бесплатное уклонение после портала ничего не меняет.",
        "example": "Рывок сквозь врага отмечает его слабую точку;",
        "shop": "Магазин: лечение 45, три артефакта, новые товары 35 / 60 / 90, восполнение ресурса 75 (40% ресурса) или снижение Нестабильности от 10. Очищения нет с 2026-11-07: эффекты спадают раньше, чем открывается магазин.",
        "note": ("14.6", "Уклонение, прототип (2026-11-07): есть только у восьми героев, редкий ответ, а не второй рывок. Перезарядка: Ханс (Железный кувырок) 4 с, Гвил (Сальто назад) 3,5 с, Гарк (Мрачный шаг) 4,5 с, Лансер (Прыжок с шестом) 5 с, Калисто (Разворот щитом) 4 с, бесплатно сразу после блока, Фрида (Шаг лампады) 5 с, Спайт (Кривой поклон) 5 с, Зарт (Шаг между ошибками) 4,5 с. У Немо, Райса, Умаса и Окина его нет: Сервошаг, Реактивный сдвиг, Смена укрытия и Командный рывок, плюс общий рывок."),
    }),
):
    data = book(language, "GameData")
    name, price, effect = text["vessel"]
    data.set_text("ARTIFACTS", "A143", name)
    data.set_text("ARTIFACTS", "B143", price)
    data.set_text("ARTIFACTS", "C143", effect)
    data.set_text("ARTIFACTS", "D101", text["boots"])
    data.set_text("ARTIFACTS", "A21", text["example"])
    data.set_text("ECONOMY", "A388", text["shop"])
    data.add_row("PROTOTYPE NOTES", list(text["note"]))
    done(data)

# ---------- Tracker: decisions, placeholders, tasks ----------
DECISIONS = {
    "Eng": [
        ("2026-11-07", "Only eight heroes have a dodge (Hans, Gwil, Gark, Lancer, Callisto, Frida, Spite, Zart); its cooldown is 3.5 to 5 s", "Owner's playtest: the dodge was far too fast and every hero had one; the four others escape with their own skills and the dash"),
        ("2026-11-07", "The Interworld Boots are replaced by the Vessel of Echoes of the registry; the shop has no cleansing shelf", "Owner: a free dodge after a portal and a cleanse when effects are already gone are pointless"),
        ("2026-11-07", "The jump from the Edge waits for the whole team; co-op is hosted and joined from the menu (games nearby, address)", "Owner's co-op test on two computers: player 1 jumped without player 2; the console was needed to connect"),
        ("2026-11-07", "Xbox layout with a button for every action, prompts follow the device (setting: last used, keyboard, Xbox)", "Owner's gamepad test: the sticks did not work and the screen showed only keyboard keys"),
        ("2026-11-07", "The game shows nothing that is still being made; the controls reference names keys in general words", "Owner's rule"),
        ("2026-11-07", "The Forge of Heavenly Chains is a dimension map of its own (L_Forge); the test arena stays for testers", "Owner: build the dimensions, starting with the Forge"),
    ],
    "Rus": [
        ("2026-11-07", "Уклонение есть только у восьми героев (Ханс, Гвил, Гарк, Лансер, Калисто, Фрида, Спайт, Зарт); перезарядка 3,5–5 с", "Проверка автора: уклонение было слишком частым и было у всех; остальные четверо уходят своими умениями и рывком"),
        ("2026-11-07", "Сапоги Междумирья заменены Сосудом Отголосков из реестра; в магазине нет полки очищения", "Автор: бесплатное уклонение после портала и очищение, когда эффекты уже спали, бессмысленны"),
        ("2026-11-07", "Прыжок с Края ждёт всю команду; совместная игра создаётся и находится из меню (игры рядом, адрес)", "Проверка кооператива на двух компьютерах: игрок 1 прыгнул без игрока 2; для подключения была нужна консоль"),
        ("2026-11-07", "Раскладка Xbox с кнопкой на каждое действие, подсказки по устройству (настройка: последнее, клавиатура, Xbox)", "Проверка геймпада: стики не работали, на экране были только клавиши клавиатуры"),
        ("2026-11-07", "В игре не показывается то, что ещё делается; справка по управлению называет клавиши общими словами", "Правило автора"),
        ("2026-11-07", "Кузня Небесных Цепей — отдельная карта измерения (L_Forge); тестовая арена остаётся для тестов", "Автор: делать измерения, начиная с Кузни"),
    ],
}
PLACEHOLDERS = {
    "Eng": ["Environment", "L_Forge (islands, bridges, furnaces, the Great Anchor)", "Script Utilities/ForgeMap.py, engine cubes", "Replace with the Forge environment kit (task MOD-06)", "Modeler3D", "M2", "To do"],
    "Rus": ["Окружение", "L_Forge (острова, мосты, печи, Великий Якорь)", "Скрипт Utilities/ForgeMap.py, кубы движка", "Заменить набором окружения Кузни (задача MOD-06)", "Modeler3D", "M2", "To do"],
}
for language in ("Eng", "Rus"):
    tracker = book(language, "ProjectTracker")
    for row in DECISIONS[language]:
        tracker.add_row("DECISIONS", list(row))
    tracker.add_row("ART REPLACEMENT", PLACEHOLDERS[language])
    done(tracker)
