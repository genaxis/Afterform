"""
Makes the one shared texture of the world materials (run with plain Python: python -I Utilities/MakeMaterialTextures.py).
Output: Assets/Export/Materials/T_VoxelNoise.png, 512 x 512, one pixel = one voxel (GDD 5.6: 10 cm), tiles in both axes.

The four channels hold masks, not colors; the colors come from the material instances (Utilities/CreateMaterials.py):
  R = one random value per voxel,
  G = plates of 16 x 16 voxels, each with its own value, some merged into longer plates,
  B = cracks between irregular cells: 255 on the crack, falling to 0 a few voxels away from it,
  A = large soft patches (heat, patina, wear).
"""

import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from PngFile import write_png  # noqa: E402

import ProjectPaths  # noqa: E402
OUTPUT = os.path.join(ProjectPaths.ASSETS_EXPORT, "Materials", "T_VoxelNoise.png")

# Texture size in pixels (voxels).
SIZE = 512
# Plate size in voxels.
PLATE = 16
# Number of irregular cells the cracks run between.
CRACK_CELLS = 46
# How many voxels away from a crack the mask reaches zero.
CRACK_REACH = 6.0


def smooth(value):
    """Smooth step between 0 and 1."""
    return value * value * (3.0 - 2.0 * value)


def make_voxels(rng):
    """One random value per voxel, kept away from the extremes so the surface never looks like static."""
    return [[rng.randint(48, 207) for _ in range(SIZE)] for _ in range(SIZE)]


def make_plates(rng):
    """Plates on a grid; every third one joins its right neighbour, so the rows do not read as a chessboard."""
    count = SIZE // PLATE
    values = [[rng.randint(30, 225) for _ in range(count)] for _ in range(count)]
    for y in range(count):
        for x in range(count):
            if rng.random() < 0.33:
                values[y][(x + 1) % count] = values[y][x]
    return [[values[y // PLATE][x // PLATE] for x in range(SIZE)] for y in range(SIZE)]


def make_cracks(rng):
    """Distance to the border of the two nearest cell centers, measured on the tiling texture."""
    centers = [(rng.uniform(0, SIZE), rng.uniform(0, SIZE)) for _ in range(CRACK_CELLS)]
    result = []
    for y in range(SIZE):
        row = []
        for x in range(SIZE):
            first = second = 1e9
            for center_x, center_y in centers:
                delta_x = abs(x - center_x)
                delta_y = abs(y - center_y)
                delta_x = min(delta_x, SIZE - delta_x)
                delta_y = min(delta_y, SIZE - delta_y)
                distance = math.sqrt(delta_x * delta_x + delta_y * delta_y)
                if distance < first:
                    first, second = distance, first
                elif distance < second:
                    second = distance
            row.append(int(255.0 * max(0.0, 1.0 - (second - first) / CRACK_REACH)))
        result.append(row)
    return result


def make_patches(rng):
    """Three octaves of tiling value noise."""
    result = [[0.0] * SIZE for _ in range(SIZE)]
    total = 0.0
    for cells, weight in ((4, 1.0), (9, 0.55), (21, 0.3)):
        grid = [[rng.random() for _ in range(cells)] for _ in range(cells)]
        total += weight
        for y in range(SIZE):
            grid_y = y * cells / SIZE
            top = int(grid_y)
            blend_y = smooth(grid_y - top)
            for x in range(SIZE):
                grid_x = x * cells / SIZE
                left = int(grid_x)
                blend_x = smooth(grid_x - left)
                near = grid[top][left] * (1.0 - blend_x) + grid[top][(left + 1) % cells] * blend_x
                far = grid[(top + 1) % cells][left] * (1.0 - blend_x) + grid[(top + 1) % cells][(left + 1) % cells] * blend_x
                result[y][x] += (near * (1.0 - blend_y) + far * blend_y) * weight
    low = min(min(row) for row in result)
    high = max(max(row) for row in result)
    return [[int(255.0 * (value - low) / (high - low)) for value in row] for row in result]


def main():
    # A fixed seed: running the tool again gives the same file.
    rng = random.Random(7141)
    voxels = make_voxels(rng)
    plates = make_plates(rng)
    cracks = make_cracks(rng)
    patches = make_patches(rng)
    pixels = [[(voxels[y][x], plates[y][x], cracks[y][x], patches[y][x]) for x in range(SIZE)] for y in range(SIZE)]
    os.makedirs(os.path.dirname(OUTPUT), exist_ok=True)
    write_png(OUTPUT, SIZE, SIZE, pixels)
    print("Wrote " + OUTPUT)


main()
