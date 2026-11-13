"""
GDD update of 2026-10-28, both languages (python -X utf8 Utilities/GddUpdates/HudCrowdStatus_2026_10_28.py). Safe to run again.
Asked by the user: buff/debuff icons without words and a cursor (Left Alt) to read them, a reworked pixel font, new health
bars, enemy plates that do not fill the screen or blink in a crowd. Prototype values as in StatusCatalog_AF,
APlayerController_AF::SetFreeCursor, AHUD_AF (DrawStatusRow, DrawShardRow, DrawResourcePips, DrawEnemyPlates, UpdateScale).
- 21.4: the hero block (health shards, posture, resource pips);
- 21.6: status tiles and tooltips;
- 21.15: Left Alt;
- 21.18: HUD scale;
- 21.22: the enemy plates paragraph of HeroUiAnimation_2026_10_28 is replaced by the crowd rules.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from EditGdd import GddDocument, PARAGRAPH, paragraph_text  # noqa: E402
import HeroUiAnimation_2026_10_28 as Previous  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
TEXT = {
    "Eng": {
        "resource_anchor": "The resource must not be hidden solely in a decorative character animation. Visual effects on the hero "
                           "may supplement the HUD but cannot replace it.",
        "hero_block": "Hero block, prototype: health is a row of slanted blood-crystal shards, 10 points each (lost shards turn "
                      "pale, then drain away; at low health they pulse); posture is one thin golden shard under it; the "
                      "resource is a row of pips in the hero's own shape, 10 points each, filling from the bottom (Hans: "
                      "diamonds of Resolve, Gwil: arrowheads of Focus).",
        "status_anchor": "Color must not be the only way to read a status. For accessibility, every effect must also differ "
                         "through icon shape, symbol, and animation.",
        "status": "Status row, prototype: every effect and state is an icon tile with no words. A debuff has a frame in its "
                  "color and a notch pointing down under it, a buff a gold frame and a notch pointing up over it, a mode "
                  "(walking) a plain dim frame. Tier I-III is shown by pips on the top edge, the time left by a strip "
                  "along the bottom that drains and blinks in the last 2 s; an effect still building up is dimmed and its "
                  "strip shows the buildup. With the cursor out (Left Alt) pointing at a tile opens a tooltip: name and "
                  "tier, buff or debuff, seconds left, what it does with this tier's numbers. Pointing at an ability slot "
                  "shows its name, key, cooldown, cost and what it does. Enemy effects are icons with tier pips too.",
        "f2_prefix": "F2 —",
        "alt": "Left Alt — cursor: held, it is out while the key is down; a short tap keeps it out until the next press. The "
               "hero keeps moving and fighting, only the mouse stops turning the camera; pointing at an effect or an "
               "ability opens its tooltip;",
        "access_intro": "Accessibility is a required part of the project, not a separate easy mode. It must help the player "
                        "read the game, control the character, and perceive the visuals safely.",
        "vibration": "Vibration settings;",
        "scale": "HUD scale, prototype: text and frames share one pixel grid (a letter's stroke is as thick as a frame's line), "
                 "chosen from the screen height (1x text at 720p and 1080p, 2x at 1440p, 3x at 4K) or fixed with the "
                 "setting Everlost.HUDScale (1-4). The font is the Omegapixel face with an Everlost edit: letters that read "
                 "oddly were redrawn in its own style (\"б\" no longer looks like 6, \"ф\" and \"Ф\" have a stem through the "
                 "oval), and text has a thin dark outline instead of a drop shadow, so it reads on bright sand and dark stone.",
        "plates": "Enemy plates, prototype: a crowd must never fill the screen. A plate shows only for an enemy that matters "
                  "now - the one nearest the crosshair, one hurt in the last 4 s, one winding up an attack, an elite, a "
                  "marked one - at most 6 at once, nearest first. A plate stays on its enemy (plates are never moved around) "
                  "and fades in and out in 0.2 s instead of popping. The plate is a slanted shard of health with a pale "
                  "\"recent loss\" and a thin golden shard of posture; elites have a wider shard under a small gold crown. "
                  "The name shows for the enemy at the crosshair and for elites. A coming attack (\"!\") and an opening "
                  "(OPEN) always read at full strength.",
    },
    "Rus": {
        "resource_anchor": "Ресурс нельзя прятать только в декоративную анимацию персонажа. Визуал на герое может дополнять "
                           "экранный интерфейс, но не заменять его.",
        "hero_block": "Блок героя, прототип: здоровье — ряд косых осколков кровавого кристалла, по 10 единиц на осколок "
                      "(потерянные бледнеют и затем исчезают; при низком здоровье осколки пульсируют); стойка — один тонкий "
                      "золотой осколок под ним; ресурс — ряд меток в форме, своей для каждого героя, по 10 единиц, "
                      "заполняются снизу (Ханс: ромбы Решимости, Гвил: наконечники стрел Фокуса).",
        "status_anchor": "Цвет не должен быть единственным способом чтения статуса. Для доступности каждый эффект должен "
                         "отличаться формой иконки, символом и анимацией.",
        "status": "Строка состояний, прототип: каждый эффект и состояние — плитка с иконкой, без слов. У дебаффа рамка его "
                  "цвета и зубец вниз под плиткой, у баффа — золотая рамка и зубец вверх над ней, у режима (шаг) — простая "
                  "тусклая рамка. Тир I-III показан точками на верхнем крае, оставшееся время — полоской вдоль нижнего, "
                  "которая убывает и мигает последние 2 с; эффект, который ещё копится, приглушён, и его полоска показывает "
                  "накопление. Если вывести курсор (левый Alt) и навести на плитку, открывается подсказка: название и тир, "
                  "бафф или дебафф, сколько секунд осталось, что делает — с числами этого тира. Наведение на ячейку "
                  "способности показывает её название, клавишу, перезарядку, цену и что она делает. Эффекты на врагах — "
                  "тоже иконки с точками тира.",
        "f2_prefix": "F2 —",
        "alt": "Левый Alt — курсор: пока клавиша зажата, курсор на экране; короткое нажатие оставляет его до следующего "
               "нажатия. Герой продолжает двигаться и сражаться, только мышь перестаёт поворачивать камеру; наведение на "
               "эффект или способность открывает подсказку;",
        "access_intro": "Доступность — обязательная часть проекта, а не отдельный облегчённый режим. Она должна помогать "
                        "игроку читать игру, управлять персонажем и безопасно воспринимать визуал.",
        "vibration": "Настройка вибрации;",
        "scale": "Масштаб интерфейса, прототип: текст и рамки на одной пиксельной сетке (штрих буквы толщиной с линию рамки), "
                 "масштаб выбирается по высоте экрана (текст 1x при 720p и 1080p, 2x при 1440p, 3x при 4K) или задаётся "
                 "настройкой Everlost.HUDScale (1-4). Шрифт — Omegapixel с правкой Everlost: буквы, которые читались "
                 "странно, перерисованы в его же стиле («б» больше не похожа на 6, у «ф» и «Ф» ножка проходит через овал), "
                 "а у текста вместо тени — тонкая тёмная обводка, поэтому он читается и на ярком песке, и на тёмном камне.",
        "plates": "Плашки врагов, прототип: толпа не должна заполнять экран. Плашка показывается только у врага, который "
                  "важен сейчас — ближайшего к прицелу, раненого за последние 4 с, замахивающегося для атаки, элиты, "
                  "помеченного, — не больше 6 сразу, сначала ближние. Плашка остаётся на своём враге (плашки никогда не "
                  "переставляются) и появляется и исчезает плавно за 0,2 с, а не мигает. Плашка — косой осколок здоровья с "
                  "бледной «недавней потерей» и тонкий золотой осколок стойки; у элиты осколок шире и над ним маленькая "
                  "золотая корона. Имя показывается у врага под прицелом и у элиты. Готовящаяся атака («!») и раскрытие "
                  "(OPEN) всегда видны в полную силу.",
    },
}


def paragraphs(document):
    """Texts of all paragraphs, in order."""
    return [paragraph_text(m.group(0)).strip() for m in PARAGRAPH.finditer(document.xml)]


def find_starting(document, prefix):
    """Full text of the one paragraph that starts with prefix."""
    found = [text for text in paragraphs(document) if text.startswith(prefix)]
    if len(found) != 1:
        raise ValueError("expected one paragraph starting with '%s', found %d" % (prefix, len(found)))
    return found[0]


def following(document, text):
    """The paragraph right after the one with this text."""
    texts = paragraphs(document)
    return texts[texts.index(text) + 1]


if __name__ == "__main__":
    for language, words in TEXT.items():
        file_name = "%s/Everlost_GDD_20-24_%s.docx" % (language, language)
        document = GddDocument(os.path.join(DOCUMENTS, file_name.replace("/", "/Word/", 1)))
        document.insert_after(words["resource_anchor"], words["hero_block"], like_text=words["resource_anchor"])
        document.insert_after(words["status_anchor"], words["status"], like_text=words["status_anchor"])
        f2 = find_starting(document, words["f2_prefix"])
        document.insert_after(f2, words["alt"], like_text=f2)
        # 21.18: after the last item of the settings list (the one after the vibration setting), as a normal paragraph.
        last_item = following(document, words["vibration"])
        document.insert_after(last_item, words["scale"], like_text=words["access_intro"])
        # 21.22: the crowd rules replace the plate paragraph of the previous update.
        old_plates = (Previous.ENGLISH_NUMBERS if language == "Eng" else Previous.RUSSIAN_NUMBERS)[1]
        if document.has(old_plates):
            document.replace(old_plates, words["plates"])
        for change in document.save():
            print(file_name, "|", change[:90])
