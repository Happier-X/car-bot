# -*- coding: utf-8 -*-
"""整头两轴：俯视图（偏航）+ 侧视图（俯仰）v2"""
import math, os
from PIL import Image, ImageDraw, ImageFont

W, H = 1020, 900
SS = 2
C_SHELL=(45,51,58); C_PLATE=(58,65,74); C_ARM=(52,59,67)
C_HEAD=(35,40,46); C_SCR=(46,182,166); C_AX=(77,215,196)
GHOST=(78,98,110,120)

BASE_R, BASE_H = 30.0, 40.0
PLATE_HW, PLATE_HD = 32.0, 14.0
ARM_X0, ARM_X1, ARM_HY = 28.5, 40.5, 13.0
HEAD_HW, HEAD_HD, HEAD_H = 27.5, 12.5, 32.5
AXZ = 82.0
HZ0, HZ1 = AXZ-HEAD_H, AXZ+HEAD_H

img = Image.new("RGB",(W*SS,H*SS),(9,11,14))
d = ImageDraw.Draw(img,"RGBA")
FONT=None
for fp in ["C:/Windows/Fonts/msyh.ttc","C:/Windows/Fonts/simhei.ttf","C:/Windows/Fonts/simsun.ttc"]:
    if os.path.exists(fp): FONT=fp; break
def font(sz):
    try: return ImageFont.truetype(FONT,sz*SS)
    except Exception: return ImageFont.load_default()

def mk(ox,oy,s):
    return (lambda v:(ox+v*s)*SS), (lambda v:(oy-v*s)*SS)

def rect(X,Y,x0,x1,y0,y1,col,ol=(0,0,0,120),w=1):
    d.rectangle([X(x0),Y(y1),X(x1),Y(y0)], fill=col, outline=ol, width=w*SS)

def rot2(cx,cy,px,py,deg):
    t=math.radians(deg); dx,dy=px-cx,py-cy
    return (cx+dx*math.cos(t)-dy*math.sin(t), cy+dx*math.sin(t)+dy*math.cos(t))

def filled(X,Y,pts,col,ol=(0,0,0,120)):
    d.polygon([(X(a),Y(b)) for a,b in pts], fill=col, outline=ol, width=SS)

# ================= 俯视图 =================
OX, OY = 265, 350
X,Y = mk(OX,OY,4.6)

d.ellipse([X(-BASE_R),Y(BASE_R),X(BASE_R),Y(-BASE_R)], fill=C_SHELL, outline=(0,0,0,130), width=SS)
d.ellipse([X(-17),Y(17),X(17),Y(-17)], fill=(38,44,50), outline=(0,0,0,90), width=SS)
rect(X,Y,-PLATE_HW,PLATE_HW,-PLATE_HD,PLATE_HD,C_PLATE)
rect(X,Y,-ARM_X1,-ARM_X0,-ARM_HY,ARM_HY,C_ARM)
rect(X,Y, ARM_X0, ARM_X1,-ARM_HY,ARM_HY,C_ARM)

# 幽灵（先画）
for ang in (-40, 40):
    pts=[rot2(0,0,-HEAD_HW,-HEAD_HD,ang), rot2(0,0,HEAD_HW,-HEAD_HD,ang),
         rot2(0,0,HEAD_HW, HEAD_HD,ang), rot2(0,0,-HEAD_HW, HEAD_HD,ang)]
    filled(X,Y,pts,GHOST,(120,138,152,140))
# 中立
filled(X,Y,[(-HEAD_HW,-HEAD_HD),(HEAD_HW,-HEAD_HD),(HEAD_HW,HEAD_HD),(-HEAD_HW,HEAD_HD)],C_HEAD)
rect(X,Y,-16,16,-HEAD_HD,-HEAD_HD+1.0,C_SCR)

pa=[]
for i in range(33):
    a=math.radians(-40+i*80/32)
    pa.append((X(46*math.sin(a)), Y(-46*math.cos(a))))
d.line(pa, fill=C_AX+(200,), width=3*SS)
d.polygon([pa[-1],(pa[-1][0]-10*SS,pa[-1][1]-2*SS),(pa[-1][0]-3*SS,pa[-1][1]+10*SS)], fill=C_AX+(225,))

d.text((OX*SS, 128*SS), "俯视图 · 偏航", font=font(15), fill=(236,241,244), anchor="mm")
d.text((OX*SS, 156*SS), "叉架和头一起绕竖直轴转", font=font(9.5), fill=(140,150,160), anchor="mm")
d.text((OX*SS, 610*SS), "±40°（结构限位 ±45°）", font=font(10), fill=C_AX, anchor="mm")

# ================= 侧视图 =================
OX2, OY2 = 730, 720
X2,Y2 = mk(OX2,OY2,4.6)

rect(X2,Y2,-BASE_R,BASE_R,0,BASE_H,C_SHELL)
rect(X2,Y2,-PLATE_HD,PLATE_HD,40,45,C_PLATE)
rect(X2,Y2,-ARM_HY,ARM_HY,45,92,C_ARM)

for ang in (-22, 22):
    pts=[rot2(0,AXZ,-HEAD_HD,HZ0,ang), rot2(0,AXZ,HEAD_HD,HZ0,ang),
         rot2(0,AXZ,HEAD_HD,HZ1,ang), rot2(0,AXZ,-HEAD_HD,HZ1,ang)]
    filled(X2,Y2,pts,GHOST,(120,138,152,140))
pts=[(-HEAD_HD,HZ0),(HEAD_HD,HZ0),(HEAD_HD,HZ1),(-HEAD_HD,HZ1)]
filled(X2,Y2,pts,C_HEAD)
rect(X2,Y2,-HEAD_HD,-HEAD_HD+1.0,HZ0+7,HZ1-7,C_SCR)

pa2=[]
for i in range(25):
    a=math.radians(-22+i*44/24)
    pa2.append((X2(-33*math.sin(a)), Y2(AXZ+33*math.cos(a))))
d.line(pa2, fill=C_AX+(200,), width=3*SS)
d.polygon([pa2[-1],(pa2[-1][0]-3*SS,pa2[-1][1]-11*SS),(pa2[-1][0]+10*SS,pa2[-1][1]-5*SS)], fill=C_AX+(225,))

cx,cy = X2(0), Y2(AXZ)
d.line([(X2(-ARM_HY),cy),(cx,cy)], fill=C_AX+(200,), width=2*SS)
d.ellipse([cx-5*SS,cy-5*SS,cx+5*SS,cy+5*SS], fill=(9,11,14,255), outline=C_AX+(255,), width=2*SS)

d.text((OX2*SS, 128*SS), "侧视图 · 俯仰", font=font(15), fill=(236,241,244), anchor="mm")
d.text((OX2*SS, 156*SS), "头在两臂之间绕水平轴转", font=font(9.5), fill=(140,150,160), anchor="mm")
d.text((OX2*SS, 790*SS), "±22°，轴落在头壳重心高度", font=font(10), fill=C_AX, anchor="mm")

# ================= 标题与说明 =================
d.text((30*SS, 30*SS), "整头两轴 · 怎么动", font=font(20), fill=(236,241,244))
d.text((30*SS, 66*SS), "偏航在底座，俯仰在左臂；头与叉架一起左右转，头自己上下转",
       font=font(10.5), fill=(140,150,160))

d.text((30*SS, 828*SS), "整体尺寸  宽 80 · 深 30 · 高 114 mm",
       font=font(12), fill=(226,232,238))
d.text((30*SS, 858*SS),
       "· 偏航：底座内 MG90S 竖装，轴朝上，驱动整个叉架。   · 俯仰：左臂内 MG90S 横装，轴穿入头壳，右臂为轴承座。",
       font=font(9.5), fill=(150,158,168))

img = img.resize((W,H), Image.LANCZOS)
out = os.path.join(os.path.dirname(os.path.abspath(__file__)),"documents",
                   "2026-11-09-整头两轴运动示意.png")
img.save(out,"PNG"); print("saved",out,img.size)
