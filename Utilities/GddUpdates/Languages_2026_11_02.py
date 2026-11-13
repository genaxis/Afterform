"""
GDD update of 2026-11-02, both languages (python -X utf8 Utilities/GddUpdates/Languages_2026_11_02.py). Safe to run again.
Languages of the game (LOC-02, LOC-03): a new 21.28 after 21.27; the version.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditGdd import GddDocument  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
def update(path, heading_before, body_before, heading, lines):
    doc = GddDocument(path)
    doc.insert_after(body_before, heading, heading_before)
    anchor = heading
    for line in lines:
        doc.insert_after(anchor, line, body_before)
        anchor = line
    doc.replace("2.13, 2026-11-02", "2.14, 2026-11-02")
    for change in doc.save():
        print(change[:110])


update(
    os.path.join(DOCUMENTS, "Eng", "Word", "Afterform_GDD_Eng.docx"),
    "21.27 Information Priority",
    "High: lethal attack, critical health, ally death, restoration chance, boss signal, danger under the player, loss of control, new Instability level. Medium: portal opened, event, elite, artifact trigger, curse, ultimate ready. Low: currency, minor loot, decorative text, repeated prompts. Low priority is dimmed in dense combat.",
    "21.28 Languages",
    [
        "The game is in English and Russian. Every text a player sees is a localization entry; names follow the Glossary and the GameData sheets, so the game says what the documents say. Key names (LMB, Space) are translated only on the screen.",
        "Until the player chooses, the game follows the language of the system; the choice is kept in the local settings of that computer (23.6). Texts avoid the letters the pixel font lacks: guillemets, the long dash, the ellipsis sign. Russian lines are about a quarter longer, so every panel is checked with them.",
    ],
)

update(
    os.path.join(DOCUMENTS, "Rus", "Word", "Afterform_GDD_Rus.docx"),
    "21.27 Приоритет информации",
    "Высокий: смертельная атака, критическое здоровье, смерть союзника, шанс восстановления, сигнал босса, опасность под игроком, потеря контроля, новый уровень Нестабильности. Средний: открыт портал, событие, элита, срабатывание артефакта, проклятие, готова ульта. Низкий: валюта, мелкая добыча, декоративный текст, повторные подсказки. В плотном бою низкий приоритет приглушается.",
    "21.28 Языки",
    [
        "Игра на английском и русском. Каждый текст, который видит игрок, — запись локализации; имена берутся из Глоссария и листов GameData, поэтому игра говорит то же, что документы. Названия клавиш (ЛКМ, Пробел) переводятся только на экране.",
        "Пока игрок не выбрал язык, игра следует языку системы; выбор хранится в локальных настройках этого компьютера (23.6). В текстах нет знаков, которых нет в пиксельном шрифте: кавычек-ёлочек, длинного тире, знака многоточия. Русские строки примерно на четверть длиннее, поэтому каждая панель проверяется с ними.",
    ],
)
