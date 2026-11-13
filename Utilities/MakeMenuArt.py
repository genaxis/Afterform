"""Builds the pixel-art scene behind the main menu (run with: python -I Utilities/MakeMenuArt.py).

The owner asked (2026-11-02) for a pixel-art picture instead of the 3D hub behind the main menu. It is the Interworld seen
from afar: a night sky with stars and the rift, far clouds, the floating island with the broken Obelisk of Return, its
chains and memory fires, near clouds. Four layers of 480 x 270 pixels; the HUD scales them by whole pixels and lets the
clouds drift (AHUD_AF::DrawMenuBackground). A placeholder for the team's 2D artist: the sources are in
Assets/Source/Aseprite/MainMenu (each layer 1:1 with transparency, plus a x4 preview of the whole picture).

Output:
  Assets/Export/Aseprite/UI_HUD/T_MenuSky.png, T_MenuCloudsFar.png, T_MenuIsland.png, T_MenuCloudsNear.png
  Assets/Source/Aseprite/MainMenu/<the same names>.png and MenuPreview_x4.png
"""

import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from PngFile import write_png  # noqa: E402

import ProjectPaths  # noqa: E402
ASSETS = ProjectPaths.ASSETS
EXPORT = os.path.join(ASSETS, r"Export\Aseprite\UI_HUD")
SOURCE = os.path.join(ASSETS, r"Source\Aseprite\MainMenu")
W, H = 480, 270
CLEAR = (0, 0, 0, 0)

# Bayer 4x4: ordered dithering between two colors, the classic pixel-art gradient.
BAYER = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]


def layer():
    return [[CLEAR] * W for _ in range(H)]


def put(img, x, y, color):
    if 0 <= x < W and 0 <= y < H:
        img[y][x] = color


def dither(a, b, t, x, y):
    """Color a or b by the ordered-dither threshold of t (0 = a, 1 = b)."""
    return b if t * 16 > BAYER[y % 4][x % 4] + 0.5 else a


def sky():
    img = layer()
    bands = [(8, 5, 20, 255), (14, 8, 34, 255), (22, 13, 52, 255), (34, 20, 72, 255), (48, 28, 92, 255)]
    for y in range(H):
        t = (y / (H - 1)) * (len(bands) - 1)
        low = int(t)
        high = min(low + 1, len(bands) - 1)
        for x in range(W):
            img[y][x] = dither(bands[low], bands[high], t - low, x, y)
    rng = random.Random(7)
    for _ in range(260):
        x, y = rng.randrange(W), rng.randrange(int(H * 0.75))
        bright = rng.random()
        color = (255, 255, 255, 255) if bright > 0.85 else (176, 168, 220, 255) if bright > 0.4 else (110, 100, 160, 255)
        put(img, x, y, color)
        if bright > 0.96:
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                put(img, x + dx, y + dy, (150, 140, 210, 255))
    # The rift: a jagged crack of light in the sky behind the island.
    rng = random.Random(11)
    x = 438.0
    for y in range(8, 170):
        x += rng.choice((-1, 0, 0, 1)) * 0.9
        width = 1 + int(2 * math.sin(y / 170 * math.pi))
        for dx in range(-width - 3, width + 4):
            glow = abs(dx) - width
            if glow <= 0:
                color = (190, 250, 255, 255) if abs(dx) == 0 else (90, 220, 230, 255)
            elif glow <= 3:
                base = img[y][int(x) + dx] if 0 <= int(x) + dx < W else (0, 0, 0, 255)
                color = dither(base, (70, 50, 150, 255), 0.6 - glow * 0.18, int(x) + dx, y)
            else:
                continue
            put(img, int(x) + dx, y, color)
    return img


def clouds(seed, top, height, colors, density):
    """A band of stylized clouds that tiles from left to right (the HUD repeats it while it drifts)."""
    img = layer()
    rng = random.Random(seed)
    puffs = []
    for _ in range(density):
        puffs.append((rng.randrange(W), top + rng.randrange(height), 18 + rng.randrange(40), 6 + rng.randrange(10)))
    for y in range(H):
        for x in range(W):
            inside = 0.0
            for cx, cy, rx, ry in puffs:
                for wrap in (-W, 0, W):
                    dx, dy = (x - cx - wrap) / rx, (y - cy) / ry
                    if dy > 0.6:
                        continue
                    d = dx * dx + dy * dy
                    if d < 1.0:
                        inside = max(inside, 1.0 - d)
            if inside > 0.0:
                # Lit tops, a darker belly, a hard outline: stepped bands, never a soft blur.
                shade = colors[2] if inside > 0.55 else colors[1] if inside > 0.2 else colors[0]
                img[y][x] = shade
    # The light edge on top of every cloud.
    for y in range(1, H):
        for x in range(W):
            if img[y][x][3] and not img[y - 1][x][3]:
                img[y][x] = colors[3]
    return img


def island():
    img = layer()
    cx, top = 340, 150
    stone = [(26, 20, 44, 255), (40, 32, 66, 255), (58, 48, 90, 255), (84, 74, 120, 255)]
    rng = random.Random(3)
    # The rock: an upturned jagged cone under a flat top.
    for y in range(top, top + 70):
        depth = (y - top) / 70.0
        half = int(70 * (1.0 - depth) ** 0.8 + rng.randrange(3))
        for x in range(cx - half, cx + half + 1):
            t = (x - (cx - half)) / max(2 * half, 1)
            color = stone[2] if t < 0.35 else stone[1] if t < 0.75 else stone[0]
            if (x * 7 + y * 3) % 23 == 0:
                color = stone[0]
            put(img, x, y, color)
    for x in range(cx - 72, cx + 73):
        put(img, x, top, stone[3])
        put(img, x, top + 1, stone[2])
    # Chains from the rock down into the clouds.
    for chain_x in (cx - 40, cx + 32):
        for y in range(top + 30, H):
            if (y // 3) % 2 == 0:
                put(img, chain_x, y, (90, 84, 104, 255))
            else:
                put(img, chain_x - 1, y, (70, 64, 84, 255))
                put(img, chain_x + 1, y, (70, 64, 84, 255))
    # The broken Obelisk of Return: a dark monolith with gold cracks, a piece of it hanging apart, a crystal above.
    ox = cx + 18
    for y in range(top - 78, top):
        for x in range(ox - 6, ox + 7):
            edge = x == ox - 6 or x == ox + 6
            color = stone[1] if edge else stone[2] if x < ox else stone[1]
            if y < top - 60 and x > ox + 2 and y < top - 66 + (x - ox):
                continue
            put(img, x, y, color)
    for y in range(top - 70, top - 10, 7):
        put(img, ox - 1 + (y % 3), y, (240, 196, 92, 255))
        put(img, ox + (y % 3), y + 1, (255, 230, 150, 255))
    for x in range(ox + 4, ox + 9):
        for y in range(top - 92, top - 86):
            put(img, x, y, stone[2])
    for dy in range(-4, 5):
        width = 4 - abs(dy)
        for dx in range(-width, width + 1):
            put(img, ox, top - 104 + dy, (255, 236, 160, 255) if abs(dx) + abs(dy) < 2 else (240, 190, 80, 255))
            put(img, ox + dx, top - 104 + dy, (240, 190, 80, 255) if abs(dx) else (255, 236, 160, 255))
    # Memory fires and the pale shells of heroes on the Circle.
    for fx in (cx - 60, cx - 36, cx + 44, cx + 62):
        put(img, fx, top - 1, (40, 34, 50, 255))
        put(img, fx, top - 2, (40, 34, 50, 255))
        put(img, fx, top - 3, (255, 220, 120, 255))
        put(img, fx, top - 4, (255, 246, 200, 255))
    for hx in range(cx - 52, cx - 4, 7):
        for dy in range(1, 6):
            put(img, hx, top - dy, (120, 200, 210, 255) if dy < 5 else (170, 230, 236, 255))
    # Small rocks floating around.
    for index in range(9):
        rx, ry = cx - 120 + index * 31 + rng.randrange(10), top - 40 + rng.randrange(80)
        size = 2 + rng.randrange(4)
        for y in range(ry, ry + size):
            for x in range(rx, rx + size + 1):
                put(img, x, y, stone[2] if y == ry else stone[1])
    return img


def flatten(layers):
    out = [[(0, 0, 0, 255)] * W for _ in range(H)]
    for img in layers:
        for y in range(H):
            for x in range(W):
                if img[y][x][3]:
                    out[y][x] = img[y][x]
    return out


def main():
    os.makedirs(EXPORT, exist_ok=True)
    os.makedirs(SOURCE, exist_ok=True)
    layers = {
        "T_MenuSky": sky(),
        "T_MenuCloudsFar": clouds(5, 150, 60, [(44, 30, 78, 255), (60, 44, 100, 255), (78, 60, 124, 255), (110, 92, 160, 255)], 26),
        "T_MenuIsland": island(),
        "T_MenuCloudsNear": clouds(9, 222, 40, [(20, 14, 38, 255), (30, 22, 54, 255), (44, 34, 74, 255), (70, 58, 110, 255)], 22),
    }
    for name, img in layers.items():
        write_png(os.path.join(EXPORT, name + ".png"), W, H, img)
        write_png(os.path.join(SOURCE, name + ".png"), W, H, img)
    whole = flatten(list(layers.values()))
    zoom = 4
    big = [[pixel for pixel in row for _ in range(zoom)] for row in whole for _ in range(zoom)]
    write_png(os.path.join(SOURCE, "MenuPreview_x4.png"), W * zoom, H * zoom, big)
    print("menu art written")


if __name__ == "__main__":
    main()
