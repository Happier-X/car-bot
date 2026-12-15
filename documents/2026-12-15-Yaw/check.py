"""从中位 SC 运行 SolidCraft 全体干涉及分步装配检查。"""
import json
import subprocess
from pathlib import Path

here = Path(__file__).resolve().parent
root = here.parents[1]
rotor = json.loads((here / 'rotor.json').read_text(encoding='utf8'))
rear = rotor[rotor.index('后盖'):]
board = ['PCB1', 'J2扣合区'] + rotor[rotor.index('J9星坤插合'):rotor.index('后盖')]
checks = []
names = []


def move(bodies, **kwargs):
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
move(rear, delta=[0, 70, 0])
check('rear off')
distance = 0
for dy in [3, 12, 23]:
    distance += dy
    move(board, delta=[0, dy, 0])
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
