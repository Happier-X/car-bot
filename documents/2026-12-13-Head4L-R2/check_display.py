"""复核原厂 PDF 矢量导线、R2 飞针数据，生成等比例屏背定位纸规。"""
from pathlib import Path
import json
import zipfile
import fitz
import cv2
import numpy as np

root = Path(__file__).resolve().parent
supplier = root.parent / "materials/2026-11-13-PY206-W38-V2-supplier"
with fitz.open(supplier / "浦洋2.06寸转接板原理图.pdf") as doc:
    wires = set()
    for path in doc[0].get_drawings():
        if path["color"] != (0, 0.5299999713897705, 0):
            continue
        for item in path["items"]:
            if item[0] == "l":
                wires.add(tuple(sorted(tuple(round(v, 2) for v in p) for p in item[1:])))
    # P1.5、P1.6 两条竖线分别连到同一 VCC 结点。坐标为原 PDF 点。
    junction = (431.28, 280.08)
    for x in (427.68, 434.88):
        assert ((x, 280.08), (x, 316.08)) in wires
        assert tuple(sorted(((x, 280.08), junction))) in wires
    assert ((431.28, 276.48), junction) in wires

with zipfile.ZipFile(root.parents[1] / "release/01-Head/Head-Gerber.zip") as z:
    probe = json.loads(z.read("FlyingProbeTesting.json"))
assert probe["lengthUnit"] == "mil"
pads = {int(r[1][3:]): r for r in probe["pins"]["rows"] if r[1].startswith("J2_")}
assert len(pads) == 28
assert all(pads[i][6] == "+3V3" for i in [3, 5, 6, 14])
assert all(r[4] == "B" and r[13] == 270 for r in pads.values())

# 从屏背观察，板顶层朝向观察者。FitPH 的板坐标 +Y 朝下。
photo = cv2.imdecode(np.frombuffer((supplier / "商品图-原装转接板与脚1.webp").read_bytes(),
                                   dtype=np.uint8), cv2.IMREAD_GRAYSCALE)
assert photo.shape == (800, 800)


def stripe(x, y, w, h):
    """用白色丝印亮度重心估计线中心，剔除底色。"""
    profile = photo[y:y+h, x:x+w].mean(axis=int(w > h))
    return np.average(np.arange(len(profile)), weights=np.maximum(profile-90, 0)) + (x if w < h else y)


left, right = stripe(235,300,10,180), stripe(558,320,12,169)
top, bottom = stripe(320,186,105,15), stripe(320,586,105,15)
sx = (stripe(433,232,12,32) + stripe(510,232,12,30)) / 2
sy = (stripe(450,220,53,10) + stripe(450,265,53,8)) / 2
dx = ((top + bottom)/2 - sy) * 45.5 / (bottom - top)
dy = (sx - (left + right)/2) * 37.3 / (right - left)
print("Silk offset (mm)", dx, dy)
cx, cy = 25 + 2.54, 18 - 2.36
x0, y0 = cx - 45.5 / 2, cy - 37.3 / 2
def position(r):
    return 50 - r[2] * 0.0254, 36 + r[3] * 0.0254

jx, jy = [sum(v) / 24 for v in zip(*(position(pads[i]) for i in range(1, 25)))]
assert abs(jx - cx + dx) < 0.01 and abs(jy - cy - dy) < 0.01
print("J2 / screen rear (mm)", round(jx - x0, 3), round(jy - y0, 3))
pdf = fitz.open()
mm = 72 / 25.4
page = pdf.new_page(width=210 * mm, height=297 * mm)
def pt(x, y):
    return fitz.Point(x * mm, y * mm)

def label(x, y, s, size=10):
    page.insert_text(pt(x,y), s, fontname="china-s", fontsize=size)

label(20, 26, "SilkPH / R2 屏背定位纸规", 14)
label(20, 39, "A4 实际大小打印，关闭适应页面。量下方标尺，确认长度为 50 mm。")
label(20, 47, "屏幕背面朝向自己，排线从右边折回，公头在左下。只比对位置，不按压触点。")
for scale, ox, oy in [(1, 24, 70), (2, 84, 70)]:
    def pos(x,y):
        return pt(ox + scale*x, oy + scale*y)
    label(ox, oy-5, "实尺寸 1:1" if scale == 1 else "放大 2:1  仅示意")
    page.draw_rect(fitz.Rect(pos(0,0),pos(50,36)), color=(.5,.5,.5), width=.4, dashes="[3 2] 0")
    page.draw_rect(fitz.Rect(pos(x0,y0),pos(x0+45.5,y0+37.3)), width=.5)
    for i,r in pads.items():
        x,y = position(r)
        w,h = r[10]*.0254/2,r[9]*.0254/2
        page.draw_rect(fitz.Rect(pos(x-w,y-h),pos(x+w,y+h)), color=None,
                       fill=(.85,.2,0) if i==1 else (.14,.36,.5))
    for dx,dy in [(5,0),(0,5)]:
        page.draw_line(pos(jx-dx,jy-dy),pos(jx+dx,jy+dy),width=.28)
    label(ox+scale*21,oy+scale*15,"屏背",9)
    if scale==2:
        label(ox+scale*15,oy+scale*24.5,"J2.1",8)
        page.draw_line(pos(14.7,24),pos(*position(pads[1])),width=.35)
page.draw_line(pt(24,121),pt(74,121),width=.6)
for i in range(6):
    page.draw_line(pt(24+i*10,119),pt(24+i*10,123),width=.6)
label(24,129,"50 mm")
label(20,166,"实线为屏外框，虚线为主板投影。十字中心距屏左边 6.17 mm，距顶边 27.30 mm。")
label(20,176,"橙色为母座 J2 第 1 焊盘的投影。不要按此图直接贴装或识别裸屏第 1 脚。")
label(20,186,"用透明纸叠看，或剪出十字附近窗口比对。若自然折回时中心不合，请勿拉扯排线。")
label(20,196,"纸规无法验证扣合高度。断电试扣原转接板，测屏背至板面的距离，再核对 2.90 mm 设计间距。")
pdf.save(root / "SilkJ2.pdf")
