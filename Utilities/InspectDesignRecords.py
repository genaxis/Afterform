"""Read relevant design records without changing the workbooks."""
import json
import re
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
from EditExcel import Workbook
from AuditWorkbooks import sheetNames
from ProjectPaths import DOCUMENTS

root = Path(DOCUMENTS)
result = {}
for name in ('Afterform_GameData_Rus.xlsx', 'Afterform_ContentRegisterId_Rus.xlsx', 'Afterform_NegativeEffectsAndInteraction_Rus.xlsx'):
    book = Workbook(root / 'Rus/Excel' / name)
    result[name] = {}
    for sheet in sheetNames(book):
        cells = book.getCells(sheet)
        if sheet in ('README', 'ENEMIES', 'BOSSES', 'HERO KITS', 'HERO LORE', 'RETURN TREE', 'EVENTS', 'TUTORIAL', 'SOUND LIST', 'SOUND MIX', 'DATA FIELDS', 'PORTAL DATA'):
            continue
        matches = {ref: value for ref, value in cells.items() if value and (re.search(r'Зарт|Нори|Муста|Сущность|рецепт|сундук|валют|личн.{0,10}ресурс|оглуш|стойк|защит|артефакт|крестовин', value, re.I))}
        result[name][sheet] = matches
out = Path('Temporary/OwnerDecisionsBefore.json')
out.write_text(json.dumps(result, ensure_ascii=False, indent=2), encoding='utf-8')
print(out)
