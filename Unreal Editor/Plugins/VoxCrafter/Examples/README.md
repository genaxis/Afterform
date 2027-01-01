# VoxCrafter: JSON v1

`DeskLamp.json` — пример на 22 вокселя и три слоя. Файлы JSON хранятся на диске, а создаваемые ассеты — в пакетах UE с путями вида `/Game/VoxCrafter/Meshes/SK_DeskLamp`.

## В редакторе

- **Import JSON** загружает модель в черновик **Untitled**. Для сохранённой модели или изменённого черновика импорт заменяет содержимое после подтверждения. `Ctrl+Z` отменяет весь импорт, **Save** сохраняет изменения.
- **Export JSON** записывает текущую модель в UTF-8. Замена файла требует подтверждения.
- **Bake JSON** → **JSON to Static Mesh** или **JSON to Skeletal Mesh** создаёт ассеты напрямую, сохраняя открытую модель без изменений. Для скелетного меша также нужен свободный путь с суффиксом `_Skeleton`.

## Структура документа

```json
{
  "version": 1,
  "voxel_size": 10,
  "palette": ["#FFFFFF", "#FF0000"],
  "layers": [
    {"name": "Body", "pivot": [0, 0, 0], "voxels": [[0, 0, 0, 0]]},
    {"name": "Arm", "parent": "Body", "pivot": [0.5, 0, 0], "voxels": [[1, 0, 0, 1]]}
  ]
}
```

Четыре поля верхнего уровня обязательны. Порядок полей произвольный. Неизвестные и повторяющиеся поля отклоняются.

- `voxel_size` — положительная длина ребра в сантиметрах. Оси соответствуют UE, Z направлена вверх. Координата задаёт центр куба.
- `palette` — от 1 до 256 цветов. Используйте `#RRGGBB` в sRGB. Допустим также массив линейных компонентов `[r,g,b]` от 0 до 1. Так экспорт сохраняет точные значения из Color Picker. Неуказанные слоты получают стандартные оттенки серого. Экспорт записывает все 256 слотов.
- `layers` — от 1 до 4096 слоёв. Порядок задаёт индексы слоёв. `name` — уникальное имя кости без учёта регистра, без пробелов по краям. `Root` и `None` зарезервированы.
- `parent` — необязательное имя родительской кости, по умолчанию `Root`. Родитель может идти позже дочернего слоя. Циклы и ссылки на отсутствующие кости отклоняются. Координаты Pivot остаются в пространстве модели. Порядок костей в Skeletal Mesh может отличаться от порядка слоёв; обращайтесь к костям по имени.
- `hidden` и `locked` — необязательные логические флаги скрытия и блокировки слоя, по умолчанию `false`.
- `pivot` — необязательная точка вращения в единицах сетки, по умолчанию `[0,0,0]`. Допускаются дробные значения.
- `voxels` — массив записей `[x,y,z,color_index]` из четырёх целых чисел. Координаты от −4 194 304 до 4 194 304. Индекс цвета отсчитывается от нуля и должен существовать в переданной палитре. Индекс `0` — обычный непрозрачный цвет. Пустую ячейку пропустите. Каждая позиция встречается только один раз во всём документе.
- Ограничения: 32 МиБ на файл, 262 144 вокселя суммарно. Можно импортировать пустые слои. Для запекания требуется хотя бы один воксель.

## Python в Unreal Editor

Включите **Python Editor Script Plugin**. Запуск `bake_json.py` из редактора создаст оба меша и скелет из соседнего файла `DeskLamp.json`. Повторный запуск с занятыми именами завершится ошибкой, сохранив предыдущие ассеты.

Для генерации в памяти:

```python
import json
import unreal

api = unreal.VoxelBlueprintLibrary
model = api.create_model()
document = {
    "version": 1, "voxel_size": 5, "palette": ["#3080FF"],
    "layers": [{"name": "Body", "voxels": [[x, 0, 0, 0] for x in range(4)]}],
}
error = api.import_json(model, json.dumps(document))
if error:
    raise ValueError(error)
mesh = api.bake_to_skeletal_mesh(model, "/Game/VoxCrafter/Meshes/SK_Bar")
if not mesh:
    raise RuntimeError("Проверьте свободные имена пакетов и Output Log")
```

`import_json`, `import_json_file` и `export_json_file` возвращают пустую строку при успехе и текст ошибки при отказе. `export_json(model)` возвращает JSON либо пустую строку. `export_json_file(model, path)` по умолчанию защищает существующий файл; для явной замены передайте `True` третьим аргументом.

При первом создании `M_VoxelMaster` нужен рендеринг. Для командлета используйте `-AllowCommandletRendering` без `-NullRHI`.

### Моделирование из Python

```python
import unreal as ue

api, v = ue.VoxelBlueprintLibrary, ue.IntVector
source, target = api.create_model(), api.create_model()
zero = v(0, 0, 0)
api.apply_brush(source, ue.VoxelTool.BOX_FILL, 0, zero, v(3, 3, 0), 20)
base = api.select_region(source, 0, zero, v(3, 3, 0))
walls = api.extrude_selection(source, 0, base, 2, 4)
assert len(walls) == 64
assert api.shade_selection(source, 0, walls, 2, 0, 255) > 0
assert api.shade_selection(source, 0, walls, 2, 0, 255, 3, 42) > 0
assert api.copy_voxels(source, 0, walls)
assert api.clipboard_size() == 64
assert api.combine_clipboard(target, 0, zero, ue.VoxelCombine.PASTE) == 64
assert api.combine_clipboard(target, 0, v(1, 0, 0), ue.VoxelCombine.UNION) == 16
assert api.combine_clipboard(target, 0, zero, ue.VoxelCombine.INTERSECT) == 16
assert api.combine_clipboard(target, 0, v(2, 0, 0), ue.VoxelCombine.SUBTRACT) == 32
assert api.slice_layer(source, 0, 2, 3, "Top") == 1
assert api.separate_selection(source, 0, base, "Base") == 2
```

Для `shade_selection` и `combine_clipboard` результат −1 означает ошибку, 0 — отсутствие изменений. `slice_layer` и `separate_selection` возвращают индекс нового слоя или −1. `extrude_selection` возвращает массив добавленных позиций, при отказе — пустой массив.

### Кисти и VOX из Python

`api.apply_sized_stroke(model, ue.VoxelTool.ATTACH, 0, origin, v(4, 0, 0), 10, 2, 1)` рисует мазок шириной 3 на плоскости XY. Предпоследний обязательный аргумент задаёт нормаль (0 — X, 1 — Y, 2 — Z), последний — радиус 0–7. Для `transform_selection` можно передать `quarter_turns=-1` для вращения на −90° вокруг выбранной оси.

```python
import unreal as ue
from pathlib import Path

api, v = ue.VoxelBlueprintLibrary, ue.IntVector
model = api.create_model()
origin = v(0, 0, 0)
api.apply_brush(model, ue.VoxelTool.SPHERE, 0, origin, v(3, 0, 0), 10)
api.flood_fill(model, 0, origin, 70)
cells = api.select_region(model, 0, v(-3, -3, -3), v(3, 3, 3))
copied = api.transform_selection(model, 0, cells, v(8, 0, 0), origin, -1, True)
if not copied:
    raise RuntimeError("Область назначения занята")
path = str(Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_saved_dir())) / "Spheres.vox")
error = api.export_vox_file(model, path)
if error:
    raise RuntimeError(error)
restored = api.create_model()
error = api.import_vox_file(restored, path)
if error:
    raise RuntimeError(error)
```
