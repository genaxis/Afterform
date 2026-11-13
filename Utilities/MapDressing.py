"""
Dressing shared by the open dimension maps (owner, 2026-11-08: "make the look of the maps better"). The blocks stay
placeholders for the environment kit (tracker sheet ART REPLACEMENT), but the places get depth and read from afar:
  - strata: two narrowing layers of rock and hanging teeth under every island, instead of one plain box;
  - edge trim: a thin line of the dimension's light under every rim, so a drop reads from across the map;
  - rubble: low broken plates near the rims (never on an arena, never at the end of a bridge);
  - debris: rocks floating in the gaps and around the map;
  - a horizon: huge silhouettes on a ring far outside the play area, some with a lit tip, so the fog has shapes in it;
  - pools of coloured light over the places that matter.
It also places the event of an Event portal (ARiftEvent_AF: dormant unless the team came through such a portal).
Each map calls dress() and place_event() from its build(); nothing here is solid except the low rubble.
"""

import math
import random

import unreal

import ForgeLook as look
import ForgeMap as kit


def _inside(x, y, circles):
    return any((x - cx) ** 2 + (y - cy) ** 2 <= r * r for cx, cy, r in circles)


def strata(cube, rock, middle, size, height, label, rng):
    """Two narrowing layers of rock under an island's cliff and teeth hanging from them."""
    width, depth = size
    for index, (inset, thick, top) in enumerate(((7.0, 10.0, 25.0), (15.0, 14.0, 35.0))):
        look.block(cube, rock, kit.M(middle[0], middle[1], height - top - thick * 0.5),
                   unreal.Vector(max(width - inset * 2.0, 6.0), max(depth - inset * 2.0, 6.0), thick), "%sStrata%d" % (label, index), solid=False)
    for index in range(5):
        x = middle[0] + rng.uniform(-0.33, 0.33) * width
        y = middle[1] + rng.uniform(-0.33, 0.33) * depth
        length = rng.uniform(10.0, 22.0)
        rotation = unreal.Rotator(roll=rng.uniform(-10.0, 10.0), pitch=rng.uniform(-10.0, 10.0), yaw=rng.uniform(0.0, 90.0))
        look.block(cube, rock, kit.M(x, y, height - 49.0 - length * 0.5), unreal.Vector(rng.uniform(5.0, 10.0), rng.uniform(5.0, 10.0), length),
                   "%sTooth%d" % (label, index), rotation, solid=False)


def edge_trim(cube, glow, middle, size, height, label):
    """A thin line of light just under the rim of an island, on all four sides."""
    width, depth = size
    z = height - 1.6
    for index, (dx, dy, sx, sy) in enumerate(((0.0, -0.5, 1.0, 0.0), (0.0, 0.5, 1.0, 0.0), (-0.5, 0.0, 0.0, 1.0), (0.5, 0.0, 0.0, 1.0))):
        x = middle[0] + dx * (width + 0.4)
        y = middle[1] + dy * (depth + 0.4)
        scale = unreal.Vector(width * sx + 0.3, depth * sy + 0.3, 0.35)
        look.block(cube, glow, kit.M(x, y, z), scale, "%sTrim%d" % (label, index), solid=False)


def rubble(cube, rock, middle, size, height, label, rng, keep_out):
    """Low broken plates near the rims of an island: never on an arena, never where a bridge lands."""
    width, depth = size
    placed = 0
    for attempt in range(40):
        if placed >= 7:
            break
        side = rng.randrange(4)
        along = rng.uniform(-0.45, 0.45)
        inset = rng.uniform(2.5, 6.0)
        if side < 2:
            x, y = middle[0] + along * width, middle[1] + (-1 if side == 0 else 1) * (depth * 0.5 - inset)
        else:
            x, y = middle[0] + (-1 if side == 2 else 1) * (width * 0.5 - inset), middle[1] + along * depth
        if _inside(x, y, keep_out):
            continue
        rotation = unreal.Rotator(roll=rng.uniform(-6.0, 6.0), pitch=rng.uniform(-6.0, 6.0), yaw=rng.uniform(0.0, 180.0))
        look.block(cube, rock, kit.M(x, y, height + 0.2), unreal.Vector(rng.uniform(2.0, 4.5), rng.uniform(1.5, 3.5), rng.uniform(0.4, 0.8)),
                   "%sRubble%d" % (label, placed), rotation)
        placed += 1


def debris(cube, rock, glow, islands, count, rng, label="Debris"):
    """Rocks floating in the gaps between the islands and around the map; one in five carries a seam of light."""
    xs = [m[0] for _, m, _, _ in islands]
    ys = [m[1] for _, m, _, _ in islands]
    low, high = min(h for _, _, _, h in islands), max(h for _, _, _, h in islands)
    placed = 0
    for attempt in range(count * 8):
        if placed >= count:
            break
        x = rng.uniform(min(xs) - 120.0, max(xs) + 120.0)
        y = rng.uniform(min(ys) - 120.0, max(ys) + 120.0)
        # Over the void only: never inside an island's footprint.
        if any(abs(x - m[0]) < s[0] * 0.5 + 10.0 and abs(y - m[1]) < s[1] * 0.5 + 10.0 for _, m, s, _ in islands):
            continue
        z = rng.uniform(low - 30.0, high + 45.0)
        size = rng.uniform(4.0, 14.0)
        rotation = unreal.Rotator(roll=rng.uniform(-40.0, 40.0), pitch=rng.uniform(-40.0, 40.0), yaw=rng.uniform(0.0, 180.0))
        look.block(cube, rock, kit.M(x, y, z), unreal.Vector(size, size * rng.uniform(0.5, 0.9), size * rng.uniform(0.3, 0.6)), "%s%d" % (label, placed), rotation, solid=False)
        if placed % 5 == 0:
            look.block(cube, glow, kit.M(x, y, z), unreal.Vector(size + 0.3, 0.3, size * 0.3 + 0.2), "%sSeam%d" % (label, placed), rotation, solid=False)
        placed += 1


def horizon(cube, silhouette, glow, rng, count=22, radius=(520.0, 820.0), label="Horizon"):
    """Huge silhouettes on a ring far outside the play area: spires, broken towers, leaning slabs. The fog greys them out."""
    for index in range(count):
        angle = math.radians(index * 360.0 / count + rng.uniform(-6.0, 6.0))
        distance = rng.uniform(*radius)
        x, y = math.cos(angle) * distance, math.sin(angle) * distance
        height = rng.uniform(90.0, 260.0)
        width = rng.uniform(18.0, 46.0)
        kind = index % 3
        if kind == 0:
            # A spire.
            look.block(cube, silhouette, kit.M(x, y, height * 0.5 - 60.0), unreal.Vector(width, width, height), "%sSpire%d" % (label, index), solid=False)
        elif kind == 1:
            # A broken tower: a block and a tilted top.
            look.block(cube, silhouette, kit.M(x, y, height * 0.35 - 60.0), unreal.Vector(width * 1.4, width * 1.4, height * 0.7), "%sTower%d" % (label, index), solid=False)
            look.block(cube, silhouette, kit.M(x + width * 0.2, y, height * 0.78 - 60.0), unreal.Vector(width, width, height * 0.3), "%sTowerTop%d" % (label, index),
                       unreal.Rotator(roll=rng.uniform(-18.0, 18.0), pitch=rng.uniform(-18.0, 18.0), yaw=0.0), solid=False)
        else:
            # A leaning slab.
            look.block(cube, silhouette, kit.M(x, y, height * 0.4 - 60.0), unreal.Vector(width * 2.2, width * 0.5, height * 0.8), "%sSlab%d" % (label, index),
                       unreal.Rotator(roll=rng.uniform(-14.0, 14.0), pitch=0.0, yaw=math.degrees(angle) + 90.0), solid=False)
        if index % 2 == 0:
            look.block(cube, glow, kit.M(x, y, height - 60.0 + 2.0), unreal.Vector(width * 0.4, width * 0.4, 4.0), "%sLight%d" % (label, index), solid=False)


def light_pools(points, color, label="LightPool"):
    """Pools of coloured light (no shadows) over the places that matter: (x, y, z, intensity, radius) in meters."""
    for index, (x, y, z, intensity, radius) in enumerate(points):
        light = look.place(unreal.PointLight, kit.M(x, y, z))
        component = light.point_light_component
        component.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
        component.set_editor_property("intensity", intensity)
        component.set_editor_property("attenuation_radius", radius * 100.0)
        component.set_editor_property("light_color", color)
        component.set_editor_property("cast_shadows", False)
        light.set_actor_label("%s%d" % (label, index))


def dress(cube, islands, bridges, rock, trim, accent, silhouette, keep_out, seed, light_color, lights=()):
    """
    Dresses a map. keep_out: arena circles (x, y, radius in meters); the ends of every bridge are kept clear by themselves.
    lights: pools of light (x, y, z, intensity, radius).
    """
    rng = random.Random(seed)
    clear = list(keep_out) + [(p[0], p[1], 12.0) for start, end, _ in bridges for p in (start, end)]
    for name, middle, size, height in islands:
        strata(cube, rock, middle, size, height, name, rng)
        edge_trim(cube, trim, middle, size, height, name)
        rubble(cube, rock, middle, size, height, name, rng, clear)
    debris(cube, rock, accent, islands, 28, rng)
    horizon(cube, silhouette, accent, rng)
    light_pools(lights, light_color)


def place_event(location, yaw, wave_enemies, enemy_class, label="FallenObelisk"):
    """The Fallen Obelisk (ARiftEvent_AF): it wakes only in a dimension entered through an Event portal."""
    event = look.place(unreal.RiftEvent_AF, location, unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw))
    event.set_editor_property("wave_enemies", wave_enemies)
    event.set_editor_property("enemy_class", enemy_class)
    event.set_actor_label(label)
    return event
