"""Builds the health emblems of the heroes (run with: python -I Tools/MakeVitalArt.py).

Every hero shows health with an emblem of its own (decision of 2026-11-02): Hans a detailed heart wrapped in a chain,
Gwil a coral heart pierced by an arrow, Nemo a power core, Rice a revolver cylinder and so on. The emblems are 32x32
pixel art drawn here with simple shapes, shading and a dark outline; they are placeholders: the team's 2D artist
finishes them from the source files.

Output:
  Assets/Export/Aseprite/UI_HUD/T_ELIcon_Vital<Hero>.png       the game texture (Tools/ImportUIArt.py imports it)
  Assets/Source/Aseprite/Vitals/<Hero>/Vital<Hero>.png         the source for the artist, 1:1
  Assets/Source/Aseprite/Vitals/<Hero>/Vital<Hero>_x8.png      the same, eight times larger, to look at
  Saved/VitalPreview.png                                       all emblems on one sheet
The artist may replace Vital<Hero>.png (same size, 32x32, transparent background) and run this script with --keep,
which then copies the artist's files to the game instead of drawing new ones.
"""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from PngFile import write_png, read_png  # noqa: E402

PROJECT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ASSETS = r"D:\Gamedev\Assets"
EXPORT = os.path.join(ASSETS, r"Export\Aseprite\UI_HUD")
SOURCE = os.path.join(ASSETS, r"Source\Aseprite\Vitals")
SIZE = 32
OUTLINE = (20, 8, 14, 255)


class Canvas:
    """A 32x32 RGBA canvas with shading helpers."""

    def __init__(self):
        self.pixels = [[None] * SIZE for _ in range(SIZE)]

    def put(self, x, y, color):
        """Sets one pixel (ignores pixels outside the canvas)."""
        if 0 <= x < SIZE and 0 <= y < SIZE:
            self.pixels[y][x] = color

    def get(self, x, y):
        """The pixel, or None outside the canvas."""
        return self.pixels[y][x] if 0 <= x < SIZE and 0 <= y < SIZE else None

    def shade(self, mask, ramp, light=(-0.55, -0.85), spread=1.7, base=None):
        """Fills a mask with a color ramp: lit from the top left, a light rim on the lit edges, a dark rim on the others."""
        cells = [(x, y) for y in range(SIZE) for x in range(SIZE) if mask(x, y)]
        if not cells:
            return
        xs = [c[0] for c in cells]
        ys = [c[1] for c in cells]
        cx, cy = (min(xs) + max(xs)) / 2.0, (min(ys) + max(ys)) / 2.0
        rx, ry = max((max(xs) - min(xs)) / 2.0, 1.0), max((max(ys) - min(ys)) / 2.0, 1.0)
        middle = (len(ramp) - 1) / 2.0 if base is None else base
        inside = set(cells)
        for x, y in cells:
            t = -((x - cx) / rx * light[0] * -1 + (y - cy) / ry * light[1] * -1)
            index = middle + t * spread
            if (x - 1, y) not in inside or (x, y - 1) not in inside:
                index += 1
            if (x + 1, y) not in inside or (x, y + 1) not in inside:
                index -= 1
            self.put(x, y, ramp[max(0, min(len(ramp) - 1, int(round(index))))])

    def line(self, points, color, width=1):
        """A polyline through points (floats allowed), width 1 or more."""
        for (x0, y0), (x1, y1) in zip(points, points[1:]):
            steps = int(max(abs(x1 - x0), abs(y1 - y0)) * 2) + 1
            for step in range(steps + 1):
                x = x0 + (x1 - x0) * step / steps
                y = y0 + (y1 - y0) * step / steps
                for dy in range(width):
                    for dx in range(width):
                        self.put(int(round(x - (width - 1) / 2 + dx)), int(round(y - (width - 1) / 2 + dy)), color)

    def outlined(self, color=OUTLINE):
        """RGBA rows with a dark outline around every drawn pixel."""
        out = [[p if p else (0, 0, 0, 0) for p in row] for row in self.pixels]
        for y in range(SIZE):
            for x in range(SIZE):
                if self.pixels[y][x]:
                    continue
                if any(self.get(nx, ny) for nx, ny in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1))):
                    out[y][x] = color
        return out


def heart(cx, cy, scale):
    """The classic heart curve as a mask: (u^2 + v^2 - 1)^3 - u^2 v^3 <= 0."""
    def mask(x, y):
        u = (x + 0.5 - cx) / scale
        v = (cy - (y + 0.5)) / scale * 1.05
        return (u * u + v * v - 1) ** 3 - u * u * v ** 3 <= 0
    return mask


def ellipse(cx, cy, rx, ry):
    """A filled ellipse as a mask."""
    return lambda x, y: ((x + 0.5 - cx) / rx) ** 2 + ((y + 0.5 - cy) / ry) ** 2 <= 1.0


def ring(cx, cy, outer, inner):
    """A ring as a mask."""
    return lambda x, y: inner * inner < (x + 0.5 - cx) ** 2 + (y + 0.5 - cy) ** 2 <= outer * outer


def tube(points, radius):
    """A thick polyline as a mask (vessels, branches, bronchi)."""
    def mask(x, y):
        px, py = x + 0.5, y + 0.5
        for (x0, y0), (x1, y1) in zip(points, points[1:]):
            dx, dy = x1 - x0, y1 - y0
            length = dx * dx + dy * dy
            t = 0.0 if length == 0 else max(0.0, min(1.0, ((px - x0) * dx + (py - y0) * dy) / length))
            if (px - x0 - t * dx) ** 2 + (py - y0 - t * dy) ** 2 <= radius * radius:
                return True
        return False
    return mask


def union(*masks):
    """Pixels in any of the masks."""
    return lambda x, y: any(m(x, y) for m in masks)


def minus(mask, cut):
    """Pixels of mask outside cut."""
    return lambda x, y: mask(x, y) and not cut(x, y)


# Color ramps, dark to light.
BLOOD = [(46, 6, 14, 255), (92, 12, 24, 255), (146, 22, 34, 255), (194, 40, 44, 255), (232, 82, 76, 255), (250, 156, 138, 255)]
VESSEL = [(60, 10, 30, 255), (104, 22, 46, 255), (156, 46, 66, 255), (206, 92, 104, 255)]
STEEL = [(34, 36, 48, 255), (74, 78, 94, 255), (128, 134, 152, 255), (190, 196, 212, 255), (236, 240, 248, 255)]
GOLD = [(84, 52, 14, 255), (146, 98, 30, 255), (204, 152, 52, 255), (240, 200, 92, 255), (255, 240, 170, 255)]
CORAL = [(96, 26, 30, 255), (164, 52, 48, 255), (222, 98, 76, 255), (246, 150, 110, 255), (255, 206, 168, 255)]
IRON = [(22, 20, 26, 255), (48, 44, 54, 255), (82, 76, 88, 255), (124, 116, 128, 255), (170, 162, 170, 255)]
EMBER = [(70, 16, 8, 255), (132, 36, 12, 255), (196, 72, 20, 255), (236, 128, 40, 255), (255, 196, 96, 255)]
CYAN = [(10, 40, 56, 255), (20, 88, 110, 255), (40, 156, 180, 255), (110, 220, 236, 255), (220, 252, 255, 255)]
BRASS = [(70, 44, 18, 255), (128, 86, 34, 255), (186, 134, 56, 255), (226, 186, 100, 255), (250, 230, 170, 255)]
PAPER = [(140, 126, 118, 255), (196, 184, 172, 255), (232, 224, 212, 255), (250, 246, 238, 255)]
PINK = [(98, 30, 46, 255), (160, 62, 80, 255), (212, 110, 124, 255), (240, 162, 168, 255), (255, 214, 214, 255)]
TEAL = [(10, 48, 44, 255), (22, 96, 86, 255), (44, 152, 132, 255), (100, 210, 180, 255), (200, 250, 232, 255)]
VIOLET = [(40, 18, 60, 255), (76, 36, 108, 255), (124, 70, 166, 255), (176, 124, 216, 255)]
FLAME = [(140, 60, 10, 255), (220, 120, 30, 255), (250, 196, 80, 255), (255, 240, 180, 255), (255, 255, 240, 255)]
WOOD = [(70, 40, 22, 255), (118, 74, 40, 255), (160, 110, 62, 255)]


def chain_link(canvas, cx, cy, flat):
    """One chain link: a ring seen from above, or a link seen from the side (alternating along a chain)."""
    if flat:
        canvas.shade(ring(cx, cy, 2.6, 1.2), STEEL, spread=1.2)
    else:
        canvas.shade(ellipse(cx, cy, 1.3, 1.8), STEEL, spread=1.2)


def vital_hans():
    """Hans: a detailed heart with its great vessels, wrapped by a chain (the Forge of Heavenly Chains)."""
    c = Canvas()
    veins = [(30, 26, 64, 255), (56, 50, 110, 255), (92, 88, 160, 255), (140, 140, 206, 255)]
    # Behind the heart: the superior vena cava on the right and the arch of the aorta with its three branches on top.
    c.shade(tube([(22.6, 12), (22.6, 4.5)], 1.5), veins, spread=1.0)
    c.shade(tube([(13.2, 3.4), (12.8, 0.6)], 0.9), VESSEL, spread=0.6)
    c.shade(tube([(15.6, 3.0), (15.6, 0.4)], 0.9), VESSEL, spread=0.6)
    c.shade(tube([(17.8, 3.4), (18.4, 0.8)], 0.9), VESSEL, spread=0.6)
    c.shade(tube([(18.6, 12), (18.6, 7.0), (17.6, 4.4), (15.6, 3.4), (12.8, 4.0), (11.0, 6.2), (10.6, 8.6)], 2.1), VESSEL, spread=1.3)
    # In front: the pulmonary trunk, rising to the left.
    c.shade(tube([(14.4, 12), (13.0, 8.4), (10.2, 6.6), (7.6, 6.8)], 1.8), veins, spread=1.1)
    c.shade(heart(16.0, 19.6, 9.8), BLOOD, spread=1.9)
    # The groove between the ventricles and the coronary vessels: thin dark lines over the muscle.
    dark = BLOOD[1]
    c.line([(17.5, 11), (16.6, 15), (15.4, 20), (13.6, 25)], dark)
    c.line([(16.4, 15.5), (19.6, 17.0), (21.6, 20.5)], dark)
    c.line([(15.6, 19.5), (11.8, 18.5), (9.4, 15.6)], BLOOD[2])
    c.line([(21.6, 12.5), (23.4, 15.5)], BLOOD[2])
    # Light on the left ventricle, the wet shine of muscle.
    for x, y in ((9, 13), (10, 12), (11, 12), (9, 14), (12, 11)):
        c.put(x, y, BLOOD[5])
    c.put(10, 13, (255, 228, 216, 255))
    c.put(20, 13, BLOOD[4])
    c.put(21, 14, BLOOD[4])
    # The chain across the heart, link by link.
    for index in range(8):
        t = index / 7.0
        chain_link(c, 3.5 + 25.0 * t, 24.5 - 9.0 * t + math.sin(t * 3.1) * 1.2, index % 2 == 0)
    return c

def vital_gwil():
    """Gwil: a heart grown of coral, branching and porous (the sea he came from)."""
    c = Canvas()
    shape = heart(16.0, 17.0, 11.0)
    c.shade(shape, CORAL, spread=1.8)
    # Coral branches over the surface and pores between them.
    for points in ([(16, 26), (15, 20), (12, 15), (9, 11)], [(15, 20), (19, 15), (22, 10)], [(12, 15), (14, 11)], [(19, 15), (24, 15)]):
        c.line(points, CORAL[1])
    for x, y in ((10, 14), (13, 18), (20, 12), (18, 18), (11, 19), (22, 17), (16, 23), (8, 12), (24, 11), (17, 13)):
        if shape(x, y):
            c.put(x, y, CORAL[0])
    for x, y in ((9, 10), (10, 9), (21, 9)):
        c.put(x, y, CORAL[4])
    return c


def vital_gark():
    """Gark: a dark, scarred heart sewn up with coarse stitches, the heart of an executioner."""
    c = Canvas()
    dark = [(30, 6, 10, 255), (62, 12, 18, 255), (98, 20, 26, 255), (134, 34, 38, 255), (176, 70, 70, 255)]
    c.shade(heart(16.0, 17.0, 11.0), dark, spread=1.6)
    scar = (200, 150, 130, 255)
    c.line([(9, 10), (14, 15), (17, 21), (20, 26)], (40, 8, 12, 255))
    for x, y in ((10, 9), (12, 13), (14, 14), (15, 18), (17, 20), (18, 24)):
        c.put(x - 1, y + 1, scar)
        c.put(x + 1, y - 1, scar)
    c.line([(20, 9), (24, 13)], (40, 8, 12, 255))
    c.put(21, 12, scar)
    c.put(23, 10, scar)
    return c


def vital_lancer():
    """Lancer: the dragon's heart, dark scales split by veins of fire."""
    c = Canvas()
    shape = heart(16.0, 17.0, 11.0)
    c.shade(shape, [(40, 14, 10, 255), (80, 26, 16, 255), (124, 40, 20, 255), (166, 62, 28, 255), (204, 96, 44, 255)], spread=1.4)
    fire = [(255, 150, 40, 255), (255, 210, 110, 255)]
    for points in ([(16, 9), (15, 14), (16, 19), (15, 25)], [(15, 14), (10, 12), (7, 14)], [(16, 19), (21, 16), (25, 12)], [(15, 14), (20, 11)]):
        c.line(points, fire[0])
    c.shade(ellipse(15.5, 17.5, 2.2, 2.2), [fire[0], fire[1], (255, 250, 220, 255)], spread=0.6)
    return c


def vital_nemo():
    """Nemo: a power core, a hexagon with a glowing heart of light and circuit lines."""
    c = Canvas()

    def hexagon(x, y):
        px, py = x + 0.5 - 16, y + 0.5 - 16
        return abs(py) <= 12 and abs(px) * 0.866 + abs(py) * 0.5 <= 12 * 0.866
    c.shade(hexagon, STEEL, spread=1.4)
    c.shade(ellipse(16, 16, 7, 7), CYAN, spread=1.2, base=2.5)
    c.shade(ellipse(16, 16, 3.5, 3.5), CYAN, spread=0.6, base=4)
    for points in ([(4, 16), (8, 16)], [(24, 16), (28, 16)], [(16, 4), (16, 8)], [(16, 24), (16, 28)]):
        c.line(points, CYAN[3])
    return c


def vital_rice():
    """Rice: a hot heart, its cracks glowing amber like the barrels after a long burst."""
    c = Canvas()
    shape = heart(16.0, 17.0, 11.0)
    c.shade(shape, BLOOD, spread=1.7)
    amber = (255, 168, 40, 255)
    for points in ([(11, 9), (13, 13), (11, 17), (14, 22)], [(20, 10), (18, 15), (21, 19)], [(13, 13), (17, 14)]):
        c.line(points, amber)
    for x, y in ((12, 11), (19, 13), (13, 20), (20, 18)):
        c.put(x, y, (255, 236, 160, 255))
    return c


def vital_spite():
    """Spite: a wind-up clockwork heart with a key in its side, a toy that laughs."""
    c = Canvas()
    shape = heart(15.0, 17.0, 10.5)
    c.shade(shape, [(70, 20, 60, 255), (124, 36, 100, 255), (182, 62, 142, 255), (226, 112, 182, 255), (250, 176, 220, 255)], spread=1.6)
    c.shade(ring(15, 17, 5.2, 3.6), BRASS, spread=0.8, base=2.5)
    c.put(15, 13, BRASS[4])
    c.line([(15, 17), (15, 14)], BRASS[1])
    c.line([(15, 17), (17, 18)], BRASS[1])
    # The key on the right side.
    c.line([(25, 17), (29, 17)], STEEL[2])
    c.shade(ring(29.5, 14.5, 2.2, 0.8), STEEL, spread=0.6)
    c.shade(ring(29.5, 19.5, 2.2, 0.8), STEEL, spread=0.6)
    return c


def vital_umas():
    """Umas: two lungs and the windpipe, his Breath."""
    c = Canvas()
    c.shade(tube([(16, 2), (16, 11)], 1.6), PINK, spread=0.8, base=2)
    c.shade(ellipse(10.5, 18, 6.5, 10), PINK, spread=1.6)
    c.shade(ellipse(21.5, 18, 6.5, 10), PINK, spread=1.6)
    c.line([(16, 11), (13, 13), (10, 18)], PINK[0])
    c.line([(16, 11), (19, 13), (22, 18)], PINK[0])
    c.line([(12, 15), (8, 17)], PINK[1])
    c.line([(20, 15), (24, 17)], PINK[1])
    for y in range(3, 11, 2):
        c.put(15, y, PINK[3])
        c.put(16, y, PINK[3])
    return c


def vital_zart():
    """Zart: a heart held shut by a stabilizing seal, its rune burning teal."""
    c = Canvas()
    c.shade(heart(16.0, 17.0, 11.0), BLOOD, spread=1.6)
    c.shade(ring(16, 17, 7.5, 5.8), TEAL, spread=0.6, base=3)
    rune = TEAL[4]
    c.line([(16, 12), (16, 22)], rune)
    c.line([(12, 15), (20, 15)], rune)
    c.line([(13, 20), (16, 18), (19, 20)], rune)
    return c


def vital_callisto():
    """Callisto: a gilded heart, the command that beats where his head is not."""
    c = Canvas()
    c.shade(heart(16.0, 17.5, 11.0), GOLD, spread=1.8)
    for points in ([(16, 10), (16, 25)], [(10, 14), (22, 14)]):
        c.line(points, GOLD[1])
    c.shade(ellipse(16, 14.5, 2.4, 2.4), [(120, 10, 20, 255), (210, 30, 40, 255), (255, 140, 140, 255)], spread=0.8)
    for x, y in ((9, 10), (10, 9), (21, 9)):
        c.put(x, y, GOLD[4])
    return c


def vital_okin():
    """Okin: a heart inside a steel gear, the beat of his mechanical arm."""
    c = Canvas()

    def gear(x, y):
        px, py = x + 0.5 - 16, y + 0.5 - 16
        radius = math.hypot(px, py)
        angle = math.atan2(py, px)
        tooth = 1.0 if math.cos(angle * 8) > 0.35 else 0.0
        return radius <= 11.0 + tooth * 2.5 and radius >= 0
    c.shade(gear, STEEL, spread=1.4)
    c.shade(ellipse(16, 16, 8, 8), IRON, spread=0.6, base=1)
    c.shade(heart(16.0, 16.8, 5.6), BLOOD, spread=1.2)
    return c


def vital_frida():
    """Frida: a flame burning inside her ribs, the light she cleanses with."""
    c = Canvas()
    bone = [(110, 96, 84, 255), (170, 156, 138, 255), (220, 210, 192, 255), (248, 242, 228, 255)]
    c.shade(tube([(16, 3), (16, 29)], 1.2), bone, spread=0.5, base=2)
    for row in range(5):
        y = 7 + row * 4.5
        width = 11 - abs(row - 2) * 1.5
        c.shade(tube([(16, y), (16 - width * 0.6, y + 1), (16 - width, y + 3.5)], 1.0), bone, spread=0.6, base=2)
        c.shade(tube([(16, y), (16 + width * 0.6, y + 1), (16 + width, y + 3.5)], 1.0), bone, spread=0.6, base=2)
    c.shade(ellipse(16, 18, 4.2, 7.5), FLAME, spread=1.2, base=2.5)
    c.shade(ellipse(16, 20, 2, 3.8), FLAME, spread=0.4, base=4)
    return c

VITALS = {
    "Hans": vital_hans,
    "Gwil": vital_gwil,
    "Gark": vital_gark,
    "Lancer": vital_lancer,
    "Nemo": vital_nemo,
    "Rice": vital_rice,
    "Spite": vital_spite,
    "Umas": vital_umas,
    "Zart": vital_zart,
    "Callisto": vital_callisto,
    "Okin": vital_okin,
    "Frida": vital_frida,
}


def enlarge(rows, zoom):
    """Rows scaled up by an integer factor (nearest)."""
    return [[pixel for pixel in row for _ in range(zoom)] for row in rows for _ in range(zoom)]


def main():
    keep = "--keep" in sys.argv
    os.makedirs(EXPORT, exist_ok=True)
    sheet_columns = 6
    zoom = 6
    sheet_rows = (len(VITALS) + sheet_columns - 1) // sheet_columns
    sheet = [[(40, 38, 46, 255)] * (sheet_columns * (SIZE + 2) * zoom) for _ in range(sheet_rows * (SIZE + 2) * zoom)]
    for index, (hero, builder) in enumerate(VITALS.items()):
        folder = os.path.join(SOURCE, hero)
        os.makedirs(folder, exist_ok=True)
        source = os.path.join(folder, f"Vital{hero}.png")
        if keep and os.path.exists(source):
            # The artist's file wins: it goes to the game as it is.
            _, _, rows = read_png(source)
        else:
            rows = builder().outlined()
            write_png(source, SIZE, SIZE, rows)
            write_png(os.path.join(folder, f"Vital{hero}_x8.png"), SIZE * 8, SIZE * 8, enlarge(rows, 8))
        write_png(os.path.join(EXPORT, f"T_ELIcon_Vital{hero}.png"), SIZE, SIZE, rows)
        ox, oy = (index % sheet_columns) * (SIZE + 2) + 1, (index // sheet_columns) * (SIZE + 2) + 1
        for y in range(SIZE):
            for x in range(SIZE):
                if rows[y][x][3]:
                    for zy in range(zoom):
                        for zx in range(zoom):
                            sheet[(oy + y) * zoom + zy][(ox + x) * zoom + zx] = rows[y][x]
    write_png(os.path.join(PROJECT, r"Saved\VitalPreview.png"), len(sheet[0]), len(sheet), sheet)
    print(f"{len(VITALS)} emblems written to {EXPORT} and {SOURCE}")


if __name__ == "__main__":
    main()
