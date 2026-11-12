# -*- coding: utf-8 -*-
"""头壳等轴测爆炸图 v2 —— 自动取景、加大爆炸间距、开腔后壳。"""
import math, os
from PIL import Image, ImageDraw, ImageFont

CX, CYX, CYY, CZ = 0.866, 0.88, 0.34, 1.0   # x/y/z 方向在屏幕上的权重
def proj(x, y, z):
    return (x * CX + y * CYX, x * 0.5 - y * CYY - z * CZ)

def hx(c):
    c = c.lstrip('#'); return tuple(int(c[i:i+2], 16) for i in (0, 2, 4))
def shade(c, f):
    r, g, b = hx(c); return (max(0,min(255,int(r*f))), max(0,min(255,int(g*f))), max(0,min(255,int(b*f))))

# ---------------- 零件几何 ----------------
BEZ  = (0.0,   2.0)
SCR  = (16.0,  16.8)
CAR  = (31.0,  32.5)
SRV  = (46.0,  55.0)
BRD  = (68.0,  69.6)
SHL  = (82.0,  94.0)

SCX0, SCX1 = -17.4, 17.4
SCZ0, SCZ1 = 11.0, 54.1
ZC = (SCZ0 + SCZ1) / 2.0

BOXES = []   # (x0,x1,y0,y1,z0,z1,color,amp)
def B(x0,x1,y0,y1,z0,z1,c,a=1.0): BOXES.append((x0,x1,y0,y1,z0,z1,c,a))

# 6 后壳（开腔）
B(-27.5, 27.5, SHL[1]-2.0, SHL[1], 0, 65, "#4a5460", 0.62)      # 背板
B(-27.5, -25.5, SHL[0], SHL[1], 0, 65, "#4a5460", 0.52)         # 左壁
B( 25.5,  27.5, SHL[0], SHL[1], 0, 65, "#4a5460", 0.52)         # 右壁
B(-27.5, 27.5, SHL[0], SHL[1], 63, 65, "#4a5460", 0.66)         # 顶壁
B(-27.5, 27.5, SHL[0], SHL[1],  0,  2, "#4a5460", 0.46)         # 底壁

# 5 转接/驱动板 + 元件
B(-22, 22, BRD[0], BRD[1], 6.5, 58.5, "#2f6350", 1.0)
B(-15, -7, BRD[0]-1.8, BRD[0], 44, 52, "#c9a227", 0.9)
B(  2, 13, BRD[0]-2.6, BRD[0], 46, 56, "#c9a227", 0.9)
B( 12, 18, BRD[0]-1.4, BRD[0], 18, 24, "#c9a227", 0.9)
B(-13, -6, BRD[0]-1.2, BRD[0], 11, 15, "#c9a227", 0.9)

# 4 微型舵机
B(-15.5,-10, SRV[0], SRV[1], 26.5, 30.5, "#8c5a2b", 1.0)        # 左耳
B( 10, 15.5, SRV[0], SRV[1], 26.5, 30.5, "#8c5a2b", 1.0)        # 右耳
B(-10, 10, SRV[0], SRV[1], 24.5, 40.5, "#b8763a", 1.0)          # 本体

# 3 屏支架
B(-19, 19, CAR[0], CAR[1], 9.5, 55.5, "#2f5f7a", 1.0)

# 2 屏幕
B(SCX0, SCX1, SCR[0], SCR[1], SCZ0, SCZ1, "#2fb8a8", 1.0)

# 1 前压框
B(-27.5,-18, BEZ[0], BEZ[1], 0, 65, "#39434f", 1.0)
B( 18, 27.5, BEZ[0], BEZ[1], 0, 65, "#39434f", 1.0)
B(-18, 18, BEZ[0], BEZ[1], 55, 65, "#39434f", 1.0)
B(-18, 18, BEZ[0], BEZ[1],  0, 10, "#39434f", 1.0)

# ---------------- 取景 ----------------
MINX = MINY = 1e9; MAXX = MAXY = -1e9
def reg(x, y, z):
    global MINX, MINY, MAXX, MAXY
    a, b = proj(x, y, z)
    MINX = min(MINX, a); MAXX = max(MAXX, a)
    MINY = min(MINY, b); MAXY = max(MAXY, b)

for (x0,x1,y0,y1,z0,z1,c,a) in BOXES:
    for x in (x0,x1):
        for y in (y0,y1):
            for z in (z0,z1): reg(x,y,z)
reg(-40, CAR[0], ZC); reg(40, CAR[0], ZC)      # 转轴
reg(-19, CAR[0], ZC+30)                        # 圆弧

PAD_L, PAD_R, PAD_T, PAD_B = 96, 96, 130, 46
S = min((1000 - PAD_L - PAD_R) / (MAXX-MINX), (1150 - PAD_T - PAD_B) / (MAXY-MINY))
OX = PAD_L - MINX*S
OY = PAD_T - MINY*S
OUT_W = 1000
GEOM_BOTTOM = MAXY*S + OY
LEG_Y = int(GEOM_BOTTOM + 18)
OUT_H = LEG_Y + 470

SS = 2
img = Image.new("RGB", (OUT_W*SS, OUT_H*SS), (9, 11, 14))
dr = ImageDraw.Draw(img, "RGBA")

def P(p):
    a, b = proj(*p)
    return ((OX + a*S)*SS, (OY + b*S)*SS)

FONT = None
for fp in ["C:/Windows/Fonts/msyh.ttc", "C:/Windows/Fonts/simhei.ttf", "C:/Windows/Fonts/simsun.ttc"]:
    if os.path.exists(fp): FONT = fp; break
def font(sz):
    try: return ImageFont.truetype(FONT, sz*SS)
    except Exception: return ImageFont.load_default()

def face(pts, color, outline=(0,0,0,110), w=2):
    dr.polygon([P(p) for p in pts], fill=color, outline=outline, width=w*SS)

def box3(x0,x1,y0,y1,z0,z1, base, amp=1.0):
    face([(x1,y0,z0),(x1,y1,z0),(x1,y1,z1),(x1,y0,z1)], shade(base,0.70*amp))
    face([(x0,y0,z1),(x1,y0,z1),(x1,y1,z1),(x0,y1,z1)], shade(base,1.20*amp))
    face([(x0,y0,z0),(x1,y0,z0),(x1,y0,z1),(x0,y0,z1)], shade(base,1.00*amp))

def cyl(cx, y0, y1, cz, r, base, n=30):
    circ = [(cx + r*math.cos(2*math.pi*i/n), cz + r*math.sin(2*math.pi*i/n)) for i in range(n)]
    for i in range(n):
        a, b = circ[i], circ[(i+1) % n]
        k = 0.72 + 0.42*max(0.0, (a[0]-cx)/r)
        dr.polygon([P((a[0],y0,a[1])), P((b[0],y0,b[1])), P((b[0],y1,b[1])), P((a[0],y1,a[1]))],
                   fill=shade(base, k))
    face([(p[0], y0, p[1]) for p in circ], shade(base, 1.16))

def dashed(p0, p1, color=(130,150,170,190), w=3, dash=6.0, gap=4.5):
    a, b = P(p0), P(p1)
    dx, dy = b[0]-a[0], b[1]-a[1]; L = math.hypot(dx, dy)
    if L < 1: return
    ux, uy = dx/L, dy/L; t = 0.0
    while t < L:
        e = min(t + dash*SS, L)
        dr.line([(a[0]+ux*t, a[1]+uy*t), (a[0]+ux*e, a[1]+uy*e)], fill=color, width=w*SS)
        t = e + gap*SS

# ---------------- 绘制（远 → 近）----------------
order = sorted(BOXES, key=lambda b: -b[2])
for (x0,x1,y0,y1,z0,z1,c,a) in order:
    box3(x0,x1,y0,y1,z0,z1,c,a)

# 舵机输出轴 + 支架铰链凸台
cyl(0, SRV[0]-4.0, SRV[0], ZC, 3.0, "#d9a24a")
cyl(0, SRV[0]-4.0, SRV[0]-3.4, ZC, 1.0, "#6b4f2a")
cyl(-19.0, CAR[0]-3.4, CAR[0], ZC, 2.6, "#4d8fb0")
cyl( 19.0, CAR[0]-3.4, CAR[0], ZC, 2.6, "#4d8fb0")

# FPC 排线
dr.line([P((SCX0, SCR[0]+0.4, 24)), P((SCX0-5, SCR[0]+0.4, 19)),
         P((SCX0-5.5, SCR[0]+0.4, 9))], fill=(226,186,88,255), width=7*SS, joint="curve")

# 俯仰幽灵 + 转轴 + 圆弧
AVY, AVZ = CAR[0], ZC
def rot(x, y, z, deg):
    t = math.radians(deg); dy, dz = y-AVY, z-AVZ
    return (x, AVY + dy*math.cos(t) - dz*math.sin(t), AVZ + dy*math.sin(t) + dz*math.cos(t))
TH = -13.0
g = [rot(SCX0, SCR[0], SCZ0, TH), rot(SCX1, SCR[0], SCZ0, TH),
     rot(SCX1, SCR[0], SCZ1, TH), rot(SCX0, SCR[0], SCZ1, TH)]
gp = [P(p) for p in g]
for i in range(4):
    dr.line([gp[i], gp[(i+1) % 4]], fill=(96,206,190,105), width=3*SS)

# 装配方向（贯穿各层的虚轴）
dashed((0, -6, ZC), (0, 100, ZC), (110,120,135,95), 2, 3.0, 6.0)
# 转轴
dashed((-42, AVY, AVZ), (42, AVY, AVZ), (150,170,190,200), 3, 7, 5)

# 圆弧箭头（屏幕左缘外侧）
r = 24.0
arc = []
for i in range(21):
    a = -13 + 26*i/20.0; t = math.radians(a)
    arc.append(P((-23.0, AVY + r*math.sin(t), AVZ + r*math.cos(t))))
dr.line(arc, fill=(96,206,190,225), width=4*SS)
dr.polygon([arc[-1], (arc[-1][0]-16*SS, arc[-1][1]-14*SS), (arc[-1][0]+4*SS, arc[-1][1]-16*SS)],
           fill=(96,206,190,235))

# ---------------- 编号 ----------------
badges = [
    (1, (-23.5, BEZ[1]+0.4, 42.0)),
    (2, (0,    SCR[0]-0.2, 20.0)),
    (3, (14,   CAR[0]-0.2, 47.0)),
    (4, (-4,   SRV[0]-4.2, 36.0)),
    (5, (-15,  BRD[0]-2.8, 50.0)),
    (6, (22,   SHL[1],     56.0)),
]
for num, p in badges:
    q = P(p); R = 15*SS
    dr.ellipse([q[0]-R, q[1]-R, q[0]+R, q[1]+R], fill=(10,14,18,250), outline=(77,215,196,255), width=3*SS)
    dr.text(q, str(num), font=font(17), fill=(235,245,245), anchor="mm")

# ---------------- 标题 ----------------
dr.text((PAD_L*SS, 42*SS), "头壳结构 · 等轴测爆炸图", font=font(29), fill=(236,241,244))
dr.text((PAD_L*SS, 92*SS), "屏幕在壳内绕水平轴做 ±12° 俯仰，其余零件固定",
        font=font(16), fill=(138,148,158))

# ---------------- 图例 ----------------
LEG = [
    ("1", "前压框",      "55 × 65 × 2",        "压住屏幕边缘"),
    ("2", "AMOLED 屏幕", "34.8 × 43.1 × 0.8",  "左侧引出 FPC"),
    ("3", "屏支架",      "38 × 46 × 1.5",      "两侧带铰链凸台"),
    ("4", "微型舵机",    "20 × 16 × 9",        "3.7g 数字舵机"),
    ("5", "转接/驱动板", "44 × 52 × 1.6",      "固定在后壳"),
    ("6", "后壳",        "55 × 65 × 12",       "开腔，走线用"),
]
dr.text((PAD_L*SS, (LEG_Y-40)*SS), "零件表", font=font(17), fill=(110,200,186))
for i, (num, nm, dim, note) in enumerate(LEG):
    y = (LEG_Y + 14 + i*66)*SS
    cx0 = PAD_L*SS + 14*SS
    dr.ellipse([cx0-13*SS, y-13*SS, cx0+13*SS, y+13*SS], fill=(10,14,18,255),
               outline=(77,215,196,255), width=2*SS)
    dr.text((cx0, y+1*SS), num, font=font(14), fill=(235,245,245), anchor="mm")
    dr.text((cx0+28*SS, y-30*SS), nm, font=font(19), fill=(238,242,245))
    dr.text((cx0+28*SS, y+2*SS), dim, font=font(14), fill=(120,200,186))
    dr.text((cx0+240*SS, y+2*SS), note, font=font(14), fill=(150,158,168))

dr.text((PAD_L*SS, (LEG_Y + 14 + 6*66 + 30)*SS),
        "屏幕与支架随舵机轴倾转；舵机、转接板、后壳固定在壳上。",
        font=font(14), fill=(140,150,160))

img = img.resize((OUT_W, OUT_H), Image.LANCZOS)
out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "documents",
                   "2026-11-09-车机机器人头壳3D爆炸图.png")
img.save(out, "PNG")
print("saved", out, img.size, "scale", round(S,2))
