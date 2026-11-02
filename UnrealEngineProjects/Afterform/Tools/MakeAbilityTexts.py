# -*- coding: utf-8 -*-
"""Descriptions of the heroes' abilities for the Left Alt tooltips (run with: python -I -X utf8 Tools/MakeAbilityTexts.py).

Item 4 of 2026-11-02: every ability tells what it is for, with the words that carry its point marked:
  <k>key term</>  <d>damage</>  <p>protection, healing, a buff</>  <c>control: slow, stun, pull</>  <n>number or time</>
The marks are kept in both languages. Numbers follow Afterform_GameData, sheet HERO KITS (prototype values).

Writes Source/Afterform/Private/UI/ELAbilityTexts.inl (English, NSLOCTEXT "AfterformAbilities") and puts the Russian lines into
Tools/Localization/GameText_ru.json under "AfterformAbilities,<class>"; then run Tools/Localize.ps1.
The pixel font has no guillemets, long dash or ellipsis: write plain quotes and hyphens.
"""

import collections
import json
import os

TOOLS = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(TOOLS)
INL = os.path.join(PROJECT, r"Source\Afterform\Private\UI\ELAbilityTexts.inl")
RUSSIAN = os.path.join(TOOLS, r"Localization\GameText_ru.json")

# Class name (without the U prefix), English, Russian.
TEXTS = [
    # Shared movement.
    ("ELAbilityJump", "Jump. In the air press again for a <k>second jump</> (<n>1 stamina</>); during a dash it becomes a long <k>dash jump</>.",
     "Прыжок. В воздухе нажмите ещё раз для <k>второго прыжка</> (<n>1 выносливость</>); во время рывка это длинный <k>прыжок с рывка</>."),
    ("ELAbilityMantle", "Climb onto a crate or a ledge, or vault a fence, when one stands right in front.",
     "Забраться на ящик или уступ, перемахнуть через забор, если он прямо перед героем."),
    ("ELAbilityDash", "A quick <k>burst of speed</> where you steer, on the ground or in the air, for <n>1 stamina</>. No invulnerability: the hero's own dodge (E) escapes blows.",
     "Быстрый <k>рывок</> туда, куда вы ведёте героя, на земле или в воздухе, за <n>1 выносливость</>. Неуязвимости нет: от ударов спасает уклонение."),
    ("ELAbilitySlide", "From a run, <k>slide</> on low and keep the speed; a jump out of a slide carries it into the air.",
     "Из бега - <k>подкат</>: герой скользит низко и сохраняет скорость; прыжок из подката уносит её в воздух."),
    ("ELAbilityDodge", "A short dash during which <p>every blow misses</>. The answer to any attack you see coming.",
     "Короткий рывок, во время которого <p>все удары проходят мимо</>. Ответ на любую замеченную атаку."),
    # Every hero's own dodge (2026-11-02, the Risk of Rain 2 way).
    ("ELAbilityHansDodge", "Iron Roll: a heavy forward <k>combat roll</>; <p>every blow misses</> while it lasts.",
     "Железный кувырок: тяжёлый <k>боевой кувырок</> вперёд; пока он длится, <p>все удары проходят мимо</>."),
    ("ELAbilityGwilDodge", "Backflip: up and <k>back</>, away from where Gwil looks, the bow still on target; <p>untouchable</> in the air.",
     "Сальто назад: вверх и <k>назад</>, прочь от взгляда, лук смотрит на цель; в воздухе <p>неуязвим</>."),
    ("ELAbilityGarkDodge", "Grim Stride: a heavy stride ahead that <c>shoves common enemies aside</>; <p>every blow misses</>.",
     "Мрачный шаг: тяжёлый шаг вперёд, <c>расталкивающий обычных врагов</>; <p>все удары проходят мимо</>."),
    ("ELAbilityLancerDodge", "Pole Vault: a long <k>leap</> forward and up on the spear, over enemies and gaps; <p>untouchable</> in the air.",
     "Прыжок с шестом: длинный <k>прыжок</> вперёд и вверх на копье, над врагами и провалами; в воздухе <p>неуязвим</>."),
    ("ELAbilityNemoDodge", "Blink: Nemo is <k>gone</> and stands <n>18 m</> farther at once, through enemies, never through walls.",
     "Скачок: Немо <k>исчезает</> и сразу стоит на <n>18 м</> дальше, сквозь врагов, но не сквозь стены."),
    ("ELAbilityOkinDodge", "Toria Pull: the arm grips the ground ahead and <k>pulls</> Okin far; <p>every blow misses</>.",
     "Рывок Тории: рука цепляется за землю впереди и <k>тянет</> Окина далеко; <p>все удары проходят мимо</>."),
    ("ELAbilityRiceDodge", "Jet Burst: the jetpack throws Rice <n>23 m</>, on the ground or <k>in the air</>; <p>untouchable</> while it fires.",
     "Реактивный рывок: ранец бросает Райса на <n>23 м</>, по земле или <k>в воздухе</>; пока он горит, Райс <p>неуязвим</>."),
    ("ELAbilityUmasDodge", "Tactical Roll: a low <k>roll</> to the side, the rifle kept close; <p>every blow misses</>.",
     "Тактический перекат: низкий <k>перекат</> в сторону, винтовка у груди; <p>все удары проходят мимо</>."),
    ("ELAbilityCallistoDodge", "Shield Pivot: a step with a full <k>turn behind the shield</>; right after a block it is <p>free</>.",
     "Разворот щитом: шаг с полным <k>оборотом за щитом</>; сразу после блока он <p>бесплатен</>."),
    ("ELAbilityFridaDodge", "Lamp Step: a slow light <k>glide</>; it leaves a trail where effects <p>build half as fast</>.",
     "Шаг лампады: медленное лёгкое <k>скольжение</>; остаётся след, на котором эффекты <p>копятся вдвое медленнее</>."),
    ("ELAbilitySpiteDodge", "Crooked Bow: Spite <k>vanishes in smoke</> and shows a few meters away; his false silhouette <c>draws the enemies</>.",
     "Кривой поклон: Спайт <k>исчезает в дыму</> и появляется в нескольких метрах; его ложный силуэт <c>притягивает врагов</>."),
    ("ELAbilityZartDodge", "Step Between Errors: a short <k>blink</>; across the edge of a hazard or a seal it gives <p>30% less damage</> for <n>2 s</>.",
     "Шаг между ошибками: короткий <k>скачок</>; через край опасной зоны или печати даёт <p>на 30% меньше урона</> на <n>2 с</>."),    # Hans.
    ("ELAbilityHansNeskCombo", "Sweeps of Nesk: press again to chain them. Each hit builds <k>Resolve</>.",
     "Взмахи Неска: нажимайте снова, чтобы связать их в серию. Каждый удар копит <k>Решимость</>."),
    ("ELAbilityHansHeavyStrike", "A slow overhead blow for Resolve: big <d>damage</> and <c>posture damage</>.",
     "Медленный удар сверху за Решимость: большой <d>урон</> и <c>урон по стойке</>."),
    ("ELAbilityHansGuard", "Raise the guard: blocked hits lose most of their damage. Raised <k>right before a hit</> it is a <p>perfect block</>.",
     "Поднять защиту: заблокированный удар теряет большую часть урона. Поднятая <k>прямо перед ударом</> - <p>идеальный блок</>."),
    ("ELAbilityHansResolve", "<k>Fracture</>: Hans's abilities stack it on enemies; <n>3</> stacks crack the armor and the enemy takes <d>25% more damage</> for <n>5 s</>.",
     "<k>Раскол</>: способности Ханса накапливают его на врагах; <n>3</> заряда трескают панцирь, и <n>5 с</> враг получает <d>на 25% больше урона</>."),
    ("ELAbilityHansAnvilStrike", "A lunge and an overhead blow along a line: <d>18 damage</>, <c>40 posture damage</> and <k>+1 Fracture</> to up to <n>3</> enemies.",
     "Выпад и удар сверху по линии: <d>18 урона</>, <c>40 урона по стойке</> и <k>+1 Раскол</> до <n>3</> врагам."),
    ("ELAbilityHansBridgeStance", "For <n>4 s</> Hans <p>blocks from every side</>; the first blow is a perfect block, and allies behind him take <p>30% less damage</>.",
     "<n>4 с</> Ханс <p>блокирует со всех сторон</>; первый удар - идеальный блок, а союзники за его спиной получают <p>на 30% меньше урона</>."),
    ("ELAbilityHansSunder", "Nesk strikes the ground: spends all <k>Resolve</> (30-60) for <d>damage</> and <c>posture damage</> to everyone within <n>7.5 m</>, <k>+1 Fracture</>.",
     "Неск бьёт в землю: тратит всю <k>Решимость</> (30-60) на <d>урон</> и <c>урон по стойке</> всем в <n>7,5 м</>, <k>+1 Раскол</>."),
    ("ELAbilityHansGraceOfTheFall", "Awakening: a chain zone for <n>10 s</>; enemies inside are <c>30% slower</> and every hit of Hans adds <k>Fracture</>.",
     "Пробуждение: зона цепей на <n>10 с</>; враги внутри <c>медленнее на 30%</>, каждый удар Ханса добавляет <k>Раскол</>."),
    # Gwil.
    ("ELAbilityGwilQuickShot", "A quick shot of Kasken. Aimed at a <k>weak point</> it deals <d>more damage</> and returns Focus.",
     "Быстрый выстрел Каскена. В <k>слабую точку</> - <d>больше урона</> и возврат Фокуса."),
    ("ELAbilityGwilChargedShot", "Hold to draw the bow: a full draw deals <d>heavy damage</>; with <n>25 Focus</> it <d>pierces</> enemies.",
     "Удерживайте, чтобы натянуть лук: полный выстрел наносит <d>большой урон</>; за <n>25 Фокуса</> он <d>пробивает</> врагов."),
    ("ELAbilityGwilAim", "Aim: weak points light up. Hold on an enemy to <k>mark</> it for Dexo Volley.",
     "Прицел: подсвечиваются слабые точки. Задержите на враге, чтобы <k>отметить</> его для Залпа Дексо."),
    ("ELAbilityGwilKick", "A kick that <c>pushes</> an enemy away to win room for the bow.",
     "Пинок, который <c>отталкивает</> врага и даёт место для лука."),
    ("ELAbilityGwilEbbLeap", "Leap back about <n>9 m</> and shoot in the air: <d>8 damage</>, the target is <c>slowed by 30%</> for <n>3 s</>.",
     "Отскок назад примерно на <n>9 м</> и выстрел в воздухе: <d>8 урона</>, цель <c>замедлена на 30%</> на <n>3 с</>."),
    ("ELAbilityGwilDexoVolley", "The quiver fires <n>6</> arrows at the <k>marked</> enemies; each curves to the <k>weak point</> and hits there return Focus.",
     "Колчан выпускает <n>6</> стрел по <k>отмеченным</> врагам; каждая уходит в <k>слабую точку</>, попадания возвращают Фокус."),
    ("ELAbilityGwilCoralSnare", "A coral ring in front of Gwil: the first enemy to step in is <c>rooted for 2 s</> and <k>marked</>.",
     "Коралловое кольцо перед Гвилом: первый враг, вошедший в него, <c>обездвижен на 2 с</> и <k>отмечен</>."),
    ("ELAbilityGwilConstellation", "Awakening: for <n>12 s</> marked enemies share <d>40% of the damage</> dealt to any of them, and the bow draws faster.",
     "Пробуждение: <n>12 с</> отмеченные враги делят <d>40% урона</>, нанесённого любому из них, а лук натягивается быстрее."),
    # Callisto.
    ("ELAbilityCallistoLasta", "Two thrusts and a wide sweep of Lasta. The first thrust names a <k>Command Target</> if there is none.",
     "Два укола и широкий взмах Ласты. Первый укол назначает <k>Цель Приказа</>, если её нет."),
    ("ELAbilityCallistoJata", "A rapier lunge at the Target: <d>18 damage</>, then for <n>3 s</> it takes <d>30% more damage</> from everyone.",
     "Выпад рапиры в Цель: <d>18 урона</>, затем <n>3 с</> она получает <d>на 30% больше урона</> от всех."),
    ("ELAbilityCallistoShield", "Raise the shield Dirp: it holds <p>70% of a blow</>. With it raised, the Order becomes a <p>Shield</>.",
     "Поднять щит Дирп: он держит <p>70% удара</>. С поднятым щитом Приказ становится <p>Щитом</>."),
    ("ELAbilityCallistoOrderTarget", "For <n>1 Command</>, the enemy under the crosshair becomes the <k>Command Target</> for <n>8 s</>, a boss too.",
     "За <n>1 Командование</> враг под прицелом становится <k>Целью Приказа</> на <n>8 с</>, даже босс."),
    ("ELAbilityCallistoBanner", "Plant the banner for <n>12 s</>: enemies near it are <k>marked</>, allies gain <p>resources faster</>.",
     "Знамя на <n>12 с</>: враги рядом <k>отмечены</>, союзники <p>быстрее копят ресурсы</>."),
    ("ELAbilityCallistoOrder", "For <n>1 Command</>: <k>Assault</> - heroes near deal <d>25% more damage</> and run faster; with the shield up, <p>Shield</> - they take 30% less.",
     "За <n>1 Командование</>: <k>Штурм</> - герои рядом наносят <d>на 25% больше урона</> и бегут быстрее; с поднятым щитом <p>Щит</> - получают на 30% меньше."),
    ("ELAbilityCallistoArchive", "Awakening: the last three orders <p>repeat stronger</>, and the Command Target does not fade for <n>10 s</>.",
     "Пробуждение: три последних приказа <p>повторяются сильнее</>, а Цель Приказа не исчезает <n>10 с</>."),
    # Gark.
    ("ELAbilityGarkTrionCombo", "Three wide sweeps of Trion. Hits on wounded enemies build <k>Sentence</>.",
     "Три широких взмаха Триона. Удары по раненым врагам копят <k>Приговор</>."),
    ("ELAbilityGarkHeavyBlow", "Executioner's Blow: <d>36 damage</> and <c>50 posture damage</>.",
     "Удар палача: <d>36 урона</> и <c>50 урона по стойке</>."),
    ("ELAbilityGarkGuard", "Guard with the haft; a <p>perfect block</> gives Sentence.",
     "Защита древком; <p>идеальный блок</> даёт Приговор."),
    ("ELAbilityGarkStep", "Cross up to <n>12 m</> to the most wounded enemy and strike: below the threshold it is an <d>execution</>.",
     "Рывок до <n>12 м</> к самому раненому врагу и удар: ниже порога - <d>казнь</>."),
    ("ELAbilityGarkMask", "<k>Sentence</> the enemy under the crosshair for <n>8 s</>: its execution threshold rises, and its death <p>heals Gark</>.",
     "<k>Приговорить</> врага под прицелом на <n>8 с</>: порог казни выше, а его смерть <p>лечит Гарка</>."),
    ("ELAbilityGarkVerdict", "A sweep all around: spends all <k>Sentence</> (30-100) for <d>damage</>; every enemy below the threshold is <d>executed</>.",
     "Взмах вокруг: тратит весь <k>Приговор</> (30-100) на <d>урон</>; все враги ниже порога <d>казнены</>."),
    ("ELAbilityGarkLastSentence", "Awakening: for <n>10 s</> enemies can be <d>executed</> at far higher health, and every execution readies the Step again.",
     "Пробуждение: <n>10 с</> врагов можно <d>казнить</> при куда большем здоровье, каждая казнь перезаряжает Шаг."),
    # Lancer.
    ("ELAbilityLancerThrusts", "Thrusts of Raito: long and narrow. Hits from the <k>tip</> build <k>Impulse</>.",
     "Уколы Райто: длинные и узкие. Удары <k>остриём</> копят <k>Импульс</>."),
    ("ELAbilityLancerPierce", "A piercing thrust of <n>11 m</> through up to <n>3</> enemies: <d>30 damage</>.",
     "Пронзающий укол на <n>11 м</> сквозь <n>3</> врагов: <d>30 урона</>."),
    ("ELAbilityLancerBrace", "Brace the spear: blocks hits; a <p>perfect block</> gives Impulse.",
     "Упереть копьё: блокирует удары; <p>идеальный блок</> даёт Импульс."),
    ("ELAbilityLancerLunge", "Rush <n>12 m</> along the spear through every enemy on the way: <d>18 damage</> each.",
     "Рывок на <n>12 м</> вдоль копья сквозь всех врагов на пути: <d>18 урона</> каждому."),
    ("ELAbilityLancerHoldLine", "Draw a line for <n>5 s</>: an enemy that steps on it is <c>thrown back</> and <c>slowed</>.",
     "Черта на <n>5 с</>: враг, ступивший на неё, <c>отброшен</> и <c>замедлен</>."),
    ("ELAbilityLancerThrow", "Throw Raito <n>22 m</> through every enemy on its line (<d>24 damage</>) and <k>pull yourself</> after it.",
     "Бросок Райто на <n>22 м</> сквозь всех врагов на линии (<d>24 урона</>), и Лансер <k>подтягивается</> следом."),
    ("ELAbilityLancerSkyPierce", "Awakening: the dragon dives along the crosshair for <d>30 damage</>; for <n>10 s</> thrusts leave <d>burning trails</>.",
     "Пробуждение: дракон пикирует вдоль прицела, <d>30 урона</>; <n>10 с</> уколы оставляют <d>жгучие следы</>."),
    # Nemo.
    ("ELAbilityNemoVexShot", "Vex: red bolts every <n>0.2 s</>. Every <n>3</> hits make an <k>Energy Cell</>.",
     "Векс: красные заряды каждые <n>0,2 с</>. Каждые <n>3</> попадания дают <k>Энергоячейку</>."),
    ("ELAbilityNemoVexBeam", "Vex Beam: charge it; a full charge spends a cell and <d>pierces 3 enemies</>.",
     "Луч Векса: зарядите его; полный заряд тратит ячейку и <d>пробивает 3 врагов</>."),
    ("ELAbilityNemoVexAim", "Aim the blaster Vex.", "Прицел бластера Векс."),
    ("ELAbilityNemoSpekCombo", "Spek: three quick saber cuts on up to <n>3</> enemies.",
     "Спек: три быстрых разреза саблей до <n>3</> врагам."),
    ("ELAbilityNemoSpekCut", "Arc Cut: <d>24 damage</>; with a cell it also sends an <d>energy arc</> <n>10 m</> ahead.",
     "Дуговой разрез: <d>24 урона</>; с ячейкой ещё и <d>энергетическая дуга</> на <n>10 м</> вперёд."),
    ("ELAbilityNemoParry", "Parry with Spek: a <p>perfect window</> of <n>0.2 s</>.",
     "Парирование Спеком: <p>идеальное окно</> <n>0,2 с</>."),
    ("ELAbilityNemoSwitch", "<k>Protocol</>: switch Vex and Spek. Right after a hit the first blow of the other weapon deals <d>50% more</>.",
     "<k>Протокол</>: смена Векса и Спека. Сразу после попадания первый удар другим оружием наносит <d>на 50% больше</>."),
    ("ELAbilityNemoServoStep", "Blink <n>8 m</> ahead through enemies; a false copy stays behind and enemies <c>lose you</> for <n>1.5 s</>.",
     "Скачок на <n>8 м</> сквозь врагов; на месте остаётся ложная копия, враги <c>теряют Немо</> на <n>1,5 с</>."),
    ("ELAbilityNemoTrueLine", "For a cell: decoys <d>break</>, and the <n>3</> nearest enemies take <d>30% more damage</> for <n>8 s</>.",
     "За ячейку: обманки <d>ломаются</>, а <n>3</> ближайших врага получают <d>на 30% больше урона</> <n>8 с</>."),
    ("ELAbilityNemoShellOverload", "Awakening: for <n>10 s</> cells <p>refill</> constantly, bolts pierce and every cut sends an arc.",
     "Пробуждение: <n>10 с</> ячейки <p>постоянно пополняются</>, заряды пробивают, каждый разрез выпускает дугу."),
    # Rice.
    ("ELAbilityRiceShot", "Lexon and Dikon fire in turn. Every shot raises <k>Heat</>; at <n>100</> the pistols <c>jam</>.",
     "Лексон и Дикон стреляют по очереди. Каждый выстрел поднимает <k>Нагрев</>; на <n>100</> пистолеты <c>клинит</>."),
    ("ELAbilityRiceStream", "Hold to fire without pause. Stop at <n>70-99</> Heat for a <k>Cold Trigger</>: the next shot deals <d>60% more</>.",
     "Удерживайте для стрельбы без пауз. Остановка на <n>70-99</> Нагрева даёт <k>Холодный Спуск</>: следующий выстрел на <d>60% сильнее</>."),
    ("ELAbilityRiceAim", "Aim both pistols.", "Прицел обоими пистолетами."),
    ("ELAbilityRiceKick", "A kick that <c>pushes</> an enemy away.", "Пинок, который <c>отталкивает</> врага."),
    ("ELAbilityRiceJetShift", "The jetpack throws Rice <n>9 m</>; ended in the air he <k>hovers</> and his shots bring half the Heat.",
     "Ранец бросает Райса на <n>9 м</>; в воздухе он <k>зависает</>, и выстрелы дают половину Нагрева."),
    ("ELAbilityRiceCrossfire", "A fan of <n>10</> bullets around the crosshair: <d>8 damage</> each; <k>+30 Heat</>.",
     "Веер из <n>10</> пуль вокруг прицела: <d>8 урона</> каждая; <k>+30 Нагрева</>."),
    ("ELAbilityRiceAmberBurst", "<n>8</> homing shots at the target; the hotter the pistols, the <d>more damage</>. Then Heat drops to <n>0</>.",
     "<n>8</> самонаводящихся выстрелов в цель; чем горячее пистолеты, тем <d>больше урон</>. Затем Нагрев падает до <n>0</>."),
    ("ELAbilityRiceAmberRain", "Awakening: Rice <k>hovers</> for <n>8 s</>, the jam clears, the pistols fire <d>50% faster</>.",
     "Пробуждение: Райс <k>парит</> <n>8 с</>, клин снят, пистолеты стреляют <d>на 50% быстрее</>."),
    # Spite.
    ("ELAbilitySpiteMoka", "Throw from the bag Moka; every third throw is a <k>random trick</>: a push, smoke, a bleeding shard, a spark...",
     "Бросок из сумки Мока; каждый третий - <k>случайный трюк</>: толчок, дым, кровоточащий осколок, искра."),
    ("ELAbilitySpiteKumo", "A grenade that <d>bursts</> and <c>slows</>. It spends all <k>Trick</>: each charge makes it bigger.",
     "Граната, которая <d>взрывается</> и <c>замедляет</>. Тратит весь <k>Трюк</>: каждый заряд делает её сильнее."),
    ("ELAbilitySpiteAim", "Aim the throws.", "Прицел бросков."),
    ("ELAbilitySpiteSpring", "A spring box throws Spite back; the first enemy on it is <c>thrown up and stunned</>.",
     "Коробка-пружина отбрасывает Спайта назад; первый враг на ней <c>подброшен и оглушён</>."),
    ("ELAbilitySpiteGift", "Toss a jester doll: for <n>6 s</> it <c>draws enemies</>, then bursts into a trick.",
     "Кукла шута: <n>6 с</> она <c>притягивает врагов</>, потом взрывается трюком."),
    ("ELAbilitySpiteTargetError", "A <k>false target</> on an enemy: others nearby <c>attack it</> instead of the heroes.",
     "<k>Ложная цель</> на враге: остальные рядом <c>атакуют его</> вместо героев."),
    ("ELAbilitySpiteFinalJoke", "Awakening: every decoy and spring <d>bursts</>; for <n>10 s</> every throw is a trick.",
     "Пробуждение: все обманки и пружины <d>взрываются</>; <n>10 с</> каждый бросок - трюк."),
    # Umas.
    ("ELAbilityUmasShot", "A heavy shot of Lefo. In the scope with <n>50+</> <k>Breath</> it is a <d>precision shot</>: x2-x3 damage, pierces.",
     "Тяжёлый выстрел Лефо. В прицеле при <n>50+</> <k>Дыхания</> - <d>точный выстрел</>: урон x2-x3, пробивает."),
    ("ELAbilityUmasAim", "The scope: <k>Breath</> fills faster while Umas stands still.",
     "Прицел: <k>Дыхание</> копится быстрее, пока Умас стоит."),
    ("ELAbilityUmasButt", "A rifle butt that <c>pushes</> an enemy away.", "Удар прикладом, который <c>отталкивает</> врага."),
    ("ELAbilityUmasRelocate", "A low slide of <n>10 m</>; for <n>2.5 s</> enemies <c>lose</> Umas.",
     "Низкий подкат на <n>10 м</>; <n>2,5 с</> враги <c>теряют</> Умаса."),
    ("ELAbilityUmasKit", "Set the kit down: near it Umas is <p>settled</>, shots are <d>30% stronger</> and Breath fills twice as fast.",
     "Поставить набор: рядом с ним Умас <p>на позиции</>, выстрелы <d>на 30% сильнее</>, Дыхание копится вдвое быстрее."),
    ("ELAbilityUmasDrone", "The drone hovers at the crosshair for <n>8 s</>: enemies near it are <k>marked</> for the team, decoys break.",
     "Дрон висит у прицела <n>8 с</>: враги рядом <k>отмечены</> для команды, обманки ломаются."),
    ("ELAbilityUmasOneLine", "Awakening: for <n>8 s</> shots <d>pierce 4 enemies</> and Breath does not run out.",
     "Пробуждение: <n>8 с</> выстрелы <d>пробивают 4 врагов</>, Дыхание не кончается."),
    # Zart.
    ("ELAbilityZartNori", "Strikes of the staff Nori; the third <k>stabilizes</> enemies: their attacks carry <p>no negative effects</>.",
     "Удары посоха Нори; третий <k>стабилизирует</> врагов: их атаки <p>не накладывают эффектов</>."),
    ("ELAbilityZartSlam", "A slam all around: <c>40 posture damage</> and <p>every negative effect</> is taken off Zart and allies near.",
     "Удар вокруг: <c>40 урона по стойке</>, и с Зарта и союзников рядом снимаются <p>все негативные эффекты</>."),
    ("ELAbilityZartGuard", "Guard: holds <p>60% of a blow</>.", "Защита: держит <p>60% удара</>."),
    ("ELAbilityZartCarpet", "Musta's carpet: a <p>safe passage</> for <n>8 s</>, heroes on it run faster and ignore hazards.",
     "Ковёр Мусты: <p>безопасный проход</> на <n>8 с</>, герои на нём бегут быстрее и не замечают опасных зон."),
    ("ELAbilityZartSeal", "A seal at the crosshair for <n>10 s</>: hazards inside <c>go out</>, heroes build effects <p>half as fast</>.",
     "Печать у прицела на <n>10 с</>: опасные зоны внутри <c>гаснут</>, эффекты на героях копятся <p>вдвое медленнее</>."),
    ("ELAbilityZartCancel", "For <n>2 Stability</>: the attack an enemy is winding up <c>never happens</>. A boss is only stabilized.",
     "За <n>2 Стабильности</>: атака, которую готовит враг, <c>не случается</>. Босс лишь стабилизирован."),
    ("ELAbilityZartProtocol", "Awakening: a great seal around Zart for <n>10 s</>; decoys break and heroes take <p>20% less damage</>.",
     "Пробуждение: большая печать вокруг Зарта на <n>10 с</>; обманки ломаются, герои получают <p>на 20% меньше урона</>."),
    # Okin.
    ("ELAbilityOkinToria", "Punches of Toria, slow but heavy, with big <c>posture damage</>. Hits on the <k>mark</> build Authority.",
     "Удары Тории, медленные, но тяжёлые, с большим <c>уроном по стойке</>. Удары по <k>метке</> копят Авторитет."),
    ("ELAbilityOkinGrip", "The arm flies <n>14 m</>: a common enemy is <c>pulled in and stunned</>; the target gets the <k>mark</>.",
     "Рука летит на <n>14 м</>: обычный враг <c>притянут и оглушён</>; цель получает <k>метку</>."),
    ("ELAbilityOkinGuard", "Guard with Toria: holds <p>60% of a blow</>.", "Защита Торией: держит <p>60% удара</>."),
    ("ELAbilityOkinDash", "Rush up to <n>12 m</> at an enemy: <d>14 damage</>, <c>25 posture damage</>, the <k>mark</> if there is none.",
     "Рывок до <n>12 м</> к врагу: <d>14 урона</>, <c>25 урона по стойке</>, <k>метка</>, если её нет."),
    ("ELAbilityOkinPoint", "Raise the arm for <n>5 s</>: heroes near take <p>20% less damage</>, Distortion leaves them.",
     "Поднять руку на <n>5 с</>: герои рядом получают <p>на 20% меньше урона</>, Искажение их покидает."),
    ("ELAbilityOkinPalm", "Spends all <k>Authority</> (40-100) on the mark: <d>damage</> and <c>posture damage</>; at <n>100</> it <c>stuns</>.",
     "Тратит весь <k>Авторитет</> (40-100) на метку: <d>урон</> и <c>урон по стойке</>; на <n>100</> <c>оглушает</>."),
    ("ELAbilityOkinRiftCommand", "Awakening: <d>30% of the damage</> to the mark gathers; press again and Toria strikes with all of it.",
     "Пробуждение: <d>30% урона</> по метке копится; нажмите снова, и Тория бьёт всем накопленным."),
    # Frida.
    ("ELAbilityFridaOriss", "Swings of the censer Oriss; the third sends a wave that <p>washes effects</> off heroes.",
     "Взмахи кадила Орисс; третий посылает волну, которая <p>смывает эффекты</> с героев."),
    ("ELAbilityFridaMark", "Ashen Mark: <d>20 damage</>; every hero who strikes the marked enemy gains a <p>shield</>.",
     "Пепельная Метка: <d>20 урона</>; каждый герой, бьющий отмеченного врага, получает <p>щит</>."),
    ("ELAbilityFridaGuard", "Guard with the veil Vela: holds half a blow and halves effect buildup.",
     "Защита покровом Вела: держит половину удара и вдвое снижает накопление эффектов."),
    ("ELAbilityFridaToll", "Within <n>12 m</> the strongest effect of every hero <p>drops a tier</>; hazards weaken for <n>5 s</>.",
     "В <n>12 м</> сильнейший эффект каждого героя <p>падает на ступень</>; опасные зоны слабеют на <n>5 с</>."),
    ("ELAbilityFridaVeil", "For <n>1 Grace</>: a <p>shield of 30</> on the hero under the crosshair, or on Frida.",
     "За <n>1 Благодать</>: <p>щит 30</> на герое под прицелом или на самой Фриде."),
    ("ELAbilityFridaFilter", "For <n>2 Grace</>: <p>takes every effect</> off heroes near and bursts them out as <d>damage</>.",
     "За <n>2 Благодати</>: <p>снимает все эффекты</> с героев рядом и выпускает их волной <d>урона</>."),
    ("ELAbilityFridaLastBell", "Awakening: for <n>10 s</> heroes inside build effects <p>70% slower</>, enemies take more posture damage.",
     "Пробуждение: <n>10 с</> герои внутри копят эффекты <p>на 70% медленнее</>, враги получают больше урона по стойке."),
]


def main():
    lines = [
        "// Generated by Tools/MakeAbilityTexts.py. Do not edit by hand: change the script and run it again.",
        "// Each entry: ability class name without the U prefix, its description with marked words.",
    ]
    for name, english, _ in TEXTS:
        escaped = english.replace("\\", "\\\\").replace('"', '\\"')
        lines.append(f'{{ TEXT("{name}"), NSLOCTEXT("AfterformAbilities", "{name}", "{escaped}") }},')
    with open(INL, "w", encoding="utf-8", newline="\n") as handle:
        handle.write("\n".join(lines) + "\n")

    with open(RUSSIAN, encoding="utf-8") as handle:
        russian = json.load(handle, object_pairs_hook=collections.OrderedDict)
    for name, _, text in TEXTS:
        russian["AfterformAbilities," + name] = text
    with open(RUSSIAN, "w", encoding="utf-8") as handle:
        json.dump(russian, handle, ensure_ascii=False, indent=2)
    print(f"{len(TEXTS)} descriptions")


if __name__ == "__main__":
    main()
