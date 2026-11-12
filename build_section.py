# -*- coding: utf-8 -*-
"""侧面剖视：屏幕在壳内绕舵机轴倾转。几何已按避让重新排布。"""
import math, os
from PIL import Image, ImageDraw, ImageFont

W, H = 1000, 790
SS = 2
S = 8.2

C_SHELL  = (43, 49, 56)
C_SCREEN = (47, 184, 168)
C_CAR    = (47, 95, 122)
C_SRV    = (184, 118, 58)
C_AXIS   = (77, 215, 196)
C_DIM    = (120, 132, 145)
C_WARN   = (214, 120, 92)

AX_D, AX_Z = 10.3, 32.5
SCR_D0, SCR_D1 = 7.0, 7.8
CAR_D0, CAR_D1 = 8.5, 10.0
SCR_Z0, SCR_Z1 = 11.0, 54.1
CAR_Z0, CAR_Z1 = 9.5, 55.5
TILT = 10.0

img = Image.new("RGB", (W*SS, H*SS), (9, 11, 14))
d = ImageDraw.Draw(img, "RGBA")

FONT = None
for fp in ["C:/Windows/Fonts/msyh.ttc", "C:/Windows/Fonts/simhei.ttf", "C:/Windows/Fonts/simsun.ttc"]:
    if os.path.exists(fp): FONT = fp; break
def font(sz):
    try: return ImageFont.truetype(FONT, sz*SS)
    except Exception: return ImageFont.load_default()

def rot(dd, zz, ang):
    t = math.radians(ang); a, b = dd-AX_D, zz-AX_Z
    return (AX_D + a*math.cos(t) - b*math.sin(t), AX_Z + a*math.sin(t) + b*math.cos(t))

def panel(px, ang, title, sub):
    ox, oy = px + 52, 596
    def X(v): return (ox + v*S)*SS
    def Y(v): return (oy - v*S)*SS
    def rect(d0, d1, z0, z1, col, ol=(0,0,0,110)):
        d.rectangle([X(d0), Y(z1), X(d1), Y(z0)], fill=col, outline=ol, width=SS)

    # 外壳（固定）
    rect(23.0, 25.0, 0, 65, C_SHELL)
    rect(0, 25.0, 63, 65, C_SHELL)
    rect(0, 25.0, 0, 2, C_SHELL)
    rect(0, 2.0, 55, 65, C_SHELL)
    rect(0, 2.0, 0, 10, C_SHELL)

    # 中立位幽灵
    if abs(ang) > 0.1:
        gh = [(SCR_D0,SCR_Z0),(SCR_D1,SCR_Z0),(SCR_D1,SCR_Z1),(SCR_D0,SCR_Z1)]
        gp = [(X(a), Y(b)) for a,b in gh]
        for i in range(4):
            x1,y1 = gp[i]; x2,y2 = gp[(i+1)%4]
            n = max(2, int(math.hypot(x2-x1, y2-y1)/(5*SS)))
            for k in range(0, n, 2):
                t1, t2 = k/n, min(1,(k+1)/n)
                d.line([(x1+(x2-x1)*t1, y1+(y2-y1)*t1), (x1+(x2-x1)*t2, y1+(y2-y1)*t2)],
                       fill=(95,112,122,160), width=2*SS)

    # 舵机（固定）
    rect(10.3, 19.3, 24.5, 40.5, C_SRV)
    rect(10.3, 11.6, 30.0, 35.0, (152, 98, 47))
    rect(17.2, 19.3, 26.0, 30.0, (140, 88, 42))   # 安装脚

    # 转动部分
    for (dd0,dd1,z0,z1,col) in [(CAR_D0,CAR_D1,CAR_Z0,CAR_Z1,C_CAR),
                                (SCR_D0,SCR_D1,SCR_Z0,SCR_Z1,C_SCREEN)]:
        q = [rot(dd0,z0,ang), rot(dd1,z0,ang), rot(dd1,z1,ang), rot(dd0,z1,ang)]
        d.polygon([(X(a), Y(b)) for a,b in q], fill=col, outline=(0,0,0,120), width=SS)

    # 转轴 + 力臂
    cx, cy = X(AX_D), Y(AX_Z)
    for zz in (SCR_Z0, SCR_Z1):
        d.line([(cx, cy), (X(rot(SCR_D0, zz, ang)[0]), Y(rot(SCR_D0, zz, ang)[1]))],
               fill=(150,170,180,90), width=SS)
    d.ellipse([cx-4.5*SS, cy-4.5*SS, cx+4.5*SS, cy+4.5*SS],
              fill=(10,14,18,255), outline=C_AXIS+(255,), width=2*SS)

    # 角度弧
    if abs(ang) > 0.1:
        pa = []
        for i in range(17):
            t = math.radians(ang*i/16.0)
            pa.append((X(AX_D - 20*math.sin(t)), Y(AX_Z + 20*math.cos(t))))
        d.line(pa, fill=C_AXIS+(210,), width=3*SS)

    # 前沿间隙标注（顶部）
    if abs(ang) > 0.1:
        dtop = rot(SCR_D0, SCR_Z1, ang)[0]
        ytop = Y(SCR_Z1) - 12*SS
        d.line([(X(2.0), ytop), (X(dtop), ytop)], fill=C_WARN+(200,), width=SS)
        d.line([(X(2.0), ytop-4*SS), (X(2.0), ytop+4*SS)], fill=C_WARN+(200,), width=SS)
        d.line([(X(dtop), ytop-4*SS), (X(dtop), ytop+4*SS)], fill=C_WARN+(200,), width=SS)
        d.text(((X(2.0)+X(dtop))/2, ytop-11*SS), f"{dtop-2.0:.1f}mm",
               font=font(8.5), fill=C_WARN, anchor="mm")

    d.text((px*SS + 152*SS, 646*SS), title, font=font(15), fill=(236,241,244), anchor="mm")
    d.text((px*SS + 152*SS, 676*SS), sub, font=font(10), fill=(140,150,160), anchor="mm")

panel(20,   0, "中立 · 0°",    "屏幕垂直于中轴")
panel(340,  TILT, "低头 · +10°",  "上缘前探，面朝下")
panel(660, -TILT, "抬头 · −10°", "上缘后仰，面朝上")

d.text((24*SS, 32*SS), "侧面剖视 · 屏幕怎么俯仰", font=font(21), fill=(236,241,244))
d.text((24*SS, 72*SS), "外壳、舵机固定；只有屏幕和支架绕舵机轴倾转",
       font=font(11), fill=(140,150,160))

LX = 24*SS
def swatch(x, col, label, circle=False):
    if circle:
        d.ellipse([x-6*SS, 716*SS-6*SS, x+6*SS, 716*SS+6*SS],
                  fill=(10,14,18,255), outline=col+(255,), width=2*SS)
    else:
        d.rectangle([x-8*SS, 716*SS-6*SS, x+8*SS, 716*SS+6*SS], fill=col)
    d.text((x+16*SS, 710*SS), label, font=font(10), fill=(170,178,188))

swatch(LX+10*SS, C_SHELL, "外壳（固定）")
swatch(LX+112*SS, C_SRV,  "舵机（固定）")
swatch(LX+206*SS, C_CAR,  "支架（转）")
swatch(LX+298*SS, C_SCREEN, "屏幕（转）")
swatch(LX+400*SS, C_AXIS, "转轴", circle=True)

d.text((LX, 748*SS), "屏幕整体后移 5mm，为上缘倾转留出避让空间；实际限位 ±10°，结构挡块在 ±13°。",
       font=font(10), fill=(130,140,150))

img = img.resize((W, H), Image.LANCZOS)
out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "documents",
                   "2026-11-09-屏幕俯仰侧面剖视.png")
img.save(out, "PNG")
print("saved", out, img.size)
