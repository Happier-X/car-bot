# -*- coding: utf-8 -*-
"""裙罩式整头两轴：正视 + 侧视剖面"""
import math, os
from PIL import Image, ImageDraw, ImageFont

W, H = 1020, 880
SS = 2
C_BASE=(45,51,58); C_NECK=(52,59,67); C_HEAD=(32,37,43)
C_SCR=(46,182,166); C_SRV=(184,118,58); C_AX=(77,215,196)
C_DIM=(125,136,148); GHOST=(110,130,145,150)

BASE_R, BASE_H = 30.0, 40.0
TT_H = 5.0
NECK_W, NECK_D = 40.0, 18.0
NECK_Z = (45.0, 80.0)
SRV = (-6.1, 6.1, 57.0, 79.8)          # y0,y1,z0,z1
AXZ = 68.0
HEAD_W, HEAD_D = 55.0, 34.0
HEAD_Z = (52.0, 128.0)
WALL = 2.5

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

def rect(X,Y,x0,x1,y0,y1,col,ol=(0,0,0,125),w=1):
    d.rectangle([X(x0),Y(y1),X(x1),Y(y0)], fill=col, outline=ol, width=w*SS)

def rot2(cy,cz,py,pz,deg):
    t=math.radians(deg); dy,dz=py-cy,pz-cz
    return (cy+dy*math.cos(t)-dz*math.sin(t), cz+dy*math.sin(t)+dz*math.cos(t))

# ============ 正视图 ============
OX, OY = 250, 790
X,Y = mk(OX,OY,4.3)

rect(X,Y,-BASE_R,BASE_R,0,BASE_H,C_BASE)
d.ellipse([X(-BASE_R),Y(BASE_H),X(BASE_R),Y(0)], outline=(0,0,0,0))  # noop
rect(X,Y,-24,24,BASE_H,BASE_H+TT_H,(58,65,74))
rect(X,Y,-NECK_W/2,NECK_W/2,NECK_Z[0],NECK_Z[1],C_NECK)
rect(X,Y,-HEAD_W/2,HEAD_W/2,HEAD_Z[0],HEAD_Z[1],C_HEAD)
rect(X,Y,-16,16,80,123,C_SCR,(8,38,34,210))

# 宽度标注
yy = Y(HEAD_Z[1]) - 26*SS
d.line([(X(-HEAD_W/2),yy),(X(HEAD_W/2),yy)], fill=C_AX+(190,), width=SS)
for v in (-HEAD_W/2, HEAD_W/2):
    d.line([(X(v),yy-5*SS),(X(v),yy+5*SS)], fill=C_AX+(190,), width=SS)
d.text(((X(-HEAD_W/2)+X(HEAD_W/2))/2, yy-14*SS), "55", font=font(10), fill=C_AX, anchor="mm")
# 颈宽
yy2 = Y(NECK_Z[0]) + 30*SS
d.line([(X(-NECK_W/2),yy2),(X(NECK_W/2),yy2)], fill=C_DIM+(190,), width=SS)
for v in (-NECK_W/2, NECK_W/2):
    d.line([(X(v),yy2-5*SS),(X(v),yy2+5*SS)], fill=C_DIM+(190,), width=SS)
d.text(((X(-NECK_W/2)+X(NECK_W/2))/2, yy2+14*SS), "颈 40", font=font(9), fill=C_DIM, anchor="mm")

d.text((OX*SS, 108*SS), "正视图 · 外形", font=font(15), fill=(236,241,244), anchor="mm")
d.text((OX*SS, 136*SS), "头 55，比脖子宽一点，没有耳朵", font=font(9.5), fill=(140,150,160), anchor="mm")

# ============ 侧视剖面 ============
OX2, OY2 = 740, 800
X2,Y2 = mk(OX2,OY2,4.3)

rect(X2,Y2,-BASE_R,BASE_R,0,BASE_H,C_BASE)
rect(X2,Y2,-24,24,BASE_H,BASE_H+TT_H,(58,65,74))
rect(X2,Y2,-NECK_D/2,NECK_D/2,NECK_Z[0],NECK_Z[1],C_NECK)
rect(X2,Y2,SRV[0],SRV[1],SRV[2],SRV[3],C_SRV)

# 头：裙罩（顶壁 + 前后壁，底部开口）
HD = HEAD_D/2
rect(X2,Y2,-HD,HD,HEAD_Z[1]-WALL,HEAD_Z[1],C_HEAD)
rect(X2,Y2,-HD,-HD+WALL,HEAD_Z[0],HEAD_Z[1],C_HEAD)
rect(X2,Y2,HD-WALL,HD,HEAD_Z[0],HEAD_Z[1],C_HEAD)
rect(X2,Y2,-HD+WALL,-HD+WALL+1.0,80,123,C_SCR)

# 幽灵 ±12
for ang in (-12, 12):
    pts=[rot2(0,AXZ,-HD,HEAD_Z[0],ang), rot2(0,AXZ,HD,HEAD_Z[0],ang),
         rot2(0,AXZ,HD,HEAD_Z[1],ang), rot2(0,AXZ,-HD,HEAD_Z[1],ang)]
    q=[(X2(a),Y2(b)) for a,b in pts]
    for i in range(4):
        x1,y1=q[i]; x2,y2=q[(i+1)%4]
        n=max(2,int(math.hypot(x2-x1,y2-y1)/(6*SS)))
        for k in range(0,n,2):
            t1,t2=k/n,min(1,(k+1)/n)
            d.line([(x1+(x2-x1)*t1,y1+(y2-y1)*t1),(x1+(x2-x1)*t2,y1+(y2-y1)*t2)],
                   fill=GHOST, width=2*SS)

# 轴
cx,cy = X2(0), Y2(AXZ)
d.line([(X2(-NECK_D/2-1),cy),(X2(NECK_D/2+1),cy)], fill=C_AX+(200,), width=2*SS)
d.ellipse([cx-5*SS,cy-5*SS,cx+5*SS,cy+5*SS], fill=(9,11,14,255), outline=C_AX+(255,), width=2*SS)

# 角度弧
pa=[]
for i in range(19):
    a=math.radians(-12+24*i/18)
    pa.append((X2(-28*math.sin(a)), Y2(AXZ+28*math.cos(a))))
d.line(pa, fill=C_AX+(200,), width=3*SS)

d.text((OX2*SS, 108*SS), "侧视剖面 · 机构", font=font(15), fill=(236,241,244), anchor="mm")
d.text((OX2*SS, 136*SS), "头壳罩住脖子，轴藏在罩内", font=font(9.5), fill=(140,150,160), anchor="mm")
d.text((OX2*SS, 830*SS), "±12°（结构限位 ±15°）", font=font(10), fill=C_AX, anchor="mm")

# 图例
LX = 30*SS
def sw(x,col,label):
    d.rectangle([x, 794*SS, x+16*SS, 806*SS], fill=col)
    d.text((x+22*SS, 792*SS), label, font=font(9.5), fill=(165,173,183))
sw(LX, C_HEAD, "头壳")
sw(LX+80*SS, C_SRV, "俯仰舵机")
sw(LX+180*SS, C_NECK, "颈部")
d.ellipse([LX+262*SS-5*SS, 800*SS-5*SS, LX+262*SS+5*SS, 800*SS+5*SS],
          fill=(9,11,14,255), outline=C_AX+(255,), width=2*SS)
d.text((LX+274*SS, 792*SS), "俯仰轴", font=font(9.5), fill=(165,173,183))

# 标题
d.text((30*SS, 28*SS), "整头两轴 · 裙罩式", font=font(20), fill=(236,241,244))
d.text((30*SS, 64*SS), "头壳下半部是罩子，罩住颈部和舵机；外观宽度仍是 55", font=font(10.5), fill=(140,150,160))

img = img.resize((W,H), Image.LANCZOS)
out = os.path.join(os.path.dirname(os.path.abspath(__file__)),"documents",
                   "2026-11-09-整头两轴裙罩式.png")
img.save(out,"PNG"); print("saved",out,img.size)
