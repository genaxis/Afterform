# -*- coding: utf-8 -*-
"""
A sketch of the interface in an "overgrown relic" style (owner, 2026-11-12: show it first, do not put it into the game):
worn iron frames with rust and rivets on dark slate, the Rift's teal light in the gauges, moss and hanging vines taking the
corners, a console of events. Nothing here is used by the game: it is one picture to judge the direction by.

  python -I -X utf8 Tools/MakeUIMockup.py
Writes D:\\Gamedev\\Assets\\Source\\Aseprite\\Concepts\\UI_Relic_Mockup.png (1920 x 1080: drawn at 960 x 540, every pixel doubled).
The letters are the game's own pixel font, the icons and the hero's emblem are the game's own sprites.
"""

import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from PngFile import read_png, write_png  # noqa: E402
import MakeUIArt as art  # noqa: E402

HUD = os.path.join(art.ASSET, r"Export\Aseprite\UI_HUD")
OUTPUT = os.path.join(art.ASSET, r"Source\Aseprite\Concepts")
WIDTH, HEIGHT, ZOOM = 960, 540, 2

SLATE = (20, 23, 28)
SLATE_HI = (30, 34, 41)
SLATE_LO = (13, 15, 19)
IRON = (84, 90, 98)
IRON_HI = (132, 140, 148)
IRON_LO = (44, 48, 54)
INK = (8, 9, 12)
RUST = (150, 84, 48)
RUST_LO = (104, 54, 34)
TEAL = (66, 242, 230)
TEAL_MID = (34, 142, 140)
TEAL_LO = (16, 62, 68)
MOSS = (62, 108, 56)
MOSS_HI = (106, 152, 74)
MOSS_LO = (36, 66, 42)
BONE = (214, 224, 216)
DIM = (112, 124, 128)
GOLD = (242, 184, 72)
PURPLE = (176, 124, 255)
RED = (212, 52, 56)
RED_LO = (104, 26, 32)
AMBER = (255, 158, 52)
GREEN = (126, 232, 110)

canvas = [[(0, 0, 0)] * WIDTH for _ in range(HEIGHT)]


def put(x, y, color, alpha=1.0):
    if 0 <= x < WIDTH and 0 <= y < HEIGHT:
        if alpha >= 1.0:
            canvas[y][x] = color
        else:
            old = canvas[y][x]
            canvas[y][x] = tuple(int(old[i] + (color[i] - old[i]) * alpha) for i in range(3))


def rect(x, y, w, h, color, alpha=1.0):
    for yy in range(y, y + h):
        for xx in range(x, x + w):
            put(xx, yy, color, alpha)


def shade(color, factor):
    return tuple(max(0, min(255, int(c * factor))) for c in color)


def mix(a, b, t):
    return tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3))


# ---------------------------------------------------------------------------------------------- letters and sprites
_font = read_png(os.path.join(HUD, "T_ELPixelFont.png"))[2]
_glyphs = {}
for _row, _letters in enumerate(art.FONT_GLYPHS):
    for _column, _letter in enumerate(_letters):
        x0 = 1 + _column * (art.CELL_WIDTH + 1)
        y0 = 1 + _row * (art.CELL_HEIGHT + 1)
        cell = [[_font[y0 + y][x0 + x][3] > 128 for x in range(art.CELL_WIDTH)] for y in range(art.CELL_HEIGHT)]
        lit = [x for x in range(art.CELL_WIDTH) if any(cell[y][x] for y in range(art.CELL_HEIGHT))]
        _glyphs[_letter] = (cell, lit[0] if lit else 0, (lit[-1] - lit[0] + 1) if lit else 5)


def text_width(string):
    return sum((_glyphs[c][2] + 2) if c in _glyphs else 7 for c in string) - 2


def text(x, y, string, color, shadow=True, align="left"):
    """The game's font: capitals 14 pixels tall; y is the top of the cell (the capitals start 5 rows lower)."""
    if align == "right":
        x -= text_width(string)
    elif align == "center":
        x -= text_width(string) // 2
    for character in string:
        if character not in _glyphs:
            x += 7
            continue
        cell, first, width = _glyphs[character]
        for yy in range(art.CELL_HEIGHT):
            for xx in range(width):
                if cell[yy][first + xx]:
                    if shadow:
                        put(x + xx + 1, y + yy + 1, INK)
                    put(x + xx, y + yy, color)
        x += width + 2
    return x


def sprite(name, x, y, scale=1, tint=None, alpha=1.0):
    width, height, pixels = read_png(os.path.join(HUD, name))
    for yy in range(height):
        for xx in range(width):
            r, g, b, a = pixels[yy][xx]
            if a > 40:
                color = (r, g, b) if tint is None else tuple(int(c * t / 255) for c, t in zip((r, g, b), tint))
                rect(x + xx * scale, y + yy * scale, scale, scale, color, alpha * a / 255.0)


# ---------------------------------------------------------------------------------------------- the materials
def slate(x, y, w, h, seed):
    """Dark stone: an uneven fill, lighter toward the top, a few hairline cracks."""
    rng = random.Random(seed)
    for yy in range(h):
        for xx in range(w):
            base = mix(SLATE_HI, SLATE, min(1.0, yy / max(h * 0.6, 1)))
            grain = rng.random()
            color = shade(base, 0.86 if grain < 0.12 else 1.1 if grain > 0.93 else 1.0)
            put(x + xx, y + yy, color)
    for _ in range(max(1, w * h // 5000)):
        cx, cy = x + rng.randrange(6, max(7, w - 6)), y + rng.randrange(4, max(5, h - 4))
        for _step in range(rng.randrange(6, 18)):
            put(cx, cy, SLATE_LO)
            cx += rng.choice((-1, 0, 1, 1))
            cy += rng.choice((0, 1, 1))
            if not (x + 2 < cx < x + w - 2 and y + 2 < cy < y + h - 2):
                break


def iron_frame(x, y, w, h, seed, thick=3):
    """Worn iron around a panel: a lit top and left, a dark bottom and right, rivets in the corners, rust where water sat."""
    rng = random.Random(seed)
    rect(x - 1, y - 1, w + 2, h + 2, INK)
    for t in range(thick):
        tone = IRON_HI if t == 0 else IRON if t == 1 else IRON_LO
        low = IRON if t == 0 else IRON_LO if t == 1 else shade(IRON_LO, 0.8)
        rect(x + t, y + t, w - 2 * t, 1, tone)
        rect(x + t, y + t, 1, h - 2 * t, tone)
        rect(x + t, y + h - 1 - t, w - 2 * t, 1, low)
        rect(x + w - 1 - t, y + t, 1, h - 2 * t, low)
    # Chips and rust: more of it at the bottom, where the damp gathers.
    for _ in range((w + h) // 3):
        on_bottom = rng.random() < 0.6
        px = x + rng.randrange(w)
        py = y + h - 1 - rng.randrange(thick) if on_bottom else y + rng.randrange(thick)
        if rng.random() < 0.3:
            px, py = (x + rng.randrange(thick) if rng.random() < 0.5 else x + w - 1 - rng.randrange(thick)), y + rng.randrange(h)
        put(px, py, RUST if rng.random() < 0.6 else RUST_LO)
        if rng.random() < 0.35:
            put(px, py + 1, RUST_LO, 0.7)
    for cx, cy in ((x + 4, y + 4), (x + w - 6, y + 4), (x + 4, y + h - 6), (x + w - 6, y + h - 6)):
        rect(cx, cy, 2, 2, IRON_HI)
        put(cx + 1, cy + 1, IRON_LO)
        put(cx + 2, cy + 2, INK, 0.6)


def panel(x, y, w, h, seed):
    slate(x, y, w, h, seed)
    iron_frame(x, y, w, h, seed + 7)


def moss(x, y, length, seed, down=True):
    """A cushion of moss along an edge: thick in the middle of its run, with lit tips."""
    rng = random.Random(seed)
    for i in range(length):
        depth = int((1.0 - abs(i / max(length - 1, 1) * 2.0 - 1.0) ** 2) * rng.randrange(3, 9)) + rng.randrange(0, 3)
        for d in range(depth):
            tone = MOSS_HI if d == 0 and rng.random() < 0.5 else MOSS if rng.random() < 0.7 else MOSS_LO
            put(x + i, y + (d if down else -d), tone)
        if rng.random() < 0.08:
            put(x + i, y + (-1 if down else 1), MOSS_HI)


def vine(x, y, length, seed):
    """A strand hanging from an edge: it wanders a little and carries small leaves."""
    rng = random.Random(seed)
    cx = x
    for i in range(length):
        put(cx, y + i, MOSS_LO if i % 3 else MOSS)
        if rng.random() < 0.3:
            side = rng.choice((-1, 1))
            put(cx + side, y + i, MOSS_HI if rng.random() < 0.4 else MOSS)
            if rng.random() < 0.4:
                put(cx + side * 2, y + i + 1, MOSS)
        if rng.random() < 0.22:
            cx += rng.choice((-1, 1))
    put(cx, y + length, MOSS_HI)


def glow(cx, cy, radius, color, strength=0.5):
    for yy in range(cy - radius, cy + radius + 1):
        for xx in range(cx - radius, cx + radius + 1):
            distance = math.hypot(xx - cx, yy - cy)
            if distance < radius:
                put(xx, yy, color, strength * (1.0 - distance / radius) ** 2)


def ring(cx, cy, r_out, r_in, start, end, color, step_deg=None):
    """A piece of a ring from start to end (degrees, clockwise from the top); step_deg cuts it into segments."""
    for yy in range(cy - r_out, cy + r_out + 1):
        for xx in range(cx - r_out, cx + r_out + 1):
            distance = math.hypot(xx - cx + 0.0, yy - cy + 0.0)
            if r_in <= distance <= r_out:
                angle = (math.degrees(math.atan2(xx - cx, -(yy - cy))) + 360.0) % 360.0
                if start <= angle <= end and (step_deg is None or (angle - start) % step_deg > 1.6):
                    put(xx, yy, color)


# ---------------------------------------------------------------------------------------------- the scene behind
def backdrop():
    rng = random.Random(3)
    for y in range(HEIGHT):
        for x in range(WIDTH):
            canvas[y][x] = mix((10, 14, 22), (22, 28, 40), y / HEIGHT)
    # Far blocks of the Abyss, a pale ground, one portal: only so the interface has something to lie on.
    for index in range(46):
        w = rng.randrange(40, 150)
        h = rng.randrange(30, 150)
        x = rng.randrange(-40, WIDTH)
        y = 250 + rng.randrange(-70, 120) - h // 3
        tone = rng.randrange(18, 34)
        rect(x, y, w, h, (tone, tone + 4, tone + 12))
        rect(x, y, w, 3 + h // 14, (tone + 60, tone + 70, tone + 86))
    for y in range(360, HEIGHT):
        for x in range(WIDTH):
            put(x, y, (58, 66, 82), 0.5 + 0.3 * (y - 360) / (HEIGHT - 360))
    glow(640, 250, 120, TEAL, 0.35)
    rect(606, 196, 68, 108, (150, 226, 232))
    rect(612, 202, 56, 96, (86, 150, 170))
    for y in range(HEIGHT):
        for x in range(WIDTH):
            put(x, y, (0, 0, 0), 0.22)


# ---------------------------------------------------------------------------------------------- the pieces
def compass():
    x, y, w, h = 320, 10, 320, 26
    panel(x, y, w, h, 11)
    for index, letter in enumerate(("С", "", "", "СВ", "", "", "В", "", "", "ЮВ", "", "")):
        px = x + 20 + index * 25
        if letter:
            text(px, y + 1, letter, GOLD if letter == "В" else BONE, align="center")
        else:
            rect(px, y + 12, 2, 3, DIM)
    rect(x + w // 2 - 1, y + h - 5, 3, 3, TEAL)
    put(x + w // 2, y + h - 2, TEAL)
    moss(x + 6, y + h - 1, 46, 21)
    vine(x + 18, y + h, 16, 22)
    vine(x + 31, y + h, 9, 23)
    moss(x + w - 70, y - 1, 60, 24, down=False)


def goal():
    x, y, w, h = 14, 14, 268, 92
    panel(x, y, w, h, 31)
    text(x + 12, y + 3, "ЦЕЛЬ ИЗМЕРЕНИЯ", DIM)
    text(x + 12, y + 23, "ВЕСТНИК ЦЕПЕЙ", BONE)
    text(x + 12, y + 45, "ТЕМП", DIM)
    text(x + 62, y + 45, "РОВНЫЙ", GREEN)
    text(x + 12, y + 65, "ГЛУБИНА", DIM)
    text(x + 96, y + 65, "2 / 3", TEAL)
    # Instability: a ring that fills clockwise, cut into teeth.
    cx, cy = x + w - 46, y + 46
    ring(cx, cy, 34, 28, 0, 359.9, IRON_LO)
    ring(cx, cy, 33, 29, 0, 359.9, SLATE_LO)
    ring(cx, cy, 33, 29, 0, 151, AMBER, 15)
    ring(cx, cy, 26, 25, 0, 359.9, IRON)
    text(cx, cy - 22, "42", AMBER, align="center")
    text(cx, cy - 4, "НЕСТ", DIM, align="center")
    moss(x + w - 60, y + h - 1, 52, 41)
    vine(x + w - 22, y + h, 22, 42)
    vine(x + w - 34, y + h, 12, 43)
    moss(x + 2, y - 1, 30, 44, down=False)


def hero():
    x, y, w, h = 14, 424, 330, 102
    panel(x, y, w, h, 51)
    # The emblem of the hero in an iron ring lit by the Rift.
    cx, cy = x + 52, y + 51
    glow(cx, cy, 46, TEAL, 0.22)
    ring(cx, cy, 41, 35, 0, 359.9, IRON_LO)
    ring(cx, cy, 40, 36, 0, 359.9, IRON)
    ring(cx, cy, 42, 41, 300, 359.9, IRON_HI)
    ring(cx, cy, 42, 41, 0, 60, IRON_HI)
    ring(cx, cy, 34, 0, 0, 359.9, SLATE_LO)
    ring(cx, cy, 34, 32, 0, 359.9, TEAL_LO)
    sprite("T_ELIcon_VitalHans.png", cx - 24, cy - 24)
    for angle in (45, 135, 225, 315):
        rx = cx + int(math.sin(math.radians(angle)) * 40)
        ry = cy - int(math.cos(math.radians(angle)) * 40)
        rect(rx - 1, ry - 1, 2, 2, IRON_HI)
    text(x + 108, y + 3, "ХАНС", BONE)
    text(x + w - 12, y + 3, "96 / 120", BONE, align="right")
    # Health: slanted shards in an iron channel; the lost ones stay as dark sockets.
    bx, by = x + 108, y + 28
    rect(bx - 3, by - 3, 206, 20, INK)
    rect(bx - 2, by - 2, 204, 18, IRON_LO)
    rect(bx - 1, by - 1, 202, 16, SLATE_LO)
    for index in range(12):
        sx = bx + index * 17
        full = index < 9
        for yy in range(14):
            lean = (13 - yy) // 4
            for xx in range(13):
                color = (RED if yy > 3 else (236, 96, 92)) if full else RED_LO
                if full and yy > 10:
                    color = shade(RED, 0.72)
                put(sx + xx + lean, by + yy, color, 1.0 if full else 0.55)
    # Posture: a thin gold line. Resolve: teal crystals.
    rect(bx - 2, by + 21, 204, 7, INK)
    rect(bx - 1, by + 22, 202, 5, SLATE_LO)
    rect(bx - 1, by + 22, 150, 5, GOLD)
    rect(bx - 1, by + 22, 150, 1, (255, 226, 150))
    text(bx - 2, by + 30, "РЕШИМОСТЬ", DIM)
    for index in range(8):
        px = bx + 112 + index * 11
        lit = index < 5
        for d in range(4):
            rect(px + 3 - d, by + 40 + d, 1 + d * 2, 1, TEAL if lit else TEAL_LO)
            rect(px + 3 - d, by + 47 - d, 1 + d * 2, 1, TEAL_MID if lit else TEAL_LO)
    moss(x + 3, y - 1, 70, 61, down=False)
    moss(x + w - 96, y + h - 1, 88, 62)
    vine(x + 12, y - 2 - 0, 0, 63)
    vine(x + w - 30, y + h, 0, 64)
    for offset, length in ((6, 20), (17, 11), (26, 15)):
        vine(x + offset, y + 4, length, 65 + offset)


def abilities():
    keys = ("ЛКМ", "ЗАЖ", "ПКМ", "E", "Q", "X", "C", "Z")
    icons = ("SwordLight", "SwordHeavy", "Shield", "Dodge", "Anvil", "Bridge", "Sunder", "Ultimate")
    left, top, size, gap = 376, 446, 44, 6
    for index, (key, icon) in enumerate(zip(keys, icons)):
        x = left + index * (size + gap) + (10 if index >= 3 else 0) + (10 if index >= 7 else 0)
        awakening = index == 7
        cooling = index == 5
        slate(x, top, size, size, 71 + index)
        iron_frame(x, top, size, size, 91 + index)
        if awakening:
            glow(x + size // 2, top + size // 2, 34, TEAL, 0.5)
            rect(x + 3, top + 3, size - 6, size - 6, TEAL_LO)
            for corner in ((x + 3, top + 3), (x + size - 5, top + 3), (x + 3, top + size - 5), (x + size - 5, top + size - 5)):
                rect(corner[0], corner[1], 2, 2, TEAL)
        sprite("T_ELIcon_%s.png" % icon, x + 6, top + 6, 2, tint=(120, 130, 136) if cooling else None)
        if cooling:
            rect(x + 3, top + 3, size - 6, size - 6, INK, 0.45)
            rect(x + 3, top + 3 + 22, size - 6, size - 6 - 22, INK, 0.35)
            text(x + size // 2, top + 10, "3", AMBER, align="center")
        # The key on a small riveted plate under the socket.
        plate = max(text_width(key) + 10, 24)
        px = x + (size - plate) // 2
        rect(px - 1, top + size + 3, plate + 2, 21, INK)
        rect(px, top + size + 4, plate, 19, IRON_LO)
        rect(px, top + size + 4, plate, 1, IRON)
        text(x + size // 2, top + size + 2, key, TEAL if awakening else BONE, align="center")
    moss(left - 2, top - 1, 38, 111, down=False)
    moss(left + 5 * (size + gap) + 4, top + size - 1, 30, 112)
    vine(left + 3 * (size + gap) + 4, top + size, 0, 113)


def log():
    x, y, w, h = 632, 286, 314, 134
    panel(x, y, w, h, 131)
    rect(x + 8, y + 8, w - 16, h - 16, (9, 14, 16))
    rect(x + 8, y + 8, w - 16, 1, TEAL_LO)
    rect(x + 8, y + h - 9, w - 16, 1, TEAL_LO)
    lines = (
        ("02:14", (("ПОРТАЛ ", BONE), ("ОТКРЫТ", TEAL))),
        ("02:11", (("ЭЛИТА ", PURPLE), ("ПОВЕРЖЕНА", BONE))),
        ("02:07", (("НАЙДЕН ", BONE), ("АРТЕФАКТ", AMBER))),
        ("02:02", (("+35 ", GREEN), ("ОТГОЛОСКОВ", BONE))),
        ("01:58", (("РАСКОЛ ", GOLD), ("НА ВРАГЕ", DIM))),
        ("01:51", (("ВТОРОЙ ШАНС ", RED), ("ЦЕЛ", DIM))),
    )
    for index, (stamp, parts) in enumerate(lines):
        ly = y + 9 + index * 19
        fade = 1.0 - index * 0.11
        cx = text(x + 14, ly, "[" + stamp + "]", shade(TEAL_MID, fade), shadow=False)
        cx += 6
        for words, color in parts:
            cx = text(cx, ly, words, shade(color, fade), shadow=False)
    # Scan lines of an old screen.
    for yy in range(y + 9, y + h - 9, 3):
        rect(x + 9, yy, w - 18, 1, (0, 0, 0), 0.18)
    moss(x + 4, y - 1, 60, 141, down=False)
    moss(x + w - 50, y - 1, 44, 142, down=False)
    for offset, length in ((w - 14, 26), (w - 24, 14), (w - 33, 19), (10, 12)):
        vine(x + offset, y + 4, length, 150 + offset)


def portal_card():
    x, y, w, h = 690, 96, 256, 118
    panel(x, y, w, h, 161)
    text(x + 12, y + 3, "ПОРТАЛ", DIM)
    text(x + 12, y + 23, "ЯНТАРНЫЙ МЕТРОПОЛИС", AMBER)
    text(x + 12, y + 45, "ТИП", DIM)
    text(x + 56, y + 45, "ЭЛИТА", PURPLE)
    text(x + 12, y + 65, "РИСК", DIM)
    text(x + 12, y + 85, "НАГРАДА", DIM)
    for index in range(5):
        px = x + 110 + index * 16
        rect(px, y + 72, 12, 8, RED if index < 3 else RED_LO)
        rect(px, y + 72, 12, 1, (240, 110, 104) if index < 3 else RED_LO)
        rect(px, y + 92, 12, 8, GOLD if index < 4 else shade(GOLD, 0.3))
        rect(px, y + 92, 12, 1, (255, 226, 150) if index < 4 else shade(GOLD, 0.3))
    text(x + w - 12, y + 85, "F", TEAL, align="right")
    moss(x + w - 80, y - 1, 74, 171, down=False)
    vine(x + w - 18, y + 4, 24, 172)
    vine(x + w - 29, y + 4, 13, 173)
    moss(x + 3, y + h - 1, 40, 174)


def caption():
    text(WIDTH // 2, 48, "ЭСКИЗ ИНТЕРФЕЙСА: ЗАРОСШАЯ РЕЛИКВИЯ", DIM, align="center")


def main():
    backdrop()
    compass()
    goal()
    hero()
    abilities()
    log()
    portal_card()
    caption()
    os.makedirs(OUTPUT, exist_ok=True)
    pixels = []
    for row in canvas:
        wide = []
        for color in row:
            wide.extend([(color[0], color[1], color[2], 255)] * ZOOM)
        for _ in range(ZOOM):
            pixels.append(wide)
    path = os.path.join(OUTPUT, "UI_Relic_Mockup.png")
    write_png(path, WIDTH * ZOOM, HEIGHT * ZOOM, pixels)
    print(path)


if __name__ == "__main__":
    main()
