"""Builds the pixel-art HUD textures (run with: python -I Utilities/MakeUIArt.py).

1. Font: GLYPH:STATE Micro (Assets/Source/Fonts/GlyphstateMicro, its BMFont files) plus the Russian letters of
   Utilities/PixelFontCyrillic.py become a white-on-transparent atlas and the glyph table
   Source/Afterform/Private/UI/PixelFontGlyphs_AF.inl (cell and width of every letter).
2. Icons: draws the 16x16 ability and status icons below (shapes + automatic dark outline).

Output PNGs go to Assets/Export/Aseprite/UI_HUD; Utilities/ImportUIArt.py brings them into /Game/Afterform/UI.
"""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from PngFile import read_png, write_png  # noqa: E402

import ProjectPaths  # noqa: E402
PROJECT = ProjectPaths.PROJECT
ASSET = ProjectPaths.ASSETS
FONT_FOLDER = os.path.join(ASSET, r"Source\Fonts\GlyphstateMicro\bmfont")
FONT_TABLE = os.path.join(FONT_FOLDER, "glyphstate_micro.fnt")
FONT_SHEET = os.path.join(FONT_FOLDER, "glyphstate_micro.png")
# The line of the font is 11 rows tall and its widest letter 9 columns; the game's atlas holds every letter twice as
# large (one font pixel = one pixel of the interface = two screen pixels at the smallest text size).
LINE_ROWS = 11
FONT_ZOOM = 2
CELL_WIDTH = 9 * FONT_ZOOM
CELL_HEIGHT = LINE_ROWS * FONT_ZOOM
ATLAS_COLUMNS = 32
OUTPUT = os.path.join(ASSET, r"Export\Aseprite\UI_HUD")
GLYPH_TABLE = os.path.join(PROJECT, r"Source\Afterform\Private\UI\PixelFontGlyphs_AF.inl")

# Icon palette (one letter per color).
PALETTE = {
    "k": (22, 20, 28, 255),     # outline
    "w": (238, 234, 222, 255),  # highlight
    "l": (178, 182, 196, 255),  # light steel
    "m": (116, 120, 138, 255),  # steel
    "d": (66, 68, 84, 255),     # dark steel
    "b": (128, 76, 48, 255),    # wood / leather
    "B": (78, 44, 30, 255),     # dark leather
    "g": (236, 196, 84, 255),   # gold
    "G": (164, 116, 42, 255),   # dark gold
    "r": (206, 48, 44, 255),    # red
    "R": (120, 22, 28, 255),    # dark red
    "c": (120, 236, 224, 255),  # soul cyan
    "C": (44, 136, 140, 255),   # dark cyan
    "y": (252, 232, 120, 255),  # spark
    "p": (170, 110, 226, 255),  # violet
    "n": (96, 214, 128, 255),   # green
    "o": (244, 148, 44, 255),   # amber
    "O": (168, 84, 24, 255),    # dark amber
    "e": (150, 204, 255, 255),  # cold blue
}


class Icon:
    """A 16x16 pixel canvas with simple drawing helpers."""

    def __init__(self, size=16):
        self.size = size
        self.pixels = [[None] * size for _ in range(size)]

    def put(self, x, y, color):
        """Sets one pixel (ignores pixels outside the canvas)."""
        if 0 <= x < self.size and 0 <= y < self.size:
            self.pixels[y][x] = color

    def line(self, x0, y0, x1, y1, color):
        """Bresenham line."""
        dx, dy = abs(x1 - x0), -abs(y1 - y0)
        sx, sy = (1 if x0 < x1 else -1), (1 if y0 < y1 else -1)
        error = dx + dy
        while True:
            self.put(x0, y0, color)
            if x0 == x1 and y0 == y1:
                break
            twice = 2 * error
            if twice >= dy:
                error += dy
                x0 += sx
            if twice <= dx:
                error += dx
                y0 += sy

    def rect(self, x, y, w, h, color):
        """Filled rectangle."""
        for yy in range(y, y + h):
            for xx in range(x, x + w):
                self.put(xx, yy, color)

    def disk(self, cx, cy, radius, color):
        """Filled circle centered on a pixel corner or center (float center allowed)."""
        for yy in range(self.size):
            for xx in range(self.size):
                if (xx + 0.5 - cx) ** 2 + (yy + 0.5 - cy) ** 2 <= radius * radius:
                    self.put(xx, yy, color)

    def arc(self, cx, cy, radius, start, end, color, width=1.0):
        """Ring segment between two angles in degrees (0 = right, 90 = down)."""
        for yy in range(self.size):
            for xx in range(self.size):
                dx, dy = xx + 0.5 - cx, yy + 0.5 - cy
                distance = math.hypot(dx, dy)
                angle = math.degrees(math.atan2(dy, dx)) % 360
                inside = (start <= angle <= end) if start <= end else (angle >= start or angle <= end)
                if inside and abs(distance - radius) <= width * 0.5:
                    self.put(xx, yy, color)

    def ascii(self, x, y, rows):
        """Stamps a small ASCII drawing ('.' = skip, other letters = palette)."""
        for row_index, row in enumerate(rows):
            for column, letter in enumerate(row):
                if letter != ".":
                    self.put(x + column, y + row_index, letter)

    def outlined(self):
        """Returns RGBA rows with a dark outline around every drawn shape."""
        out = [[PALETTE[c] if c else (0, 0, 0, 0) for c in row] for row in self.pixels]
        for y in range(self.size):
            for x in range(self.size):
                if self.pixels[y][x]:
                    continue
                for nx, ny in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
                    if 0 <= nx < self.size and 0 <= ny < self.size and self.pixels[ny][nx] and self.pixels[ny][nx] != "k":
                        out[y][x] = PALETTE["k"]
                        break
        return out


def icon_sword_light():
    """Quick slash: diagonal sword with a slash trail."""
    icon = Icon()
    icon.line(2, 7, 6, 3, "C")
    icon.line(1, 4, 3, 2, "C")
    icon.line(13, 1, 6, 8, "w")
    icon.line(14, 2, 7, 9, "l")
    icon.put(14, 1, "w")
    icon.line(4, 7, 8, 11, "g")
    icon.line(5, 10, 3, 12, "b")
    icon.put(2, 13, "G")
    icon.put(3, 13, "g")
    icon.put(2, 12, "g")
    return icon


def icon_sword_heavy():
    """Heavy strike: a big sword driven down into the ground."""
    icon = Icon()
    icon.rect(7, 0, 2, 1, "g")
    icon.rect(7, 1, 2, 2, "b")
    icon.rect(3, 3, 10, 2, "g")
    icon.rect(3, 4, 10, 1, "G")
    icon.rect(6, 5, 1, 7, "w")
    icon.rect(7, 5, 2, 7, "l")
    icon.rect(9, 5, 1, 7, "m")
    icon.rect(7, 12, 2, 1, "l")
    icon.rect(1, 13, 14, 2, "d")
    icon.put(3, 11, "y")
    icon.put(2, 10, "y")
    icon.put(12, 11, "y")
    icon.put(13, 10, "y")
    icon.put(4, 12, "y")
    icon.put(11, 12, "y")
    return icon


def icon_shield():
    """Guard: heater shield with a gold cross."""
    icon = Icon()
    for y in range(1, 15):
        half = 6 if y < 9 else max(1, 6 - (y - 8))
        for x in range(8 - half, 8 + half):
            icon.put(x, y, "m" if x < 8 else "d")
    for y in range(1, 15):
        half = 6 if y < 9 else max(1, 6 - (y - 8))
        icon.put(8 - half, y, "l")
        icon.put(8 + half - 1, y, "l")
    icon.rect(2, 1, 12, 1, "l")
    icon.rect(7, 3, 2, 8, "g")
    icon.rect(4, 5, 8, 2, "g")
    return icon


def icon_dodge():
    """Dodge: two chevrons with speed lines."""
    icon = Icon()
    for offset, color in ((0, "w"), (-5, "l")):
        icon.line(7 + offset, 2, 12 + offset, 7, color)
        icon.line(8 + offset, 2, 13 + offset, 7, color)
        icon.line(12 + offset, 8, 7 + offset, 13, color)
        icon.line(13 + offset, 8, 8 + offset, 13, color)
    icon.line(0, 5, 2, 5, "C")
    icon.line(0, 10, 2, 10, "C")
    return icon


def icon_roll():
    """Roll: a circular arrow."""
    icon = Icon()
    icon.arc(8.0, 8.0, 5.5, 40, 320, "w", 2.0)
    icon.ascii(10, 1, ["ww...", ".www.", "..ww.", ".www.", "ww..."])
    icon.line(1, 14, 4, 14, "C")
    return icon


def icon_arrow():
    """Quick shot: a flying arrow."""
    icon = Icon()
    icon.line(2, 13, 12, 3, "b")
    icon.ascii(10, 1, ["..www", "...lw", "....w", ".....", "....."])
    icon.put(11, 2, "l")
    icon.put(13, 4, "l")
    icon.put(12, 3, "l")
    icon.ascii(0, 11, ["r.r..", ".rr..", "rr...", "....."])
    icon.put(1, 14, "R")
    icon.put(3, 14, "R")
    return icon


def icon_bow_draw():
    """Drawn shot: a fully drawn bow with an arrow on the string."""
    icon = Icon()
    icon.arc(13.0, 8.0, 9.0, 125, 235, "b", 1.6)
    icon.line(7, 1, 12, 8, "w")
    icon.line(12, 8, 7, 14, "w")
    icon.line(1, 8, 12, 8, "l")
    icon.put(1, 7, "w")
    icon.put(1, 9, "w")
    icon.put(0, 8, "w")
    icon.put(13, 7, "r")
    icon.put(13, 9, "r")
    icon.put(14, 7, "r")
    icon.put(14, 9, "r")
    return icon


def icon_eye():
    """Scout's aim: an eye inside a reticle."""
    icon = Icon()
    for x in range(1, 15):
        half = round(3.6 * math.sin(math.pi * (x - 0.5) / 14.0))
        for y in range(8 - half, 8 + half):
            icon.put(x, y, "w")
    icon.disk(8.0, 8.0, 2.6, "c")
    icon.rect(7, 7, 2, 2, "k")
    for x, y in ((7, 0), (8, 0), (7, 1), (8, 1), (7, 14), (8, 14), (7, 15), (8, 15)):
        icon.put(x, y, "n")
    return icon


def icon_kick():
    """Kick: a boot with an impact."""
    icon = Icon()
    icon.rect(3, 1, 5, 8, "b")
    icon.rect(3, 1, 5, 1, "B")
    icon.rect(3, 8, 9, 4, "b")
    icon.rect(11, 9, 1, 3, "b")
    icon.put(12, 10, "b")
    icon.put(12, 11, "b")
    icon.rect(3, 12, 10, 1, "B")
    icon.rect(4, 2, 1, 6, "w")
    icon.put(14, 7, "y")
    icon.put(15, 9, "y")
    icon.put(14, 12, "y")
    icon.put(15, 11, "y")
    return icon


def icon_lock():
    """Empty / locked slot: a padlock."""
    icon = Icon()
    icon.arc(8.0, 7.0, 3.5, 180, 360, "m", 1.6)
    icon.rect(4, 7, 1, 1, "m")
    icon.rect(11, 7, 1, 1, "m")
    icon.rect(3, 8, 10, 6, "d")
    icon.rect(3, 8, 10, 1, "m")
    icon.rect(7, 10, 2, 2, "k")
    return icon


def icon_ultimate():
    """Ultimate: a four-pointed star."""
    icon = Icon()
    for i in range(7):
        icon.line(8, 1 + i, 8, 15 - i, "g")
    icon.line(1, 8, 15, 8, "g")
    for r in range(1, 4):
        icon.line(8 - r, 8 - (3 - r), 8 + r, 8 - (3 - r), "g")
        icon.line(8 - r, 8 + (3 - r), 8 + r, 8 + (3 - r), "g")
    icon.rect(7, 7, 3, 3, "y")
    return icon


def icon_ping():
    """Ping marker: a white diamond (tinted with the player's color when drawn)."""
    icon = Icon()
    for y in range(1, 15):
        half = 7 - abs(y - 7.5) + 0.5
        for x in range(16):
            if abs(x + 0.5 - 8) <= half - 0.5:
                icon.put(x, y, "w")
    icon.rect(7, 7, 2, 2, "l")
    return icon


def icon_ping_enemy():
    """Enemy ping: diamond with an exclamation mark."""
    icon = icon_ping()
    icon.rect(7, 4, 2, 5, "R")
    icon.rect(7, 10, 2, 2, "R")
    return icon


def icon_soul():
    """Soul Form: a cyan flame / wisp."""
    icon = Icon()
    icon.disk(8.0, 10.5, 4.2, "c")
    for y in range(2, 9):
        half = (y - 1) * 0.55
        for x in range(16):
            if abs(x + 0.5 - (8 + (8 - y) * 0.25)) <= half:
                icon.put(x, y, "c")
    icon.disk(8.0, 11.0, 2.2, "w")
    icon.put(7, 10, "C")
    icon.put(9, 10, "C")
    return icon


def icon_artifact():
    """Any artifact until each has its own art: a faceted shard, tinted by rarity on the HUD."""
    icon = Icon()
    for y in range(2, 14):
        half = (y - 1) * 0.75 if y < 7 else (13 - y) * 0.8
        for x in range(16):
            if abs(x + 0.5 - 8.0) <= half:
                icon.put(x, y, "w")
    for y in range(7, 13):
        icon.put(8, y, "d")
    return icon


def icon_tempo():
    """Transition Tempo: an even pulse, tinted on the HUD."""
    icon = Icon()
    icon.line(1, 8, 4, 8, "w")
    icon.line(4, 8, 6, 3, "w")
    icon.line(6, 3, 9, 13, "w")
    icon.line(9, 13, 11, 8, "w")
    icon.line(11, 8, 14, 8, "w")
    return icon


def icon_instability():
    """Route Instability: a broken ring with a crack through it, tinted on the HUD."""
    icon = Icon()
    icon.arc(8.0, 8.0, 5.5, 40, 150, "w", 2.0)
    icon.arc(8.0, 8.0, 5.5, 200, 320, "w", 2.0)
    icon.line(9, 1, 7, 6, "w")
    icon.line(7, 6, 10, 9, "w")
    icon.line(10, 9, 7, 14, "w")
    return icon


def icon_stun():
    """Staggered: circling stars."""
    icon = Icon()
    icon.arc(8.0, 9.0, 5.5, 0, 360, "d", 1.0)
    for cx, cy in ((3, 6), (12, 5), (9, 13)):
        icon.put(cx, cy, "y")
        icon.put(cx - 1, cy, "y")
        icon.put(cx + 1, cy, "y")
        icon.put(cx, cy - 1, "y")
        icon.put(cx, cy + 1, "y")
    return icon


def icon_mark():
    """Marked target: a green reticle."""
    icon = Icon()
    icon.arc(8.0, 8.0, 5.5, 0, 360, "n", 1.4)
    icon.rect(7, 0, 2, 5, "n")
    icon.rect(7, 11, 2, 5, "n")
    icon.rect(0, 7, 5, 2, "n")
    icon.rect(11, 7, 5, 2, "n")
    return icon


def icon_run():
    """Sprint: a boot with speed lines."""
    icon = Icon()
    icon.rect(7, 2, 4, 7, "b")
    icon.rect(7, 8, 8, 4, "b")
    icon.rect(7, 12, 8, 1, "B")
    icon.rect(8, 3, 1, 5, "w")
    for y, length in ((4, 4), (7, 5), (10, 4)):
        icon.line(0, y, length - 1, y, "C")
    return icon


def icon_walk():
    """Walk: two footprints."""
    icon = Icon()
    for x, y in ((3, 8), (9, 2)):
        icon.rect(x, y + 1, 4, 4, "l")
        icon.rect(x + 1, y, 2, 1, "l")
        icon.rect(x + 1, y + 6, 2, 2, "l")
    return icon


def icon_weak():
    """Weakened (after a return): a cracked violet heart."""
    icon = Icon()
    icon.disk(5.0, 6.0, 3.6, "p")
    icon.disk(11.0, 6.0, 3.6, "p")
    for y in range(6, 15):
        half = 7.5 - (y - 6) * 0.9
        for x in range(16):
            if abs(x + 0.5 - 8) <= half:
                icon.put(x, y, "p")
    icon.line(8, 3, 6, 7, "k")
    icon.line(6, 7, 9, 10, "k")
    icon.line(9, 10, 7, 13, "k")
    return icon


def icon_protect():
    """Return protection: a soul-colored shield outline."""
    icon = icon_shield()
    for y in range(16):
        for x in range(16):
            if icon.pixels[y][x] in ("m", "d"):
                icon.pixels[y][x] = "C"
            elif icon.pixels[y][x] in ("l", "g"):
                icon.pixels[y][x] = "c"
    return icon


def icon_burn():
    """Burning: an orange flame with a yellow core (GDD 21.6: pulsing flame icon)."""
    icon = Icon()
    for y in range(2, 15):
        # Teardrop: narrow tip at the top, round belly at the bottom, the tip leans right.
        t = (y - 2) / 12.0
        half = 6.0 * math.sin(min(t * 1.25, 1.0) * math.pi / 2.0) if y < 12 else 6.0 - (y - 11) * 1.3
        center = 8.0 + (1.0 - t) * 1.5
        for x in range(16):
            if abs(x + 0.5 - center) <= half:
                icon.put(x, y, "r")
    for y in range(6, 14):
        t = (y - 6) / 7.0
        half = 3.5 * math.sin(min(t * 1.4, 1.0) * math.pi / 2.0) if y < 12 else 3.5 - (y - 11) * 1.2
        for x in range(16):
            if abs(x + 0.5 - 8.3) <= half:
                icon.put(x, y, "g")
    icon.rect(7, 10, 3, 3, "y")
    return icon


def icon_poison():
    """Poison: a green droplet with a bubble and a crack."""
    icon = Icon()
    icon.disk(8.0, 10.0, 4.6, "n")
    for y in range(1, 8):
        half = (y - 0.5) * 0.62
        for x in range(16):
            if abs(x + 0.5 - 8.0) <= half:
                icon.put(x, y, "n")
    icon.put(6, 8, "w")
    icon.put(6, 9, "w")
    icon.put(5, 10, "w")
    icon.disk(10.0, 11.5, 1.2, "C")
    return icon


def icon_curse():
    """Weakening: a broken violet sword (GDD table: "broken sword in UI")."""
    icon = Icon()
    icon.line(12, 2, 8, 6, "p")
    icon.line(13, 3, 9, 7, "p")
    icon.put(13, 2, "w")
    # The break: a gap, then the lower half of the blade slightly offset.
    icon.line(6, 9, 5, 10, "p")
    icon.line(7, 10, 6, 11, "p")
    icon.line(3, 9, 7, 13, "G")
    icon.line(4, 12, 2, 14, "B")
    icon.put(1, 15, "G")
    icon.put(9, 9, "w")
    icon.put(10, 8, "w")
    return icon


def icon_blood():
    """Bleeding: a dark red cut with two falling drops (design table: "red blood drop")."""
    icon = Icon()
    icon.line(3, 2, 11, 7, "R")
    icon.line(3, 3, 11, 8, "r")
    icon.put(4, 3, "w")
    for cx, top, radius in ((6.0, 9, 1.9), (11.0, 10, 2.3)):
        icon.disk(cx, top + 3.0, radius, "r")
        for y in range(top, top + 3):
            half = (y - top + 0.5) * 0.55
            for x in range(16):
                if abs(x + 0.5 - cx) <= half:
                    icon.put(x, y, "r")
    icon.put(10, 12, "w")
    return icon


def icon_shock():
    """Shock: a yellow lightning bolt with blue-white sparks (design table: "lightning icon sparks")."""
    icon = Icon()
    icon.ascii(3, 1, [
        "....yyyy",
        "...yyyy.",
        "..yyyy..",
        ".yyyyyyy",
        "....yyy.",
        "...yyy..",
        "..yyy...",
        ".yyw....",
        ".yw.....",
        "yw......",
    ])
    for x, y in ((1, 3), (13, 6), (12, 12), (2, 13)):
        icon.put(x, y, "c")
    icon.put(13, 2, "w")
    return icon


def icon_signal():
    """Signaled: an amber target dot inside broadcast arcs (the Signal Moth hands the hero to the city's shooters)."""
    icon = Icon()
    icon.disk(8.0, 9.0, 2.0, "g")
    icon.put(7, 8, "w")
    icon.arc(8.0, 9.0, 4.6, 200, 340, "G", 1.2)
    icon.arc(8.0, 9.0, 7.2, 210, 330, "g", 1.2)
    icon.rect(7, 11, 2, 4, "G")
    return icon


def icon_distortion():
    """Distortion: a violet eye split by a crack, its two halves shifted apart, a cyan echo beside it (glitch)."""
    icon = Icon()
    for (dx, dy, color) in ((-1, -1, "C"), (0, 0, "p")):
        icon.arc(8.0 + dx, 8.0 + dy, 5.0, 200, 340, color, 1.2)
        icon.arc(8.0 + dx, 8.0 + dy, 5.0, 20, 160, color, 1.2)
    icon.disk(6.5, 8.0, 1.8, "p")
    icon.disk(10.5, 9.0, 1.8, "c")
    icon.line(8, 1, 7, 6, "w")
    icon.line(7, 6, 9, 10, "w")
    icon.line(9, 10, 8, 15, "w")
    icon.put(13, 3, "c")
    icon.put(2, 13, "p")
    return icon


# ---------- Hero abilities (prototype kit, GDD 18.2 / 18.3) ----------

def icon_anvil():
    """Hans, Anvil Strike: an anvil with a blade striking down on it."""
    icon = Icon()
    icon.rect(3, 10, 11, 2, "m")       # anvil face
    icon.rect(1, 10, 3, 1, "m")        # horn
    icon.rect(6, 12, 5, 2, "d")        # waist
    icon.rect(4, 14, 9, 2, "d")        # foot
    icon.put(4, 10, "l")
    icon.line(9, 1, 9, 8, "l")         # the blade coming down
    icon.line(10, 1, 10, 8, "w")
    icon.rect(7, 0, 5, 1, "G")         # guard
    icon.put(2, 8, "y")
    icon.put(13, 8, "y")
    icon.put(12, 7, "g")
    return icon


def icon_bridge():
    """Hans, Stand on the Bridge: a big shield over the arch of a bridge."""
    icon = Icon()
    icon.arc(8.0, 16.0, 7.0, 180, 360, "d", 1.6)
    icon.rect(1, 15, 14, 1, "d")
    icon.rect(4, 2, 8, 7, "m")
    for y in range(9, 13):
        half = 4 - (y - 9)
        icon.rect(8 - half, y, half * 2, 1, "m")
    icon.line(8, 3, 8, 11, "g")
    icon.line(5, 5, 11, 5, "g")
    icon.put(5, 3, "w")
    return icon


def icon_sunder():
    """Hans, Sundering: Nesk driven into the ground, cracks running out."""
    icon = Icon()
    icon.line(8, 0, 8, 9, "l")
    icon.line(7, 0, 7, 9, "w")
    icon.rect(5, 2, 6, 1, "G")
    icon.rect(7, 0, 2, 1, "b")
    icon.rect(1, 11, 14, 1, "d")
    icon.line(7, 11, 3, 15, "y")
    icon.line(8, 11, 13, 14, "y")
    icon.line(7, 12, 9, 15, "g")
    icon.put(2, 10, "y")
    icon.put(13, 10, "y")
    return icon


def icon_chain_zone():
    """Hans, Grace of the Fall: a ring of chain links around a cracked ground."""
    icon = Icon()
    for index in range(8):
        angle = math.radians(index * 45.0)
        cx, cy = 8.0 + math.cos(angle) * 5.5, 8.0 + math.sin(angle) * 5.5
        icon.disk(cx, cy, 1.4, "g" if index % 2 == 0 else "G")
    icon.line(6, 7, 9, 9, "y")
    icon.line(9, 9, 8, 11, "y")
    return icon


# ---------- Gark (GDD 18.5): the poleaxe Trion, Sentence ----------

def poleaxe_head(icon, x, y, flip=False):
    """Crescent blade of Trion with its back spike, its haft socket at (x, y)."""
    sign = -1 if flip else 1
    icon.arc(x + sign * 3.0, y + 0.5, 3.5, 100 if not flip else 280, 260 if not flip else 80, "l", 1.6)
    icon.arc(x + sign * 3.0, y + 0.5, 3.5, 140 if not flip else 320, 220 if not flip else 40, "w", 0.8)
    icon.put(x - sign * 2, y, "m")
    icon.put(x - sign * 3, y, "d")
    icon.put(x, y, "G")


def icon_poleaxe():
    """Gark, Trion strikes: a poleaxe swung in a wide violet arc."""
    icon = Icon()
    icon.arc(8.0, 9.0, 6.5, 190, 300, "p", 1.0)
    icon.line(3, 14, 11, 4, "b")
    icon.line(4, 14, 12, 4, "B")
    poleaxe_head(icon, 11, 4)
    return icon


def icon_execution():
    """Gark, Executioner's Step: the poleaxe falling on a red mark, speed lines behind."""
    icon = Icon()
    icon.line(8, 1, 8, 10, "b")
    icon.line(9, 1, 9, 10, "B")
    poleaxe_head(icon, 9, 10)
    icon.line(2, 3, 5, 3, "p")
    icon.line(1, 6, 5, 6, "p")
    icon.line(3, 9, 5, 9, "p")
    icon.rect(6, 14, 7, 1, "r")
    icon.put(9, 13, "R")
    return icon


def icon_sentence():
    """Gark, Mask of the Condemned: a blank white mask crossed by a red stroke."""
    icon = Icon()
    for y in range(2, 14):
        half = 5 if y < 10 else 5 - (y - 9)
        icon.rect(8 - half, y, half * 2, 1, "w")
    icon.rect(5, 6, 2, 1, "k")
    icon.rect(9, 6, 2, 1, "k")
    icon.line(3, 13, 13, 3, "r")
    icon.line(3, 12, 12, 3, "R")
    return icon


def icon_verdict():
    """Gark, Verdict: a full circle swept by the poleaxe, the Sentence burning inside."""
    icon = Icon()
    icon.arc(8.0, 8.0, 6.5, 0, 359, "p", 1.2)
    icon.arc(8.0, 8.0, 6.5, 200, 320, "w", 1.0)
    icon.disk(8.0, 8.0, 2.2, "r")
    icon.put(8, 7, "y")
    icon.line(8, 8, 13, 3, "b")
    poleaxe_head(icon, 13, 3)
    return icon


def icon_last_sentence():
    """Gark, Last Sentence: the poleaxe raised over a red seal."""
    icon = Icon()
    icon.arc(8.0, 11.0, 4.5, 0, 359, "r", 1.2)
    icon.disk(8.0, 11.0, 1.6, "R")
    icon.line(8, 1, 8, 9, "b")
    poleaxe_head(icon, 8, 2)
    icon.put(2, 2, "y")
    icon.put(14, 4, "y")
    return icon


def icon_execute():
    """Executable enemy (Gark's threshold): a small skull."""
    icon = Icon()
    icon.disk(8.0, 7.0, 5.0, "w")
    icon.rect(5, 11, 6, 3, "w")
    icon.rect(5, 6, 2, 2, "R")
    icon.rect(9, 6, 2, 2, "R")
    icon.put(8, 9, "k")
    icon.put(6, 13, "k")
    icon.put(8, 13, "k")
    icon.put(10, 13, "k")
    return icon


# ---------- Lancer (GDD 18.8): the spear Raito, Impulse ----------

def spear(icon, x0, y0, x1, y1):
    """Raito from (x0, y0) to its tip at (x1, y1): a dark shaft and a bright head."""
    icon.line(x0, y0, x1, y1, "b")
    dx = 1 if x1 > x0 else (-1 if x1 < x0 else 0)
    dy = 1 if y1 > y0 else (-1 if y1 < y0 else 0)
    icon.put(x1, y1, "w")
    icon.put(x1 - dx, y1 - dy, "l")
    icon.put(x1 - dx * 2, y1 - dy * 2, "l")
    icon.put(x1 - dx * 2 - dy, y1 - dy * 2 + dx, "m")
    icon.put(x1 - dx * 2 + dy, y1 - dy * 2 - dx, "m")


def icon_spear():
    """Lancer, Raito thrusts: a spear thrust forward with speed lines and a bright tip."""
    icon = Icon()
    spear(icon, 1, 14, 14, 1)
    icon.line(1, 9, 5, 5, "c")
    icon.line(6, 15, 10, 11, "c")
    icon.put(14, 1, "y")
    return icon


def icon_spear_heavy():
    """Lancer, Piercing Thrust: a level spear through two marks."""
    icon = Icon()
    spear(icon, 0, 8, 15, 8)
    icon.disk(6.5, 8.5, 2.0, "R")
    icon.disk(11.5, 8.5, 2.0, "R")
    icon.line(0, 8, 15, 8, "b")
    icon.rect(13, 7, 3, 3, "l")
    icon.put(15, 8, "w")
    return icon


def icon_lunge():
    """Lancer, Ash Lunge: a spear far ahead of a trail of ash."""
    icon = Icon()
    spear(icon, 6, 9, 15, 4)
    for x, y in ((1, 12), (3, 11), (5, 11), (2, 14), (4, 13)):
        icon.put(x, y, "m")
    icon.line(0, 10, 5, 8, "d")
    return icon


def icon_hold_line():
    """Lancer, Hold the Line: a spear planted upright on a glowing line."""
    icon = Icon()
    icon.rect(0, 12, 16, 2, "c")
    icon.rect(0, 13, 16, 1, "C")
    spear(icon, 8, 13, 8, 1)
    icon.put(2, 10, "c")
    icon.put(13, 10, "c")
    return icon


def icon_throw_spear():
    """Lancer, Thrown Raito: a spear flying in an arc, a chain hook trailing it."""
    icon = Icon()
    icon.arc(8.0, 14.0, 9.0, 220, 300, "C", 1.0)
    spear(icon, 3, 9, 14, 3)
    icon.line(1, 13, 3, 9, "m")
    icon.put(1, 14, "l")
    return icon


def icon_sky_pierce():
    """Lancer, Sky Pierce: the dragon's head diving with a spear of light."""
    icon = Icon()
    icon.disk(6.0, 5.0, 3.5, "C")
    icon.rect(8, 4, 5, 3, "C")
    icon.put(4, 4, "y")
    icon.line(3, 1, 5, 2, "c")
    icon.line(7, 1, 7, 2, "c")
    icon.line(8, 8, 13, 14, "w")
    icon.line(9, 8, 14, 14, "c")
    icon.put(14, 15, "y")
    return icon


def blaster(icon, x, y):
    """Vex seen from the side, its muzzle to the right of (x, y): a grip, a long body and a red emitter."""
    icon.rect(x, y, 8, 3, "d")
    icon.rect(x + 1, y, 6, 1, "m")
    icon.rect(x + 1, y + 3, 2, 3, "d")
    icon.put(x + 8, y + 1, "r")
    icon.put(x + 9, y + 1, "y")


def icon_blaster():
    """Nemo, Vex: the blaster firing a red bolt."""
    icon = Icon()
    blaster(icon, 1, 8)
    icon.line(11, 9, 15, 9, "r")
    icon.line(12, 8, 14, 8, "R")
    return icon


def icon_blaster_beam():
    """Nemo, Vex Beam: the blaster with a thick charged beam."""
    icon = Icon()
    blaster(icon, 0, 9)
    icon.rect(10, 9, 6, 3, "r")
    icon.rect(10, 10, 6, 1, "y")
    icon.put(11, 7, "y")
    icon.put(13, 13, "y")
    return icon


def saber(icon, x0, y0, x1, y1):
    """Spek from its hilt at (x0, y0) to the tip at (x1, y1): a dark hilt, a pale blade with a red edge."""
    icon.line(x0, y0, x1, y1, "l")
    dx = 1 if x1 > x0 else (-1 if x1 < x0 else 0)
    dy = 1 if y1 > y0 else (-1 if y1 < y0 else 0)
    icon.put(x0, y0, "d")
    icon.put(x0 + dx, y0 + dy, "d")
    icon.put(x0 + dx * 2 - dy, y0 + dy * 2 + dx, "m")
    icon.put(x0 + dx * 2 + dy, y0 + dy * 2 - dx, "m")
    icon.put(x1, y1, "w")


def icon_saber():
    """Nemo, Spek: a diagonal saber with a red cut beside it."""
    icon = Icon()
    saber(icon, 2, 13, 13, 2)
    icon.arc(8.0, 8.0, 7.0, 200, 290, "r", 1.0)
    return icon


def icon_saber_arc():
    """Nemo, Arc Cut: the saber raised and a red energy crescent flying ahead."""
    icon = Icon()
    saber(icon, 1, 14, 7, 2)
    icon.arc(7.0, 8.0, 7.0, 300, 60, "r", 2.0)
    icon.arc(7.0, 8.0, 5.5, 320, 40, "y", 1.0)
    return icon


def icon_protocol():
    """Nemo, Protocol Switch: the blaster and the saber with two arrows turning between them."""
    icon = Icon()
    blaster(icon, 0, 2)
    saber(icon, 6, 14, 15, 9)
    icon.arc(8.0, 8.0, 6.0, 20, 70, "r", 1.0)
    icon.arc(8.0, 8.0, 6.0, 200, 250, "r", 1.0)
    icon.put(13, 6, "y")
    icon.put(2, 10, "y")
    return icon


def icon_servo():
    """Nemo, Servo Step: a solid figure ahead of its flickering red copy."""
    icon = Icon()
    for y in range(3, 14, 2):
        icon.rect(2, y, 4, 1, "R")
    icon.rect(3, 2, 2, 2, "r")
    icon.rect(10, 2, 2, 2, "l")
    icon.rect(9, 4, 4, 6, "m")
    icon.rect(9, 10, 1, 4, "d")
    icon.rect(12, 10, 1, 4, "d")
    icon.line(6, 7, 8, 7, "w")
    return icon


def icon_true_line():
    """Nemo, True Line: a red scan line through a reticle, a broken copy on the side."""
    icon = Icon()
    icon.arc(8.0, 8.0, 5.5, 0, 360, "l", 1.0)
    icon.line(0, 8, 15, 8, "r")
    icon.rect(7, 7, 2, 2, "y")
    icon.put(2, 3, "p")
    icon.put(4, 2, "p")
    icon.put(3, 5, "p")
    return icon


def icon_shell_overload():
    """Nemo, Shell Overload: a red core bursting through the cracked shell."""
    icon = Icon()
    icon.disk(8.0, 8.0, 6.0, "d")
    icon.disk(8.0, 8.0, 3.5, "r")
    icon.disk(8.0, 8.0, 1.6, "y")
    icon.line(8, 0, 8, 2, "y")
    icon.line(8, 13, 8, 15, "y")
    icon.line(0, 8, 2, 8, "y")
    icon.line(13, 8, 15, 8, "y")
    icon.line(11, 4, 13, 2, "r")
    icon.line(4, 11, 2, 13, "r")
    return icon


def icon_computed():
    """Computed enemy (Nemo's True Line): a red square reticle with a dot."""
    icon = Icon()
    for x, y in ((2, 2), (11, 2), (2, 11), (11, 11)):
        icon.rect(x, y, 3, 1, "r")
    for x, y in ((2, 2), (13, 2), (2, 11), (13, 11)):
        icon.rect(x, y, 1, 3, "r")
    icon.rect(7, 7, 2, 2, "y")
    return icon


def pistol(icon, x, y, flip=False):
    """A pistol seen from the side, its muzzle at (x, y) pointing right (left when flip)."""
    step = -1 if flip else 1
    for i in range(6):
        icon.put(x - step * i, y, "m" if i else "l")
        icon.put(x - step * i, y + 1, "d")
    grip_x = x + 4 if flip else x - 5
    icon.rect(grip_x, y + 2, 2, 3, "b")


def icon_pistols():
    """Rice, Lexon and Dikon: two pistols firing amber shots."""
    icon = Icon()
    pistol(icon, 8, 3)
    pistol(icon, 8, 10)
    icon.line(10, 3, 14, 3, "o")
    icon.line(10, 10, 14, 10, "o")
    return icon


def icon_pistols_stream():
    """Rice, Bullet Stream: two pistols and a row of shots."""
    icon = Icon()
    pistol(icon, 6, 3)
    pistol(icon, 6, 10)
    for x in (8, 11, 14):
        icon.put(x, 3, "o")
        icon.put(x, 10, "o")
        icon.put(x - 1, 7, "y")
    return icon


def icon_jet():
    """Rice, Sessil Jet Shift: the jetpack with two flames streaming behind."""
    icon = Icon()
    icon.rect(6, 2, 5, 8, "m")
    icon.rect(7, 3, 3, 2, "l")
    icon.rect(6, 10, 2, 2, "d")
    icon.rect(9, 10, 2, 2, "d")
    icon.line(6, 12, 5, 15, "o")
    icon.line(10, 12, 11, 15, "o")
    icon.put(7, 12, "y")
    icon.put(9, 12, "y")
    icon.line(0, 5, 3, 5, "l")
    icon.line(1, 8, 4, 8, "l")
    return icon


def icon_crossfire():
    """Rice, Crossfire: a wide fan of amber bullets."""
    icon = Icon()
    for angle in (-45, -25, -8, 8, 25, 45):
        radians = math.radians(angle)
        x1 = round(2 + 13 * math.cos(radians))
        y1 = round(8 + 13 * math.sin(radians))
        icon.line(2, 8, x1, y1, "O")
        icon.put(x1, y1, "o")
    icon.rect(1, 7, 3, 3, "d")
    return icon


def icon_amber_burst():
    """Rice, Amber Burst: shots converging on a burning target."""
    icon = Icon()
    icon.disk(11.5, 8.0, 3.0, "o")
    icon.disk(11.5, 8.0, 1.5, "y")
    icon.line(0, 3, 7, 6, "O")
    icon.line(0, 8, 7, 8, "O")
    icon.line(0, 13, 7, 10, "O")
    return icon


def icon_amber_rain():
    """Rice, Amber Rain: a small figure high above with amber shots raining down."""
    icon = Icon()
    icon.rect(7, 1, 2, 2, "l")
    icon.rect(6, 3, 4, 3, "m")
    icon.put(7, 6, "o")
    icon.put(8, 6, "y")
    for x, y in ((2, 9), (5, 11), (8, 9), (11, 12), (14, 10), (3, 14), (12, 15)):
        icon.put(x, y, "o")
        icon.put(x, y - 1, "O")
    return icon


def icon_overheat():
    """Overheated: a pistol glowing red with heat waves."""
    icon = Icon()
    pistol(icon, 11, 9)
    icon.rect(7, 9, 5, 1, "r")
    for x in (6, 9, 12):
        icon.line(x, 2, x - 1, 4, "r")
        icon.line(x - 1, 4, x, 6, "o")
    return icon


def icon_cold_release():
    """Cold release: a pistol with a blue frost spark at the muzzle."""
    icon = Icon()
    pistol(icon, 9, 9)
    icon.line(12, 6, 12, 12, "e")
    icon.line(9, 9, 15, 9, "e")
    icon.put(12, 9, "w")
    icon.put(11, 8, "w")
    icon.put(13, 10, "w")
    return icon


def grenade(icon, x, y):
    """Kumo with its top-left corner at (x, y): a round body, a pin on top."""
    icon.disk(x + 3.0, y + 5.0, 3.0, "d")
    icon.disk(x + 2.5, y + 4.5, 1.2, "m")
    icon.rect(x + 2, y, 2, 2, "l")
    icon.put(x + 4, y, "g")


def icon_moka():
    """Spite, Moka: an open bag with a trinket flying out."""
    icon = Icon()
    icon.rect(2, 8, 9, 7, "b")
    icon.rect(2, 8, 9, 2, "B")
    icon.rect(5, 11, 3, 2, "g")
    icon.line(11, 7, 14, 3, "p")
    icon.put(15, 2, "y")
    icon.put(9, 5, "y")
    return icon


def icon_kumo():
    """Spite, Kumo: a grenade with a spark on its way, bouncing off a line."""
    icon = Icon()
    grenade(icon, 7, 1)
    icon.line(0, 14, 15, 14, "m")
    icon.line(2, 13, 6, 9, "o")
    icon.put(1, 12, "y")
    return icon


def icon_spring():
    """Spite, Jack-in-the-Box: a box with a zigzag spring and a jester's head."""
    icon = Icon()
    icon.rect(3, 11, 10, 4, "p")
    icon.rect(3, 11, 10, 1, "g")
    for y, x in ((10, 6), (9, 9), (8, 6), (7, 9), (6, 7)):
        icon.put(x, y, "l")
        icon.put(x + 1, y, "m")
    icon.rect(6, 2, 4, 4, "w")
    icon.put(7, 3, "k")
    icon.put(5, 1, "r")
    icon.put(10, 1, "g")
    return icon


def icon_gift():
    """Spite, Wrong Gift: a ribboned box with a red fuse."""
    icon = Icon()
    icon.rect(3, 6, 10, 9, "p")
    icon.rect(7, 6, 2, 9, "g")
    icon.rect(3, 9, 10, 2, "g")
    icon.line(7, 5, 4, 2, "r")
    icon.line(8, 5, 11, 2, "r")
    icon.put(12, 1, "y")
    return icon


def icon_target_error():
    """Spite, Target Error: a reticle crossed out in red."""
    icon = Icon()
    icon.arc(8.0, 8.0, 5.5, 0, 360, "l", 1.0)
    icon.line(8, 0, 8, 3, "l")
    icon.line(8, 12, 8, 15, "l")
    icon.line(0, 8, 3, 8, "l")
    icon.line(12, 8, 15, 8, "l")
    icon.line(3, 3, 12, 12, "r")
    icon.line(12, 3, 3, 12, "r")
    return icon


def icon_final_joke():
    """Spite, Final Joke: a jester's mask split in two."""
    icon = Icon()
    icon.rect(3, 3, 5, 9, "w")
    icon.rect(9, 4, 4, 9, "p")
    icon.put(5, 6, "k")
    icon.put(11, 7, "k")
    icon.line(4, 10, 7, 10, "r")
    icon.line(9, 11, 11, 11, "r")
    icon.line(8, 1, 8, 14, "y")
    return icon


def rifle(icon, x, y):
    """Lefo from its butt at (x, y) to the right: a stock, a long barrel and a scope."""
    icon.rect(x, y, 3, 2, "b")
    icon.rect(x + 3, y, 12, 1, "d")
    icon.rect(x + 3, y + 1, 4, 1, "d")
    icon.rect(x + 5, y - 2, 4, 1, "m")
    icon.put(x + 7, y - 1, "m")
    icon.put(x + 5, y + 2, "B")


def icon_rifle():
    """Umas, Lefo: the long rifle and a thin pale shot."""
    icon = Icon()
    rifle(icon, 0, 8)
    icon.line(9, 5, 15, 5, "e")
    icon.put(15, 8, "y")
    return icon


def icon_rifle_butt():
    """Umas, Rifle Butt: the stock striking with an impact."""
    icon = Icon()
    icon.line(14, 2, 6, 9, "d")
    icon.rect(3, 9, 4, 4, "b")
    icon.put(1, 13, "y")
    icon.put(0, 11, "y")
    icon.put(3, 15, "y")
    return icon


def icon_slide():
    """Umas, Relocate Cover: a low figure sliding, with dust behind."""
    icon = Icon()
    icon.rect(9, 7, 2, 2, "l")
    icon.line(9, 9, 13, 12, "m")
    icon.line(8, 9, 12, 12, "m")
    icon.line(11, 12, 15, 12, "d")
    icon.line(0, 14, 15, 14, "d")
    for x, y in ((1, 12), (3, 13), (5, 12), (4, 10)):
        icon.put(x, y, "l")
    return icon


def icon_kit():
    """Umas, Gibson: the bag standing on a bright settled ring."""
    icon = Icon()
    icon.arc(8.0, 11.0, 7.0, 0, 180, "c", 1.0)
    icon.rect(4, 3, 8, 8, "n")
    icon.rect(4, 3, 8, 2, "C")
    icon.rect(7, 6, 2, 3, "l")
    return icon


def icon_drone():
    """Umas, Exima: the drone with a scanning beam below it."""
    icon = Icon()
    icon.rect(3, 3, 10, 4, "n")
    icon.rect(1, 2, 3, 1, "m")
    icon.rect(12, 2, 3, 1, "m")
    icon.rect(6, 4, 4, 2, "e")
    icon.line(7, 8, 3, 14, "c")
    icon.line(8, 8, 12, 14, "c")
    icon.rect(6, 13, 4, 1, "C")
    return icon


def icon_one_line():
    """Umas, One Line: a single bright line through three marks."""
    icon = Icon()
    for x in (3, 8, 13):
        icon.disk(x + 0.5, 8.0, 2.2, "R")
    icon.line(0, 8, 15, 8, "w")
    icon.line(0, 7, 15, 7, "e")
    return icon


def halberd(icon, x0, y0, x1, y1):
    """Lasta from (x0, y0) to its tip at (x1, y1): a dark shaft, an axe blade beside the head."""
    icon.line(x0, y0, x1, y1, "b")
    icon.put(x1, y1, "w")
    icon.rect(x1 - 3, y1 + 1, 3, 3, "l")
    icon.put(x1 - 4, y1 + 2, "m")


def icon_lasta():
    """Callisto, Lasta: a halberd thrust forward, a gold mark at its tip."""
    icon = Icon()
    halberd(icon, 1, 14, 13, 2)
    icon.put(15, 0, "g")
    icon.put(14, 1, "y")
    return icon


def icon_jata():
    """Callisto, Jata: a thin rapier with a guard, an orange gleam along it."""
    icon = Icon()
    icon.line(3, 12, 14, 1, "w")
    icon.line(5, 11, 14, 2, "o")
    icon.line(1, 10, 5, 14, "g")
    icon.line(0, 15, 3, 12, "b")
    return icon


def icon_command_target():
    """Command Target: a gold crown of four corners over a point."""
    icon = Icon()
    icon.rect(3, 4, 10, 2, "g")
    for x in (3, 7, 12):
        icon.rect(x, 2, 1 if x != 7 else 2, 2, "y")
    icon.rect(7, 9, 2, 2, "r")
    icon.line(4, 7, 7, 10, "G")
    icon.line(11, 7, 8, 10, "G")
    return icon


def icon_order_target():
    """Callisto, Order Target: a pointing arm of light at a gold mark."""
    icon = Icon()
    icon.line(0, 13, 9, 6, "l")
    icon.line(0, 14, 9, 7, "m")
    icon.arc(12.0, 4.0, 3.2, 0, 360, "g", 1.0)
    icon.rect(11, 3, 2, 2, "r")
    return icon


def icon_order_assault():
    """Callisto, Order: three gold chevrons going forward."""
    icon = Icon()
    for x in (1, 6, 11):
        icon.line(x, 3, x + 3, 7, "g")
        icon.line(x + 3, 8, x, 12, "y")
    return icon


def icon_order_shield():
    """Order Shield: a gold shield with a banner stripe."""
    icon = Icon()
    icon.rect(3, 2, 10, 7, "g")
    icon.rect(4, 9, 8, 2, "G")
    icon.rect(6, 11, 4, 2, "G")
    icon.rect(7, 13, 2, 1, "G")
    icon.rect(7, 2, 2, 11, "r")
    return icon


def icon_banner():
    """Callisto, Morf: a banner on its pole planted in the ground."""
    icon = Icon()
    icon.rect(3, 1, 2, 14, "m")
    icon.rect(5, 2, 8, 7, "r")
    icon.rect(5, 3, 8, 1, "g")
    icon.rect(8, 9, 2, 2, "R")
    icon.line(0, 15, 8, 15, "d")
    return icon


def icon_archive_of_war():
    """Callisto, Archive of War: three stacked pages with a gold seal."""
    icon = Icon()
    icon.rect(1, 2, 9, 10, "m")
    icon.rect(3, 4, 9, 10, "l")
    icon.rect(5, 6, 9, 9, "w")
    icon.disk(10.0, 11.0, 2.4, "r")
    icon.rect(9, 10, 2, 2, "g")
    return icon


def icon_nori():
    """Zart, Nori: a long pole with rope turns, a soft ring at its end."""
    icon = Icon()
    icon.line(1, 14, 12, 3, "b")
    icon.arc(13.0, 2.5, 2.2, 0, 360, "c", 1.0)
    for x, y in ((5, 10), (8, 7)):
        icon.put(x, y, "w")
    return icon


def icon_nori_slam():
    """Zart, Slam: the pole on the ground with rings going out."""
    icon = Icon()
    icon.rect(7, 1, 2, 11, "b")
    icon.arc(8.0, 12.0, 4.0, 180, 360, "c", 1.0)
    icon.arc(8.0, 12.0, 7.0, 180, 360, "C", 1.0)
    icon.line(0, 13, 15, 13, "m")
    return icon


def icon_carpet():
    """Zart, Musta's Carpet: a patterned way rolling out from a roll."""
    icon = Icon()
    icon.rect(4, 3, 8, 12, "R")
    icon.rect(6, 3, 4, 12, "g")
    icon.rect(7, 5, 2, 2, "R")
    icon.rect(7, 9, 2, 2, "R")
    icon.rect(3, 1, 10, 3, "b")
    return icon


def icon_seal():
    """Zart, Seal: a bright ring with a cross of rule lines."""
    icon = Icon()
    icon.arc(8.0, 8.0, 6.0, 0, 360, "y", 1.5)
    icon.line(8, 3, 8, 12, "g")
    icon.line(3, 8, 12, 8, "g")
    icon.rect(7, 7, 2, 2, "w")
    return icon


def icon_cancel():
    """Zart, Cancel: an open palm before a struck-out mark."""
    icon = Icon()
    icon.arc(8.0, 8.0, 6.0, 0, 360, "r", 1.0)
    icon.line(3, 12, 12, 3, "r")
    icon.rect(6, 7, 5, 6, "l")
    for x in (6, 8, 10):
        icon.rect(x, 4, 1, 4, "l")
    return icon


def icon_closed_protocol():
    """Zart, Closed Protocol: two rings and a lock in the middle."""
    icon = Icon()
    icon.arc(8.0, 8.0, 7.0, 0, 360, "g", 1.0)
    icon.arc(8.0, 8.0, 5.0, 0, 360, "c", 1.0)
    icon.rect(6, 7, 4, 4, "y")
    icon.arc(8.0, 7.0, 1.8, 180, 360, "l", 1.0)
    return icon


def icon_stabilized():
    """Stabilized enemy: a small steady ring with a dot."""
    icon = Icon()
    icon.arc(8.0, 8.0, 4.5, 0, 360, "c", 1.5)
    icon.rect(7, 7, 2, 2, "w")
    return icon


def icon_ebb():
    """Gwil, Ebb: a wave pulling back and an arrow flying forward."""
    icon = Icon()
    icon.arc(5.0, 12.0, 4.0, 180, 330, "C", 1.4)
    icon.arc(9.0, 13.0, 3.0, 180, 340, "c", 1.2)
    icon.line(4, 6, 14, 1, "l")
    icon.line(12, 1, 14, 1, "w")
    icon.line(14, 1, 14, 3, "w")
    icon.put(4, 5, "b")
    icon.put(5, 7, "b")
    return icon


def icon_dexo():
    """Gwil, Dexo Volley: the quiver with three living aquamarine arrows leaving it."""
    icon = Icon()
    icon.rect(3, 8, 4, 7, "b")
    icon.rect(3, 8, 4, 1, "B")
    icon.put(4, 10, "G")
    for x0, y0, x1, y1 in ((5, 7, 12, 1), (6, 8, 14, 5), (4, 7, 7, 1)):
        icon.line(x0, y0, x1, y1, "c")
        icon.put(x1, y1, "w")
    return icon


def icon_snare():
    """Gwil, Coral Snare: a ring of coral spikes closing."""
    icon = Icon()
    icon.arc(8.0, 10.0, 5.5, 0, 360, "r", 1.4)
    for x, y in ((3, 6), (8, 3), (13, 6), (2, 11), (14, 11)):
        icon.line(x, y, 8 + (x - 8) // 2, 10 + (y - 10) // 2, "r")
        icon.put(x, y, "c")
    icon.put(8, 10, "R")
    return icon


def icon_constellation():
    """Gwil, Constellation Kasken: marked stars joined by lines of Focus."""
    icon = Icon()
    stars = [(2, 11), (6, 4), (11, 8), (14, 2)]
    for (x0, y0), (x1, y1) in zip(stars, stars[1:]):
        icon.line(x0, y0, x1, y1, "C")
    for x, y in stars:
        icon.disk(x + 0.5, y + 0.5, 1.5, "c")
        icon.put(x, y, "w")
    return icon


def icon_toria():
    """Okin, Toria: a great mechanical fist."""
    icon = Icon()
    icon.rect(4, 4, 8, 7, "l")
    icon.rect(4, 3, 2, 1, "w")
    icon.rect(7, 3, 2, 1, "w")
    icon.rect(10, 3, 2, 1, "w")
    icon.rect(4, 6, 8, 1, "G")
    icon.rect(6, 11, 4, 3, "g")
    icon.put(7, 8, "y")
    icon.put(8, 8, "y")
    return icon


def icon_leader_grip():
    """Okin, Leader's Grip: an open claw pulling along a line."""
    icon = Icon()
    icon.line(14, 8, 7, 8, "y")
    icon.line(2, 3, 6, 7, "l")
    icon.line(2, 13, 6, 9, "l")
    icon.rect(5, 7, 2, 3, "w")
    icon.put(1, 3, "w")
    icon.put(1, 13, "w")
    return icon


def icon_command_dash():
    """Okin, Command Dash: a fist with speed lines."""
    icon = Icon()
    icon.rect(8, 5, 6, 6, "l")
    icon.rect(13, 6, 2, 4, "w")
    icon.line(1, 5, 6, 5, "y")
    icon.line(3, 8, 7, 8, "y")
    icon.line(1, 11, 6, 11, "y")
    return icon


def icon_pointing_arm():
    """Okin, Pointing Arm: the arm raised, an index finger up, rays around it."""
    icon = Icon()
    icon.rect(7, 2, 2, 5, "w")
    icon.rect(5, 7, 6, 4, "l")
    icon.rect(6, 11, 4, 4, "g")
    icon.put(3, 3, "y")
    icon.put(12, 3, "y")
    icon.put(2, 7, "y")
    icon.put(13, 7, "y")
    return icon


def icon_rift_palm():
    """Okin, Rift Palm: an open palm over a crack."""
    icon = Icon()
    icon.rect(5, 2, 6, 6, "l")
    icon.rect(5, 1, 1, 1, "w")
    icon.rect(7, 1, 1, 1, "w")
    icon.rect(9, 1, 1, 1, "w")
    icon.line(8, 9, 6, 11, "r")
    icon.line(6, 11, 9, 13, "r")
    icon.line(9, 13, 7, 15, "r")
    return icon


def icon_rift_command():
    """Okin, Rift Command: a fist inside a ring of order."""
    icon = Icon()
    icon.arc(8.0, 8.0, 7.0, 0, 360, "y", 1.0)
    icon.rect(5, 5, 6, 6, "l")
    icon.rect(5, 4, 6, 1, "w")
    icon.put(7, 7, "r")
    icon.put(8, 7, "r")
    return icon


def icon_toria_mark():
    """The mark of Toria on an enemy: a target with a fist-shaped core."""
    icon = Icon()
    icon.arc(8.0, 8.0, 6.0, 0, 360, "r", 1.0)
    icon.rect(6, 6, 4, 4, "w")
    icon.rect(7, 1, 2, 3, "y")
    icon.rect(7, 12, 2, 3, "y")
    icon.rect(1, 7, 3, 2, "y")
    icon.rect(12, 7, 3, 2, "y")
    return icon


def icon_stand_first():
    """Okin, Stand First: a figure planted before a wall of arrows."""
    icon = Icon()
    icon.rect(6, 2, 4, 4, "l")
    icon.rect(5, 6, 6, 5, "g")
    icon.rect(5, 11, 2, 3, "g")
    icon.rect(9, 11, 2, 3, "g")
    icon.line(1, 14, 14, 14, "y")
    return icon


def icon_oriss():
    """Frida, Oriss: the censer on its chain with a light inside."""
    icon = Icon()
    icon.line(8, 0, 8, 5, "l")
    icon.rect(5, 6, 6, 6, "y")
    icon.rect(4, 7, 8, 4, "G")
    icon.rect(6, 8, 4, 2, "w")
    icon.rect(6, 12, 4, 1, "G")
    icon.put(3, 3, "w")
    icon.put(13, 4, "w")
    return icon


def icon_ashen_mark():
    """Frida, Ashen Mark: a grey sign under a small shield."""
    icon = Icon()
    icon.disk(8.0, 8.0, 5.5, "m")
    icon.line(5, 5, 11, 11, "w")
    icon.line(11, 5, 5, 11, "w")
    icon.put(8, 1, "y")
    icon.put(8, 14, "y")
    icon.put(1, 8, "y")
    icon.put(14, 8, "y")
    return icon


def icon_ashen_toll():
    """Frida, Ashen Toll: a bell with sound rings."""
    icon = Icon()
    icon.rect(7, 2, 2, 2, "y")
    icon.rect(6, 4, 4, 2, "G")
    icon.rect(5, 6, 6, 3, "G")
    icon.rect(4, 9, 8, 2, "y")
    icon.rect(7, 11, 2, 2, "w")
    icon.arc(8.0, 7.0, 7.0, 330, 30, "w", 1.0)
    icon.arc(8.0, 7.0, 7.0, 150, 210, "w", 1.0)
    return icon


def icon_prayer_veil():
    """Frida, Prayer Veil: a veil falling over a shield."""
    icon = Icon()
    icon.rect(3, 2, 10, 2, "w")
    icon.rect(3, 4, 2, 9, "l")
    icon.rect(11, 4, 2, 9, "l")
    icon.rect(6, 5, 4, 5, "y")
    icon.rect(7, 10, 2, 2, "y")
    return icon


def icon_living_filter():
    """Frida, Living Filter: dark drops drawn into a bright heart."""
    icon = Icon()
    icon.disk(8.0, 8.0, 3.0, "y")
    icon.rect(7, 7, 2, 2, "w")
    icon.line(1, 2, 4, 5, "r")
    icon.line(14, 2, 11, 5, "r")
    icon.line(1, 13, 4, 10, "r")
    icon.line(14, 13, 11, 10, "r")
    return icon


def icon_last_bell():
    """Frida, Sanctuary of the Last Bell: a bell inside a circle."""
    icon = Icon()
    icon.arc(8.0, 8.0, 7.0, 0, 360, "y", 1.0)
    icon.rect(7, 3, 2, 2, "w")
    icon.rect(6, 5, 4, 3, "G")
    icon.rect(4, 8, 8, 2, "y")
    icon.rect(7, 10, 2, 2, "w")
    return icon


def icon_lamp_step():
    """Frida, Lamp Step: a small flame on a trail."""
    icon = Icon()
    icon.rect(7, 3, 2, 2, "w")
    icon.rect(6, 5, 4, 3, "y")
    icon.rect(7, 8, 2, 1, "G")
    icon.line(1, 12, 14, 12, "y")
    icon.line(3, 14, 12, 14, "G")
    return icon


def icon_ward():
    """A shield that takes the next blows: a bright curved plate."""
    icon = Icon()
    icon.rect(4, 3, 8, 7, "w")
    icon.rect(5, 10, 6, 2, "l")
    icon.rect(7, 12, 2, 2, "l")
    icon.rect(6, 5, 4, 4, "y")
    return icon


ICONS = {
    "Toria": icon_toria,
    "LeaderGrip": icon_leader_grip,
    "CommandDash": icon_command_dash,
    "PointingArm": icon_pointing_arm,
    "RiftPalm": icon_rift_palm,
    "RiftCommand": icon_rift_command,
    "ToriaMark": icon_toria_mark,
    "StandFirst": icon_stand_first,
    "Oriss": icon_oriss,
    "AshenMark": icon_ashen_mark,
    "AshenToll": icon_ashen_toll,
    "PrayerVeil": icon_prayer_veil,
    "LivingFilter": icon_living_filter,
    "LastBell": icon_last_bell,
    "LampStep": icon_lamp_step,
    "Ward": icon_ward,
    "Anvil": icon_anvil,
    "Bridge": icon_bridge,
    "Sunder": icon_sunder,
    "ChainZone": icon_chain_zone,
    "Ebb": icon_ebb,
    "Dexo": icon_dexo,
    "Snare": icon_snare,
    "Constellation": icon_constellation,
    "Poleaxe": icon_poleaxe,
    "Execution": icon_execution,
    "Sentence": icon_sentence,
    "Verdict": icon_verdict,
    "LastSentence": icon_last_sentence,
    "Execute": icon_execute,
    "Spear": icon_spear,
    "SpearHeavy": icon_spear_heavy,
    "Lunge": icon_lunge,
    "HoldLine": icon_hold_line,
    "ThrowSpear": icon_throw_spear,
    "SkyPierce": icon_sky_pierce,
    "Lasta": icon_lasta,
    "Jata": icon_jata,
    "CommandTarget": icon_command_target,
    "OrderTarget": icon_order_target,
    "OrderAssault": icon_order_assault,
    "OrderShield": icon_order_shield,
    "Banner": icon_banner,
    "ArchiveOfWar": icon_archive_of_war,
    "Nori": icon_nori,
    "NoriSlam": icon_nori_slam,
    "Carpet": icon_carpet,
    "Seal": icon_seal,
    "Cancel": icon_cancel,
    "ClosedProtocol": icon_closed_protocol,
    "Stabilized": icon_stabilized,
    "Moka": icon_moka,
    "Kumo": icon_kumo,
    "Spring": icon_spring,
    "Gift": icon_gift,
    "TargetError": icon_target_error,
    "FinalJoke": icon_final_joke,
    "Rifle": icon_rifle,
    "RifleButt": icon_rifle_butt,
    "Slide": icon_slide,
    "Kit": icon_kit,
    "Drone": icon_drone,
    "OneLine": icon_one_line,
    "Blaster": icon_blaster,
    "BlasterBeam": icon_blaster_beam,
    "Saber": icon_saber,
    "SaberArc": icon_saber_arc,
    "Protocol": icon_protocol,
    "Servo": icon_servo,
    "TrueLine": icon_true_line,
    "ShellOverload": icon_shell_overload,
    "Computed": icon_computed,
    "Pistols": icon_pistols,
    "PistolsStream": icon_pistols_stream,
    "Jet": icon_jet,
    "Crossfire": icon_crossfire,
    "AmberBurst": icon_amber_burst,
    "AmberRain": icon_amber_rain,
    "Overheat": icon_overheat,
    "ColdRelease": icon_cold_release,
    "Burn": icon_burn,
    "Blood": icon_blood,
    "Shock": icon_shock,
    "Signal": icon_signal,
    "Distortion": icon_distortion,
    "Poison": icon_poison,
    "Curse": icon_curse,
    "SwordLight": icon_sword_light,
    "SwordHeavy": icon_sword_heavy,
    "Shield": icon_shield,
    "Dodge": icon_dodge,
    "Roll": icon_roll,
    "Arrow": icon_arrow,
    "BowDraw": icon_bow_draw,
    "Eye": icon_eye,
    "Kick": icon_kick,
    "Lock": icon_lock,
    "Ultimate": icon_ultimate,
    "Ping": icon_ping,
    "PingEnemy": icon_ping_enemy,
    "Soul": icon_soul,
    "Artifact": icon_artifact,
    "Tempo": icon_tempo,
    "Instability": icon_instability,
    "Stun": icon_stun,
    "Mark": icon_mark,
    "Run": icon_run,
    "Walk": icon_walk,
    "Weak": icon_weak,
    "Protect": icon_protect,
}


def read_font():
    """The letters of GLYPH:STATE Micro: character -> rows of the 11-row line ("#" = lit), as wide as its advance less the gap."""
    import re
    width, height, pixels = read_png(FONT_SHEET)
    letters = {}
    with open(FONT_TABLE, encoding="utf-8") as handle:
        for line in handle:
            if not line.startswith("char "):
                continue
            entry = {key: int(value) for key, value in re.findall(r"(\w+)=(-?\d+)", line)}
            code = entry["id"]
            # The game's text is 16-bit: the emoji copies of the game symbols are left out (their private-use twins stay).
            if code > 0xFFFF or code == 32:
                continue
            lit = []
            for y in range(entry["height"]):
                for x in range(entry["width"]):
                    if pixels[entry["y"] + y][entry["x"] + x][3] > 128:
                        lit.append((x + entry["xoffset"], y + entry["yoffset"]))
            if not lit:
                continue
            shift = -min(0, min(x for x, _ in lit))
            columns = max(entry["xadvance"] - 1, max(x for x, _ in lit) + 1 + shift)
            rows = [["."] * columns for _ in range(LINE_ROWS)]
            for x, y in lit:
                if 0 <= y < LINE_ROWS:
                    rows[y][x + shift] = "#"
            letters[chr(code)] = ["".join(row) for row in rows]
    return letters


def make_font():
    """Builds the font atlas T_PixelFont (GLYPH:STATE Micro plus the Russian letters) and the glyph table for the HUD."""
    from PixelFontCyrillic import GLYPHS, TWINS
    letters = read_font()
    for letter, twin in TWINS.items():
        letters[letter] = letters[twin]
    for letter, (top, drawing) in GLYPHS.items():
        columns = max(len(row) for row in drawing)
        rows = ["." * columns for _ in range(LINE_ROWS)]
        for index, row in enumerate(drawing):
            rows[top + index] = row.ljust(columns, ".")
        letters[letter] = rows

    order = sorted(letters)
    row_count = (len(order) + ATLAS_COLUMNS - 1) // ATLAS_COLUMNS
    width = 1 + ATLAS_COLUMNS * (CELL_WIDTH + 1)
    height = 1 + row_count * (CELL_HEIGHT + 1)
    atlas = [[(255, 255, 255, 0)] * width for _ in range(height)]
    lines = [
        "// Generated by Utilities/MakeUIArt.py from GLYPH:STATE Micro and Utilities/PixelFontCyrillic.py. Do not edit by hand.",
        "// Each entry: character, cell column, cell row, first column of the letter inside the cell, width of the letter.",
        f"// Atlas {width}x{height}, cells {CELL_WIDTH}x{CELL_HEIGHT} with a 1 px grid; one font pixel is {FONT_ZOOM} texels.",
    ]
    for index, letter in enumerate(order):
        column, row_index = index % ATLAS_COLUMNS, index // ATLAS_COLUMNS
        x0 = 1 + column * (CELL_WIDTH + 1)
        y0 = 1 + row_index * (CELL_HEIGHT + 1)
        rows = letters[letter]
        for y, row in enumerate(rows):
            for x, mark in enumerate(row):
                if mark == "#":
                    for zy in range(FONT_ZOOM):
                        for zx in range(FONT_ZOOM):
                            atlas[y0 + y * FONT_ZOOM + zy][x0 + x * FONT_ZOOM + zx] = (255, 255, 255, 255)
        lines.append(f"{{ {ord(letter)}, {column}, {row_index}, 0, {len(rows[0]) * FONT_ZOOM} }},")
    write_png(os.path.join(OUTPUT, "T_PixelFont.png"), width, height, atlas)
    with open(GLYPH_TABLE, "w", encoding="utf-8", newline="\n") as handle:
        handle.write("\n".join(lines) + "\n")
    make_font_preview(letters)


def make_font_preview(letters):
    """A sheet of sample lines in both languages (Saved/UIFontPreview.png, 4x) to look the letters over."""
    samples = [
        "AFTERFORM 0123456789 The quick brown fox jumps over the lazy dog.",
        "АБВГДЕЁЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЫЬЭЮЯ",
        "абвгдеёжзийклмнопрстуфхцчшщъыьэюя",
        "Съешь же ещё этих мягких французских булок, да выпей чаю.",
        "Здоровье 420/500  Стойкость  Цель измерения: Надсмотрщик Кузни",
        "Игрок 2  Игрок 3  ЧАТ  Способности  Ресурс  Бафы и дебафы",
        "ПОРТАЛ НЕСТАБИЛЕН. Не хватает Эфира души. Союзник слишком далеко!",
    ]
    zoom = 4
    width = 2 + max(sum(len(letters.get(c, ["..."])[0]) + 1 if c != " " else 3 for c in line) for line in samples)
    height = 2 + len(samples) * (LINE_ROWS + 2)
    sheet = [[(18, 16, 24, 255)] * (width * zoom) for _ in range(height * zoom)]
    for index, line in enumerate(samples):
        x = 2
        for character in line:
            if character == " ":
                x += 3
                continue
            rows = letters.get(character, letters["?"])
            for y, row in enumerate(rows):
                for column, mark in enumerate(row):
                    if mark == "#":
                        for zy in range(zoom):
                            for zx in range(zoom):
                                sheet[(1 + index * (LINE_ROWS + 2) + y) * zoom + zy][(x + column) * zoom + zx] = (236, 226, 200, 255)
            x += len(rows[0]) + 1
    write_png(os.path.join(PROJECT, r"Saved\UIFontPreview.png"), width * zoom, height * zoom, sheet)


def gray_icon(icon):
    """
    The icon as a two-tone picture for the hero-themed ability slots (owner, 2026-11-16): light parts white, dark parts
    a middle gray, no outline. The HUD tints it with the hero's lightest tone and draws the outline itself in the
    hero's darkest one, so one texture serves every hero's colors.
    """
    rows = []
    for row in icon.pixels:
        out = []
        for mark in row:
            if not mark or mark == "k":
                out.append((0, 0, 0, 0))
                continue
            r, g, b, _ = PALETTE[mark]
            light = (r * 0.3 + g * 0.59 + b * 0.11) / 255.0
            value = 255 if light > 0.42 else 168
            out.append((value, value, value, 255))
        rows.append(out)
    return rows


def make_icons():
    """Writes every icon PNG (and its two-tone gray twin T_Icon_<Name>_Gray)."""
    for name, builder in ICONS.items():
        icon = builder()
        write_png(os.path.join(OUTPUT, f"T_Icon_{name}.png"), icon.size, icon.size, icon.outlined())
        write_png(os.path.join(OUTPUT, f"T_Icon_{name}_Gray.png"), icon.size, icon.size, gray_icon(icon))

    # The health heart is the user's own sprite (Aseprite/Heart.png), copied as is.
    width, height, heart = read_png(os.path.join(ASSET, r"Source\Aseprite\Heart.png"))
    # If the sprite was saved enlarged (every art pixel a uniform NxN block), shrink it back to 1:1.
    for factor in (4, 3, 2):
        if width % factor or height % factor:
            continue
        uniform = all(heart[y][x] == heart[y - y % factor][x - x % factor] for y in range(height) for x in range(width))
        if uniform:
            heart = [[heart[y * factor][x * factor] for x in range(width // factor)] for y in range(height // factor)]
            width, height = width // factor, height // factor
            break
    write_png(os.path.join(OUTPUT, "T_Icon_Heart.png"), width, height, heart)
    print(f"Heart sprite: {width}x{height}")

    # Preview sheet (8x zoom) for a quick look.
    zoom = 6
    columns = 10
    count = len(ICONS)
    rows = (count + columns - 1) // columns
    sheet_width, sheet_height = columns * 18 * zoom, rows * 18 * zoom
    sheet = [[(40, 38, 46, 255)] * sheet_width for _ in range(sheet_height)]
    for index, builder in enumerate(ICONS.values()):
        icon = builder().outlined()
        ox, oy = (index % columns) * 18 + 1, (index // columns) * 18 + 1
        for y in range(16):
            for x in range(16):
                if icon[y][x][3]:
                    for zy in range(zoom):
                        for zx in range(zoom):
                            sheet[(oy + y) * zoom + zy][(ox + x) * zoom + zx] = icon[y][x]
    write_png(os.path.join(PROJECT, r"Saved\UIIconPreview.png"), sheet_width, sheet_height, sheet)


if __name__ == "__main__":
    os.makedirs(OUTPUT, exist_ok=True)
    make_font()
    make_icons()
    print(f"UI art written to {OUTPUT}")
