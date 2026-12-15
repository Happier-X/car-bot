"""核查图纸投影、J2 焊盘和头板试排数据，需 PyMuPDF、Shapely。"""
import csv
import json
from pathlib import Path
from zipfile import ZipFile

import fitz
from shapely.geometry import Polygon, box

here = Path(__file__).resolve().parent
drawing = here.parent / 'materials/2026-11-13-PY206-W38-V2-supplier/PY206-W38-V2.pdf'
with fitz.open(drawing) as pdf:
    folded, = [s for s in pdf[8].get_drawings() if len(s['items']) == 1027 and
               abs(s['rect'].x0 - 330.55) < .02 and abs(s['rect'].y0 - 698.80) < .02]
glass = Polygon([((item[1].x-372.03)/1.823, (730.73-item[1].y)/1.712)
                 for item in folded['items']])
shell = box(-10.5, -6.4, 10.5, 6.4).buffer(12, 128)
cavity = box(-10.5, -6.4, 10.5, 6.4).buffer(10, 128)
assert glass.is_valid and glass.contains(shell)
print('壳体相对图纸最小内缩 mm', round(shell.distance(glass.boundary), 3))

data = json.loads((here/'PCB1-geometry.json').read_text(encoding='utf8'))
path, = [v['path'] for k, v in data['geometry'].items() if k.startswith('POLY')]
coords = [v for v in path if v != 'L']
board = Polygon([(x*.0254-20, -z*.0254-15.9) for x, z in zip(coords[::2], coords[1::2])])
assert board.is_valid and cavity.contains(board)
clearance = board.distance(cavity.boundary)
assert clearance >= .499
print('板边最小余量 mm', round(clearance, 3))
with (here/'PCB1-placement.csv').open(encoding='utf8') as f:
    parts = {row['ref']: row for row in csv.DictReader(f)}
assert len(parts) == 105
for row in parts.values():
    assert abs(float(row['x_mil'])*.0254-20-float(row['anchor_X_mm'])) < .001
    assert abs(64.1-float(row['y_mil'])*.0254-float(row['anchor_Z_mm'])) < .001

# OK-14GF024-04 的 25 至 28 固定焊盘，底面 270°。
assert (parts['J2']['layer'], parts['J2']['deg']) == ('2', '270')
for x, z in [(float(parts['J2']['anchor_X_mm']), float(parts['J2']['anchor_Z_mm'])-80),
             (16.58, -8.65)]:
    pad = box(x+1.125-.325, z-3.15-.35, x+1.125+.325, z-3.15+.35)
    print('J2 最外固定盘距板边 mm', x, round(pad.distance(board.boundary), 3))
    if x == 15.22:
        assert board.contains(pad) and pad.distance(board.boundary) > .3

for version in ['Desk', 'Hang']:
    with ZipFile(here.parents[1]/f'cad/CarBot-{version}.sc') as z:
        features = json.loads(z.read('document.json'))['features']
    bodies = {b: f for f in features for b in f.get('requested_body_names', [])
              if f['type'] == 'box' and f.get('operation') == 'new_body'}
    for name, dims in [('原装玻璃', (45.5, 1.3, 37.3)), ('直筒头壳', (45, 35.09, 36.8)),
                       ('PCB1', (40, 1.6, 31.8))]:
        f = bodies[name]
        assert all(abs(float(f[k])-v) < .001 for k, v in zip(('length', 'width', 'height'), dims))
    for ref, row in parts.items():
        if ref in 'TP1 TP2 TP3 TP4 C57 C58 C59 R35 R55 R56 U16'.split():
            continue
        name = {'MK1': '麦-1', 'MK2': '麦1', 'J2': 'J2扣合区', 'J9': 'J9星坤插合'}.get(ref, ref)
        f = bodies[name]
        x, y, z = f['corner']
        assert abs(x+float(f['length'])/2-float(row['anchor_X_mm'])-
                   (1.725 if ref == 'J9' else 0)) < .001, ref
        assert abs(z+float(f['height'])/2-float(row['anchor_Z_mm'])+
                   (1.8 if ref == 'SW2' else 0)) < .001, ref
        assert abs(y+15.19 if row['layer'] == '1' else y+float(f['width'])+16.79) < .001, ref
    print(version, '94 个首装件包络对位通过')
