# -*- coding: utf-8 -*-
"""
A sketch of the interface "Seam of Worlds" (owner, 2026-11-16: make something of the reference pictures, show it first,
do not put it into the game). Nothing here is used by the game: it is one picture to judge the direction by.

Second version, after the owner's remarks on the first ("ash and bone"):
  - one common interface for everything that is not the hero: the compass, the goal, the allies, the boss bar, the
    menus. Its panels are dark glass of the void, edged by a thin seam of light with notched corners, as if each panel
    were a piece cut out of the space between worlds;
  - every hero has an interface of its own: the hero block (the rim around the heart, the colors of the arc) and the
    ability icons follow the hero's palette and look (Hans: iron and forge fire, Gwil: coral and the sea, Nemo: machine
    light, Frida: lamp gold and ash). The bottom strip shows three more heroes;
  - ability icons are bold two-tone pictures on a background of the hero's colors, each with a background of its own
    (a split, rays, a halo, stripes), so no two slots look alike;
  - state icons have no frames: the picture with a dark outline and a shadow;
  - the team chat has no frame: lines of text with an outline over the world.

  python -I -X utf8 Utilities/MakeUIConcept.py
Writes Assets\\Source\\Aseprite\\Concepts\\UI_SeamOfWorlds_Concept.png (drawn at 640 x 480, every pixel x3).
The letters are the game's own pixel font (one font pixel = one pixel here), the icons and the hearts are the game's own
sprites, recolored for the sketch.
"""

import math
import os
import random
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from PngFile import read_png, write_png  # noqa: E402
import ProjectPaths  # noqa: E402

HUD = os.path.join(ProjectPaths.ASSETS, r"Export\Aseprite\UI_HUD")
VITALS = os.path.join(ProjectPaths.ASSETS, r"Source\Aseprite\Vitals")
OUTPUT = os.path.join(ProjectPaths.ASSETS, r"Source\Aseprite\Concepts")
GLYPH_TABLE = os.path.join(ProjectPaths.PROJECT, r"Source\Afterform\Private\UI\PixelFontGlyphs_AF.inl")
WIDTH, HEIGHT, ZOOM = 640, 480, 3
SCENE_HEIGHT = 360

# The common interface: the void's glass, the seam of light, the soul's teal, plain text colors.
INK = (8, 8, 12)
VOID = (16, 15, 24)
VOID_HI = (26, 24, 38)
SEAM = (168, 200, 236)
SEAM_LO = (70, 78, 108)
SOUL = (110, 226, 230)
TEXT = (226, 228, 236)
DIM = (128, 128, 146)
GOLD = (240, 196, 96)
GREEN = (126, 220, 110)
ORANGE = (244, 150, 70)

# The heroes' own palettes, five tones from light to dark like the references: cream, bright, middle, deep, near black.
HEROES = {
    "Hans": {"name": "ХАНС", "ramp": [(244, 230, 196), (240, 164, 64), (186, 58, 40), (96, 26, 26), (34, 14, 16)],
             "rim": "chain", "icons": ["SwordLight", "SwordHeavy", "Shield", "Dodge", "Anvil", "Bridge", "Sunder", "Ultimate"],
             "resource": "РЕШИМОСТЬ", "health": (96, 120)},
    "Gwil": {"name": "ГВИЛ", "ramp": [(246, 232, 210), (244, 132, 112), (46, 156, 156), (20, 72, 82), (10, 28, 34)],
             "rim": "coral", "icons": ["BowDraw", "Arrow", "Ebb", "Dodge", "Dexo", "Snare", "Mark", "Constellation"],
             "resource": "ФОКУС", "health": (62, 90)},
    "Nemo": {"name": "НЕМО", "ramp": [(222, 242, 252), (96, 206, 244), (60, 96, 208), (32, 32, 104), (12, 12, 38)],
             "rim": "machine", "icons": ["Blaster", "BlasterBeam", "Protocol", "Servo", "TrueLine", "ShellOverload", "Computed", "Ultimate"],
             "resource": "ЯЧЕЙКИ", "health": (40, 105)},
    "Frida": {"name": "ФРИДА", "ramp": [(250, 238, 206), (244, 194, 84), (150, 104, 70), (74, 48, 38), (30, 20, 18)],
              "rim": "flame", "icons": ["Oriss", "AshenMark", "PrayerVeil", "LampStep", "AshenToll", "LivingFilter", "Ward", "LastBell"],
              "resource": "БЛАГОДАТЬ", "health": (88, 95)},
}

canvas = [[(0, 0, 0)] * WIDTH for _ in range(HEIGHT)]


# ---------------------------------------------------------------------------------------------- drawing helpers
def put(x, y, color, alpha=1.0):
    """One pixel; alpha below 1 mixes it with what lies there."""
    x, y = int(x), int(y)
    if 0 <= x < WIDTH and 0 <= y < HEIGHT:
        if alpha >= 1.0:
            canvas[y][x] = color
        elif alpha > 0.0:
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


def glow(cx, cy, radius, color, strength=0.5):
    for yy in range(cy - radius, cy + radius + 1):
        for xx in range(cx - radius, cx + radius + 1):
            distance = math.hypot(xx - cx, yy - cy)
            if distance < radius:
                put(xx, yy, color, strength * (1.0 - distance / radius) ** 2)


def disc(cx, cy, radius, color):
    for yy in range(cy - radius - 1, cy + radius + 2):
        for xx in range(cx - radius - 1, cx + radius + 2):
            if math.hypot(xx + 0.5 - cx, yy + 0.5 - cy) <= radius:
                put(xx, yy, color)


def ring(cx, cy, inner, outer, start, end, paint):
    """A band of a ring, angles in degrees clockwise from the top; paint(along 0..1, across 0..1, angle) gives a color."""
    for yy in range(cy - outer - 1, cy + outer + 2):
        for xx in range(cx - outer - 1, cx + outer + 2):
            ox, oy = xx + 0.5 - cx, yy + 0.5 - cy
            distance = math.hypot(ox, oy)
            if inner <= distance < outer:
                angle = math.degrees(math.atan2(ox, -oy))
                if start <= angle <= end:
                    color = paint((angle - start) / max(end - start, 0.01), (distance - inner) / max(outer - inner, 0.01), angle)
                    if color is not None:
                        put(xx, yy, color)


# ---------------------------------------------------------------------------------------------- letters and sprites
def load_font():
    """The game's atlas (two texels per font pixel) read back at one pixel per font pixel."""
    _, _, atlas = read_png(os.path.join(HUD, "T_PixelFont.png"))
    glyphs = {}
    with open(GLYPH_TABLE, encoding="utf-8") as handle:
        for line in handle:
            match = re.match(r"\{\s*(\d+),\s*(\d+),\s*(\d+),\s*(\d+),\s*(\d+)\s*\}", line.strip())
            if not match:
                continue
            code, column, row, first, width = map(int, match.groups())
            x0 = 1 + column * 19 + first
            y0 = 1 + row * 23
            glyphs[chr(code)] = [[atlas[y0 + fy * 2][x0 + fx * 2][3] > 128 for fx in range(width // 2)] for fy in range(11)]
    return glyphs


FONT = load_font()
CAP_TOP = 3  # capitals begin three rows down the cell and are six rows tall


def text_width(string):
    width = 0
    for character in string:
        width += 3 if character == " " else len(FONT.get(character, FONT["?"])[0]) + 1
    return max(width - 1, 0)


def text(x, y, string, color, align="left", outline=True):
    """The game's font; y is the top of the capitals. Returns the x after the text."""
    if align == "right":
        x -= text_width(string)
    elif align == "center":
        x -= text_width(string) // 2
    top = y - CAP_TOP
    for character in string:
        if character == " ":
            x += 3
            continue
        cells = FONT.get(character, FONT["?"])
        width = len(cells[0])
        if outline:
            for fy in range(11):
                for fx in range(width):
                    if cells[fy][fx]:
                        for dx, dy in ((-1, 0), (1, 0), (0, -1), (0, 1), (-1, -1), (1, -1), (-1, 1), (1, 1), (0, 2)):
                            put(x + fx + dx, top + fy + dy, INK, 0.92)
        for fy in range(11):
            for fx in range(width):
                if cells[fy][fx]:
                    put(x + fx, top + fy, color)
        x += width + 1
    return x


def arc_text(cx, cy, radius, start, string, color):
    """Text laid along a ring like the game's DrawPixelTextAlongArc: each letter turned to the ring at its place."""
    for outline_pass in (True, False):
        cursor = 0.0
        for character in string:
            cells = FONT.get(character, FONT["?"])
            width = len(cells[0])
            angle = math.radians(start + math.degrees((cursor + width / 2.0) / radius))
            px, py = cx + math.sin(angle) * radius, cy - math.cos(angle) * radius
            cos, sin = math.cos(angle), math.sin(angle)

            def lit(fx, fy):
                return 0 <= fx < width and 0 <= fy < 11 and cells[fy][fx]

            for yy in range(int(py) - 9, int(py) + 10):
                for xx in range(int(px) - 9, int(px) + 10):
                    dx, dy = xx + 0.5 - px, yy + 0.5 - py
                    # Back into the letter: turned the other way, around the middle of its capitals.
                    fx = int(math.floor(dx * cos + dy * sin + width / 2.0))
                    fy = int(math.floor(-dx * sin + dy * cos + CAP_TOP + 3.0))
                    if outline_pass:
                        if any(lit(fx + ox, fy + oy) for ox in (-1, 0, 1) for oy in (-1, 0, 1)):
                            put(xx, yy, INK, 0.92)
                    elif lit(fx, fy):
                        put(xx, yy, color)
            cursor += width + 1


def read_sprite(path):
    width, height, pixels = read_png(path)
    return width, height, pixels


def sprite(path, x, y, alpha=1.0):
    """A sprite of the game at one pixel per texel."""
    width, height, pixels = read_sprite(path)
    for yy in range(height):
        for xx in range(width):
            r, g, b, a = pixels[yy][xx]
            if a > 40:
                put(x + xx, y + yy, (r, g, b), alpha * a / 255.0)


def icon_path(name):
    return os.path.join(HUD, "T_Icon_%s.png" % name)


def free_icon(name, x, y, glow_color=None):
    """A state icon with no frame (owner, 2026-11-16): the picture, a dark outline around it and a shadow under it."""
    width, height, pixels = read_sprite(icon_path(name))
    lit = {(xx, yy) for yy in range(height) for xx in range(width) if pixels[yy][xx][3] > 40}
    if glow_color is not None:
        glow(x + width // 2, y + height // 2, 11, glow_color, 0.3)
    for xx, yy in lit:
        put(x + xx + 1, y + yy + 2, INK, 0.55)
    for xx, yy in lit:
        for dx, dy in ((-1, 0), (1, 0), (0, -1), (0, 1)):
            if (xx + dx, yy + dy) not in lit:
                put(x + xx + dx, y + yy + dy, INK)
    sprite(icon_path(name), x, y)


# ---------------------------------------------------------------------------------------------- the common interface
def seam_panel(x, y, w, h, title=None):
    """A piece of the void: dark glass, a thin seam of light around it, notched corners, a brighter stitch on the top."""
    for yy in range(h):
        for xx in range(w):
            put(x + xx, y + yy, mix(VOID_HI, VOID, min(1.0, yy / max(h * 0.8, 1))), 0.9)
    notch = 3
    for xx in range(x + notch, x + w - notch):
        put(xx, y, SEAM_LO)
        put(xx, y + h - 1, SEAM_LO)
    for yy in range(y + notch, y + h - notch):
        put(x, yy, SEAM_LO)
        put(x + w - 1, yy, SEAM_LO)
    for step in range(notch + 1):  # the cut corners
        put(x + step, y + notch - step, SEAM_LO)
        put(x + w - 1 - step, y + notch - step, SEAM_LO)
        put(x + step, y + h - 1 - notch + step, SEAM_LO)
        put(x + w - 1 - step, y + h - 1 - notch + step, SEAM_LO)
    # The stitch: the seam is brightest in the middle of the top edge, as if light leaked through it there.
    for xx in range(x + notch, x + w - notch):
        t = 1.0 - abs((xx - x) / max(w - 1, 1) * 2.0 - 1.0)
        put(xx, y, mix(SEAM_LO, SEAM, t ** 1.5))
    glow(x + w // 2, y, 10, SEAM, 0.18)
    if title:
        text(x + 7, y + 6, title, DIM)


def hero_ring(cx, cy, theme, ramp):
    """The rim around the hero's heart in the hero's own look."""
    bright, middle, deep, dark = ramp[1], ramp[2], ramp[3], ramp[4]
    ring(cx, cy, 36, 40, -112, 112, lambda along, across, angle: INK if across < 0.25 or across > 0.75 else None)
    if theme == "chain":
        # Links of a chain: ovals one after the other, every second one turned.
        ring(cx, cy, 37, 39, -110, 110, lambda along, across, angle:
             (bright if int((angle + 110) // 7) % 2 == 0 else deep) if int((angle + 110)) % 7 not in (0,) else INK)
    elif theme == "coral":
        ring(cx, cy, 37, 39, -110, 110, lambda along, across, angle: middle if across < 0.5 else deep)
        for angle in range(-100, 101, 25):
            a = math.radians(angle)
            bx, by = cx + math.sin(a) * 40, cy - math.cos(a) * 40
            for step in range(4):  # a small branch of coral out of the rim
                put(bx + math.sin(a) * step + (step % 2), by - math.cos(a) * step, bright if step == 3 else ramp[1])
    elif theme == "machine":
        ring(cx, cy, 37, 39, -110, 110, lambda along, across, angle:
             INK if int(angle + 110) % 20 < 2 else (middle if across > 0.5 else deep))
        for angle in range(-100, 101, 40):
            a = math.radians(angle)
            disc(int(cx + math.sin(a) * 38), int(cy - math.cos(a) * 38), 1, bright)
    elif theme == "flame":
        ring(cx, cy, 37, 39, -110, 110, lambda along, across, angle: deep if across < 0.5 else middle)
        for angle in range(-96, 97, 24):
            a = math.radians(angle)
            fx, fy = cx + math.sin(a) * 41, cy - math.cos(a) * 41
            for step, color in enumerate((ramp[2], ramp[1], ramp[0])):
                put(fx, fy - step, color)
            put(fx - 1, fy, ramp[2])
            put(fx + 1, fy, ramp[2])


def hero_block(cx, cy, hero, small=False):
    """The block of the owner's sketch in the hero's own look: heart, posture, the arc of health with its edge number."""
    data = HEROES[hero]
    ramp = data["ramp"]
    health, top = data["health"]
    fraction = health / top
    start, end = -105.0, 105.0
    glow(cx, cy, 46, ramp[2], 0.12)
    hero_ring(cx, cy, data["rim"], ramp)
    ring(cx, cy, 24, 36, start - 2, end + 2, lambda along, across, angle: INK)
    edge = start + (1.0 - fraction) * (end - start)

    def paint(along, across, angle):
        if abs(angle - edge) < 1.6:
            return INK
        if angle > edge:
            return ramp[0] if across > 0.85 else (ramp[2] if across < 0.2 else ramp[1])
        return shade(ramp[3], 1.15) if across > 0.8 else ramp[3]

    ring(cx, cy, 25, 35, start, end, paint)
    ring(cx, cy, 20, 23, start - 2, end + 2, lambda along, across, angle: INK)
    ring(cx, cy, 21, 22, start, end, lambda along, across, angle: GOLD if 1.0 - along < 0.8 else shade(GOLD, 0.3))
    middle = 30.0
    number = str(health)
    gap = math.degrees(2.0 / middle)
    arc_text(cx, cy, middle, min(edge + gap, end - gap - math.degrees(text_width(number) / middle)), number, TEXT)
    disc(cx, cy, 19, INK)
    disc(cx, cy, 18, ramp[3])
    disc(cx, cy, 17, mix(ramp[4], INK, 0.5))
    glow(cx, cy, 17, ramp[2], 0.25)
    sprite(os.path.join(VITALS, hero, "Vital%s.png" % hero), cx - 16, cy - 16)
    text(cx - 16, cy + 30, data["name"], ramp[1], align="right")
    text(cx + 16, cy + 30, "%d/%d" % (health, top), TEXT)


def ability_tile(x, y, size, icon, ramp, pattern, state="ready"):
    """A bold two-tone ability picture on a background of the hero's colors; each slot has a background of its own."""
    cx, cy = x + size / 2.0, y + size / 2.0
    back_light, back_dark = (ramp[2], ramp[3]) if state != "awakening" else (ramp[1], ramp[2])
    for yy in range(size):
        for xx in range(size):
            px, py = xx - size / 2.0 + 0.5, yy - size / 2.0 + 0.5
            if pattern == 0:  # split along the diagonal
                light = xx + yy < size
            elif pattern == 1:  # rays from the corner
                light = int(math.degrees(math.atan2(yy + 2, xx + 2)) // 11) % 2 == 0
            elif pattern == 2:  # a halo behind the picture
                light = math.hypot(px, py) < size * 0.36
            else:  # slanted stripes
                light = (xx - yy) // 4 % 2 == 0
            put(x + xx, y + yy, back_light if light else back_dark)
    width, height, pixels = read_sprite(icon_path(icon))
    ox, oy = x + (size - width) // 2, y + (size - height) // 2
    lit = {(xx, yy) for yy in range(height) for xx in range(width) if pixels[yy][xx][3] > 40}
    for xx, yy in lit:  # the dark outline that cuts the picture out of its background
        for dx, dy in ((-1, 0), (1, 0), (0, -1), (0, 1), (1, 1)):
            if (xx + dx, yy + dy) not in lit:
                put(ox + xx + dx, oy + yy + dy, ramp[4])
    for xx, yy in lit:
        r, g, b, _ = pixels[yy][xx]
        light = (r * 0.3 + g * 0.59 + b * 0.11) / 255.0
        put(ox + xx, oy + yy, ramp[0] if light > 0.55 else ramp[1] if light > 0.3 else ramp[2])
    # A thin edge of the darkest tone, and the cooldown as a dark veil with its number.
    for xx in range(size):
        put(x + xx, y, ramp[4])
        put(x + xx, y + size - 1, ramp[4])
    for yy in range(size):
        put(x, y + yy, ramp[4])
        put(x + size - 1, y + yy, ramp[4])
    if state == "cooling":
        rect(x + 1, y + 1, size - 2, size - 2, INK, 0.55)
        text(x + size // 2, y + size // 2 - 3, "3", ORANGE, align="center")
    if state == "awakening":
        glow(int(cx), int(cy), size, ramp[1], 0.25)


def ability_row(left, top, hero, size=22, gap=4, keys=True, per_row=8):
    """The eight slots of a hero; per_row 4 lays them in two rows (the small strip under the scene)."""
    data = HEROES[hero]
    ramp = data["ramp"]
    labels = ("ЛКМ", "ЗАЖ", "ПКМ", "E", "Q", "X", "C", "Z")
    x, y = left, top
    for index, icon in enumerate(data["icons"]):
        if index > 0 and index % per_row == 0:
            x, y = left, y + size + gap
        elif per_row == 8 and index in (3, 7):
            x += 5
        state = "awakening" if index == 7 else "cooling" if index == 5 else "ready"
        ability_tile(x, y, size, icon, ramp, (index * 3 + len(hero)) % 4, state)
        if keys:
            text(x + size // 2, y + size + 4, labels[index], ramp[1] if index == 7 else DIM, align="center")
        x += size + gap
    return x


def resource_strip(left, top, width, hero):
    """The resource over the abilities in the hero's colors: its name, pips, the value."""
    data = HEROES[hero]
    ramp = data["ramp"]
    rect(left, top, width, 11, ramp[4], 0.85)
    rect(left, top + 10, width, 1, ramp[2])
    after = text(left + 4, top + 3, data["resource"], ramp[1])
    count = min(10, max(0, (left + width - 4 - (after + 4)) // 6))
    for index in range(count):
        px = left + width - 4 - (count - index) * 6
        color = ramp[1] if index < 6 else ramp[3]
        rect(px, top + 3, 4, 5, color)
        rect(px, top + 3, 4, 1, ramp[0] if index < 6 else ramp[3])


# ---------------------------------------------------------------------------------------------- the scene behind
def backdrop():
    rng = random.Random(5)
    for y in range(HEIGHT):
        for x in range(WIDTH):
            canvas[y][x] = mix((12, 12, 22), (28, 28, 42), min(y, SCENE_HEIGHT) / SCENE_HEIGHT)
    for _ in range(40):
        w, h = rng.randrange(20, 80), rng.randrange(14, 80)
        x, y = rng.randrange(-20, WIDTH), 160 + rng.randrange(-40, 60) - h // 3
        tone = rng.randrange(20, 36)
        rect(x, y, w, h, (tone, tone + 2, tone + 10))
        rect(x, y, w, 2 + h // 16, (tone + 52, tone + 58, tone + 72))
    for y in range(230, SCENE_HEIGHT):
        for x in range(WIDTH):
            put(x, y, (60, 62, 78), 0.45 + 0.3 * (y - 230) / (SCENE_HEIGHT - 230))
    glow(330, 150, 60, SOUL, 0.35)
    rect(312, 118, 36, 58, (150, 226, 232))
    rect(315, 121, 30, 52, (80, 146, 166))
    rect(312, 214, 16, 34, (24, 22, 28))
    rect(315, 204, 10, 11, (30, 28, 34))
    rect(310, 248, 7, 22, (20, 18, 24))
    rect(323, 248, 7, 22, (20, 18, 24))
    for y in range(SCENE_HEIGHT):
        for x in range(WIDTH):
            put(x, y, (0, 0, 0), 0.25)
    # The strip under the scene: the other heroes' own interfaces.
    rect(0, SCENE_HEIGHT, WIDTH, HEIGHT - SCENE_HEIGHT, (14, 13, 20))
    rect(0, SCENE_HEIGHT, WIDTH, 1, SEAM_LO)


# ---------------------------------------------------------------------------------------------- the common parts
def compass():
    x, y, w, h = 210, 6, 220, 14
    seam_panel(x, y, w, h)
    marks = ("С", "", "", "СВ", "", "", "В", "", "", "ЮВ", "", "", "Ю")
    for index, letter in enumerate(marks):
        px = x + 14 + index * 16
        if letter:
            text(px, y + 5, letter, GOLD if letter == "В" else TEXT, align="center")
        else:
            rect(px, y + 7, 1, 2, DIM)
    for row, width in enumerate((1, 3, 5)):
        rect(x + w // 2 - width // 2, y + h + row, width, 1, SOUL)


def boss_bar():
    x, y, w = 200, 36, 240
    text(320, y, "ВЕСТНИК ЦЕПЕЙ", TEXT, align="center")
    text(320, y + 9, "ФАЗА II", DIM, align="center")
    by = y + 20
    rect(x - 1, by - 1, w + 2, 7, INK)
    rect(x, by, w, 5, VOID)
    rect(x, by, int(w * 0.7), 5, (240, 200, 200), 0.35)
    rect(x, by, int(w * 0.62), 5, (206, 44, 52))
    rect(x, by, int(w * 0.62), 1, (246, 120, 110))
    for tick in (1, 2):
        rect(x + w * tick // 3, by, 1, 5, INK)
    # The seam's ends: two small cuts of light, the same as the panels' corners.
    for side in (x - 4, x + w + 2):
        rect(side, by - 2, 2, 9, SEAM_LO)
        rect(side, by + 1, 2, 3, SEAM)


def goal():
    x, y, w, h = 486, 8, 146, 62
    seam_panel(x, y, w, h, "ЦЕЛЬ ИЗМЕРЕНИЯ")
    text(x + 7, y + 19, "ВЕСТНИК ЦЕПЕЙ", TEXT)
    text(x + 7, y + 33, "ТЕМП", DIM)
    text(x + 35, y + 33, "РОВНЫЙ", GREEN)
    text(x + 7, y + 45, "ГЛУБИНА", DIM)
    text(x + 51, y + 45, "2/3", SOUL)
    cx, cy = x + w - 24, y + 34
    ring(cx, cy, 13, 19, -180, 180, lambda along, across, angle: INK)
    ring(cx, cy, 14, 18, -180, 180, lambda along, across, angle:
         None if ((angle + 180) % 20) < 2.5 else (ORANGE if along < 0.42 else shade(ORANGE, 0.3)))
    text(cx, cy - 3, "42", ORANGE, align="center")


def allies():
    rows = (("ГВИЛ", HEROES["Gwil"]["ramp"][1], 0.7, "34М"), ("ЛАНСЕР", (255, 170, 90), 0.0, "ДУША"))
    for index, (name, color, fraction, right) in enumerate(rows):
        x, y, w, h = 8, 140 + index * 30, 112, 24
        seam_panel(x, y, w, h)
        text(x + 7, y + 6, name, color)
        text(x + w - 7, y + 6, right, SOUL if fraction == 0.0 else DIM, align="right")
        rect(x + 7, y + 16, w - 14, 3, INK)
        rect(x + 7, y + 16, int((w - 14) * (fraction if fraction > 0 else 0.35)), 3, (206, 44, 52) if fraction > 0 else SOUL)


def chat():
    """The team chat with no frame: lines with an outline over the world, an event marked by a small diamond."""
    x, y = 470, 200
    lines = (
        (("ГВИЛ:", HEROES["Gwil"]["ramp"][1]), (" к колодцу!", TEXT), False),
        (("ЛАНСЕР:", (255, 170, 90)), (" герой пал, душа ждёт", DIM), True),
        (("ХАНС:", HEROES["Hans"]["ramp"][1]), (" держу их, иди", TEXT), False),
        (("ЛАНСЕР:", (255, 170, 90)), (" душа снова в оболочке", DIM), True),
    )
    for index, (name, words, event) in enumerate(lines):
        ly = y + index * 12
        cx = x
        if event:
            for row, width in enumerate((1, 3, 1)):
                rect(cx + 1 - width // 2 + 1, ly + row + 1, width, 1, SEAM)
            cx += 6
        cx = text(cx, ly, name[0], name[1])
        text(cx, ly, words[0], words[1])


def states():
    """States around the hero block: free icons, no frames."""
    for index, (icon, color) in enumerate((("Burn", ORANGE), ("Weak", (178, 128, 255)), ("Shield", SOUL))):
        free_icon(icon, 10 + index * 20, 236, color)


def caption():
    text(8, 8, "ЭСКИЗ ИНТЕРФЕЙСА: ШОВ МИРОВ", DIM)
    text(8, 20, "ОБЩЕЕ - ПАНЕЛИ ПУСТОТЫ, ГЕРОЙ - СВОЙ ВИД", shade(DIM, 0.8))


def main():
    backdrop()
    compass()
    boss_bar()
    goal()
    allies()
    chat()
    states()
    # The hero at play: Hans, his own block, resource and abilities.
    hero_block(62, 300, "Hans")
    left = 196
    resource_strip(left, 300, 248, "Hans")
    ability_row(left, 314, "Hans")
    # The strip under the scene: the same parts of three other heroes in their own looks.
    for index, hero in enumerate(("Gwil", "Nemo", "Frida")):
        bx = 6 + index * 212
        hero_block(bx + 50, SCENE_HEIGHT + 58, hero)
        resource_strip(bx + 106, SCENE_HEIGHT + 22, 98, hero)
        ability_row(bx + 108, SCENE_HEIGHT + 38, hero, size=20, gap=4, keys=False, per_row=4)
    caption()
    os.makedirs(OUTPUT, exist_ok=True)
    pixels = []
    for row in canvas:
        wide = []
        for color in row:
            wide.extend([(color[0], color[1], color[2], 255)] * ZOOM)
        for _ in range(ZOOM):
            pixels.append(wide)
    path = os.path.join(OUTPUT, "UI_SeamOfWorlds_Concept.png")
    write_png(path, WIDTH * ZOOM, HEIGHT * ZOOM, pixels)
    print(path)


if __name__ == "__main__":
    main()
