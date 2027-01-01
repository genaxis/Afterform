"""Apply owner decisions to bilingual GDD; gameplay implementation is untouched.

The 2026-11-24 decisions supersede the conflicting design text, not historical
implementation descriptions. Section numbers and existing link targets remain.
"""
import re
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from ProjectPaths import OBSIDIAN_VAULT

vault = Path(OBSIDIAN_VAULT)


def replaceSection(text, number, body):
    """Replace a section body while preserving its existing numbered heading."""
    pattern = r'(^## ' + re.escape(number) + r' [^\n]+\n).*?(?=^## |^---\s*$|\Z)'
    result, count = re.subn(pattern, lambda match: match[1] + '\n' + body.strip() + '\n\n', text, count=1, flags=re.M | re.S)
    if count != 1:
        raise ValueError('Missing section ' + number)
    return result


def editChapter(language, number, transform):
    """Edit the unique chapter with an explicit language-specific transform."""
    paths = list((vault / language / 'GDD').glob(f'{number:03d}-*.md'))
    if len(paths) != 1:
        raise ValueError((language, number, paths))
    path = paths[0]
    text = path.read_text(encoding='utf-8-sig')
    result = transform(text, language == 'Rus')
    if result != text:
        path.write_text(result, encoding='utf-8', newline='\n')
        print(path.relative_to(vault))


def heroes(text, rus):
    """Document E as an ability slot, preserve kit-specific Awakening keys."""
    text = text.replace('Каждый герой имеет три активные способности на клавишах Q, X, C (или верх, право, низ крестовины геймпада). У каждой способности своя перезарядка.',
        'Клавиши способностей определяются набором героя. E — клавиша способности, а не обязательного уклонения: на ней может быть уклонение или другое действие, например восполнение зарядов Зарта. У каждой способности своя перезарядка. Крестовина геймпада закреплена за четырьмя активными артефактами, а не способностями. Клавиша Пробуждения указывается в наборе; в текущем описании Зарта это R.')
    text = text.replace('Each hero has three active abilities on Q, X and C (or D-pad up, right and down on a gamepad). Each ability has its own cooldown.',
        "Ability keys are defined by the hero's kit. E is an ability key, not a mandatory dodge: it may trigger a dodge or another action, such as Zart's charge replenishment. Each ability has its own cooldown. The gamepad D-pad is reserved for the four active artifacts, not abilities. The Awakening key is specified by the kit; Zart's current description uses R.")
    text = text.replace('| Зарт | смотритель аномалий, стабилизация, рюкзак | печати защиты, рюкзак хранилище, команда |', '| Зарт | смотритель аномалий, поддержка, лечение | выстрелы аномалиями, лечащие аномалии, артефактный рюкзак |')
    text = text.replace('| Zart | anomaly caretaker, stabilization, backpack | protective seals, storage backpack, teamwork |', '| Zart | anomaly caretaker, support, healing | anomaly shots, healing anomalies, artifact backpack |')
    text = text.replace('изменения валют и состава ветвей требуют согласования, а не отдельной цены в каждой главе.', 'ветвь «Сущность» удалена. Новая полная стоимость не назначается без расчёта оставшихся узлов.')
    text = text.replace('currency and branch changes require agreement, not a separate price table in every chapter.', 'the Essence branch is removed. No new full-tree cost is assigned without calculating the remaining nodes.')
    return text


def combat(text, rus):
    """Replace the obsolete combat rules with the owner's explicit decisions."""
    text = re.sub(r'\*\*(?:Пример для Зарта|Example for Zart):\*\*\n.*?(?=^## 14\.5)', '', text, flags=re.M | re.S)
    if rus:
        text = text.replace('| Три активные способности (Q, X, C) |', '| Способности героя (клавиши по набору) |')
        text = text.replace('| Уклонение или манёвр (E) | на клавише способности, собственное уклонение героя |', '| Способность на E | определяется набором героя; может быть уклонением, но E не закреплена за уклонением |')
        text = text.replace('| Ульта, Пробуждение (Z) |', '| Ульта, Пробуждение (клавиша по набору) |')
        text = text.replace('Рывок не даёт неуязвимости.', 'Рывок по умолчанию не даёт неуязвимости; сама награда Пульсом её не предоставляет.')
        text = text.replace('Рывок сквозь неблокируемый удар в последний момент → +1 деление.', 'Успешный рывок, позволяющий избежать неблокируемого удара в последний момент → +1 деление. Неуязвимость по умолчанию не предоставляется; попадание не считается успешным избеганием атаки.')
        text = text.replace('- Автоматически срабатывает при обнаружении высокого размаха врага (игрок видит телеграф и может выбрать присед или прыжок).', '- Выполняется только вручную: игрок сам выбирает момент приседа. Телеграф не запускает присед автоматически.')
        text = re.sub(r'^E — своё уклонение героя,.*?Вертикаль служит и бою\.', 'E — клавиша способности по набору героя. Уклонение может быть этой способностью, но не является обязательным назначением E. У Зарта на E — восполнение зарядов, а не прежний Скачок. Общий рывок на Shift отделён от способности на E. Шаг включается отдельно. Герой забирается на препятствия и перемахивает тонкие кнопкой прыжка; вертикаль служит и бою.', text, flags=re.M)
        text = text.replace('нельзя восстанавливать здоровье артефактами', 'артефакты не дают разового восстановления непосредственно при подборе')
        text = replaceSection(text, '14.9', '''У всех участников боя есть шкала блокирования, на которую влияет количество защиты. Шкала заполняется от внешних воздействий: ударов, выстрелов, ловушек (кольев, шипов, взрывов), интерактивных предметов, точек интереса и других источников. Это заполнение, а не расход личного ресурса героя.

При полном заполнении накладывается негативный эффект «Оглушение»: цель останавливается на месте, проигрывает анимацию оглушения и получает повышенный входящий урон от всех источников, включая эффекты. Длительности и множитель заданы в `Afterform_NegativeEffectsAndInteraction`, лист CONTROL.

Боссы и хранители невосприимчивы к Оглушению. Решение механики босса может открыть предусмотренное фазой окно уязвимости, но это не наложение Оглушения. Формула зависимости заполнения от защиты, порог и восстановление шкалы этим решением не задаются.''')
        text = text.replace('Семь эффектов: Отравление, Горение, Заморозка, Кровотечение, Шок, Ослабление, Искажение. Три тира', 'Семь эффектов с накоплением: Отравление, Горение, Заморозка, Кровотечение, Шок, Ослабление, Искажение. Отдельный негативный эффект «Оглушение» вызывается заполнением шкалы блокирования по 14.9; к нему не применяется трёхтирная шкала этих семи эффектов. Три тира')
        text = text.replace('контроль на боссах ослаблен,', 'Оглушение не действует на боссов и хранителей, другие виды контроля описываются отдельно,')
        text = replaceSection(text, '14.19', 'Числовые бонусы артефактов разрешены, в том числе к максимальному здоровью и восстановлению. Запрещён разовый эффект непосредственно при подборе артефакта, например мгновенное лечение или снятие негативных эффектов в момент подбора. Подбор добавляет предмет; его дальнейшая работа определяется активным или пассивным эффектом. Проклятия дают силу за риск. Правила предметов — в главе 19.')
        text = text.replace('Никаких чисто числовых артефактов.', 'Никаких разовых эффектов артефакта непосредственно при подборе.').replace('Никакого артефакта, восстанавливающего здоровье.', 'Подбор артефакта не должен сам по себе лечить или очищать эффекты.')
    else:
        text = text.replace('| Three active abilities (Q, X, C) |', '| Hero abilities (kit-defined keys) |')
        text = text.replace("| Dodge or maneuver (E) | on the ability key; the hero's own dodge |", '| Ability on E | defined by the kit; may be a dodge, but E is not reserved for dodging |')
        text = text.replace('| Ultimate, Awakening (Z) |', '| Ultimate, Awakening (kit-defined key) |')
        text = text.replace('The dash grants no invulnerability.', 'The dash grants no invulnerability by default; earning Pulse does not grant it either.')
        text = text.replace('Dashing through an unblockable attack at the last moment → +1 segment.', 'Successfully dashing to avoid an unblockable attack at the last moment → +1 segment. No invulnerability is granted by default; being hit is not a successful avoidance.')
        text = text.replace("- Activates automatically when an enemy's high sweep is detected (the player sees the telegraph and may choose to crouch or jump).", '- Activated manually only: the player chooses when to crouch. A telegraph never triggers crouching automatically.')
        text = re.sub(r"^E is the hero's own dodge,.*?Verticality serves combat as well\.", "E is a kit-defined ability key. The ability may be a dodge, but dodging is not E's mandatory function. Zart uses E to replenish charges, not for the former Blink. The shared dash on Shift is separate from the E ability. Walking is toggled separately. The jump button climbs obstacles and vaults thin ones; verticality also serves combat.", text, flags=re.M)
        text = text.replace('artifacts may not restore health', 'artifacts do not provide one-off healing immediately on pickup')
        text = replaceSection(text, '14.9', '''All combat participants have a blocking gauge influenced by their amount of defense. External impacts fill it: melee hits, shots, traps (stakes, spikes, explosions), interactive objects, points of interest and other sources. This is gauge buildup, not spending a personal hero resource.

A full gauge applies the Stun negative effect: the target stops in place, plays a stun animation and takes increased incoming damage from every source, including effects. Durations and the multiplier are defined in `Afterform_NegativeEffectsAndInteraction`, sheet CONTROL.

Bosses and Guardians are immune to Stun. Solving a boss mechanic may open a phase-defined vulnerability window, but that is not applying Stun. This decision does not define the defense-to-buildup formula, threshold or gauge recovery.''')
        text = text.replace('Seven effects: Poison, Burning, Freezing, Bleeding, Shock, Weakening and Distortion. Three tiers', 'Seven buildup effects: Poison, Burning, Freezing, Bleeding, Shock, Weakening and Distortion. Stun is a separate negative effect triggered by filling the blocking gauge under 14.9; the three-tier scale of those seven effects does not apply to it. Three tiers')
        text = text.replace('crowd control is reduced against bosses,', 'Stun cannot affect bosses or Guardians, other control types are specified separately,')
        text = replaceSection(text, '14.19', 'Numerical artifact bonuses are allowed, including maximum health and recovery bonuses. A one-off effect immediately on pickup is prohibited, such as instantly healing or removing negative effects when the artifact is collected. Pickup adds the item; subsequent behavior is defined by its active or passive effect. Curses offer power at a price. Item rules are in chapter 19.')
        text = text.replace('No purely numerical artifacts.', 'No one-off artifact effects immediately on pickup.').replace('No artifact that restores health.', 'Artifact pickup must not itself heal or cleanse effects.')
    return text


def economy(text, rus):
    """Synchronize backpack duration, rewards, recipes and shared purchases."""
    if rus:
        start = text.index('**Числовые артефакты разрешены:**') if '**Числовые артефакты разрешены:**' in text else text.index('**Числовые бонусы разрешены:**')
        end = text.index('## 19.3', start)
        text = text[:start] + '**Числовые бонусы разрешены:** например, к максимальному здоровью и восстановлению. Запрещены разовые эффекты непосредственно в момент подбора: артефакт не является мгновенной аптечкой или очищением при получении. Это не запрещает активные и пассивные эффекты уже полученного предмета.\n\n' + text[end:]
        text = text.replace('страница книги, найденная в разных местах измерения (сундуки, точки интереса, события, редко с элитных врагов).', 'страница книги, которую очень редко можно найти лежащей на локации или очень редко купить у торговца. Рецепты не выпадают из сундуков и врагов. Точная вероятность не назначена.')
        text = text.replace('роется в нём 3–5 с (игрок выбирает предмет)', 'роется в нём, пока игрок сам не выйдет (игрок выбирает предмет)')
        text = text.replace('**Назначение:** случайные награды (артефакты, валюта, рецепты).', '**Назначение:** только артефакты. Валюта и рецепты из сундука не выдаются.')
        text = re.sub(r'2\. Сундук открывается, появляется случайная награда:\n.*?(?=\n\*\*Шанс появления:)', '2. Сундук открывается и выдаёт артефакт. Получение артефакта гарантировано; редкость определяется таблицей наград.\n', text, flags=re.S)
        text = text.replace('враги, элитные враги, боссы, сундуки, точки интереса |', 'убийство врагов, включая элиту и боссов; продажа артефактов торговцу |')
        text = text.replace('**Артефакты видны всем:** в магазине, на земле, игроки видят артефакты друг друга. Предмет исчезает с земли и из магазина, когда его кто-то поднял.', '**Товары видны всем одинаково.** Покупка убирает товар из общего ассортимента и создаёт предмет на земле. Только последующий подбор убирает предмет с земли; покупатель и подобравший игрок могут быть разными.')
        text = replaceSection(text, '19.12', '''Все игроки видят один и тот же ассортимент. Покупка и подбор — разные действия:

1. Игрок оплачивает общий товар у торговца.
2. Оплаченный товар выпадает на землю и больше не доступен для повторной покупки в этом предложении.
3. Любой игрок команды может подобрать выпавший предмет: как покупатель, так и союзник.
4. При подборе предмет исчезает с земли и попадает к подобравшему; покупка не помещает его автоматически в инвентарь плательщика.

Свободные награды за цели не меняются этим правилом магазина. Печати и Фрагменты кристаллов относятся ко всей команде. Передача через рюкзак Зарта описана в 19.6.''')
        text = text.replace('- Никаких артефактов, которые восстанавливают здоровье в численном формате (оно и так само восстанавливается).\n- Никаких артефактов, которые очищают от дебафов (они и так сами спадают, кроме постоянных).', '- Никакого разового лечения, очищения или другого разового эффекта непосредственно при подборе артефакта. Числовые бонусы и последующая работа активных и пассивных предметов этим не запрещаются.')
        insert = 'Валюта получается убийством врагов или продажей артефактов торговцу, а не из сундуков, за подбор рецептов или как отдельная выдача за точки интереса. Прогресс финала и постоянные сюжетные отметки не приравниваются к выплате валюты. Цены продажи и точные вероятности редких рецептов требуют отдельных значений в Excel.\n\n'
        text = text.replace('## 19.8 Валюты\n\n', '## 19.8 Валюты\n\n' + insert) if insert not in text else text
        offer = '**Продажа и редкие рецепты:** торговец принимает артефакты за валюту. Очень редко у него может продаваться рецепт; это не гарантированная полка. Рецепт нельзя получить из врага или сундука.\n\n'
        text = text.replace('## 19.10 Основные источники артефактов', offer + '## 19.10 Основные источники артефактов') if offer not in text else text
    else:
        start = text.index('**Numerical artifacts are allowed:**') if '**Numerical artifacts are allowed:**' in text else text.index('**Numerical bonuses are allowed**')
        end = text.index('## 19.3', start)
        text = text[:start] + '**Numerical bonuses are allowed**, for example to maximum health and recovery. One-off effects immediately on pickup are prohibited: an artifact is not an instant healing or cleansing pickup. This does not prohibit active and passive effects of an item already acquired.\n\n' + text[end:]
        text = text.replace('a book page found in various places within a dimension (chests, points of interest, events, and rarely from elite enemies).', 'a book page found very rarely as an item lying in a location, or offered very rarely for sale by a merchant. Recipes never drop from chests or enemies. No exact probability is assigned.')
        text = text.replace('rummages through it for 3–5 s (the player chooses an item)', 'rummages through it until the player chooses to exit (the player selects an item)')
        text = text.replace('**Purpose:** random rewards (artifacts, currency, recipes).', '**Purpose:** artifacts only. A chest provides neither currency nor recipes.')
        text = re.sub(r'2\. The chest opens and a random reward appears:\n.*?(?=\n\*\*Spawn chance:)', '2. The chest opens and provides an artifact. An artifact is guaranteed; its rarity follows the reward table.\n', text, flags=re.S)
        text = text.replace('enemies, elite enemies, bosses, chests, points of interest |', 'killing enemies, including elites and bosses; selling artifacts to a merchant |')
        text = text.replace("**Artifacts are visible to everyone:** in shops and on the ground, players see each other's artifacts. An item disappears from the ground and from the shop when someone picks it up.", '**Everyone sees the same shop goods.** Purchase removes the offer from the shared stock and creates the item on the ground. Only subsequent pickup removes it from the ground; the buyer and the player collecting it may differ.')
        text = replaceSection(text, '19.12', '''All players see the same stock. Purchase and pickup are separate actions:

1. A player pays the merchant for a shared item.
2. The purchased item drops on the ground and that offer is no longer available for another purchase.
3. Any teammate may collect it: the buyer or another player.
4. Pickup removes the item from the ground and gives it to the collector; payment does not automatically put it in the buyer's inventory.

This shop rule does not change free objective rewards. Seals and Crystal Fragments belong to the team. Transfers through Zart's backpack are described in 19.6.''')
        text = text.replace('- No artifacts that restore a numerical amount of health (it already recovers automatically).\n- No artifacts that cleanse debuffs (they already expire on their own, except permanent ones).', '- No one-off healing, cleansing or other one-off effect immediately on artifact pickup. This does not prohibit numerical bonuses or subsequent active and passive item behavior.')
        insert = 'Currency comes from killing enemies or selling artifacts to a merchant, not from chests, collecting recipes or a separate point-of-interest payout. Finale progression and permanent story flags are not currency payouts. Sale prices and exact rare-recipe probabilities require separate Excel values.\n\n'
        text = text.replace('## 19.8 Currencies\n\n', '## 19.8 Currencies\n\n' + insert) if insert not in text else text
        offer = '**Sales and rare recipes:** merchants buy artifacts for currency. A recipe may be offered for sale very rarely; it is not a guaranteed shelf. Recipes cannot drop from enemies or chests.\n\n'
        text = text.replace('## 19.10 Primary Artifact Sources', offer + '## 19.10 Primary Artifact Sources') if offer not in text else text
    return text


def tree(text, rus):
    """Remove Essence from the design, without inventing replacement nodes."""
    text = text.replace('| Сущность | личный ресурс и его правила |\n', '').replace('| Essence | personal resource and its rules |\n', '')
    text = text.replace('Состав ветвей и валют при переходе к Пульсу требует согласования с главами 12 и 19;', 'Ветвь «Сущность» удалена: личных ресурсов героев нет, используется общий Пульс. Её узлы выведены из действующего дизайна с сохранением идентификаторов для истории;')
    text = text.replace('Branches and currencies for the Pulse transition require agreement with chapters 12 and 19;', 'The Essence branch is removed: heroes have no personal resources and use the shared Pulse. Its nodes are retired from the active design, retaining IDs for history;')
    text = text.replace('Существующие узлы Зарта в Excel относятся к прежнему прототипу и требуют отдельного согласования с новым набором; новые эффекты узлов здесь не назначаются.', 'Узлы Зарта, эффекты которых опирались на прежние печати и Стабильность, выведены из действующего дизайна. Их ID сохранены; новые эффекты узлов не выдумываются. Рюкзак является основой нового набора, а не прежняя Печать Из Рюкзака.')
    text = text.replace('Existing Zart nodes in Excel belong to the earlier prototype and require separate reconciliation with the revised kit; no new node effects are assigned here.', 'Zart nodes based on the former seals and Stability are retired from the active design. Their IDs are retained; replacement effects are not invented. The backpack, not the former Pack-Borne Seal, is the basis of the revised kit.')
    text = text.replace('Прототип: узлы текущего героя', 'Историческая реализация до перехода на Пульс (не новый дизайн): узлы текущего героя').replace('Prototype: the nodes of the current hero', 'Historical implementation before the Pulse transition (not the revised design): the nodes of the current hero')
    return text


def controls(text, rus):
    """Reserve the D-pad for artifacts; do not invent a new ability layout."""
    text = text.replace('| E | своё уклонение героя (кувырок, сальто, скачок...) |', '| E | способность по набору героя; может быть уклонением, но не обязана им быть |')
    text = text.replace("| E | the hero's own dodge (a roll, a flip, a blink...) |", '| E | kit-defined ability; may be a dodge, but need not be |')
    text = text.replace('| Крестовина | вверх пинг, остальные направления быстрые команды |', '| Крестовина | четыре активных артефакта, по одному на направление |')
    text = text.replace('| D-pad | up is ping, other directions are quick commands |', '| D-pad | four active artifacts, one per direction |')
    text = text.replace('Прототип (2026-11-07, раскладка Xbox):', 'Историческая раскладка Xbox от 2026-11-07, до решения об артефактах (не актуальная спецификация крестовины):')
    text = text.replace('Prototype (2026-11-07, Xbox layout):', 'Historical Xbox layout from 2026-11-07, before the artifact decision (not the current D-pad specification):')
    message = ('\nКрестовина не дублирует способности, пинг и быстрые команды. Замена их прежних назначений ещё не задана; новая комбинация кнопок здесь не назначается.\n' if rus else '\nThe D-pad does not duplicate abilities, ping or quick commands. Replacement bindings for former D-pad actions are not specified; no new button combination is assigned here.\n')
    if message not in text:
        text = text.replace('## 21.17', message + '\n## 21.17')
    return text


def artifacts(text, rus):
    """Make the cross-chapter pickup rule unambiguous."""
    addition = ('\nЧисловые бонусы разрешены. Запрещён именно разовый эффект непосредственно при подборе предмета, а не числовой активный или пассивный эффект уже полученного артефакта. Сундуки дают только артефакты; источники валюты, рецептов и порядок покупки с последующим подбором заданы в главе 19.\n' if rus else '\nNumerical bonuses are allowed. The prohibition concerns a one-off effect immediately on pickup, not a numerical active or passive effect of an artifact already acquired. Chests provide artifacts only; currency and recipe sources and the purchase-then-pickup sequence are defined in chapter 19.\n')
    if addition not in text:
        text = text.replace('## 16.2', addition + '\n## 16.2')
    return text


def finishNotes():
    """Resolve audit items and record the new design separately from runtime."""
    for language in ('Rus', 'Eng'):
        rus = language == 'Rus'
        directory = vault / language
        marker = '## Решения владельца от 2026-11-24' if rus else '## Owner decisions dated 2026-11-24'
        context = directory / f'Context-{language}.md'
        text = context.read_text(encoding='utf-8')
        if marker not in text:
            text += ('\n## Решения владельца от 2026-11-24\n\nПроектный замысел в GDD и Excel обновлён по двенадцати уточнениям. E — способность по набору; крестовина — четыре активных артефакта; рюкзак Зарта открыт до выхода игрока; присед ручной; рывок без неуязвимости по умолчанию; сундуки только с артефактами; валюта за убийство врагов или продажу артефактов; рецепты очень редко лежат на локации или продаются; купленный товар сначала появляется на земле и может быть подобран союзником. Ветвь «Сущность» удалена из действующего дизайна. Значения Оглушения — `Afterform_NegativeEffectsAndInteraction`, CONTROL.\n\nЭто не изменение реализации: C++ и игровые ассеты этим проходом не обновлялись. Старые узлы и личные ресурсы в описаниях реализации относятся к прежнему прототипу. В Excel ID отменённых узлов сохраняются в RETIRED NODES; зависимости без утверждённой замены помечены Pending redesign. `MakeReturnTree.py --check` проверяет только готовую часть дизайна, ничего не записывая в runtime.\n' if rus else
                     '\n## Owner decisions dated 2026-11-24\n\nThe GDD and Excel design were updated with twelve clarifications. E is a kit-defined ability; the D-pad controls four active artifacts; Zart backpack stays open until exit; crouch is manual; dash grants no default invulnerability; chests contain artifacts only; currency comes from enemy kills or artifact sales; recipes are very rare loose items or merchant offers; purchased goods first appear on the ground and may be collected by an ally. The Essence branch is removed from active design. Stun values are in `Afterform_NegativeEffectsAndInteraction`, CONTROL.\n\nThis is not an implementation change: C++ and gameplay assets were not updated in this pass. Old nodes and personal resources in implementation descriptions belong to the former prototype. Excel retains retired IDs in RETIRED NODES; dependencies without approved replacements are Pending redesign. `MakeReturnTree.py --check` validates only ready designs, without writing runtime files.\n')
            context.write_text(text, encoding='utf-8', newline='\n')
        for number in (2, 21):
            path = next((directory / 'GDD').glob(f'{number:03d}-*.md'))
            text = path.read_text(encoding='utf-8')
            text = text.replace('RPG-прогрессия: личные ресурсы,', 'RPG-прогрессия: общий Пульс,').replace('RPG progression: personal resources,', 'RPG progression: shared Pulse,')
            text = text.replace('Здоровье, личный ресурс, заряд ульты,', 'Здоровье, общий Пульс, шкала блокирования, заряд ульты,').replace('Health, personal resource, ultimate charge,', 'Health, shared Pulse, blocking gauge, ultimate charge,')
            text = text.replace('полоса личного ресурса', 'полоса общего Пульса').replace('the personal resource strip', 'the shared Pulse strip')
            if number == 21 and '| 1–4 |' not in text:
                text = text.replace('| Esc |', ('| 1–4 | четыре активных артефакта |\n' if rus else '| 1–4 | four active artifacts |\n') + '| Esc |', 1)
            path.write_text(text, encoding='utf-8', newline='\n')
        path = next((directory / 'GDD').glob('014-*.md'))
        text = path.read_text(encoding='utf-8')
        text = text.replace('## 14.9 Стойка, пошатывание и оглушение', '## 14.9 Шкала блокирования и Оглушение').replace('## 14.9 Posture, Stagger and Stun', '## 14.9 Blocking Gauge and Stun')
        text = text.replace('бьёт по стойке, раскрывает цель', 'заполняет шкалу блокирования цели').replace('damages posture, opens the target', 'fills the target blocking gauge')
        text = text.replace('бьёт по стойке (1,5x)', 'усиливает заполнение шкалы блокирования; коэффициент отдельно не утверждён').replace('hits posture (1.5×)', 'increases blocking-gauge buildup; no revised coefficient is assigned')
        path.write_text(text, encoding='utf-8', newline='\n')
        path = next((directory / 'GDD').glob('019-*.md'))
        text = path.read_text(encoding='utf-8')
        text = text.replace('Прогресс финала и постоянные сюжетные отметки не приравниваются к выплате валюты. ', '').replace('Finale progression and permanent story flags are not currency payouts. ', '')
        text = text.replace('| Печати Междумирья | мета | измерения, боссы, хранители |', '| Печати Междумирья | мета | убийство врагов по соответствующей таблице наград |').replace('| Interworld Seals | meta | dimensions, bosses, Guardians |', '| Interworld Seals | meta | enemy kills under the relevant reward table |')
        text = text.replace('| Фрагменты кристаллов | мета | финал, хранители |', '| Фрагменты кристаллов | мета | убийство финального противника и хранителей |').replace('| Crystal Fragments | meta | finale, Guardians |', '| Crystal Fragments | meta | finale-enemy and Guardian kills |')
        path.write_text(text, encoding='utf-8', newline='\n')
        report = directory / f'Documents-Audit-{language}.md'
        text = report.read_text(encoding='utf-8')
        oldHeading = '## Логика и баланс:' if rus else '## Logic and balance:'
        start = text.index(oldHeading) if oldHeading in text else text.index(marker)
        end = text.index('## Дизайн и реализация' if rus else '## Design and implementation', start)
        body = ('''## Решения владельца от 2026-11-24

Все двенадцать замечаний получили решения. Это принятый дизайн, а не подтверждение реализации.

| № | Зафиксированное решение |
|---|---|
| 1 | E — способность по набору; уклонение является возможным, а не обязательным её видом. Универсальная новая клавиша Пробуждения не назначена: применяется набор героя. |
| 2 | Пример Печати Из Рюкзака удалён. Артефактный рюкзак — актуальная способность Зарта. |
| 3 | Рюкзак открыт, пока игрок сам не выйдет; не фиксированные 3–5 секунд. |
| 4 | Крестовина — четыре активных артефакта. Замены прежних назначений пинга и быстрых действий не придуманы. |
| 5 | Запрещён разовый эффект непосредственно при подборе. Числовые бонусы полученного предмета разрешены. |
| 6 | Шкала блокирования заполняется внешними воздействиями и зависит от защиты. Полная шкала вызывает Оглушение. Длительности и бонус урона — в Excel CONTROL. Боссы и хранители невосприимчивы. |
| 7 | Присед ручной. |
| 8 | Рывок по умолчанию не даёт неуязвимости. |
| 9 | Сундуки дают только артефакты. Валюта — за врагов или продажу артефактов. Рецепты очень редко лежат на локации или продаются у торговца, не выпадают из врагов и сундуков. |
| 10 | Ассортимент общий. Оплата создаёт предмет на земле; подобрать его может покупатель или союзник. |
| 11 | Сущность удалена. Отменённые ID сохранены в RETIRED NODES, не переиспользуются. Зависимые узлы помечены Pending redesign, а не получили выдуманные условия. |
| 12 | Заголовки ресурсов, описание и оружие Зарта, реестр и глоссарий синхронизированы. Старые узлы Зарта выведены из текущего дизайна без выдуманных замен. |

Остаются не противоречия, а не заданные параметры: формула влияния защиты, порог/восстановление шкалы, цены продажи, точные вероятности редких рецептов и новые условия зависимых узлов. Старые стоимости личных ресурсов не конвертировались в Пульс по выдуманному курсу. Новая полная стоимость Древа и число забегов не утверждены.

''' if rus else '''## Owner decisions dated 2026-11-24

All twelve findings received decisions. This is approved design, not implementation confirmation.

| No. | Recorded decision |
|---|---|
| 1 | E is a kit-defined ability; a dodge is possible, not mandatory. No new universal Awakening key is assigned: use the hero kit. |
| 2 | The Pack-Borne Seal example is removed. Artifact Backpack is the current Zart ability. |
| 3 | Backpack stays open until the player exits, not a fixed 3–5 seconds. |
| 4 | D-pad controls four active artifacts. No replacement bindings for former ping/quick actions were invented. |
| 5 | One-off effects immediately on pickup are prohibited. Numerical bonuses of acquired items are allowed. |
| 6 | Defense influences a blocking gauge filled by external impacts. A full gauge triggers Stun. Durations and the damage bonus are in Excel CONTROL. Bosses and Guardians are immune. |
| 7 | Crouch is manual. |
| 8 | Dash grants no default invulnerability. |
| 9 | Chests contain artifacts only. Currency comes from kills or artifact sales. Recipes are very rare loose items or merchant offers, never enemy/chest drops. |
| 10 | Shared stock. Payment drops an item on the ground; the buyer or a teammate can collect it. |
| 11 | Essence is removed. Retired IDs remain in RETIRED NODES and are not reused. Dependent nodes are Pending redesign, without invented gates. |
| 12 | Resource headings, Zart descriptions and gear, register and glossary are synchronized. Former Zart nodes are retired without invented replacements. |

Remaining unspecified parameters are not unresolved contradictions: defense formula, gauge threshold/recovery, sale prices, exact rare-recipe probabilities and replacement prerequisites. Old personal-resource costs were not converted to Pulse using an invented rate. No revised full-tree total or run-count estimate is approved.

''')
        text = text[:start] + body + text[end:]
        report.write_text(text, encoding='utf-8', newline='\n')


def main():
    """Apply paired owner-approved design corrections without changing runtime."""
    for language in ('Rus', 'Eng'):
        for number, transform in ((12, heroes), (14, combat), (16, artifacts), (18, tree), (19, economy), (21, controls)):
            editChapter(language, number, transform)

    finishNotes()


if __name__ == '__main__':
    main()
