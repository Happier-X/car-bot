# -*- coding: utf-8 -*-
"""整头两轴（耳机式）装配示意 v2 —— 自动取景。"""
import math, os
from PIL import Image, ImageDraw, ImageFont

CXc, CYx, CYy = 0.866, 0.50, 0.866
def proj(x, y, z):
    return (x*CXc + y*CYx, x*0.5 - y*CYy - z)

def hx(c):
    c = c.lstrip('#'); return tuple(int(c[i:i+2],16) for i in (0,2,4))
def shade(c,f):
    r,g,b = hx(c); return (max(0,min(255,int(r*f))),max(0,min(255,int(g*f))),max(0,min(255,int(b*f))))

# ---------- 几何（mm）----------
AXZ = 82.0
HZ0, HZ1 = 49.5, 114.5          # 头壳 65 高，轴在心高
BASE_R, BASE_H = 30.0, 40.0
PLATE_Z = (40.0, 45.0)
ARM_Z   = (45.0, 92.0)
ARM_X   = 12.0
HEAD_W, HEAD_D = 55.0, 25.0

PLATE = (-32, 32, -14, 14, PLATE_Z[0], PLATE_Z[1])
LARM  = (-(HEAD_W/2+1+ARM_X), -(HEAD_W/2+1), -13, 13, ARM_Z[0], ARM_Z[1])
RARM  = ( (HEAD_W/2+1),  (HEAD_W/2+1+ARM_X), -13, 13, ARM_Z[0], ARM_Z[1])
HEAD  = (-HEAD_W/2, HEAD_W/2, -HEAD_D/2, HEAD_D/2, HZ0, HZ1)
BOXES = [(PLATE,"#3d444d"),(LARM,"#39404a"),(RARM,"#39404a"),(HEAD,"#23282e")]

YAW_R = 40.0
PIT_R = 36.0

OUT_W, OUT_H = 820, 1180
SS = 2

# ---------- 取景 ----------
pts = []
def reg(p): pts.append(proj(*p))
for (x0,x1,y0,y1,z0,z1) in [PLATE,LARM,RARM,HEAD]:
    for x in (x0,x1):
        for y in (y0,y1):
            for z in (z0,z1): reg((x,y,z))
for i in range(48):
    a = 2*math.pi*i/48
    reg((BASE_R*math.cos(a), BASE_R*math.sin(a), 0))
    reg((BASE_R*math.cos(a), BASE_R*math.sin(a), BASE_H))
for i in range(33):
    a = math.radians(-62 + 124*i/32)
    reg((YAW_R*math.sin(a), -YAW_R*math.cos(a), 10))
for i in range(25):
    a = math.radians(-22 + 44*i/24)
    reg((-42, -PIT_R*math.sin(a), AXZ + PIT_R*math.cos(a)))
reg((0,0,0)); reg((0,0,120))
reg((-46,0,AXZ)); reg((46,0,AXZ))

MINX = min(p[0] for p in pts); MAXX = max(p[0] for p in pts)
MINY = min(p[1] for p in pts); MAXY = max(p[1] for p in pts)

PAD_L, PAD_R, PAD_T, PAD_B = 70, 70, 110, 250
S = min((OUT_W-PAD_L-PAD_R)/(MAXX-MINX), (OUT_H-PAD_T-PAD_B)/(MAXY-MINY))
OX = PAD_L - MINX*S
OY = PAD_T - MINY*S

img = Image.new("RGB", (OUT_W*SS, OUT_H*SS), (9,11,14))
d = ImageDraw.Draw(img, "RGBA")
FONT = None
for fp in ["C:/Windows/Fonts/msyh.ttc","C:/Windows/Fonts/simhei.ttf","C:/Windows/Fonts/simsun.ttc"]:
    if os.path.exists(fp): FONT = fp; break
def font(sz):
    try: return ImageFont.truetype(FONT, sz*SS)
    except Exception: return ImageFont.load_default()

def P(p):
    a,b = proj(*p); return ((OX + a*S)*SS, (OY + b*S)*SS)
def face(points, color, ol=(0,0,0,120), w=2):
    d.polygon([P(p) for p in points], fill=color, outline=ol, width=w*SS)
def box3(bx, base, amp=1.0):
    x0,x1,y0,y1,z0,z1 = bx
    face([(x1,y0,z0),(x1,y1,z0),(x1,y1,z1),(x1,y0,z1)], shade(base,0.70*amp))
    face([(x0,y0,z1),(x1,y0,z1),(x1,y1,z1),(x0,y1,z1)], shade(base,1.22*amp))
    face([(x0,y0,z0),(x1,y0,z0),(x1,y0,z1),(x0,y0,z1)], shade(base,1.00*amp))
def cyl(cx, cy, z0, z1, r, base, n=44):
    ring = [(cx+r*math.cos(2*math.pi*i/n), cy+r*math.sin(2*math.pi*i/n)) for i in range(n)]
    for i in range(n):
        a,b = ring[i], ring[(i+1)%n]
        face([(a[0],a[1],z0),(b[0],b[1],z0),(b[0],b[1],z1),(a[0],a[1],z1)],
             shade(base, 0.62 + 0.38*max(0,(a[0]-cx)/r)), None, 0)
    face([(p[0],p[1],z1) for p in ring], shade(base,1.28), (0,0,0,120), 2)
def dashed3(p0,p1,col=(130,150,168,190),w=2,dash=4.5,gap=3.2):
    a,b = P(p0),P(p1); dx,dy=b[0]-a[0],b[1]-a[1]; L=math.hypot(dx,dy)
    if L<1: return
    ux,uy=dx/L,dy/L; t=0.0
    while t<L:
        e=min(t+dash*SS,L)
        d.line([(a[0]+ux*t,a[1]+uy*t),(a[0]+ux*e,a[1]+uy*e)], fill=col, width=w*SS)
        t=e+gap*SS

# ---------- 画 ----------
cyl(0,0,0,BASE_H,BASE_R,"#3d444d")
for (bx,c) in sorted(BOXES, key=lambda t: -t[0][2]):
    box3(bx,c)

# 屏幕
sx0,sx1 = -16.0, 16.0
sz0,sz1 = HZ0+7, HZ1-7
face([(sx0,-HEAD_D/2,sz0),(sx1,-HEAD_D/2,sz0),(sx1,-HEAD_D/2,sz1),(sx0,-HEAD_D/2,sz1)],
     (46,182,166), (8,38,34,220), 2)

# 轴
dashed3((0,0,0),(0,0,120),(105,190,178,130),2,4,3.6)
dashed3((-46,0,AXZ),(46,0,AXZ),(105,190,178,130),2,4,3.6)

# 偏航弧
arc=[]
for i in range(33):
    a=math.radians(-62+124*i/32)
    arc.append(P((YAW_R*math.sin(a),-YAW_R*math.cos(a),10)))
d.line(arc, fill=(77,215,196,215), width=3*SS)
d.polygon([arc[-1],(arc[-1][0]-11*SS,arc[-1][1]-2*SS),(arc[-1][0]-4*SS,arc[-1][1]+11*SS)],
          fill=(77,215,196,225))

# 俯仰弧
arc2=[]
for i in range(25):
    a=math.radians(-22+44*i/24)
    arc2.append(P((-42,-PIT_R*math.sin(a),AXZ+PIT_R*math.cos(a))))
d.line(arc2, fill=(77,215,196,215), width=3*SS)
d.polygon([arc2[-1],(arc2[-1][0]-3*SS,arc2[-1][1]-12*SS),(arc2[-1][0]+11*SS,arc2[-1][1]-6*SS)],
          fill=(77,215,196,225))

# 轴心
q=P((0,0,AXZ)); R=5*SS
d.ellipse([q[0]-R,q[1]-R,q[0]+R,q[1]+R], fill=(9,11,14,255), outline=(77,215,196,255), width=2*SS)

# 标注
def tag(p, text, dx, dy, col=(205,214,222)):
    q = P(p)
    d.line([q,(q[0]+dx*SS,q[1]+dy*SS)], fill=(140,155,170,150), width=SS)
    d.text((q[0]+(dx+5)*SS, q[1]+(dy-5)*SS), text, font=font(11), fill=col)

tag((0,0,118),  "偏航 ±60° · 底座内舵机", 14, -20)
tag((-42,0,AXZ+22), "俯仰 ±22° · 左臂内舵机", -118, -30)
tag((HEAD_W/2, HEAD_D/2, HZ1-10), "头壳 55×65×25", 16, -10)
tag((0,0,6), "底座 Ø60", -104, 16)

# 标题
d.text((30*SS, 28*SS), "整头两轴 · 耳机式", font=font(20), fill=(236,241,244))
d.text((30*SS, 66*SS), "叉架连同头一起偏航；头在两臂之间俯仰", font=font(10.5), fill=(140,150,160))

# 底部尺寸
d.text((30*SS, 968*SS), "整体尺寸", font=font(10.5), fill=(110,200,186))
d.text((30*SS, 990*SS), "宽 80 · 深 30 · 高 114 mm", font=font(13), fill=(228,234,240))
lines = [
    "偏航舵机竖装底座内，输出轴朝上，驱动整个叉架旋转。",
    "俯仰舵机装左臂内，轴向右穿入头壳；右臂为轴承座，两侧受力。",
    "俯仰轴落在头壳重心高度，静止时舵机不吃力，不会嗡嗡响。",
    "头深 25，前后各留 12.5；±22° 时头底角离底盘约 2mm。",
]
for i, t in enumerate(lines):
    d.text((30*SS, (1020+i*26)*SS), "· " + t, font=font(10), fill=(150,158,168))

img = img.resize((OUT_W, OUT_H), Image.LANCZOS)
out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "documents",
                   "2026-11-09-整头两轴耳机式结构.png")
img.save(out, "PNG")
print("saved", out, img.size, "S=", round(S,2))
