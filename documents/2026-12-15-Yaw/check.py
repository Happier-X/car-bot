"""从中位 SC 运行 SolidCraft 全体干涉及分步装配检查。"""
import json
import subprocess
import zipfile
from math import hypot, isclose
from pathlib import Path

here = Path(__file__).resolve().parent
root = here.parents[1]


def check_head_stack(model, features):
    """从 SC 读取配合面。余量扣减为装配验收条件，单位 mm。"""
    bodies = {name: f for f in features if not f['suppressed']
              for name in f.get('body_names', []) if f.get('operation') == 'new_body'}
    pcb, panel = bodies['PCB1'], bodies['屏背含泡棉']
    front = pcb['corner'][1]
    seat = front + float(pcb['width'])
    screen = panel['corner'][1] + float(panel['width'])
    for side in ('上', '下'):
        head, ring, insert = [bodies[side+k] for k in ('螺丝', '绝缘隔套', '铜套')]
        shaft, = [f for f in features if f.get('participants') == [side+'螺丝']
                  and f.get('operation') == 'join' and not f['suppressed']]
        bore, = [f for f in features if f.get('participants') == [side+'绝缘隔套']
                 and f.get('operation') == 'cut' and not f['suppressed']]
        x, y, z = head['base']
        under = y - float(head['height'])
        tip = shaft['base'][1] - float(shaft['height'])
        for part in (head, shaft, ring, bore, insert):
            if part['axis'] != [0, -1, 0] or part['base'][::2] != [x, z]:
                raise ValueError((model, side, part))
        fits = [(under, ring['base'][1]), (under-float(ring['height']), seat),
                (insert['base'][1], front), (under-tip, 5), (float(bore['radius']), 1.05),
                (float(shaft['radius']), 1), (float(insert['height']), 2)]
        if not all(isclose(a, b, abs_tol=1e-6) for a, b in fits):
            raise ValueError((model, side, fits))
        # 螺长、板厚各 ±0.10，隔套高 ±0.05，屏背相对板前面 ±0.20。
        margins = {'屏背': tip-screen-.45, '入套深度': front-tip-.25}
        for label, part, offset in [('隔套', ring, .22), ('螺丝头', head, .12)]:
            bottom = part['base'][1] - float(part['height'])
            gaps = []
            for name, obj in bodies.items():
                if obj['type'] != 'box' or not isclose(obj['corner'][1], seat):
                    continue
                u, _, w = obj['corner']
                radius = hypot(max(u-x, x-u-float(obj['length']), 0),
                               max(w-z, z-w-float(obj['height']), 0))
                # 径向漂移含安装偏心和外径偏差，器件横向另留 0.10。
                lateral = radius-float(part['radius'])-offset-.10
                axial = bottom-seat-float(obj['width'])-.15-.05
                gaps.append((max(lateral, axial), name))
            gap, nearest = min(gaps)
            margins[label+'到'+nearest] = gap
        print(model, side, {k: round(v, 3) for k, v in margins.items()})
        if margins['入套深度'] < 1.5 or margins['屏背'] < .6 or min(margins.values()) < .15:
            raise ValueError((model, side, margins))


def check_mounts(head):
    """用板文档中的独立 NPTH 核对两款双板、螺丝与嵌件轴线。"""
    pads = {}
    active = False
    pcb = 'PCB1_1' if head else 'PCB2_1'
    with (root/f'eda-project/bot/pcb/{pcb}.epcb2').open(encoding='utf8') as src:
        for line in src:
            header, sep, data = line.rstrip().partition('||')
            if not sep:
                continue
            meta = json.loads(header)
            if meta['type'] == 'DOCHEAD':
                active = json.loads(data.removesuffix('|'))['docType'] == 'PCB'
            elif active and meta['type'] == 'PAD':
                if data == '|':
                    pads.pop(meta['id'], None)
                else:
                    pads[meta['id']] = json.loads(data.removesuffix('|'))
    axes = []
    for pad in pads.values():
        hole = pad.get('hole')
        if hole and not pad['plated'] and hole['holeType'] == 'ROUND':
            if abs(hole['width'] * .0254 - 2.2) > .001 or pad['netName']:
                raise ValueError(pad)
            x, y = pad['centerX']*.0254, pad['centerY']*.0254
            pair = (x-20, 64.1-y) if head else (12.5-x, 22-y)
            axes.append([round(c, 3) for c in pair])
    if len(axes) != (2 if head else 4):
        raise ValueError(axes)
    for model in ('Desk', 'Hang'):
        with zipfile.ZipFile(root/f'cad/CarBot-{model}.sc') as archive:
            fs = json.loads(archive.read('document.json'))['features']
        groups = [(['PCB2 轮廓'], '1.1'), (['底盖'], '1.6'),
                               ([f'底板{i}螺丝' for i in range(1, 5)], '1.9'),
                               ([f'底板{i}铜套' for i in range(1, 5)], '1.6')]
        if head:
            check_head_stack(model, fs)
            groups = [(['PCB1'], '1.1'), (['直筒头壳'], '1.5'),
                      (['上螺丝', '下螺丝'], '1.9'), (['上绝缘隔套', '下绝缘隔套'], '1.4'), (['上铜套', '下铜套'], '1.5')]
        for bodies, radius in groups:
            points = [f['base'][::2] if head else f['base'][:2] for f in fs if f['type'] == 'cylinder'
                      and not f['suppressed'] and f['radius'] == radius
                      and set(f.get('participants', f.get('body_names', []))) & set(bodies)]
            if sorted(points) != sorted(axes):
                raise ValueError((model, bodies, points, axes))


check_mounts(head=True)
check_mounts(head=False)
rotor = json.loads((here / 'rotor.json').read_text(encoding='utf8'))
rear = rotor[rotor.index('后盖'):]
board = ['PCB1', 'J2扣合区'] + rotor[rotor.index('J9星坤插合'):rotor.index('后盖')]
checks = []
names = []


def move(bodies, *, translate=None, **kwargs):
    if translate is not None:
        kwargs["translate"] = translate
    elif "angle" not in kwargs:
        raise ValueError(kwargs)
    checks.append(dict(command='solid.move', params=dict(bodies=bodies, **kwargs)))


def check(name):
    names.append(name)
    checks.append(dict(command='inspect.interference', params={}))


last = 0
for angle in [0, -60, -45, -30, -15, 15, 30, 45, 60]:
    if angle:
        move(rotor, origin=[0, 0, 0], axis=[0, 0, 1], angle=angle-last)
    check(f'yaw {angle}')
    last = angle
move(rotor, origin=[0, 0, 0], axis=[0, 0, 1], angle=-last)
move(rear, translate=[0, 70, 0])
check('rear off')
tools = []
for side, x, z in [('上', -15.6, 92), ('下', 10.5, 67.1)]:
    tools.append(side+'批杆')
    checks.append(dict(command='solid.cylinder', params=dict(base=[x, -12.09, z],
        axis=[0, 1, 0], radius=1.9, height=40, operation='new_body', body_name=tools[-1])))
check('driver access')
move(tools, translate=[0, 140, 0])
for dy in (6, 54):
    move(['上螺丝', '下螺丝', '上绝缘隔套', '下绝缘隔套'], translate=[0, dy, 0])
    check(f'screws +{dy}')
distance = 0
for dy in [3, 12, 23]:
    distance += dy
    move(board, translate=[0, dy, 0])
    check(f'withdraw {distance}')
# 板离壳后，用连续矩形体覆盖 J9 向 +Y 的 12 mm 拔出路径。
checks.append(dict(command='solid.box', params=dict(corner=[-18.1, 34.81, 74],
    length=5.8, width=12, height=12, operation='new_body', body_name='J9Travel')))
check('unplug J9')
# J8 在底板离壳时，保留相邻电容及解锁带，沿用 WVS 的轴向扫掠体。
j8 = json.loads((here.parent/'2026-12-15-WVS/unplug.json').read_text(encoding='utf8'))[3:7]
for step in j8:
    step['params'].pop('targets', None)
    step['params']['operation'] = 'new_body'
checks.extend(j8)
checks.append(dict(command='inspect.interference', params=dict(bodies=['J8 X2011']+
    [s['params']['body_name'] for s in j8])))
names.append('J8 off chassis')
for model in ('Desk', 'Hang'):
    cmd = ['solidcraft-cli', 'run', '-', '--in', str(root/f'cad/CarBot-{model}.sc'), '--results']
    proc = subprocess.run(cmd, input=json.dumps(checks, ensure_ascii=False), encoding='utf8',
                          capture_output=True, timeout=100)
    if proc.returncode:
        raise SystemExit(proc.stderr[:500])
    rows = {}
    for name, r in zip(names, [v for v in json.loads(proc.stdout) if 'interferences' in v], strict=True):
        rows[name] = {k: r[k] for k in ('count', 'checked', 'pairs_not_checked', 'unchecked',
                                       'budget_exceeded', 'truncated')}
        if any(v for k, v in rows[name].items() if k != 'checked'):
            raise SystemExit((model, name, rows[name], [(i['a'], i['b']) for i in r['interferences']]))
    print(model, len(rows), rows['yaw 0'])
    (here/f'{model}.json').write_text(json.dumps(rows, indent=2)+'\n', encoding='utf8')
