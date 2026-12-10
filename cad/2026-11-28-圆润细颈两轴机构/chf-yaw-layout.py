"""生成 b3e7cdc → CHF 偏航的 SolidCraft 增量命令流；不运行 CAD，也不覆盖工程。"""
import argparse
import json
from math import asin, atan2, cos, hypot, pi, sin

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--check', action='store_true', help='输出已改型工程的姿态检查命令流')
parser.add_argument('--tension', type=float, choices=(-0.55, 0, 0.55), default=0)
parser.add_argument('--dense', action='store_true', help='检查 ±60° 工作区，每 5° 一点')
parser.add_argument('--proxies', action='store_true', help='仅输出装拆和走线校核命令')
parser.add_argument('--motor-tools', action='store_true', help='输出底侧齿箱和托架工具校核命令')
args = parser.parse_args()
commands = []


def cmd(command, **params):
    commands.append(dict(command=command, params=params))


def box(name, xyz, dim, op='new', target=None, *, centered=False):
    kw = {'center' if centered else 'corner': xyz}
    kw.update(length=dim[0], width=dim[1], height=dim[2], operation=op, name=name)
    kw.update(targets=[target]) if target else kw.update(body_name=name)
    cmd('solid.box', **kw)


def cyl(name, xyz, r, h, op='new', target=None, axis=(0, 0, 1)):
    kw = dict(base=xyz, radius=r, height=h, axis=axis, operation=op, name=name)
    kw.update(targets=[target]) if target else kw.update(body_name=name)
    cmd('solid.cylinder', **kw)


shaft = '单轴偏航中空轴包络'
flange = '2804可拆转子法兰'  # 保持 b3e7cdc 的 body ID / 螺孔和历史关联
holder = '2804定子与滑环可拆底托'
follower = 'YM007-06转子随动套'
case = '长方体-身体外壳'
slave = 'CHF 从动轮与滑环空心接管'
pinion = 'CHF 主动轮包络'
cradle = 'CHF 底拆电机托架'
gearbox = 'CHF 齿轮箱包络'
motor = 'CHF 15BY 电机包络'
d_shaft = 'CHF 实心 D 轴包络'
belt = 'CHF 20T-40T 闭环同步带包络'
screws = [f'CHF 滑环定位肩螺钉 {sign:+}' for sign in (-1, 1)]
x, y = 16.0, -16.65 + args.tension
slot_y = -16.65
r1, r2 = 40 / pi, 20 / pi  # 2-mm pitch, 40T yaw / 20T drive
z_belt = -2.0  # 4 mm 带宽的中心高；高于 15BY 圆罐顶部 z=-4.9

bottom_parts = ['长方体-可拆底板', '长方体-供电底框', '供电小板外形参考']

if args.motor_tools:
    cmd('solid.remove', bodies=bottom_parts)
    tools = {
        '校核 齿箱左工具': (11.75, y-2.2, -21.4),
        '校核 齿箱右工具': (20.25, y-2.2, -21.4),
        '校核 底托共用工具': (22.5, -6.7, -25.6),
    }
    for name, (tx, ty, tz) in tools.items():
        cyl(name, (tx, ty, -42), 0.75, tz+42)
    cmd('inspect.interference', bodies=list(tools), budget_s=12)
elif args.proxies:
    # 拆底板后的中性位上提/下放路径。实体保留用于干涉检查，代理不保存到正式工程。
    cmd('solid.remove', bodies=[*bottom_parts, *screws])
    for sign in (-1, 1):
        cyl(f'校核 分束 {sign:+}', (sign*2.1, 0, -22.18), 0.5, 2.0)
        cyl(f'校核 轴向起子 {sign:+}', (0, sign*5.6, -42), 1.5, 18.72)
    cyl('校核 转子下方引线区', (0, 0, -38.45), 1.1, 4.1)
    cyl('校核 接管主通道', (0, 0, -20.48), 2.75, 19.3)
    cmd('inspect.interference', budget_s=20)
    # 拆掉夹座后在壳内向下取出滑环与随动套，先从下方松两颗连接螺钉。
    cmd('solid.remove', bodies=[holder, '校核 接管主通道', '校核 转子下方引线区',
                                *[f'校核 {kind} {sign:+}' for kind in ('分束', '轴向起子') for sign in (-1, 1)]])
    moving = [follower, 'YM007-06滑环外壳包络', 'YM007-06转子小轴包络']
    for _ in range(9):
        cmd('solid.move', bodies=moving, translate=[0, 0, -2], name='滑环总成底拆校核')
        cmd('inspect.interference', budget_s=20)
elif args.check:
    # 每一姿态先检查整个模型（包含头部及壳），输出原始碰撞对；用途见改型记录。
    for angle in (range(-60, 61, 5) if args.dense else range(-90, 91, 15)):
        cmd('parameters.change', name='yaw_only_angle', expression=f'{angle} deg')
        cmd('inspect.interference', budget_s=12)
else:
    cmd('solid.remove', bodies=['无刷偏航电机预留包络', 'M创2804随转磁环预留包络', '躯干独立无刷驱动板预留'])

    # 42:1 版厂家尺寸图：齿箱 12×18×10；输出轴距齿箱端 4；电机 Ø15，出线另计。
    box(gearbox, (x-6, y-4, -17.4), (12, 18, 10))
    cyl(motor, (x, y+14, -12.4), 7.5, 10.7, axis=(0, 1, 0))
    cyl('CHF 电机后端凸台', (x, y+24.7, -12.4), 2.5, 1, axis=(0, 1, 0))
    cyl(d_shaft, (x, y, -7.4), 1.5, 8)
    box('D 轴平面', (x+1, y-2, -7.5), (2, 4, 8.2), 'cut', d_shaft)
    cyl(pinion, (x, y, -4.4), r2-0.25, 4.65)
    cyl('主动轮 D 孔圆侧', (x, y, -4.5), 1.56, 4.85, 'cut', pinion)
    box('主动轮 D 孔平侧的占位补面', (x+1.07, y-1.18, -4.39), (0.75, 2.36, 4.63), 'join', pinion)

    # 保持原可拆法兰，借三颗 M2.5 从上锁入从动轮；中心一直通到原滑环位置。
    cyl(slave, (0, 0, -4.4), r1-0.25, 4.65)
    # 上缘环绕原法兰下段，Ø24.4 让位，不改变法兰或中空轴。
    cyl('从动轮上缘法兰让位', (0, 0, -1.1), 12.2, 1.5, 'cut', slave)
    cyl('接管延伸至滑环套顶', (0, 0, -20.6), 4.8, 16.3, 'join', slave)
    cyl('接管及从动轮穿线孔', (0, 0, -20.7), 3, 19.7, 'cut', slave)
    for idx, (hx, hy) in enumerate(((-8, 0), (8, 0), (0, -8)), 1):
        cyl(f'从动轮 M2.5 底孔 {idx}', (hx, hy, -3.9), 1.025, 2.9, 'cut', slave)
    # 两个定位肩螺钉的圆柱肩传扭，螺纹/头部提供轴向闭合。
    # 非标准 M1.4 定位肩螺钉按记录加工，孔为名义包络。
    cyl('随动套下侧夹紧环', (0, 0, -22.28), 4.75, 0.35, 'join', follower)
    cyl('小轴夹紧配合孔', (0, 0, -22.35), 1.275, 1.85, 'cut', follower)
    for sign in (-1, 1):
        lug_y = sign*5.6
        cyl(f'接管定位耳 {sign:+}', (0, lug_y, -20.6), 1.95, 3, 'join', slave)
        cyl(f'随动套定位耳 {sign:+}', (0, lug_y, -22.28), 1.95, 1.68, 'join', follower)
        cyl(f'接管 M1.4 底孔 {sign:+}', (0, lug_y, -20.66), 0.575, 2.5, 'cut', slave)
        cyl(f'接管定位肩沉孔 {sign:+}', (0, lug_y, -20.65), 0.95, 0.55, 'cut', slave)
        cyl(f'随动套定位肩通孔 {sign:+}', (0, lug_y, -22.38), 0.95, 1.88, 'cut', follower)
        cyl(f'滑环随动套过线 {sign:+}', (sign*2.1, 0, -22.35), 0.65, 1.85, 'cut', follower)
        screw = screws[(sign+1)//2]
        cyl(screw, (0, lug_y, -23.28), 1.2, 1.0)
        cyl(f'定位肩 {sign:+}', (0, lug_y, -22.281), 0.9, 2.13, 'join', screw)
        cyl(f'螺纹底径代理 {sign:+}', (0, lug_y, -20.16), 0.55, 1.9, 'join', screw)
        cyl(f'底托轴向起子通孔 {sign:+}', (0, lug_y, -39), 1.6, 17, 'cut', holder)
    # 去掉底托上缘旋转干涉，保留 z≤−23.45 的定子夹持高度。
    cyl('底托上缘旋转避让', (0, 0, -23.45), 7.8, 6.2, 'cut', holder)
    # 两个工具孔与圆形盲切在夹座后角切出约 0.000023 mm³ 的游离薄屑。
    cmd('solid.remove', bodies=[f'{holder} (1)'], name='移除底托让位后的游离薄屑')
    # 小轴用软头径向螺钉在壳外压紧，孔沿 45° 绕开两个分束孔和定位耳。
    cyl('随动套径向 M1.4 底孔', (4, 4, -21.44), 0.575, 4.7, 'cut', follower, axis=(-1, -1, 0))
    cmd('solid.move', bodies=[slave, follower, *screws], angle='yaw_only_angle', axis=[0, 0, 1], origin=[0, 0, 0], name='从动轮及随动套随偏航旋转')

    # 闭环的内外轮廓均由两条公切线与两端圆弧构成，保留包角处的背厚。
    axis_angle = atan2(y, x)
    tangent_offset = pi/2 - asin((r1-r2)/hypot(x, y))
    low, high = axis_angle-tangent_offset, axis_angle+tangent_offset
    cmd('sketch.create', plane='XY', offset=z_belt-2, name='CHF 同步带闭环截面')

    def point(cx, cy, radius, angle):
        return [cx + radius*cos(angle), cy + radius*sin(angle)]

    for index, delta in enumerate((1.075, -0.24), 1):
        driven_low, driven_high = [point(0, 0, r1+delta, angle) for angle in (low, high)]
        drive_low, drive_high = [point(x, y, r2+delta, angle) for angle in (low, high)]
        cmd('sketch.line', points=[driven_low, drive_low])
        cmd('sketch.arc.three_point', start=drive_low, end=drive_high,
            through=point(x, y, r2+delta, axis_angle))
        cmd('sketch.line', points=[drive_high, driven_high])
        cmd('sketch.arc.three_point', start=driven_high, end=driven_low,
            through=point(0, 0, r1+delta, axis_angle+pi))
        cmd('sketch.constraint.fix',
            entities=[f'l{2*index-1}', f'l{2*index}', f'a{2*index-1}', f'a{2*index}'], fixed=True)

    cmd('sketch.solve')
    cmd('sketch.finish')
    cmd('solid.extrude', distance=4, operation='new', name=belt, body_name=belt)

    # 主动轮一侧包角原侵入 y=-24 的内壁。盲切到 y=-24.85，外表面仍为 -26。
    cyl('主动轮侧皮带内壁让位', (x, slot_y, -4.5), 8.2, 5, 'cut', case)

    # 支架在齿箱下方，固定于原滑环托架紧固点；齿箱孔距来自厂图，螺纹形式待确认。
    box(cradle, (9.5, slot_y-4.9, -21.4), (14, 5.5, 4))
    box('延伸臂竖肋', (20.2, slot_y-1.4, -25.6), (3.3, 1.9, 5), 'join', cradle)
    box('延伸臂', (20.1, slot_y-0.5, -25.6), (4.6, -4.4-slot_y, 2), 'join', cradle)
    for idx, hx in enumerate((x-4.25, x+4.25), 1):
        # 安装孔沿 Y 做短槽（圆柱端 + 直段），中心 +/-0.55 mm；张紧后锁固。
        hole_y = slot_y-2.2
        for end in (-0.55, 0.55):
            cyl(f'电机安装槽 {idx} 端 {end:+}', (hx, hole_y+end, -21.5), 0.85, 4.2, 'cut', cradle)
        box(f'电机安装槽 {idx} 直段', (hx-0.85, hole_y-0.55, -21.5), (1.7, 1.1, 4.2), 'cut', cradle)
    cyl('共用右侧底托安装点', (22.5, -6.7, -25.7), 1.15, 2.15, 'cut', cradle)

print(json.dumps({'commands': commands}, ensure_ascii=True, indent=2))
