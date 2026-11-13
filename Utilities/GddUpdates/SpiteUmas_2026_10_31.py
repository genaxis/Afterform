"""
GDD update of 2026-10-31, both languages (python -X utf8 Utilities/GddUpdates/SpiteUmas_2026_10_31.py). Safe to run again.
The prototype kits of Spite and Umas approved by the user (Heroes/Spite/SpiteSkills_AF.cpp, Heroes/Umas/UmasSkills_AF.cpp):
- 18.10 / 18.11: the kits, written after the "Resource: ..." line of each hero;
- 13.10: the rifle that pierced the core is Lefo (the model and 18.11; Gibson is the bag);
- 21.15: the C key line names the special actions of Spite and Umas.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditGdd import GddDocument  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
ENGLISH_SPITE = [
    "Prototype kit of Spite: 90 health, 70 posture, no guard, quick. He has no hand weapon: Moka is the bag at his hip, "
    "Kumo the grenade in his hand. Trick (0-5 charges): +1 from every enemy that attacks one of his decoys or steps on his "
    "spring. An enemy fooled by his silhouette also gives him 25% more speed for 2.5 s (Wrong Exit).",
    "Basic attacks: LMB - Moka: Bag of Tricks, throws at the enemy under the crosshair (18 m, 9 damage); every third throw "
    "is a random trick: a pop (throws enemies back), smoke (slows), a shard (Bleeding), a spark (Shock), a sour joke "
    "(Weakening) or a small doll that draws enemies for 2 s. Hold LMB - Kumo: Grenade's Laugh, a grenade to the crosshair "
    "(25 m) that bounces once and bursts: 20 damage in 4.5 m, enemies slowed for 2.5 s. It spends all Trick: every charge "
    "is +20% damage and radius, at 5 charges a random trick joins the blast without a chance of failure. RMB - aim.",
    "E - Crooked Bow: the dodge leaves a false silhouette for 1.5 s; common enemies within 12 m go for it instead of Spite.",
    "Q - Jack-in-the-Box: a spring box throws Spite about 9 m back and up. The box stays 10 s: the first enemy that steps "
    "on it takes 10 damage and 25 posture damage, is thrown up and stunned for 1.5 s (a boss only takes the damage). "
    "Cooldown 9 s.",
    "X - Wrong Gift: a jester doll tossed to the crosshair (up to 15 m). For 6 s it draws common and elite enemies within "
    "12 m; three blows break it, and it bursts into a random trick when it breaks or its time is up. Cooldown 12 s.",
    "C - Target Error (Spite's special action): a false target sign on the enemy under the crosshair (up to 30 m) for 6 s. "
    "Other enemies within 12 m attack it instead of the heroes, and their blows hurt it. Bosses and Guardians can be "
    "neither marked nor fooled. Cooldown 14 s.",
    "Z - Awakening \"Final Joke\": every decoy and spring of Spite bursts at once, half again as strong; for 10 s every "
    "Moka throw is a trick, Kumo always has a full charge for free, and his silhouettes burst when they are hit.",
]
RUSSIAN_SPITE = [
    "Прототип набора Спайта: 90 здоровья, 70 стойки, без блока, быстрый. Оружия в руке у него нет: Мока — сумка на бедре, "
    "Кумо — граната в руке. Трюк (0-5 зарядов): +1 за каждого врага, который атакует его приманку или наступает на его "
    "пружину. Враг, обманутый силуэтом, ещё даёт на 2,5 с на 25% больше скорости (Неверный Выход).",
    "Базовые атаки: ЛКМ — Мока: Сумка Фокусов, броски во врага под прицелом (18 м, 9 урона); каждый третий бросок — "
    "случайный фокус: хлопок (отбрасывает врагов), дым (замедляет), осколок (Кровотечение), искра (Шок), злая шутка "
    "(Ослабление) или маленькая кукла, отвлекающая врагов на 2 с. Удержание ЛКМ — Кумо: Смех Гранаты, граната в прицел "
    "(25 м), которая отскакивает один раз и взрывается: 20 урона в радиусе 4,5 м, враги замедлены на 2,5 с. Тратит весь "
    "Трюк: каждый заряд даёт +20% урона и радиуса, при 5 зарядах к взрыву добавляется случайный фокус без риска провала. "
    "ПКМ — прицел.",
    "E — Кривой Поклон: уклонение оставляет ложный силуэт на 1,5 с; обычные враги в радиусе 12 м идут к нему, а не к Спайту.",
    "Q — Чёртик из коробки: коробка с пружиной отбрасывает Спайта примерно на 9 м назад и вверх. Коробка остаётся на 10 с: "
    "первый наступивший на неё враг получает 10 урона и 25 урона по стойке, подлетает и оглушён на 1,5 с (босс получает "
    "только урон). Перезарядка 9 с.",
    "X — Неправильный Подарок: кукла-шут летит в прицел (до 15 м). 6 с она притягивает обычных и элитных врагов в радиусе "
    "12 м; три удара ломают её, и она взрывается случайным фокусом, когда сломана или вышло время. Перезарядка 12 с.",
    "C — Ошибка Цели (особое действие Спайта): ложная метка цели на враге под прицелом (до 30 м) на 6 с. Другие враги в "
    "радиусе 12 м атакуют его вместо героев, и их удары его ранят. Боссов и Стражей нельзя ни пометить, ни обмануть. "
    "Перезарядка 14 с.",
    "Z — Пробуждение «Финальная Шутка»: все приманки и пружины Спайта разом взрываются в полтора раза сильнее; 10 с каждый "
    "бросок Моки — фокус, Кумо всегда заряжена полностью бесплатно, а силуэты взрываются от удара.",
]

ENGLISH_UMAS = [
    "Prototype kit of Umas: 90 health, 75 posture, no guard, slower than the other ranged heroes. Breath (0-100): +20 a "
    "second after 0.5 s of standing still, twice as fast in the scope and again by his kit; -30 a second while he moves.",
    "Basic attacks: LMB - Lefo, a heavy shot every 0.9 s, 22 damage, half as strong without the scope; the first shot after "
    "a complete stop is 30% stronger (First Breath). In the scope with 50+ Breath it is a precision shot: it spends all "
    "Breath, deals x2 at 50 and x3 at 100, and pierces up to 3 enemies; if it kills, half the Breath comes back (Final "
    "Exhale). RMB - the scope; V - the rifle butt; E - roll.",
    "Q - Relocate Cover: a low slide of 10 m (14 m after a precision shot). For 2.5 s, or until his next shot, enemies lose "
    "him (Low Profile). Cooldown 8 s.",
    "X - Gibson: Positioning Kit: the kit stays on the ground for 20 s. Within 3.2 m of it Umas is settled: Breath fills "
    "twice as fast, shots are 30% stronger and 20% more frequent, and he aims on one knee. Cooldown 22 s.",
    "C - Exima: Lens of Death (Umas's special action): the drone flies to the crosshair (up to 40 m) and hovers for 8 s. "
    "Enemies within 15 m of it are marked for the whole team, decoys and projections break. Cooldown 16 s.",
    "Z - Awakening \"One Line\": for 8 s every shot pierces up to 4 enemies, Breath does not run out, and a precision shot "
    "costs half.",
]
RUSSIAN_UMAS = [
    "Прототип набора Умаса: 90 здоровья, 75 стойки, без блока, медленнее других стрелков. Дыхание (0-100): +20 в секунду "
    "после 0,5 с неподвижности, вдвое быстрее в прицеле и ещё вдвое у опорного модуля; -30 в секунду в движении.",
    "Базовые атаки: ЛКМ — Лефо, тяжёлый выстрел раз в 0,9 с, 22 урона, вдвое слабее без прицела; первый выстрел после полной "
    "остановки на 30% сильнее (Первый Вдох). В прицеле при Дыхании от 50 это точный выстрел: тратит всё Дыхание, бьёт ×2 при "
    "50 и ×3 при 100, пробивает до 3 врагов; если он убил, половина Дыхания возвращается (Последний Выдох). ПКМ — прицел; "
    "V — удар прикладом; E — перекат.",
    "Q — Смена Укрытия: низкое скольжение на 10 м (14 м после точного выстрела). 2,5 с или до следующего выстрела враги "
    "теряют Умаса (Низкий Профиль). Перезарядка 8 с.",
    "X — Гибсон: Сумка Позиции: модуль стоит на земле 20 с. В 3,2 м от него Умас на позиции: Дыхание копится вдвое быстрее, "
    "выстрелы на 30% сильнее и на 20% чаще, целится он с колена. Перезарядка 22 с.",
    "C — Экзима: Линза Смерти (особое действие Умаса): дрон летит в прицел (до 40 м) и висит там 8 с. Враги в 15 м от него "
    "помечены для всей команды, приманки и проекции ломаются. Перезарядка 16 с.",
    "Z — Пробуждение «Одна Линия»: 8 с каждый выстрел пробивает до 4 врагов, Дыхание не убывает, точный выстрел стоит "
    "половину.",
]

ENGLISH_DEATH_OLD = ("Final death: Umas calculated the true center of Saint Parallax and made the perfect shot. Gibson pierced "
                     "the core, but the Refractor had already bent the recoil line. The answering beam came not from the "
                     "front, but from a point Umas himself considered safe.")
ENGLISH_DEATH_NEW = ENGLISH_DEATH_OLD.replace("Gibson pierced", "Lefo pierced")
RUSSIAN_DEATH_OLD = ("Финальная смерть: Умас вычислил настоящий центр Святой Параллакс и сделал идеальный выстрел. «Гибсон» "
                     "пробил ядро, но Рефрактор заранее согнул линию отдачи. Ответный луч пришёл не спереди, а из точки, "
                     "которую Умас сам считал безопасной.")
RUSSIAN_DEATH_NEW = RUSSIAN_DEATH_OLD.replace("«Гибсон» пробил", "«Лефо» пробил")

ENGLISH_C_OLD = ("C — special hero action (Nemo: Protocol, the switch of his weapons; Rice: Amber Burst); heroes without one "
                 "(Hans, Gwil, Gark, Lancer) keep their third active ability here;")
ENGLISH_C_NEW = ("C — special hero action (Nemo: Protocol, the switch of his weapons; Rice: Amber Burst; Spite: Target Error; "
                 "Umas: Exima: Lens of Death); heroes without one (Hans, Gwil, Gark, Lancer) keep their third active "
                 "ability here;")
RUSSIAN_C_OLD = ("C — особое действие героя (Немо: Протокол, смена оружия; Райс: Янтарная Очередь); у героев без него "
                 "(Ханс, Гвил, Гарк, Лансер) здесь третья активная способность;")
RUSSIAN_C_NEW = ("C — особое действие героя (Немо: Протокол, смена оружия; Райс: Янтарная Очередь; Спайт: Ошибка Цели; "
                 "Умас: Экзима: Линза Смерти); у героев без него (Ханс, Гвил, Гарк, Лансер) здесь третья активная "
                 "способность;")


def insert_chain(document, anchor, paragraphs):
    """Inserts the paragraphs one after another below the anchor, each styled like the anchor."""
    previous = anchor
    for text in paragraphs:
        document.insert_after(previous, text, like_text=anchor)
        previous = text


def replace_line(file_name, old, new):
    """Replaces one paragraph of a document (nothing to do when it was replaced already)."""
    document = GddDocument(os.path.join(DOCUMENTS, file_name.replace("/", "/Word/", 1)))
    if document.has(old):
        document.replace(old, new)
    for change in document.save():
        print(file_name, "|", change[:90])


if __name__ == "__main__":
    for file_name, spite_anchor, spite, umas_anchor, umas in (
            ("Eng/Everlost_GDD_15-19_Eng.docx", "Resource: Trick.", ENGLISH_SPITE, "Resource: Breath.", ENGLISH_UMAS),
            ("Rus/Everlost_GDD_15-19_Rus.docx", "Ресурс: Трюк.", RUSSIAN_SPITE, "Ресурс: Дыхание.", RUSSIAN_UMAS)):
        document = GddDocument(os.path.join(DOCUMENTS, file_name.replace("/", "/Word/", 1)))
        insert_chain(document, spite_anchor, spite)
        insert_chain(document, umas_anchor, umas)
        for change in document.save():
            print(file_name, "|", change[:90])

    replace_line("Eng/Everlost_GDD_10-14_Eng.docx", ENGLISH_DEATH_OLD, ENGLISH_DEATH_NEW)
    replace_line("Rus/Everlost_GDD_10-14_Rus.docx", RUSSIAN_DEATH_OLD, RUSSIAN_DEATH_NEW)
    replace_line("Eng/Everlost_GDD_20-24_Eng.docx", ENGLISH_C_OLD, ENGLISH_C_NEW)
    replace_line("Rus/Everlost_GDD_20-24_Rus.docx", RUSSIAN_C_OLD, RUSSIAN_C_NEW)
