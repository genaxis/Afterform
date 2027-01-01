"""Synchronize Excel with the owner's 2026-11-24 decisions.

Uses targeted OOXML edits. Retired nodes keep IDs in an archive; dependencies
are marked pending instead of assigning unapproved replacement effects.
"""
import html
import json
import re
import sys
import xml.etree.ElementTree as ET
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from EditExcel import Workbook
from AuditWorkbooks import sheetNames
from ProjectPaths import DOCUMENTS

documents = Path(DOCUMENTS)
namespace = 'http://schemas.openxmlformats.org/spreadsheetml/2006/main'


def put(book, sheet, ref, value):
    """Write a changed text cell, preserving styles and neighboring values."""
    if book.getCells(sheet).get(ref) != value:
        book.set_text(sheet, ref, value)


def createSheet(book, name, rows):
    """Add a plain worksheet without rewriting existing sheets or relationships."""
    if name in sheetNames(book):
        return
    workbook = book.files['xl/workbook.xml'].decode('utf-8')
    rels = book.files['xl/_rels/workbook.xml.rels'].decode('utf-8')
    ids = [int(value) for value in re.findall(r'\bsheetId="(\d+)"', workbook)]
    number = max(ids, default=0) + 1
    used = set(re.findall(r'\bId="([^"]+)"', rels))
    rid = 1
    while f'rId{rid}' in used:
        rid += 1
    target = f'xl/worksheets/sheet{number}.xml'
    while target in book.files:
        number += 1
        target = f'xl/worksheets/sheet{number}.xml'
    prefix = re.search(r'<(\w+:)?sheets\b', workbook).group(1) or ''
    newSheet = f'<{prefix}sheet name="{html.escape(name, quote=True)}" sheetId="{number}" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" r:id="rId{rid}"/>'
    workbook = workbook.replace(f'</{prefix}sheets>', newSheet + f'</{prefix}sheets>', 1)
    relation = f'<Relationship Id="rId{rid}" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet{number}.xml"/>'
    rels = rels.replace('</Relationships>', relation + '</Relationships>', 1)
    parts = []
    for rowNumber, values in enumerate(rows, 1):
        cells = []
        for column, value in enumerate(values, 1):
            letters = ''
            current = column
            while current:
                current, rem = divmod(current - 1, 26)
                letters = chr(65 + rem) + letters
            ref = f'{letters}{rowNumber}'
            if isinstance(value, (int, float)):
                cells.append(f'<c r="{ref}"><v>{value}</v></c>')
            elif value is not None:
                cells.append(f'<c r="{ref}" t="inlineStr"><is><t xml:space="preserve">{html.escape(str(value))}</t></is></c>')
        parts.append(f'<row r="{rowNumber}">' + ''.join(cells) + '</row>')
    xml = f'<?xml version="1.0" encoding="utf-8"?><worksheet xmlns="{namespace}"><sheetData>' + ''.join(parts) + '</sheetData></worksheet>'
    content = book.files['[Content_Types].xml'].decode('utf-8')
    override = f'<Override PartName="/{target}" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>'
    content = content.replace('</Types>', override + '</Types>', 1)
    for key, value in (('xl/workbook.xml', workbook), ('xl/_rels/workbook.xml.rels', rels), ('[Content_Types].xml', content), (target, xml)):
        book.files[key] = value.encode('utf-8')
        book.changed.add(key)
    book.changes.append('Added sheet ' + name)


def extendRange(book, sheet, element, row):
    """Grow a filter or dimension only when the final row exceeds its range."""
    name = book._sheet_file(sheet)
    old = book.files[name].decode('utf-8')
    pattern = r'(<(?:\w+:)?' + element + r'\b[^>]*\bref="[A-Z]+\d+:[A-Z]+)(\d+)(")'
    new = re.sub(pattern, lambda match: match[1] + str(max(int(match[2]), row)) + match[3], old)
    if new != old:
        book.files[name] = new.encode('utf-8')
        book.changed.add(name)


def retireNodes(book, rus):
    """Archive Essence and obsolete Zart nodes without reusing or deleting IDs."""
    if 'RETIRED NODES' in sheetNames(book):
        archived = book.getCells('RETIRED NODES')
        return {v for k, v in archived.items() if re.fullmatch(r'C\d+', k) and v.startswith('RT_')}
    cells = book.getCells('RETURN TREE')
    retired = []
    removedIds = set()
    for ref, node in cells.items():
        if not re.fullmatch(r'C\d+', ref) or not node.startswith('RT_'):
            continue
        number = ref[1:]
        if cells.get('E' + number) in ('Essence', 'Сущность') or node.startswith('RT_ZART_'):
            reason = ('Ветвь «Сущность» удалена' if rus else 'Essence branch removed') if cells.get('E' + number) in ('Essence', 'Сущность') else ('Прежний набор Зарта отменён; замена узла не утверждена' if rus else 'Former Zart kit superseded; replacement node not approved')
            retired.append(([cells.get(column + number, '') for column in 'ABCDEFGH'] + [reason], int(number)))
            removedIds.add(node)
    createSheet(book, 'RETIRED NODES', [[cells.get(column + '1', column) for column in 'ABCDEFGH'] + ['Причина / Reason']] + [row for row, _ in retired])
    name = book._sheet_file('RETURN TREE')
    xml = book.files[name].decode('utf-8')
    for _, number in retired:
        xml, count = re.subn(r'<(?:\w+:)?row\b[^>]*\br="' + str(number) + r'"[^>]*>.*?</(?:\w+:)?row>', '', xml, count=1, flags=re.S)
        if count != 1:
            raise ValueError('Missing retired row ' + str(number))
    book.files[name] = xml.encode('utf-8')
    book.changed.add(name)
    put(book, 'RETURN TREE', 'I1', 'Состояние дизайна' if rus else 'Design status')
    put(book, 'RETURN TREE', 'J1', 'Примечание миграции' if rus else 'Migration note')
    cells = book.getCells('RETURN TREE')
    for ref, node in cells.items():
        if not re.fullmatch(r'C\d+', ref) or not node.startswith('RT_'):
            continue
        row = ref[1:]
        oldNeeds = set(re.findall(r'RT_[A-Z0-9_]+', cells.get('G' + row, '')))
        blocked = oldNeeds & removedIds
        put(book, 'RETURN TREE', 'I' + row, 'Pending redesign' if blocked else 'Active')
        if blocked:
            put(book, 'RETURN TREE', 'J' + row, ('Требование выведено из дизайна: ' if rus else 'Retired prerequisite: ') + ', '.join(sorted(blocked)) + ('. Новое условие не назначено.' if rus else '. No replacement prerequisite assigned.'))
    extendRange(book, 'RETURN TREE', 'dimension', 366)
    # Add I/J to the existing dimension while preserving row coordinates.
    xml = book.files[name].decode('utf-8')
    xml = re.sub(r'(<(?:\w+:)?dimension\b[^>]*\bref="A1:)[A-Z]+(\d+")', r'\g<1>J\2', xml)
    xml = re.sub(r'(<(?:\w+:)?autoFilter\b[^>]*\bref="A1:)[A-Z]+(\d+")', r'\g<1>J\2', xml)
    book.files[name] = xml.encode('utf-8')
    return removedIds


def markPendingNodes(book, removed, rus):
    """Propagate retired prerequisites without inventing replacement gates."""
    cells = book.getCells('RETURN TREE')
    rows = {node: ref[1:] for ref, node in cells.items() if re.fullmatch(r'C\d+', ref) and node.startswith('RT_')}
    needs = {node: set(re.findall(r'RT_[A-Z0-9_]+', cells.get('G' + row, ''))) for node, row in rows.items()}
    blocked = set(removed)
    while True:
        previous = set(blocked)
        blocked.update(node for node, prerequisites in needs.items() if prerequisites & blocked)
        if blocked == previous:
            break
    for node, row in rows.items():
        if node in blocked:
            put(book, 'RETURN TREE', 'I' + row, 'Pending redesign')
            put(book, 'RETURN TREE', 'J' + row, ('Отменённое или ожидающее переработки требование: ' if rus else 'Retired or pending prerequisite: ') + ', '.join(sorted(needs[node] & blocked)) + ('. Новое условие не назначено.' if rus else '. No replacement gate assigned.'))
    name = book._sheet_file('RETURN TREE')
    old = book.files[name].decode('utf-8')
    new = re.sub(r'(<(?:\w+:)?autoFilter\b[^>]*\bref="A1:)[A-Z]+(\d+")', r'\g<1>J\2', old)
    if old != new:
        book.files[name] = new.encode('utf-8')
        book.changed.add(name)


def gameData(book, rus):
    """Sync shared resources, Zart, economy sources and node retirement."""
    pulse = 'Пульс' if rus else 'Pulse'
    for ref, value in book.getCells('HEROES').items():
        if re.fullmatch(r'A\d+', ref) and ref != 'A1' and value:
            put(book, 'HEROES', 'D' + ref[1:], pulse)
    for ref, value in book.getCells('HERO KITS').items():
        if ref.startswith('C') and (value.startswith('Ресурс:') or value.startswith('Resource:')):
            put(book, 'HERO KITS', ref, 'Ресурс: Пульс (единый боевой ресурс).' if rus else 'Resource: Pulse (unified combat resource).')
    replacements = {
        ('HEROES', 'B17'): ('смотритель аномалий, поддержка, лечение, артефактный рюкзак', 'anomaly caretaker, support, healing, artifact backpack'),
        ('HEROES', 'C17'): ('Муста, Нория', 'Musta, Noria'),
        ('HERO LORE', 'I17'): ('Зарт возвращает приёмы работы с аномалиями, лечением и артефактным рюкзаком. Общий ресурс — Пульс; личной Стабильности нет.', 'Zart reclaims techniques involving anomalies, healing and the artifact backpack. The shared resource is Pulse; personal Stability is removed.'),
        ('HERO KITS', 'C113'): ('Оружие: Муста (посох), Нория (артефактный рюкзак).', 'Weapons: Musta (staff), Noria (artifact backpack).'),
        ('HERO KITS', 'C115'): ('Дизайн набора Зарта: Муста бьёт в ближнем бою, комбо из трёх ударов. Удержание атаки выпускает аномалию. Всего 3 заряда; выстрел тратит 1. Попадание обычной аномалией восполняет общий Пульс.', 'Zart kit design: Musta uses a three-hit melee combo. Holding attack fires an anomaly. There are 3 charges; each shot spends 1. A standard anomaly hit restores shared Pulse.'),
        ('ARTIFACTS', 'A14'): ('Числовые бонусы разрешены. Запрещён разовый эффект непосредственно при подборе; дальнейшие активные и пассивные эффекты предмета этим не запрещаются.', 'Numerical bonuses are allowed. A one-off effect immediately on pickup is prohibited; subsequent active and passive item effects are not prohibited.'),
        ('ARTIFACTS', 'B69'): ('Взаимодействует с общим Пульсом, а не личными ресурсами героев.', 'Interacts with shared Pulse, not personal hero resources.'),
        ('ECONOMY', 'C14'): ('Убийство врагов; продажа артефактов торговцу', 'Killing enemies; selling artifacts to a merchant'),
        ('ECONOMY', 'C15'): ('Убийство врагов или продажа артефактов; источник и цены требуют отдельных значений', 'Enemy kills or artifact sales; sources and prices need separate values'),
        ('ECONOMY', 'C16'): ('Убийство врагов или продажа артефактов; источники заданы таблицами без новых курсов продажи', 'Enemy kills or artifact sales; source tables apply without new sale exchange rates'),
        ('ECONOMY', 'B38'): ('Награда предметом; валюта только за убитых врагов или продажу', 'Item reward; currency only from killed enemies or sales'),
        ('ECONOMY', 'B39'): ('Качественная награда; валюта за врагов или продажу', 'Quality reward; currency from enemies or sales'),
        ('ECONOMY', 'B40'): ('Выбор награды и прогресс выхода; не отдельная выплата валюты', 'Reward choice and exit progress; no separate currency payout'),
        ('ECONOMY', 'A328'): ('Личные свободные награды не меняются правилом магазина: общий купленный товар выпадает на землю и доступен любому союзнику.', 'Personal free rewards are separate from the shop rule: purchased shared goods drop on the ground for any teammate.'),
        ('ECONOMY', 'A334'): ('Ассортимент общий. Покупатель платит; товар выпадает на землю. Подобрать может покупатель или любой союзник.', 'Stock is shared. The buyer pays; the item drops on the ground. The buyer or any teammate may pick it up.'),
        ('ECONOMY', 'A337'): ('Оплата товара не означает владения предметом: владельцем становится подобравший его игрок.', 'Paying for an offer does not grant item ownership: the player who collects it becomes its owner.'),
        ('ECONOMY', 'A371'): ('Свободные выборы наград личные; купленные товары появляются на земле и доступны всей команде.', 'Free reward choices are personal; purchased goods appear on the ground for the whole team.'),
        ('ECONOMY', 'A32'): ('Числовые бонусы артефактов разрешены. Запрещён разовый эффект непосредственно при подборе предмета, а не работа полученного активного или пассивного артефакта.', 'Numerical artifact bonuses are allowed. The prohibition is a one-off effect immediately on pickup, not subsequent active or passive artifact behavior.'),
        ('ECONOMY', 'C17'): ('Убийство врагов по соответствующей таблице наград; не отдельная выплата за посещение или цель', 'Enemy kills under the relevant reward table; not a separate visit or objective payout'),
        ('ECONOMY', 'C18'): ('Убийство хранителей и финального противника по таблице наград', 'Guardian and finale-enemy kills under the reward table'),
        ('ECONOMY', 'A335'): ('Помощь в форме души сама по себе не создаёт новую валюту: валютные источники — убийство врагов и продажа артефактов.', 'Soul Form assistance does not itself create a currency payout: currency sources are enemy kills and artifact sales.'),
        ('ECONOMY', 'B342'): ('Прямое начисление валюты за находку отменено', 'Direct currency for this discovery is removed'),
        ('ECONOMY', 'B345'): ('Прямая выдача Воспоминания за тайник отменена; рецепты не выдаются из тайника', 'Direct Memory payout from a cache is removed; caches do not grant recipes'),
        ('ECONOMY', 'B346'): ('Прямой шанс валюты за удержание отменён', 'Direct currency chance for holding is removed'),
        ('ECONOMY', 'B384'): ('Прежний итог для пяти ветвей отменён после удаления Сущности. Новый итог и оценка числа забегов не утверждены; цены отдельных оставшихся узлов не менялись.', 'The former five-branch total is retired after removing Essence. No revised total or run-count estimate is approved; individual remaining node prices are unchanged.'),
    }
    for (sheet, ref), pair in replacements.items():
        put(book, sheet, ref, pair[0 if rus else 1])
    oldLore = book.getCells('HERO LORE').get('G17', '')
    put(book, 'HERO LORE', 'G17', re.sub(r'\bNoria+\b', 'Noria', oldLore.replace('«Нори»', '«Нория»').replace('"Nori"', '"Noria"').replace('and Nori ', 'and Noria ')))
    retired = retireNodes(book, rus)
    markPendingNodes(book, retired, rus)
    put(book, 'RETURN TREE', 'A366', 'Действующий дизайн не содержит Сущности. Узлы с отменёнными зависимостями помечены Pending redesign; прежние ID хранятся в RETIRED NODES. Это не миграция игрового сохранения и не генерация runtime-узлов.' if rus else 'The active design has no Essence branch. Nodes with retired prerequisites are marked Pending redesign; former IDs remain in RETIRED NODES. This is not a gameplay save migration or runtime-node regeneration.')
    for ref in ('B53', 'B54', 'B61'):
        old = book.getCells('PROTOTYPE NOTES').get(ref, '')
        prefix = 'Историческая реализация до переработки 2026-11-24; не текущий дизайн. ' if rus else 'Historical implementation before the 2026-11-24 revision; not the current design. '
        if not old.startswith(prefix):
            put(book, 'PROTOTYPE NOTES', ref, prefix + old)
    createSheet(book, 'DESIGN 2026-11-24', [
        ['Правило' if rus else 'Rule', 'Решение' if rus else 'Decision', 'Состояние' if rus else 'Status'],
        ['E', 'Способность по набору; не обязательное уклонение' if rus else 'Kit-defined ability; not a mandatory dodge', 'Approved design'],
        ['D-pad', 'Четыре активных артефакта; замены старых назначений не определены' if rus else 'Four active artifacts; replacement bindings for former actions are not assigned', 'Approved design'],
        ['Backpack', 'До самостоятельного выхода игрока; не фиксированные 3–5 секунд' if rus else 'Until the player chooses to exit; not a fixed 3–5 seconds', 'Approved design'],
        ['Artifact pickup', 'Без разового эффекта непосредственно при подборе; числовые бонусы разрешены' if rus else 'No one-off effect immediately on pickup; numerical bonuses allowed', 'Approved design'],
        ['Chests', 'Только артефакты; не валюта и не рецепты' if rus else 'Artifacts only; no currency or recipes', 'Approved design'],
        ['Currency', 'Убийство врагов или продажа артефактов торговцу' if rus else 'Enemy kills or artifact sales to merchants', 'Approved design'],
        ['Recipes', 'Очень редко лежат на локации или продаются у торговца. Не из врагов и сундуков; точная вероятность не задана.' if rus else 'Very rare loose location items or merchant offers. Not from enemies or chests; no exact probability assigned.', 'Approved design'],
        ['Shop', 'Общие товары. Оплата → предмет на земле → любой союзник подбирает.' if rus else 'Shared stock. Payment → item on ground → any teammate picks it up.', 'Approved design'],
        ['Essence', 'Ветвь удалена. ID в RETIRED NODES не переиспользуются.' if rus else 'Branch removed. IDs in RETIRED NODES are not reused.', 'Approved design'],
        ['Sale prices', 'Не заданы; не вычислять из цены покупки без отдельного правила' if rus else 'Not assigned; do not infer from purchase price without a rule', 'Not specified'],
        ['Legacy kits', 'Старые расходы Решимости, Фокуса и иных ресурсов в описаниях прежних наборов — не новые цены Пульса; конверсия не задана.' if rus else 'Former Resolve, Focus and other costs in legacy kit descriptions are not new Pulse costs; no conversion is assigned.', 'Pending redesign'],
    ])
    retireNames = 'RETIRED NODES; DESIGN 2026-11-24'
    readme = book.getCells('README').get('B4', '')
    if 'RETIRED NODES' not in readme:
        put(book, 'README', 'B4', readme + '; ' + retireNames)
    return retired


def controlBook(book, rus):
    """Store the owner's exact stun numbers once, separately from tier effects."""
    book.add_row('EFFECTS', ['Оглушение' if rus else 'Stun', 'Контроль от шкалы блокирования' if rus else 'Control from blocking gauge', 'Остановка, анимация, повышенный урон; числа на листе CONTROL' if rus else 'Stops movement, plays animation, increases incoming damage; values in CONTROL', 'Боссы и хранители невосприимчивы' if rus else 'Bosses and Guardians are immune', 'По заполнению шкалы' if rus else 'On gauge fill', 'Анимация оглушения' if rus else 'Stun animation', 'Не использует тиры 0–300' if rus else 'Does not use 0–300 tiers', 'Остановка на месте' if rus else 'Stops in place'])
    put(book, 'RULES', 'B2', 'У семи эффектов с тирами есть накопление 0–300. Оглушение отдельно вызывается шкалой блокирования, без этих тиров.' if rus else 'The seven tiered effects use 0–300 buildup. Stun is triggered separately by the blocking gauge, without these tiers.')
    put(book, 'RULES', 'B10', 'Оглушение никогда не применяется к боссам и хранителям. Прочие ослабленные контроли и DoT не отменяют этот иммунитет.' if rus else 'Stun never applies to bosses or Guardians. Other reduced controls and DoT do not override this immunity.')
    put(book, 'SUMMARY', 'C2', 'Семь эффектов с тирами и отдельное Оглушение от шкалы блокирования.' if rus else 'Seven tiered effects plus separate Stun from the blocking gauge.')
    createSheet(book, 'CONTROL', [
        ['Параметр' if rus else 'Parameter', 'Значение' if rus else 'Value', 'Единица / Unit', 'Пояснение' if rus else 'Notes'],
        ['StunHeroDuration', 2, 's', 'Длительность для героя' if rus else 'Hero duration'],
        ['StunEnemyDuration', 3, 's', 'Длительность для врага' if rus else 'Enemy duration'],
        ['StunIncomingDamageBonus', 50, '%', 'Все источники урона, включая эффекты' if rus else 'Every damage source, including effects'],
        ['BossStunImmune', 1, 'boolean', 'Боссы невосприимчивы' if rus else 'Bosses are immune'],
        ['GuardianStunImmune', 1, 'boolean', 'Хранители невосприимчивы' if rus else 'Guardians are immune'],
        ['BlockingGauge', 'External impacts', '', 'Защита влияет на шкалу. Удары, выстрелы, колья, шипы, взрывы, интерактивные предметы, точки интереса и иные внешние воздействия заполняют её.' if rus else 'Defense influences the gauge. Hits, shots, stakes, spikes, explosions, interactive objects, points of interest and other external impacts fill it.'],
        ['StunPresentation', 'Stop + animation', '', 'Цель останавливается на месте и проигрывает анимацию оглушения.' if rus else 'The target stops in place and plays a stun animation.'],
        ['BlockingFormula', 'Not specified', '', 'Формула защиты, порог, восстановление и сброс шкалы не назначены.' if rus else 'Defense formula, threshold, recovery and gauge reset are not assigned.'],
    ])
    extendRange(book, 'EFFECTS', 'autoFilter', 9)


def registerBook(book, rus):
    """Synchronize names/types by stable register IDs; add Stun's next free ID."""
    for ref, code in book.getCells('CHARACTER').items():
        if re.fullmatch(r'A\d+', ref) and code.startswith('CHARACTER_'):
            put(book, 'CHARACTER', 'D' + ref[1:], 'Пульс' if rus else 'Pulse')
    for ref, pair in {
        'B45': ('Муста', 'Musta'), 'C45': ('Посох', 'Staff'),
        'F45': ('Посох Зарта: ближний бой и выстрелы аномалиями с зарядами', 'Zart staff: melee combat and charged anomaly shots'),
        'B46': ('Нория', 'Noria'), 'C46': ('Артефактный рюкзак', 'Artifact backpack'),
        'F46': ('Хранение и обмен артефактов; предметы внутри не действуют', 'Artifact storage and swapping; stored items have no effect'),
    }.items():
        put(book, 'WEAPON', ref, pair[0 if rus else 1])
    if not book.find_text('NEGATIVE EFFECTS', 'NEGATIVEEFFECT_130008'):
        book.add_row('NEGATIVE EFFECTS', ['NEGATIVEEFFECT_130008', 'Оглушение' if rus else 'Stun', 'Шкала блокирования' if rus else 'Blocking gauge', 'Правила GDD 14.9; значения Afterform_NegativeEffectsAndInteraction, CONTROL; иммунитет боссов и хранителей' if rus else 'Rules GDD 14.9; values Afterform_NegativeEffectsAndInteraction, CONTROL; bosses and Guardians immune', 'Approved design'])
    extendRange(book, 'NEGATIVE EFFECTS', 'autoFilter', 9)


def glossaryBook(book, retired):
    """Keep historical node IDs but do not advertise them as active designs."""
    cells = book.getCells('GLOSSARY')
    for ref, category in cells.items():
        if re.fullmatch(r'A\d+', ref) and category == 'Ресурс / Resource':
            put(book, 'GLOSSARY', 'C' + ref[1:], 'Pulse')
            put(book, 'GLOSSARY', 'D' + ref[1:], 'Пульс')
    for ref, value in {'C153': 'Musta', 'D153': 'Муста', 'C154': 'Noria', 'D154': 'Нория'}.items():
        put(book, 'GLOSSARY', ref, value)
    for ref, code in cells.items():
        if re.fullmatch(r'B\d+', ref) and code in retired:
            row = ref[1:]
            put(book, 'GLOSSARY', 'A' + row, 'Архивный узел / Retired node')
            put(book, 'GLOSSARY', 'E' + row, 'Удалён из действующего дизайна; ID не переиспользуется / Retired from active design; ID not reused')
    if not book.find_text('GLOSSARY', 'NEGATIVEEFFECT_130008'):
        book.add_row('GLOSSARY', ['Негативный эффект / Negative effect', 'NEGATIVEEFFECT_130008', 'Stun', 'Оглушение', 'Blocking gauge; GDD 14.9; values CONTROL'])


def main():
    """Apply the confirmed decisions to both workbook languages and glossary."""
    retired = set()
    manifest = {}
    for language in ('Rus', 'Eng'):
        rus = language == 'Rus'
        for stem in ('GameData', 'NegativeEffectsAndInteraction', 'ContentRegisterId', 'ProjectTracker'):
            path = documents / language / 'Excel' / f'Afterform_{stem}_{language}.xlsx'
            book = Workbook(path)
            if stem == 'GameData':
                retired |= gameData(book, rus)
            elif stem == 'NegativeEffectsAndInteraction':
                controlBook(book, rus)
            elif stem == 'ContentRegisterId':
                registerBook(book, rus)
            else:
                decision = ('Уточнения дизайна 2026-11-24: E — способность; рюкзак Зарта до выхода; крестовина — активные артефакты; запрещены разовые эффекты при подборе; шкала блокирования и Оглушение (числа CONTROL); ручной присед; рывок без неуязвимости по умолчанию; сундуки только с артефактами; валюта за врагов/продажу; рецепты очень редко на земле/у торговца; покупка выпадает на землю для любого союзника; Сущность удалена; Зарт синхронизирован. ID удалённых узлов сохранены, замены не выдуманы.' if rus else 'Design clarifications 2026-11-24: E is an ability; Zart backpack until exit; D-pad for active artifacts; no one-off pickup effects; blocking gauge and Stun (values CONTROL); manual crouch; no default dash invulnerability; artifact-only chests; currency from kills/sales; very rare loose/merchant recipes; purchase drops an item for any teammate; Essence removed; Zart synchronized. Retired node IDs retained; replacements not invented.')
                book.add_row('DECISIONS', ['2026-11-24', decision, 'Утверждено владельцем' if rus else 'Owner-approved'])
                last = max(int(re.search(r'\d+', k)[0]) for k in book.getCells('DECISIONS'))
                extendRange(book, 'DECISIONS', 'autoFilter', last)
            book.save()
            manifest[str(path.relative_to(documents))] = book.changes
    path = documents / 'Afterform_Glossary.xlsx'
    book = Workbook(path)
    glossaryBook(book, retired)
    book.save()
    manifest[path.name] = book.changes
    output = Path('Temporary/OwnerDecisionWorkbookChanges.json')
    output.write_text(json.dumps(manifest, ensure_ascii=False, indent=2), encoding='utf-8')
    print('Retired node IDs:', len(retired))
    print('Changed books:', sum(bool(items) for items in manifest.values()))
    print('Manifest:', output)


if __name__ == '__main__':
    main()
