"""Draws the heroes' health hearts and their animations for the artist (run with: python Utilities/MakeHeartArt.py;
the GIF previews need Pillow, everything else is plain Python).

Owner's orders of 2026-11-07:
  - every hero's health emblem is a heart, five states: 100%, 75%, 50%, 25%, 0%;
  - nothing drains: the heart itself changes, every heart breaks in its own way;
  - each heart comes from the hero's look and lore (sheet HERO LORE of Afterform_GameData), not from the resource;
  - rich colours, no weapons on the hearts; the hearts are animated.

How each one breaks (the idea, so the artist can keep it):
  Hans      polished steel with his red and white knight's sash: Talos's hammer dents it, the dents crack red-hot,
            the sash tears, at 0% one blow has split it in two
  Gwil      living coral of the Coral Theatre: it bleaches like a dying reef, branches break off, one spark stays
  Gark      a porcelain mask on a violet heart: the mask peels away and leaves a faceless mirror of the river
  Lancer    a dragon's heart: pulled apart from both sides, its golden sinews snap one by one
  Nemo      a steel shell round a heart of cyan light: the core overloads, its glass cracks, the lines go dark,
            at 0% the glass is broken and three last trajectories blink over the shell
  Rice      a neon sign of the Amber Metropolis: tube segments die, the heartbeat line flattens, the glass breaks
  Spite     a harlequin toy: diamonds pop out one by one, at 0% the spring of a jack-in-the-box sticks out
  Umas      an emerald crystal throwing rainbows: it shatters into shards that drift apart (false perspective)
  Zart      a heart held in a stabilizing gyroscope: the rings break, the anomaly glitches it apart
  Callisto  royal velvet with gold filigree and his seal: it is erased from history, at 0% only the cut line is left
  Okin      half living heart, half machine like his arm Toria: the bolts of the seam pop, the machine half works
            loose, at 0% it has fallen away
  Frida     "a bell instead of a heart", full of light: it crumbles to ash that drifts away, the light goes out

Animation: 8 frames at 10 frames a second, a loop. Every heart beats (a short swell; at 25% the beat is quicker and
weaker, at 0% there is none) and has motion of its own (embers, bubbles, blinking eyes, running pulse, turning rings...).

Placeholders for the team's 2D artist: nothing goes into the game. Output (one folder to hand over):
  Hearts/<Hero>/Heart<Hero>_100.png ... _000.png         32x32 still frame, transparent background
  Hearts/<Hero>/Heart<Hero>_<Fill>_Anim.png              8 frames of 32x32 in a row (256x32), the animation
  Hearts/<Hero>/Preview/Heart<Hero>_<Fill>_x8.png        the still frame eight times larger
  Hearts/<Hero>/Preview/Heart<Hero>_<Fill>_x6.gif        the animation six times larger, to watch
  Hearts/HeartSheet.png, Hearts/HeartSheet.gif           all heroes and states on one sheet, still and moving
  Hearts/ReadMe_Rus.txt, ReadMe_Eng.txt
(Hearts = Assets/Source/Aseprite/Hearts.) The game textures will be T_Icon_Heart<Hero>_<Fill>.
"""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from MakeVitalArt import Canvas, heart, ellipse, ring, tube, SIZE, enlarge  # noqa: E402
from PngFile import write_png  # noqa: E402

import ProjectPaths  # noqa: E402
OUTPUT = os.path.join(ProjectPaths.ASSETS_SOURCE, "Aseprite", "Hearts")
FILLS = (100, 75, 50, 25, 0)
FRAMES = 8
FRAME_MS = 100
CX, CY, SCALE = 16.0, 16.5, 10.4
# The swell of the heartbeat for each frame, by stage (100% ... 0%): quicker and weaker as the hero weakens.
BEATS = ((0, 0.7, 0.3, 0, 0, 0, 0, 0), (0, 0.7, 0.3, 0, 0, 0, 0, 0), (0, 0.6, 0.2, 0, 0, 0, 0, 0),
         (0, 0.45, 0, 0, 0, 0.45, 0, 0), (0, 0, 0, 0, 0, 0, 0, 0))
BEAT = 0.0  # swell of the frame being drawn, added to every heart's size


def H(scale=SCALE, cy=CY, cx=CX):
    """The heart shape of the frame being drawn (it swells with the beat)."""
    return heart(cx, cy, scale + BEAT)


def ramp(*hexes):
    """A colour ramp from HEX codes, dark to light."""
    return [tuple(int(h.lstrip("#")[i:i + 2], 16) for i in (0, 2, 4)) + (255,) for h in hexes]


def rgb(hex_code):
    """One colour from a HEX code."""
    return ramp(hex_code)[0]


def noise(x, y, seed=0):
    """A fixed pseudo-random value 0..1 for a pixel (the same every run)."""
    n = (x * 374761393 + y * 668265263 + seed * 2147483647) & 0xFFFFFFFF
    n = ((n ^ (n >> 13)) * 1274126177) & 0xFFFFFFFF
    return ((n ^ (n >> 16)) & 0xFFFF) / 65535.0


def cells(mask):
    """All pixels of a mask."""
    return [(x, y) for y in range(SIZE) for x in range(SIZE) if mask(x, y)]


def edge_depth(mask):
    """For each pixel of a mask, how many steps it lies from the outside (1 = on the edge)."""
    inside = set(cells(mask))
    depth = {}
    frontier = [p for p in inside if any((p[0] + dx, p[1] + dy) not in inside for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)))]
    for p in frontier:
        depth[p] = 1
    level = 1
    while frontier:
        level += 1
        nxt = []
        for x, y in frontier:
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                q = (x + dx, y + dy)
                if q in inside and q not in depth:
                    depth[q] = level
                    nxt.append(q)
        frontier = nxt
    return depth


def shifted(canvas, dx, dy, keep=None):
    """A canvas moved by whole pixels; `keep(x, y)` picks which source pixels move (the rest are dropped)."""
    out = Canvas()
    for y in range(SIZE):
        for x in range(SIZE):
            p = canvas.get(x, y)
            if p and (keep is None or keep(x, y)):
                out.put(x + dx, y + dy, p)
    return out


def paste(target, source):
    """Draws every pixel of source over target."""
    for y in range(SIZE):
        for x in range(SIZE):
            p = source.get(x, y)
            if p:
                target.put(x, y, p)


def shine(canvas, color, points=((10, 10), (11, 9), (10, 11), (12, 9))):
    """A small highlight on the upper left lobe."""
    for x, y in points:
        canvas.put(x, y, color)


def pulse(frame, low, high, period=FRAMES, offset=0):
    """A colour going from low to high and back over `period` frames."""
    t = 0.5 - 0.5 * math.cos(2 * math.pi * ((frame + offset) % period) / period)
    return tuple(int(low[i] + (high[i] - low[i]) * t) for i in range(3)) + (255,)


# ---------------------------------------------------------------------------------------------
# Hans: hammer blows on polished steel.
# ---------------------------------------------------------------------------------------------

# Where Talos's hammer strikes: (x, y, stage of the blow).
BLOWS = ((20, 11, 1), (10, 18, 2), (20, 21, 3))


def hans(stage, frame=0):
    """Hans held the bridge until Talos's forge hammer broke his armour. A heart of polished steel with his red and
    white knight's sash and a gold chain-link sigil; every blow leaves a dent that cracks red-hot, the sash tears, and
    at 0% one blow has split the heart in two with the forge glowing in the break."""
    shape = H()
    steel = ramp("#0E1628", "#22385A", "#3A6294", "#6A9ACE", "#B4D8F6", "#FFFFFF")
    c = Canvas()
    c.shade(shape, steel, spread=2.1)
    # A glint sweeps over the steel while it is whole.
    if stage <= 1:
        band = -6 + frame * 5
        for x, y in cells(shape):
            if abs((x - y) - band) <= 0 and noise(x, y, 7) < 0.9:
                c.put(x, y, steel[5])
    shine(c, steel[5])
    # The sash across the heart from the upper right lobe to the lower left, white with two crimson stripes; it tears
    # with the damage (a notch, then a cut, then a loose end hanging).
    sash = Canvas()
    for x, y in cells(shape):
        d = y + x * 0.62 - 24.0
        if 0.0 <= d <= 5.0:
            if stage >= 2 and 9 <= x <= 10 and d > 2.4:
                continue
            if stage >= 3 and 17 <= x <= 18:
                continue
            color = rgb("#D0102E") if 1.0 <= d < 2.2 or 3.0 <= d < 4.2 else rgb("#FAF4EC")
            if d < 1.0 and (x + y) % 2 == 0:
                color = rgb("#FFFFFF")
            if d >= 4.2:
                color = rgb("#9A8E86")
            sash.put(x, y, color)
    paste(c, sash)
    if stage >= 3:
        # The torn end hangs down.
        for x, y in ((16, 21), (16, 22), (17, 23), (16, 24)):
            if shape(x, y):
                c.put(x, y, rgb("#D0102E") if y % 2 else rgb("#FAF4EC"))
    # The gold sigil of the Forge: a chain link.
    c.shade(lambda x, y: ellipse(11, 11, 2.6, 1.8)(x, y) and not ellipse(11, 11, 1.2, 0.5)(x, y), ramp("#7A5410", "#E8B030", "#FFF0A0"), spread=0.5)
    # Hammer blows: a dent with red-hot cracks round it.
    ember = pulse(frame, rgb("#C83A08"), rgb("#FFC040"))
    for bx, by, at in BLOWS:
        if stage >= at:
            for x, y in cells(ellipse(bx, by, 2.3, 2.0)):
                if shape(x, y):
                    c.put(x, y, steel[1] if (x - bx) + (y - by) > 0 else steel[2])
            c.put(bx, by, ember)
            for angle in range(0, 360, 72 if stage < 3 else 51):
                a = math.radians(angle + at * 17)
                end = 2.6 + noise(bx, angle, 3) * 1.8
                c.line([(bx + math.cos(a) * 1.0, by + math.sin(a) * 1.0), (bx + math.cos(a) * end, by + math.sin(a) * end)], rgb("#120A0C"))
                c.put(int(bx + math.cos(a) * 1.2 + 0.5), int(by + math.sin(a) * 1.2 + 0.5), ember)
    out = c
    if stage == 4:
        # The last blow splits it: two halves, the forge glowing in the break.
        split = [(20, 6), (18, 11), (19, 15), (16, 19), (17, 24), (16, 29)]

        def left_of(x, y):
            for (x0, y0), (x1, y1) in zip(split, split[1:]):
                if y0 <= y + 0.5 <= y1:
                    return x + 0.5 < x0 + (x1 - x0) * (y + 0.5 - y0) / (y1 - y0)
            return x < 17
        out = Canvas()
        paste(out, shifted(c, -1, 0, left_of))
        paste(out, shifted(c, 1, 1, lambda x, y: not left_of(x, y)))
        for (x0, y0), (x1, y1) in zip(split, split[1:]):
            out.line([(x0, y0 + 0.5), (x1, y1 + 0.5)], ember)
        # Sparks falling from the break.
        for index in range(2):
            y = 22 + (frame + index * 4) % 8
            if y < SIZE:
                out.put(16 + index, y + 2 if y + 2 < SIZE else y, rgb("#FFB030"))
    elif stage >= 2:
        # A spark jumps from the newest crack.
        bx, by, _ = BLOWS[stage - 1]
        if frame in (2, 3):
            out.put(bx + 3, by - 3 - (frame - 2), rgb("#FFE070"))
    return out


# ---------------------------------------------------------------------------------------------
# Gwil: living coral that bleaches.
# ---------------------------------------------------------------------------------------------

def gwil(stage, frame=0):
    """Gwil sank under the stage of the Coral Theatre with the tide. A heart of living coral, glowing polyps and
    rising bubbles; it bleaches like a dying reef from the top down, branches break off, at 0% a white skeleton keeps
    one last spark of light."""
    shape = H()
    coral = ramp("#4A0828", "#8E1446", "#D42E62", "#FF6280", "#FFA4A0", "#FFE6DC")
    bleach = ramp("#6E6A66", "#A8A29A", "#D4CEC4", "#F0ECE4", "#FFFFFF", "#FFFFFF")
    c = Canvas()
    c.shade(shape, coral, spread=1.7)
    for points in ([(16, 27), (15, 21), (11, 16), (8, 11)], [(15, 21), (20, 16), (23, 10)], [(11, 16), (13, 11)], [(20, 16), (25, 15)], [(15, 21), (19, 24)]):
        c.line(points, coral[1])
    limit = (2.0, 0.66, 0.5, 0.3, -1.0)[stage]
    out = Canvas()
    bleached = set()
    for x, y in cells(shape):
        p = c.get(x, y)
        if noise(x, y, 3) * 0.45 + (1.0 - y / 30.0) * 0.55 > limit:
            light = (0.3 * p[0] + 0.59 * p[1] + 0.11 * p[2]) / 255.0
            p = bleach[min(5, int(light * 6 + 1.5))]
            bleached.add((x, y))
        out.put(x, y, p)
    depth = edge_depth(shape)
    for (x, y), d in depth.items():
        if stage >= 3 and d == 1 and noise(x, y, 9) < (0, 0, 0, 0.35, 0.55)[stage] and y < 22:
            out.put(x, y, None)
        if stage == 4 and d > 2 and noise(x, y, 11) < 0.12:
            out.put(x, y, rgb("#3A3632"))
    # Polyps twinkle in turn.
    polyps = ((10, 13), (14, 18), (21, 12), (18, 21), (12, 22), (23, 17), (16, 25), (17, 13), (8, 16))
    for index, (x, y) in enumerate(polyps):
        if out.get(x, y) and (x, y) not in bleached:
            out.put(x, y, rgb("#E0FFFA") if (index + frame) % 4 == 0 else rgb("#6CFFE8"))
    if stage == 4:
        out.put(16, 18, rgb("#B8FFF4") if frame % 4 < 2 else rgb("#6CFFE8"))
        out.put(16, 17, rgb("#6CFFE8"))
    # Bubbles rise and leave at the top; fewer as the reef dies.
    for index in range(4 - stage):
        x = (25, 27, 23, 28)[index]
        y = 9 - ((frame + index * 3) % FRAMES)
        if y >= 0:
            out.put(x + (1 if (frame + index) % 4 == 0 else 0), y, rgb("#8CF0FF"))
    return out


# ---------------------------------------------------------------------------------------------
# Gark: the mask peels away.
# ---------------------------------------------------------------------------------------------

def gark(stage, frame=0):
    """Gark was a face the River of Stolen Faces took. A glossy violet heart wearing a porcelain mask with burning
    magenta eyes that blink; the mask peels away from the left, beneath is a faceless mirror with the river's ripples
    running across, and at 0% only a faint reflection of the mask is left in it."""
    shape = H()
    violet = ramp("#120824", "#26104A", "#44207C", "#6A36B0", "#9C64E4", "#DCB4FF")
    c = Canvas()
    c.shade(shape, violet, spread=1.9)
    shine(c, violet[5])
    if stage >= 2:
        ripples = Canvas()
        drift = frame % 4
        for points in ([(6 + drift, 21), (10 + drift, 22), (14 + drift, 21)], [(15 + drift, 24), (19 + drift, 23), (22 + drift, 21)], [(9 + drift, 25), (12 + drift, 26)]):
            ripples.line(points, violet[4])
        for x, y in cells(shape):
            if ripples.get(x, y):
                c.put(x, y, violet[4])
    mask = ellipse(16, 15.0, 7.4, 7.0)
    porcelain = ramp("#6E6684", "#ACA4C4", "#DCD6EC", "#F6F4FF", "#FFFFFF")
    peel = (-99.0, 11.0, 15.0, 19.5, 99.0)[stage]
    for x, y in cells(mask):
        edge = x + noise(x, y, 5) * 3.0
        if edge < peel:
            continue
        light = 1.0 - ((x - 11) ** 2 + (y - 11) ** 2) ** 0.5 / 12.0
        c.put(x, y, porcelain[max(0, min(4, int(light * 4.4 + 0.6)))])
        if edge - peel < 1.2 and stage in (1, 2, 3):
            c.put(x, y, rgb("#FFFFFF"))
            c.put(x - 1, y, violet[0])
    blink = frame == 5
    eyes = pulse(frame, rgb("#C81EA0"), rgb("#FF5ADC"))
    for ex in (12.5, 19.5):
        for x in (int(ex) - 1, int(ex), int(ex) + 1):
            if x + noise(x, 14, 5) * 3.0 >= peel:
                c.put(x, 14, porcelain[1] if blink else eyes)
                if not blink:
                    c.put(x, 13, rgb("#FFB4F0") if x == int(ex) else violet[1])
    if stage == 4:
        for x, y in cells(ring(16, 15.0, 7.4, 6.4)):
            if (x + y + frame // 2) % 2 == 0:
                c.put(x, y, violet[4])
        c.put(12, 14, violet[5])
        c.put(19, 14, violet[5])
    return c


# ---------------------------------------------------------------------------------------------
# Lancer: pulled apart, sinews snap.
# ---------------------------------------------------------------------------------------------

def lancer(stage, frame=0):
    """Lancer held the edge until the platforms parted and tore him apart. A crimson dragon heart in golden scales;
    it is pulled apart from both sides, golden sinews stretch and tremble across the gap and snap one by one, at 0% the
    halves hang apart with embers falling between them."""
    shape = H(9.8)
    crimson = ramp("#2E0410", "#6A0A1E", "#AA1430", "#E2324A", "#FF7468", "#FFD0B4")
    whole = Canvas()
    whole.shade(shape, crimson, spread=1.7)
    scale_color = pulse(frame, rgb("#E89020"), rgb("#FFD860"))
    for row, y in enumerate(range(9, 26, 3)):
        for x in range(4 + (row % 2) * 2, 29, 4):
            if shape(x, y) and shape(x + 2, y):
                whole.line([(x, y), (x + 1, y + 1), (x + 2, y)], scale_color if (x + row + frame) % 8 == 0 else rgb("#FFB43A"))
    shine(whole, crimson[5])
    gap = (0, 2, 2, 4, 6)[stage]
    # A tremble: the halves strain against each other.
    strain = 1 if stage in (2, 3) and frame % 2 == 1 else 0
    out = Canvas()
    paste(out, shifted(whole, -(gap // 2) - strain, 0, lambda x, y: x < 16))
    paste(out, shifted(whole, gap - gap // 2, 0, lambda x, y: x >= 16))
    if stage == 0:
        for y in range(8, 27):
            if out.get(16, y) and out.get(15, y):
                out.put(16, y, rgb("#FFD860"))
    sinews = [(11, 4), (14, 3), (17, 2), (20, 1), (23, 3)]
    for y, snaps_at in sinews:
        x0, x1 = 16 - gap // 2 - 1 - strain, 16 + gap - gap // 2
        if 0 < stage < snaps_at:
            if out.get(x0, y) and out.get(x1, y):
                wobble = 1 if (frame + y) % 4 == 0 else 0
                out.line([(x0, y), ((x0 + x1) / 2.0, y + wobble), (x1, y)], rgb("#FFD860"))
        elif snaps_at <= stage < 4:
            out.put(x0 + 1, y + 1, rgb("#FF9A30"))
            out.put(x1 - 1, y + 1, rgb("#FF9A30"))
    if stage == 4:
        for index in range(4):
            y = 10 + (frame * 2 + index * 5) % 20
            out.put(15 + index % 2, y, rgb("#FF8A20") if index % 2 else rgb("#FFE070"))
    return out


# ---------------------------------------------------------------------------------------------
# Nemo: a heart of light in a steel shell, overloaded.
# ---------------------------------------------------------------------------------------------

def nemo(stage, frame=0):
    """Nemo was built to read the Silicon Terraces; the Lens Without a Centre overloaded him and he burnt from inside,
    his last three dodge trajectories still glowing over the shell. A riveted steel heart round a heart of cyan light,
    circuit lines leaving it; the core overloads (its glass cracks, it flickers white and magenta), the lines go dark,
    at 0% the glass is broken and three small arcs blink over the shell."""
    shape = H()
    steel = ramp("#2A2E3A", "#4E5466", "#7E8698", "#B4BCCC", "#E2E8F2", "#FFFFFF")
    c = Canvas()
    c.shade(shape, steel, spread=1.5)
    inner = H(SCALE - 3.0, CY + 0.4)
    core = [ramp("#0A4A60", "#1890B0", "#3CD8F0", "#A8F4FF", "#FFFFFF"),
            ramp("#0A5268", "#20A0C0", "#58E4FA", "#C0F8FF", "#FFFFFF"),
            ramp("#0A4A60", "#1890B0", "#3CD8F0", "#A8F4FF", "#FFFFFF"),
            ramp("#4A0A50", "#A02090", "#F04AD0", "#FFB0F0", "#FFFFFF"),
            ramp("#0A0C12", "#141A24", "#1E2836", "#2A3848", "#3A4A5C")][stage]
    if stage == 3 and frame % 3 == 1:
        core = ramp("#406070", "#90C8E0", "#E0F8FF", "#FFFFFF", "#FFFFFF")
    c.shade(inner, core, spread=1.3, base=2.0 if stage < 4 else 1.0)
    glow = pulse(frame, core[2], core[4]) if stage < 4 else core[1]
    c.shade(ellipse(14, 15, 1.4, 1.4), [glow, glow, rgb("#FFFFFF") if stage < 4 else core[2]], spread=0.4)
    # The glass of the core cracks.
    if stage >= 1:
        crack = rgb("#FFFFFF") if stage < 4 else rgb("#05070A")
        c.line([(17, 13), (18, 16), (17, 18)][: 2 + min(stage, 1)], crack)
    if stage >= 2:
        c.line([(18, 16), (20, 17)], rgb("#FFFFFF") if stage < 4 else rgb("#05070A"))
        c.line([(14, 18), (12, 20)], rgb("#FFFFFF") if stage < 4 else rgb("#05070A"))
    if stage == 4:
        for x, y in ((15, 17), (13, 15), (19, 19), (16, 21)):
            c.put(x, y, rgb("#5A7A8A"))
    # Rivets.
    for x, y in ((8, 9), (24, 9), (16, 27), (6, 15), (26, 15)):
        if shape(x, y):
            c.put(x, y, steel[5])
    if stage >= 3:
        for x, y in ((22, 23), (23, 22), (9, 22), (24, 12)):
            c.put(x, y, rgb("#3A2A2A"))
    # Circuit lines out of the shell: light runs along them; they die with the damage.
    lines = [((2, 17), (6, 17), 3), ((26, 17), (30, 17), 2), ((16, 28), (16, 31), 4)]
    for index, ((x0, y0), (x1, y1), dies_at) in enumerate(lines):
        alive = stage < dies_at and stage < 4
        color = rgb("#3CEBFF") if alive else rgb("#2E3440")
        c.line([(x0, y0), (x1, y1)], color)
        if alive:
            # A bright pulse running outward from the shell.
            steps = max(abs(x1 - x0), abs(y1 - y0))
            t = (frame + index * 2) % (steps + 1)
            if x0 == x1:
                c.put(x0, y0 + t, rgb("#FFFFFF"))
            elif x0 < x1 and x1 <= 6:
                c.put(x1 - t, y0, rgb("#FFFFFF"))
            else:
                c.put(x0 + t, y0, rgb("#FFFFFF"))
    if stage == 4:
        # Three last trajectories blink over the shell, one after another.
        for index, (ax, ay) in enumerate(((9, 3), (16, 1), (23, 3))):
            if frame // 2 % 4 != index:
                c.line([(ax - 1.5, ay + 1), (ax, ay), (ax + 1.5, ay + 1)], rgb("#3CEBFF") if frame // 2 % 4 == (index + 1) % 4 else rgb("#1E7A90"))
    return c


# ---------------------------------------------------------------------------------------------
# Rice: a neon sign that dies.
# ---------------------------------------------------------------------------------------------

def rice(stage, frame=0):
    """Rice ran the electric grid of the Amber Metropolis and burnt in the air as the red signal went out. A neon
    heart sign: an amber tube round a dark board, a turquoise heartbeat line running across it. Tube segments die one
    by one (the dying ones flicker), the beat flattens, at 0% the tube is dark glass with broken pieces below."""
    shape = H()
    inner = H(SCALE - 2.2, CY + 0.3)
    c = Canvas()
    c.shade(shape, ramp("#06061A", "#0E0E2A", "#181840", "#22224E"), spread=1.2)
    dead = {1: [7], 2: [7, 2, 4], 3: [7, 2, 4, 0, 5, 1], 4: list(range(9))}.get(stage, [])
    # The segment that dies next flickers.
    flicker = {0: None, 1: 2, 2: 0, 3: 3, 4: None}[stage]

    def segment(x, y):
        return int(((math.atan2(y + 0.5 - CY, x + 0.5 - CX) + math.pi) / (2 * math.pi)) * 9) % 9

    def lit(s):
        return s not in dead and not (s == flicker and frame in (3, 6))
    tube = set(cells(lambda x, y: shape(x, y) and not inner(x, y)))
    for x, y in tube:
        if not lit(segment(x, y)):
            c.put(x, y, rgb("#3A3448") if (x + y) % 3 else rgb("#5A5468"))
        else:
            c.put(x, y, rgb("#FFE6A0") if (x + y + frame) % 4 == 0 else rgb("#FFAA1E"))
    for x, y in cells(inner):
        near = [(x + dx, y + dy) for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))]
        if any(q in tube and lit(segment(*q)) for q in near):
            c.put(x, y, rgb("#5A2A10"))
    # The heartbeat runs across the board: the spike travels from left to right.
    amplitude = (1.0, 0.8, 0.5, 0.25, 0.0)[stage]
    beat = rgb("#2EF0DC") if stage < 4 else rgb("#2A5A58")
    start = 6 + (frame * 2) % 14
    shape_points = [(0, 0), (1.5, -6), (3, 5), (4.5, -3), (6, 0)]
    for x in range(7, 26):
        if inner(x, 18):
            c.put(x, 18, beat if stage < 4 else beat)
    if amplitude:
        points = [(min(25, start + dx), 18 + dy * amplitude) for dx, dy in shape_points]
        clipped = Canvas()
        clipped.line(points, beat)
        for x, y in cells(inner):
            if clipped.get(x, y):
                c.put(x, y, beat)
        # The head of the beat is brightest.
        hx, hy = points[1]
        if inner(int(hx), int(hy)):
            c.put(int(hx), int(hy), rgb("#E0FFFA"))
    if stage == 4:
        for x, y in ((9, 30), (12, 31), (20, 30), (23, 31), (16, 31)):
            c.put(x, y, rgb("#6A6478"))
    return c


# ---------------------------------------------------------------------------------------------
# Spite: a harlequin toy that comes apart.
# ---------------------------------------------------------------------------------------------

def spite(stage, frame=0):
    """Spite fooled the city's system and the system broke with him. A harlequin heart of bright diamonds with two
    jingling bells on the lobes; the diamonds pop out one by one like pieces of a toy, at 0% only a few are left and
    the spring of a jack-in-the-box bobs out of the hole."""
    shape = H()
    colors = [ramp("#7A0E44", "#D42878", "#FF6AAE"), ramp("#065A56", "#14B4AA", "#6CF4E4"),
              ramp("#7A5208", "#E8A81E", "#FFE07A"), ramp("#2E1270", "#6A3AD8", "#AC8CFF")]
    c = Canvas()
    hole = rgb("#140A1C")
    pieces = {}
    for x, y in cells(shape):
        key = (math.floor((x + y + 1.0) / 5.0), math.floor((x - y) / 5.0))
        pieces.setdefault(key, []).append((x, y))
    order = sorted(pieces, key=lambda k: noise(k[0] + 40, k[1] + 40, 21))
    gone = set(order[:int(len(order) * (0, 0.14, 0.3, 0.52, 0.8)[stage])])
    shimmer = order[-1 - (frame % max(1, len(order) - len(gone)))] if len(order) > len(gone) else None
    for key, pixels in pieces.items():
        palette = colors[(key[0] + 2 * key[1]) % 4]
        for x, y in pixels:
            if key in gone:
                c.put(x, y, hole)
                continue
            fu = ((x + y + 1.0) / 5.0) % 1.0
            fv = ((x - y) / 5.0) % 1.0
            edge = min(fu, fv, 1 - fu, 1 - fv)
            color = palette[0] if edge < 0.1 else palette[2] if fu < 0.35 and fv > 0.5 else palette[1]
            if key == shimmer and edge >= 0.1:
                color = palette[2]
            c.put(x, y, color)
    swing = (0, 1, 0, -1)[frame % 4] if stage < 4 else 0
    for index, (bx, by) in enumerate(((8, 5), (24, 5))):
        dx = swing if index == 0 else -swing
        c.shade(ellipse(bx + dx, by, 1.8, 1.8), ramp("#7A5A1A", "#D8AC3A", "#FFF0A0"), spread=0.6)
        c.put(bx + dx, by + 2, rgb("#7A5A1A"))
    if stage >= 3:
        spring = rgb("#D8DCE8") if stage == 4 else rgb("#9AA0B0")
        bob = (0, -1, -2, -1)[frame % 4] if stage == 4 else 0
        top = (7 if stage == 4 else 11) + bob
        for index, y in enumerate(range(17, top, -2)):
            c.line([(14 if index % 2 else 18, y), (18 if index % 2 else 14, y - 2)], spring)
        if stage == 4:
            c.shade(ellipse(16, top - 1.5, 2.2, 2.0), ramp("#7A0E44", "#D42878", "#FF6AAE"), spread=0.5)
            c.put(15, top - 2, hole)
            c.put(17, top - 2, hole)
    return c


# ---------------------------------------------------------------------------------------------
# Umas: an emerald that shatters.
# ---------------------------------------------------------------------------------------------

SEEDS = [(11, 10), (20, 10), (8, 17), (15, 15), (23, 16), (12, 22), (19, 22), (16, 27)]


def umas(stage, frame=0):
    """Umas's perfect shot was bent back at him by a false perspective. A faceted emerald heart, a rainbow glint
    sweeping across its facets; it shatters, the shards drift apart and sway (nothing is where it seems), at 0% they
    hang scattered and dull."""
    shape = H(9.6)
    gem = ramp("#03261A", "#065A34", "#0C9052", "#1ACC74", "#78F4B0", "#E0FFEE")
    if stage == 4:
        gem = ramp("#0E1A16", "#1C2E28", "#2A423A", "#3A584C", "#50705E", "#7A9484")
    facets = {}
    for x, y in cells(shape):
        nearest = min(range(len(SEEDS)), key=lambda i: (x - SEEDS[i][0]) ** 2 + (y - SEEDS[i][1]) ** 2)
        facets.setdefault(nearest, set()).add((x, y))
    out = Canvas()
    spread = (0.0, 0.0, 0.8, 1.6, 2.6)[stage]
    sway = (0, 0, 0.5, 0.7, 0.7)[stage] * math.sin(frame / FRAMES * 2 * math.pi)
    glint = -10 + frame * 6
    for index, pixels in facets.items():
        if stage == 4 and index == 3:
            continue
        sx, sy = SEEDS[index]
        dx, dy = sx - CX, sy - CY
        length = max(1.0, math.hypot(dx, dy))
        ox, oy = round(dx / length * (spread + sway)), round(dy / length * (spread + sway))
        tone = 1 + (index * 3 + 1) % 4
        for x, y in pixels:
            border = not all((x + a, y + b) in pixels for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1)))
            color = gem[tone]
            if border:
                color = gem[min(5, tone + 1)] if (x + y) % 2 else gem[max(0, tone - 2)]
                inner_border = shape(x + 1, y) and shape(x - 1, y) and shape(x, y + 1) and shape(x, y - 1)
                if stage >= 1 and inner_border and noise(x, y, 6) < 0.35 * stage:
                    color = rgb("#06100C")
            elif stage < 4 and abs((x + y) - glint - 20) <= 1:
                color = rgb(("#FF5AD8", "#FFE83A", "#5AE8FF")[(x + y - glint) % 3])
            out.put(x + ox, y + oy, color)
    return out


# ---------------------------------------------------------------------------------------------
# Zart: the gyroscope breaks, the anomaly glitches.
# ---------------------------------------------------------------------------------------------

def zart(stage, frame=0):
    """Zart stabilized an anomaly by becoming its seal. A deep teal heart held in the turning brass rings of a
    stabilizing gyroscope, a violet anomaly at its centre; the rings break, the anomaly leaks and the heart glitches
    apart in shifted rows and split colours that jump from frame to frame."""
    shape = H(9.8)
    teal = ramp("#04201C", "#08403A", "#106A5C", "#1CA084", "#5CDCB4", "#C4FFEC")
    body = Canvas()
    body.shade(shape, teal, spread=1.8)
    shine(body, teal[5])
    body.shade(ellipse(16, 17, 2.6, 2.6), ramp("#3A1070", "#8A3AE8", "#E0A8FF"), spread=0.6)
    body.put(16, 17, pulse(frame, rgb("#C090FF"), rgb("#FFFFFF")))
    glitched = Canvas()
    for y in range(SIZE):
        slip = 0
        seed = 30 + stage * 7 + (frame if stage >= 2 else 0)
        if stage and noise(0, y, seed) < (0, 0.12, 0.25, 0.4, 0.6)[stage]:
            slip = int(round((noise(1, y, seed + 1) - 0.5) * 2 * (0, 2, 3, 4, 5)[stage]))
        for x in range(SIZE):
            p = body.get(x, y)
            if p:
                glitched.put(x + slip, y, p)
    out = Canvas()
    if stage >= 2:
        for y in range(SIZE):
            for x in range(SIZE):
                if glitched.get(x, y):
                    if not glitched.get(x - 1, y):
                        out.put(x - 1, y, rgb("#FF2AD0"))
                    if not glitched.get(x + 1, y):
                        out.put(x + 1, y, rgb("#2AF0FF"))
    paste(out, glitched)
    brass = ramp("#6A4A12", "#C8962E", "#FFE48A")
    gaps = (0, 1, 2, 4, 7)[stage]
    turn = frame / FRAMES * (2 * math.pi / 4) if stage < 4 else 0.0
    for ring_index, tilt in enumerate((20, -20)):
        for step in range(96):
            a = step / 96.0 * 2 * math.pi
            spin = a + (turn if ring_index == 0 else -turn)
            x0, y0 = math.cos(a) * 13.5, math.sin(a) * 5.5
            t = math.radians(tilt)
            x, y = CX + x0 * math.cos(t) - y0 * math.sin(t), CY + 0.5 + x0 * math.sin(t) + y0 * math.cos(t)
            if int(step / 96.0 * 8 + ring_index * 3) % 8 < gaps:
                continue
            px, py = int(x), int(y)
            if math.sin(a) > 0 or not shape(px, py):
                bead = int((spin / (2 * math.pi)) * 96) % 12 == 0
                out.put(px, py, brass[2] if bead else brass[1])
    if stage >= 2:
        for index, (x, y) in enumerate(((3, 6), (28, 24), (27, 5), (4, 26), (8, 2), (24, 30))[: stage + 1]):
            if (index + frame) % 3:
                out.put(x, y, rgb("#B060FF"))
    return out


# ---------------------------------------------------------------------------------------------
# Callisto: erased from history.
# ---------------------------------------------------------------------------------------------

def callisto(stage, frame=0):
    """The Archive cut Callisto's name out of every book and banner. A heart of royal purple velvet with gold
    filigree (a glint runs along it) and his crimson wax seal; it is erased from history: pieces vanish into nothing,
    the filigree first, specks of it drift away, at 0% only the dashed cut line and the broken seal remain."""
    shape = H()
    velvet = ramp("#160420", "#300A44", "#50186C", "#762C96", "#A458C6", "#E0A8F2")
    c = Canvas()
    c.shade(shape, velvet, spread=1.8)
    filigree = [[(8, 12), (10, 10), (12, 11), (11, 13)], [(24, 12), (22, 10), (20, 11), (21, 13)],
                [(9, 19), (12, 21), (14, 24)], [(23, 19), (20, 21), (18, 24)], [(16, 26), (16, 24)]]
    if stage < 3:
        for index, points in enumerate(filigree):
            c.line(points, rgb("#FFF4B8") if index == frame % 5 else rgb("#F2C858"))
    shine(c, velvet[5])
    erased = (0.0, 0.18, 0.4, 0.66, 1.2)[stage]
    out = Canvas()
    depth = edge_depth(shape)
    for x, y in cells(shape):
        if noise(x, y, 13) * 0.6 + (1.0 / depth[(x, y)]) * 0.5 < erased:
            continue
        out.put(x, y, c.get(x, y))
    for (x, y), d in depth.items():
        if d == 1 and not out.get(x, y) and (x + y + (frame // 4)) % 2 == 0:
            out.put(x, y, rgb("#EADCC0"))
    # Specks of the erased heart drift up and fade.
    if 1 <= stage <= 3:
        for index in range(stage + 1):
            x = (7, 25, 10, 22)[index]
            y = 10 - (frame + index * 2) % FRAMES
            if y >= 0:
                out.put(x, y, velvet[4] if (frame + index) % FRAMES < 4 else velvet[2])
    seal = ramp("#5A0612", "#B0142C", "#F0405A", "#FFA0A8")
    if stage < 4:
        out.shade(ellipse(16, 15, 3.0, 3.0), seal, spread=0.8)
        out.put(16, 15, seal[0])
        if frame in (0, 1):
            out.put(15, 14, rgb("#FFFFFF"))
    else:
        out.shade(lambda x, y: ellipse(15, 16, 3.0, 3.0)(x, y) and x < 15, seal, spread=0.8)
        out.shade(lambda x, y: ellipse(18, 17, 3.0, 3.0)(x, y) and x > 18, seal, spread=0.8)
    return out


# ---------------------------------------------------------------------------------------------
# Okin: half living, half machine.
# ---------------------------------------------------------------------------------------------

def okin(stage, frame=0):
    """Okin led with his mechanical arm Toria; when the Gear of the Rule Breaker turned space around him the arm was
    torn off and still pointed the way out. His heart is half living (a deep crimson half with veins that pulse with
    the beat) and half machine (pale steel plates with glowing amber joints), bolted along the seam. The bolts pop one
    by one, the joints spark and flicker, the machine half works loose, and at 0% it has fallen away from the heart."""
    shape = H()
    flesh = ramp("#2A0610", "#5E0E22", "#9A1A34", "#D8324E", "#FF7484", "#FFC4CC")
    if stage >= 3:
        flesh = ramp("#1E080C", "#401018", "#6A1A28", "#9A2C3C", "#C25260", "#E09098")
    metal = ramp("#3A3434", "#6E6464", "#A69A9A", "#D4C8C8", "#F2EAEA", "#FFFFFF")
    living = Canvas()
    living.shade(lambda x, y: shape(x, y) and x >= 16, flesh, spread=1.7)
    vein = pulse(frame, flesh[1], flesh[4]) if stage < 4 else flesh[1]
    for points in ([(17, 9), (20, 12), (19, 16), (22, 20)], [(20, 12), (24, 11)], [(19, 16), (17, 22), (18, 26)]):
        living.line(points, vein)
    machine = Canvas()
    machine.shade(lambda x, y: shape(x, y) and x < 16, metal, spread=1.6)
    for y in (12, 18, 23):
        for x in range(4, 16):
            if shape(x, y):
                machine.put(x, y, metal[1])
    joint = pulse(frame, rgb("#C86A08"), rgb("#FFD050"), offset=2) if stage < 4 else rgb("#4A3A2A")
    if stage in (2, 3) and frame in (1, 4, 6):
        joint = rgb("#5A4020")
    for jx, jy in ((10, 15), (9, 21), (12, 10)):
        machine.shade(ellipse(jx, jy, 1.4, 1.4), [joint, joint, rgb("#FFFFFF") if stage < 2 else joint], spread=0.3)
    shine(machine, metal[5])
    # The bolts along the seam; they pop out with the damage.
    bolts = [(15, 9, 1), (15, 14, 2), (15, 19, 3), (15, 24, 2), (15, 27, 3)]
    for bx, by, pops_at in bolts:
        if shape(bx, by):
            machine.put(bx, by, rgb("#FFE6A0") if stage < pops_at else rgb("#140A0A"))
    out = Canvas()
    paste(out, living)
    loose = (0, 0, 0, 1, 3)[stage]
    drop = (0, 0, 0, 0, 2)[stage]
    paste(out, shifted(machine, -loose, drop))
    if stage < 3:
        for y in range(SIZE):
            if out.get(15, y) and out.get(16, y):
                out.put(16, y, flesh[0])
    # Sparks from the popped bolts.
    if 1 <= stage <= 3:
        for bx, by, pops_at in bolts:
            if stage >= pops_at and (frame + by) % 4 == 0:
                out.put(bx - loose - 1, by - 1, rgb("#FFE070"))
                out.put(bx - loose - 2, by - 2, rgb("#FFB030"))
    if stage == 4:
        out.line([(20, 10), (18, 15), (20, 20)], rgb("#100408"))
    return out


# ---------------------------------------------------------------------------------------------
# Frida: a bell of light that crumbles to ash.
# ---------------------------------------------------------------------------------------------

def frida(stage, frame=0):
    """Frida took the ashen chime into herself until her memory crumbled. "A bell instead of a heart": a heart-shaped
    bell of pearl and gold, full of warm light that flickers, sparks circling it; it crumbles to ash from its edges
    and the ash drifts up and away, the light dims, at 0% a grey fragment of the bell is left in a cloud of ash."""
    shape = H()
    pearl = ramp("#7A6A56", "#BCA88C", "#E6D8BE", "#FAF2E2", "#FFFFFA", "#FFFFFF")
    ash = ramp("#3A3634", "#5A5450", "#7A7470", "#9A9490", "#B8B2AE", "#D4CEC8")
    tone = pearl if stage < 3 else ash
    c = Canvas()
    c.shade(shape, tone, spread=1.6)
    gold = ramp("#6A4808", "#C08A1C", "#F4C848", "#FFF0A0") if stage < 4 else ramp("#3A3028", "#5A4A38", "#7A664C", "#9A8462")
    c.shade(lambda x, y: shape(x, y) and y == 11, gold, spread=0.5)
    c.shade(lambda x, y: shape(x, y) and y in (22, 23), gold, spread=0.5)
    light = (4.2, 3.4, 2.4, 1.4, 0.0)[stage]
    if light:
        light += (0.0, 0.4, 0.2, -0.2, 0.0, 0.3, -0.3, 0.1)[frame]
        c.shade(ellipse(16, 16.5, light, light * 1.2), ramp("#FFC84A", "#FFE88A", "#FFFFFF"), spread=0.6)
    shine(c, tone[5])
    c.shade(ring(16, 3.8, 1.9, 0.8), gold, spread=0.4)
    c.line([(16, 5.5), (16, 7)], gold[1])
    # The clapper swings a little.
    clap = (0, 1, 0, -1)[frame % 4] if stage < 4 else 0
    c.shade(ellipse(16 + clap, 29.0, 1.5, 1.3), gold, spread=0.4)
    taken = (0.0, 0.2, 0.36, 0.55, 0.72)[stage]
    depth = edge_depth(shape)
    out = Canvas()
    flakes = []
    for y in range(SIZE):
        for x in range(SIZE):
            p = c.get(x, y)
            if not p:
                continue
            d = depth.get((x, y))
            if d is not None and noise(x, y, 17) * 0.55 + min(d, 6) / 6.0 * 0.45 + (x / 32.0) * 0.15 < taken:
                if noise(x, y, 18) < 0.3:
                    rise = frame
                    flakes.append((x + 2 + int(noise(x, y, 19) * 3) + rise // 3, y - 3 - int(noise(x, y, 20) * 4) - rise))
                continue
            out.put(x, y, p)
    for x, y in flakes:
        if 0 <= y and not out.get(x, y):
            out.put(x, y, ash[3] if (x + y) % 2 else ash[4])
    if stage <= 1:
        for index in range(5 - stage * 2):
            a = (frame / FRAMES + index / 5.0) * 2 * math.pi
            out.put(int(16 + math.cos(a) * 13.0), int(16 + math.sin(a) * 12.0), rgb("#FFF0A0"))
    return out


HEARTS = {
    "Hans": hans, "Gwil": gwil, "Gark": gark, "Lancer": lancer, "Nemo": nemo, "Rice": rice,
    "Spite": spite, "Umas": umas, "Zart": zart, "Callisto": callisto, "Okin": okin, "Frida": frida,
}


def draw(builder, stage, frame):
    """One outlined frame: the heart of that stage, swelling with the beat of that frame."""
    global BEAT
    BEAT = BEATS[stage][frame] if frame is not None else 0.0
    try:
        return builder(stage, frame or 0).outlined()
    finally:
        BEAT = 0.0


README_RUS = """Сердца здоровья героев Afterform с анимацией (заглушки для доработки)

Что это
У каждого из 12 героев своё сердце здоровья: всегда именно сердце, образ от внешности и лора героя
(лист HERO LORE в Afterform_GameData), а не от ресурса. Оружия на сердцах нет.
5 состояний: 100%, 75%, 50%, 25%, 0%. Ничего не вытекает: сердце меняется само, и каждое ломается по-своему.

Как ломается каждое сердце
Ханс - полированная сталь с его красно-белой рыцарской перевязью и золотым знаком-звеном Кузни. Молот Талоса
  оставляет вмятины, они трескаются докрасна, перевязь рвётся; на 0% сердце расколото ударом, в разломе горн.
Гвил - живой коралл с мерцающими полипами и пузырьками. Обесцвечивается, как умирающий риф; на 0% белый скелет с искрой.
Гарк - фиолетовое глянцевое сердце в фарфоровой маске с моргающими глазами. Маска отслаивается, под ней безликое
  зеркало реки с бегущей рябью; на 0% в нём слабое отражение маски.
Лансер - алое драконье сердце в золотой чешуе. Его растягивают, золотые жилы дрожат и рвутся; на 0% половины порознь, падают угли.
Немо - стальной корпус с заклёпками вокруг сердца голубого света, по линиям наружу бегут импульсы. Перегруз: стекло
  ядра трескается, линии гаснут, ядро мерцает белым и пурпурным; на 0% стекло разбито, над корпусом по очереди
  мигают три дуги - его последние траектории.
Райс - неоновая вывеска: янтарная трубка и бирюзовый пульс, бегущий по табло. Сегменты гаснут (умирающий мигает),
  пульс выравнивается; на 0% тёмное стекло и прямая линия.
Спайт - арлекин из ярких ромбов, бубенцы качаются. Ромбы выскакивают; на 0% из дыры пружинит чёртик из табакерки.
Умас - гранёный изумруд, по граням пробегает радужный блик. Раскалывается, осколки расходятся и покачиваются.
Зарт - бирюзовое сердце в вращающихся латунных кольцах гироскопа, в центре пульсирует аномалия. Кольца ломаются,
  сердце расползается глитчем, который скачет от кадра к кадру.
Калисто - королевский бархат, по золотой вязи бежит блеск, алая печать. Его стирают из истории, крупинки улетают;
  на 0% только пунктир выреза и расколотая печать.
Окин - сердце наполовину живое (алые жилы пульсируют с ударом), наполовину машина, как его рука Тория (светлые стальные
  пластины, янтарные суставы). Болты шва выскакивают, суставы искрят и мигают, механическая половина отходит;
  на 0% она отвалилась.
Фрида - "колокол вместо сердца": жемчуг и золото, внутри дрожит свет, вокруг кружат искры, язычок качается.
  Колокол осыпается пеплом, пепел уносит вверх; на 0% серый обломок в облаке пепла.

Анимация
8 кадров, 10 кадров в секунду, по кругу. Каждое сердце бьётся: короткое набухание; на 25% удары чаще и слабее,
на 0% сердце не бьётся. Плюс у каждого своё движение (описано выше).

Файлы
<Герой>/Heart<Герой>_100.png ... _000.png - неподвижный кадр 32x32, прозрачный фон.
<Герой>/Heart<Герой>_<Процент>_Anim.png - анимация: 8 кадров 32x32 в строку (256x32).
<Герой>/Preview/..._x8.png и ..._x6.gif - то же крупно, только посмотреть.
HeartSheet.png и HeartSheet.gif - все герои и состояния на одном листе (строка = герой, столбцы = 100, 75, 50, 25, 0).

Как вернуть
Те же имена файлов, 32x32, прозрачный фон, без сглаживания; полосы анимации - 8 кадров в строку
(если кадров нужно больше или меньше - просто напиши, сколько). Детали и цвета можно менять как угодно:
главное - сердце, без оружия, и у каждого свой способ разрушения.
"""

README_ENG = """Afterform heroes' health hearts with animation (placeholders to finish)

What this is
Each of the 12 heroes has a health heart of its own: always a heart, its image from the hero's look and lore
(sheet HERO LORE of Afterform_GameData), not from the resource. No weapons on the hearts.
5 states: 100%, 75%, 50%, 25%, 0%. Nothing drains: the heart itself changes, each breaks in its own way.

How each heart breaks
Hans - polished steel with his red and white knight's sash and the gold chain-link sigil of the Forge. Talos's
  hammer dents it, the dents crack red-hot, the sash tears; at 0% a blow has split it, the forge glowing in the break.
Gwil - living coral, twinkling polyps, rising bubbles. It bleaches like a dying reef; at 0% a white skeleton with one spark.
Gark - a glossy violet heart in a porcelain mask whose eyes blink. The mask peels away; beneath, a faceless mirror with
  ripples running across; at 0% a faint reflection of the mask.
Lancer - a crimson dragon heart in golden scales. It is pulled apart, golden sinews tremble and snap; at 0% the halves
  hang apart, embers falling.
Nemo - a riveted steel shell round a heart of cyan light, pulses running out along its lines. Overload: the core's glass
  cracks, the lines go dark, the core flickers white and magenta; at 0% the glass is broken and three arcs - his last
  trajectories - blink over the shell in turn.
Rice - a neon sign: an amber tube and a turquoise heartbeat running across the board. Segments die (the dying one
  flickers), the beat flattens; at 0% dark glass and a flat line.
Spite - a harlequin of bright diamonds, the bells swing. Diamonds pop out; at 0% a jack-in-the-box spring bobs out of the hole.
Umas - a faceted emerald, a rainbow glint running over the facets. It shatters, the shards drift apart and sway.
Zart - a teal heart in the turning brass rings of a gyroscope, an anomaly pulsing at its centre. The rings break, the
  heart glitches apart, the glitch jumping from frame to frame.
Callisto - royal velvet, a glint running along gold filigree, a crimson seal. He is erased from history, specks drift
  away; at 0% only the dashed cut line and the broken seal.
Okin - a heart half living (crimson veins pulsing with the beat), half machine like his arm Toria (pale steel plates,
  amber joints). The bolts of the seam pop, the joints spark and flicker, the machine half works loose; at 0% it has
  fallen away.
Frida - "a bell instead of a heart": pearl and gold, light trembling inside, sparks circling, the clapper swinging. It
  crumbles to ash that drifts up; at 0% a grey fragment in a cloud of ash.

Animation
8 frames at 10 frames a second, looping. Every heart beats - a short swell; at 25% quicker and weaker, at 0% no beat -
and has its own motion as described above.

Files
<Hero>/Heart<Hero>_100.png ... _000.png - the still frame, 32x32, transparent background.
<Hero>/Heart<Hero>_<Fill>_Anim.png - the animation: 8 frames of 32x32 in a row (256x32).
<Hero>/Preview/..._x8.png and ..._x6.gif - the same, larger, only to look at.
HeartSheet.png and HeartSheet.gif - all heroes and states (row = hero, columns = 100, 75, 50, 25, 0).

Handing back
Same names, 32x32, transparent background, no anti-aliasing; animation strips are 8 frames in a row (say if you
need more or fewer). Details and colours may change freely: it must stay a heart, no weapon, its own way of breaking.
"""


def save_gif(path, frames, zoom, background=(40, 38, 46)):
    """An animated preview on a dark background (needs Pillow; skipped without it)."""
    try:
        from PIL import Image
    except ImportError:
        return False
    images = []
    for rows in frames:
        height, width = len(rows), len(rows[0])
        image = Image.new("RGB", (width, height), background)
        for y, row in enumerate(rows):
            for x, p in enumerate(row):
                if p[3]:
                    image.putpixel((x, y), p[:3])
        images.append(image.resize((width * zoom, height * zoom), Image.NEAREST))
    images[0].save(path, save_all=True, append_images=images[1:], duration=FRAME_MS, loop=0, disposal=1)
    return True


def main():
    os.makedirs(OUTPUT, exist_ok=True)
    zoom = 6
    columns = len(FILLS)
    width = columns * (SIZE + 2)
    height = len(HEARTS) * (SIZE + 2)
    background = (40, 38, 46, 255)
    sheets = [[[background] * width for _ in range(height)] for _ in range(FRAMES)]
    still = [[background] * width for _ in range(height)]
    gifs = True
    for row, (hero, builder) in enumerate(HEARTS.items()):
        folder = os.path.join(OUTPUT, hero)
        preview = os.path.join(folder, "Preview")
        os.makedirs(preview, exist_ok=True)
        for column, fill in enumerate(FILLS):
            name = "Heart%s_%03d" % (hero, fill)
            pixels = draw(builder, column, None)
            write_png(os.path.join(folder, name + ".png"), SIZE, SIZE, pixels)
            write_png(os.path.join(preview, name + "_x8.png"), SIZE * 8, SIZE * 8, enlarge(pixels, 8))
            frames = [draw(builder, column, frame) for frame in range(FRAMES)]
            strip = [[p for frame in frames for p in frame[y]] for y in range(SIZE)]
            write_png(os.path.join(folder, name + "_Anim.png"), SIZE * FRAMES, SIZE, strip)
            gifs = save_gif(os.path.join(preview, name + "_x6.gif"), frames, 6) and gifs
            ox, oy = column * (SIZE + 2) + 1, row * (SIZE + 2) + 1
            for y in range(SIZE):
                for x in range(SIZE):
                    if pixels[y][x][3]:
                        still[oy + y][ox + x] = pixels[y][x]
                    for frame in range(FRAMES):
                        if frames[frame][y][x][3]:
                            sheets[frame][oy + y][ox + x] = frames[frame][y][x]
    write_png(os.path.join(OUTPUT, "HeartSheet.png"), width * zoom, height * zoom, enlarge(still, zoom))
    gifs = save_gif(os.path.join(OUTPUT, "HeartSheet.gif"), sheets, 4) and gifs
    with open(os.path.join(OUTPUT, "ReadMe_Rus.txt"), "w", encoding="utf-8-sig") as file:
        file.write(README_RUS)
    with open(os.path.join(OUTPUT, "ReadMe_Eng.txt"), "w", encoding="utf-8") as file:
        file.write(README_ENG)
    print("%d heroes x %d states x %d frames written to %s%s" % (len(HEARTS), len(FILLS), FRAMES, OUTPUT, "" if gifs else " (no GIFs: Pillow missing)"))


if __name__ == "__main__":
    main()
