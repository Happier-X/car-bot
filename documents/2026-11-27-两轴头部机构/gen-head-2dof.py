# -*- coding: utf-8 -*-
"""car-bot 两轴头部机构 v1（盒体验证版）
坐标：原点 = 头壳底面中心，+Z 上，-Y 前（屏侧），+X 右
"""
import json

C = []


def box(l, w, h, corner, body=None, op=None, targets=None, name=None):
    p = {"length": l, "width": w, "height": h, "corner": corner}
    if body: p["body_name"] = body
    if op: p["operation"] = op
    if targets: p["targets"] = targets
    if name: p["name"] = name
    C.append({"command": "solid.box", "params": p})


def cyl(d, h, base, axis="Z", body=None, op=None, targets=None, name=None):
    p = {"diameter": d, "height": h, "base": base, "axis": axis}
    if body: p["body_name"] = body
    if op: p["operation"] = op
    if targets: p["targets"] = targets
    if name: p["name"] = name
    C.append({"command": "solid.cylinder", "params": p})


def cut(target, tools):
    C.append({"command": "solid.combine",
              "params": {"target": target, "tools": tools, "operation": "cut"}})


def join(target, tools):
    C.append({"command": "solid.combine",
              "params": {"target": target, "tools": tools, "operation": "join"}})


def fillet(body, pts, r, chain=False):
    C.append({"command": "solid.fillet",
              "params": {"body": body, "edges": pts, "radius": r, "tangent_chain": chain}})


def move(bodies, origin, axis, angle):
    C.append({"command": "solid.move",
              "params": {"bodies": bodies, "origin": origin, "axis": axis, "angle": angle}})


# ---------------- 参数 ----------------
HW, HD, HH = 54.0, 40.0, 48.0
WALL = 2.5
AXY, AXZ = 0.0, 22.0            # 俯仰轴心 y/z（x = -HW/2 = -27）
AX_X = -HW/2
SP_L, SP_W, SP_H = 22.5, 22.8, 12.2    # 俯仰舵机：长X 宽Y 高Z
SP_TOP = -23.5
DISC_TOP, DISC_BOT = -3.0, -7.0
NECK_D, DISC_D = 20.0, 44.0
ARM_X0, ARM_X1 = -31.0, -27.5
ARM_Y, ARM_TOP = 8.0, 25.0
SUP_D, SUP_T = 18.0, 2.0      # 支撑凸台 Ø18 x 2.0（从左壁外表面 -27 向外伸）
SUP_CLR = 0.3                 # 凸台与凹坑的单边间隙
BW, BD, BH = 56.0, 44.0, 26.0
BASE_TOP = DISC_BOT
BASE_BOT = BASE_TOP - BH
YB_TOP, YB_BOT = -11.0, -33.5          # 偏航舵机 顶面/底面 z

# ---------------- 头壳 ----------------
box(HW, HD, HH, (-HW/2, -HD/2, 0), body="head")
fillet("head", [[HW/2, HD/2, 24], [-HW/2, HD/2, 24], [HW/2, -HD/2, 24], [-HW/2, -HD/2, 24]], 9)
fillet("head", [[0, HD/2, HH], [0, HD/2, 0]], 5, chain=True)
# 内腔：圆角随外壳
box(HW-2*WALL, HD-2*WALL, HH-2*WALL,
    (-HW/2+WALL, -HD/2+WALL, WALL), body="head_in")
fillet("head_in", [[HW/2-WALL, HD/2-WALL, 24], [-(HW/2-WALL), HD/2-WALL, 24],
                   [HW/2-WALL, -(HD/2-WALL), 24], [-(HW/2-WALL), -(HD/2-WALL), 24]], 6.5)
fillet("head_in", [[0, HD/2-WALL, HH-WALL], [0, HD/2-WALL, WALL]], 2.5, chain=True)
cut("head", ["head_in"])
# 屏窗 44.3 x 36.1（圆角 R3），前面 y = -HD/2
box(44.3, 8, 36.1, (-22.15, -HD/2-4, 24.15-18.05), body="win")
fillet("win", [[22.15, -HD/2-4, 24.15+18.05-3], [22.15, -HD/2-4, 24.15-18.05+3],
               [-22.15, -HD/2-4, 24.15+18.05-3], [-22.15, -HD/2-4, 24.15-18.05+3]], 3)
cut("head", ["win"])
# 左壁外侧支撑凸台 Ø18（环形，内孔 Ø14 让舵机 Ø12 轴凸台穿过）
cyl(SUP_D, SUP_T, (AX_X-SUP_T, AXY, AXZ), axis="X", op="join", targets=["head"])
cyl(14.0, SUP_T+1.1, (AX_X-SUP_T-1.0, AXY, AXZ), axis="X", op="cut", targets=["head"])
# 左壁轴孔 Ø13（穿过舵机轴凸台 Ø12）
cyl(13, 8, (AX_X-4, AXY, AXZ), axis="X", op="cut", targets=["head"])
# 左壁内表面 Ø13.6 凹 1mm（舵机顶面嵌入）
cyl(13.6, 1, (AX_X+WALL-1, AXY, AXZ), axis="X", op="cut", targets=["head"])
# 后壁走线孔 Ø10
cyl(10, 8, (0, HD/2-4, 9), axis="Y", op="cut", targets=["head"])
# 后壁走线孔 Ø10（第二处：屏排线）
cyl(10, 8, (-14, HD/2-4, 9), axis="Y", op="cut", targets=["head"])

# ---------------- 俯仰舵机（占位体）----------------
box(SP_L, SP_W, SP_H, (SP_TOP, -SP_W/2, AXZ-SP_H/2), body="servo_p")
cyl(12, 4, (SP_TOP-4, AXY, AXZ), axis="X", op="join", targets=["servo_p"])   # 轴凸台
cyl(4.9, 4.5, (SP_TOP-8.5, AXY, AXZ), axis="X", op="join", targets=["servo_p"])  # 花键

# ---------------- 转台 ----------------
cyl(DISC_D, DISC_TOP-DISC_BOT, (0, 0, DISC_BOT), body="tt")
# 颈柱
cyl(NECK_D, -DISC_TOP, (0, 0, DISC_TOP), op="join", targets=["tt"])
# 立臂：Ø34 圆盘（容纳限位槽）+ 竖杆 + 过渡板
cyl(34.0, ARM_X1-ARM_X0, (ARM_X0, AXY, AXZ), axis="X", op="join", targets=["tt"])
box(ARM_X1-ARM_X0, 10, 6-DISC_TOP, (ARM_X0, -5, DISC_TOP), op="join", targets=["tt"])
box(-16.0-ARM_X1, 10, -0.5-DISC_TOP, (ARM_X1, -5, DISC_TOP), op="join", targets=["tt"])
# 挖掉盘与颈柱的 y < -6 部分（头壳低头时扫过的空间）
box(70, 40, 20, (-35, -46, DISC_BOT-3), op="cut", targets=["tt"])
# 立臂轴孔 Ø8.2（花键套孔）
cyl(8.2, 8, (ARM_X0-2, AXY, AXZ), axis="X", op="cut", targets=["tt"])
# 转台中心花键孔 Ø5
cyl(5.0, 8, (0, 0, DISC_BOT-2), axis="Z", op="cut", targets=["tt"])
# 立臂环坑 Ø13.4~18.6：容纳头壳支撑凸台，咬合 1.5，Ø13.4 内保留完整花键孔壁
cyl(SUP_D+2*SUP_CLR, 1.8, (AX_X-SUP_T-0.1, AXY, AXZ), axis="X", body="supA")
cyl(SUP_D-4.6, 2.2, (AX_X-SUP_T-0.3, AXY, AXZ), axis="X", op="cut", targets=["supA"])
cut("tt", ["supA"])

# 限位槽：环带 R10.5~14，|φ|<=27°，圆心 A
cyl(30.0, 8, (ARM_X0-2, AXY, AXZ), axis="X", body="slot")
cyl(21.0, 8, (ARM_X0-2, AXY, AXZ), axis="X", op="cut", targets=["slot"])
box(8, 80, 160, (ARM_X0-2, 0, AXZ-80), body="slA")
move(["slA"], [ARM_X0+1.75, AXY, AXZ], [1, 0, 0], 27)
cut("slot", ["slA"])
box(8, 80, 160, (ARM_X0-2, -80, AXZ-80), body="slB")
move(["slB"], [ARM_X0+1.75, AXY, AXZ], [1, 0, 0], -27)
cut("slot", ["slB"])
cut("tt", ["slot"])

# 头壳限位销 Ø2.5（r=13.25, φ=0 → 正下方）
cyl(2.5, 5, (ARM_X1-2.5, 0, AXZ-13.25), axis="X", op="join", targets=["head"])

# ---------------- 底座 ----------------
box(BW, BD, BH, (-BW/2, -BD/2, BASE_BOT), body="base")
bx, by, bz = BW/2, BD/2, BASE_BOT+BH/2
fillet("base", [[bx, by, bz], [-bx, by, bz], [bx, -by, bz], [-bx, -by, bz]], 10)
fillet("base", [[0, by, BASE_TOP], [0, by, BASE_BOT]], 5, chain=True)
box(BW-2*WALL, BD-2*WALL, BH-2*WALL,
    (-BW/2+WALL, -BD/2+WALL, BASE_BOT+WALL), body="base_in")
fillet("base_in", [[bx-WALL, by-WALL, bz], [-(bx-WALL), by-WALL, bz],
                   [bx-WALL, -(by-WALL), bz], [-(bx-WALL), -(by-WALL), bz]], 7.5)
fillet("base_in", [[0, by-WALL, BASE_TOP-WALL], [0, by-WALL, BASE_BOT+WALL]], 2.5, chain=True)
cut("base", ["base_in"])
# 底面舵机沉孔 Ø26
cyl(26, 3, (0, 0, BASE_BOT), axis="Z", op="cut", targets=["base"])
# 顶面让舵机轴凸台通过
cyl(13, 5, (0, 0, BASE_TOP-3), axis="Z", op="cut", targets=["base"])
# 后壁走线孔
cyl(12, 8, (0, BD/2-4, BASE_BOT+10), axis="Y", op="cut", targets=["base"])

# ---------------- 偏航舵机（占位体）----------------
box(12.2, 22.5, YB_TOP-YB_BOT, (-6.1, -11.25, YB_BOT), body="servo_y")
cyl(12, 4, (0, 0, YB_TOP), axis="Z", op="join", targets=["servo_y"])
cyl(4.9, 4, (0, 0, YB_TOP+4), axis="Z", op="join", targets=["servo_y"])

C.append({"command": "inspect.interference",
          "params": {"bodies": ["head", "tt", "base", "servo_p", "servo_y"]}})
out = {"commands": C}
with open("build.json", "w", encoding="utf-8") as f:
    json.dump(out, f, ensure_ascii=False, indent=1)
print("commands:", len(C))
