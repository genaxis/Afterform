"""
GDD update of 2026-11-01, both languages (python -X utf8 Utilities/GddUpdates/WorldLook_2026_11_01.py). Safe to run again.
World materials and the light of the Forge of Heavenly Chains (tasks TCH-05, TCH-06; Utilities/CreateMaterials.py, Utilities/ForgeLook.py):
- 5.5: how the material set is built, the edge light on voxel bodies;
- 5.9: the strongest effect glows over the body;
- 5.12: the rules of a dimension's light and the numbers of the automatic grayscale check;
- the version on the title page.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from EditGdd import GddDocument  # noqa: E402

DOCUMENTS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Documents")
def update(path, material_anchor, material_lines, status_old, status_new, scene_anchor, scene_line, version_old, version_new):
    doc = GddDocument(path)
    anchor = material_anchor
    for line in material_lines:
        doc.insert_after(anchor, line, material_anchor)
        anchor = line
    doc.replace(status_old, status_new)
    doc.insert_after(scene_anchor, scene_line)
    doc.replace(version_old, version_new)
    for change in doc.save():
        print(change[:110])


update(
    os.path.join(DOCUMENTS, "Eng", "Word", "Afterform_GDD_Eng.docx"),
    "Enemy materials must not blend into the dimension background.",
    ["All materials grow from five masters: surface, glass, telegraph, status overlay and sky. The voxel pattern runs through the world, one mask pixel is one voxel. Asset names: Afterform_ArtData, sheet MATERIALS.",
     "Voxel bodies carry a thin edge of light, so a dark figure stays apart from a dark floor: cold on heroes, warm and stronger on enemies."],
    "Every effect has three tiers; a higher tier is more intense but never hides the silhouette, weapon, head or direction of movement. At most three statuses are emphasized on a target, the rest are icons. An effect on the player is less dense than on an enemy. Tier descriptions: Afterform_ArtData, sheet STATUS VISUALS.",
    "Every effect has three tiers; a higher tier is more intense but never hides the silhouette, weapon, head or direction of movement. At most three statuses are emphasized on a target, the rest are icons. The strongest effect glows over the body, and the body stays visible under it. An effect on the player is less dense than on an enemy. Tier descriptions: Afterform_ArtData, sheet STATUS VISUALS.",
    "Every hazard reads in grayscale: its outline is at least 35 to 45% lighter or darker than the surface. No full-screen fills, frequent same-color flashes or decorative flashes next to a telegraph. While a boss telegraph is active, decoration and allied effects step back.",
    "A dimension's light: fixed exposure, one main light with shadows, all other light without shadows and with a source visible in the world. The check is automatic: a hazard outline and the objective stand at least 35% of the gray scale from their background, an enemy body 10% on average. Values for the Forge of Heavenly Chains: Afterform_ArtData, sheet LIGHT.",
    "2.4, 2026-11-01", "2.5, 2026-11-01",
)

update(
    os.path.join(DOCUMENTS, "Rus", "Word", "Afterform_GDD_Rus.docx"),
    "Материалы врагов не сливаются с фоном измерения.",
    ["Все материалы растут из пяти основ: поверхность, стекло, телеграф, наложение статуса и небо. Узор вокселей идёт по миру, один пиксель маски равен одному вокселю. Имена ассетов: Afterform_ArtData, лист MATERIALS.",
     "У воксельных тел тонкая кромка света, поэтому тёмная фигура не сливается с тёмным полом: у героев холодная, у врагов тёплая и сильнее."],
    "У каждого эффекта три тира; старший тир интенсивнее, но не скрывает силуэт, оружие, голову и направление движения. На цели выделяются максимум три статуса, остальные показаны значками. На игроке эффект менее плотный, чем на враге. Описание тиров: Afterform_ArtData, лист STATUS VISUALS.",
    "У каждого эффекта три тира; старший тир интенсивнее, но не скрывает силуэт, оружие, голову и направление движения. На цели выделяются максимум три статуса, остальные показаны значками. Самый сильный эффект светится поверх тела, и тело остаётся видно. На игроке эффект менее плотный, чем на враге. Описание тиров: Afterform_ArtData, лист STATUS VISUALS.",
    "Опасная зона читается в оттенках серого: её контур минимум на 35–45% светлее или темнее поверхности. Никаких полноэкранных заливок, частых одноцветных вспышек и декоративных вспышек рядом с телеграфом. Пока активен телеграф босса, декор и эффекты союзников уходят на второй план.",
    "Свет измерения: экспозиция постоянная, основной свет один и даёт тени, остальной свет без теней, и его источник виден в мире. Проверка автоматическая: контур опасности и цель отстоят от фона минимум на 35% шкалы серого, тело врага в среднем на 10%. Значения для Кузни Небесных Цепей: Afterform_ArtData, лист LIGHT.",
    "2.4, 2026-11-01", "2.5, 2026-11-01",
)
