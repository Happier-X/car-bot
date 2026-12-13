from pathlib import Path
import re, math, json, zipfile, csv, collections
import cv2, numpy as np
import sys

root = Path(__file__).resolve().parent
z = zipfile.ZipFile(root / "Head4L.zip")
assert z.testzip() is None
S = 80


def pix(x, y):
    return (round((x + 1) * S), round((1 - y) * S))


def render(name):
    img = np.zeros((39 * S, 53 * S), np.uint8)
    reg = None
    aps = {}
    for l in z.read(name).decode().splitlines():
        if not l or l.startswith(("G04", "G75", "%FS", "%MO", "M02")):
            continue
        if l.startswith("%ADD"):
            k, shape, fmt = re.fullmatch(r"%ADD(\d+)([CRO]),(.*)\*%", l).groups()
            aps[int(k)] = (shape, [float(a) for a in fmt.split("X")])
            continue
        if l.startswith("G54"):
            shape, dim = aps[int(l[4:-1])]
            continue
        if l == "G36*":
            reg = []
            continue
        if l == "G37*":
            cv2.fillPoly(img, [np.int32(q) for q in reg], 1)
            reg = None
            continue
        m = re.fullmatch(
            r"G0([123])X(-?\d+)Y(-?\d+)(?:I(-?\d+)J(-?\d+))?D0([123])\*", l
        )
        assert m, l
        g, x, y, i, j, op = m.groups()
        x = int(x) / 1e5
        y = int(y) / 1e5
        pt = pix(x, y)
        if op == "2":
            if reg is not None:
                reg.append([pt])
        elif op == "3":
            w, h = dim[0] / 2, dim[-1] / 2
            if shape == "C":
                cv2.circle(img, pt, round(w * S), 1, -1)
            if shape == "R":
                cv2.rectangle(img, pix(x - w, y - h), pix(x + w, y + h), 1, -1)
            if shape == "O":
                r = min(w, h)
                cv2.line(
                    img,
                    pix(x - w + r, y - h + r),
                    pix(x + w - r, y + h - r),
                    1,
                    round(2 * r * S),
                )
        else:
            pts = [pix(u, v)]
            if g != "1":
                cx = u + int(i) / 1e5
                cy = v + int(j) / 1e5
                r = math.hypot(cx - u, cy - v)
                a = math.atan2(v - cy, u - cx)
                b = math.atan2(y - cy, x - cx)
                sign = 1 if g == "3" else -1
                dt = ((b - a) * sign) % (2 * math.pi) * sign
                for t in np.linspace(
                    a, a + dt, max(4, int(abs(dt) * math.sqrt(100 * r)) + 2)
                )[1:-1]:
                    pts.append(pix(cx + r * math.cos(t), cy + r * math.sin(t)))
            pts.append(pt)
            if reg is not None:
                reg[-1].extend(pts[1:])
            else:
                cv2.polylines(img, [np.int32(pts)], False, 1, round(dim[0] * S))
        u, v = x, y
    if "--erode" in sys.argv:
        img = cv2.erode(img, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (7, 7)))
    return cv2.connectedComponents(img)[1]


via = [
    pix(float(x), float(y))
    for x, y in re.findall(
        r"X(-?[\d.]+)Y(-?[\d.]+)", z.read("Drill_PTH_Through_Via.DRL").decode()
    )
]
pins = json.loads(z.read("FlyingProbeTesting.json"))["pins"]["rows"]
reference = root.parent / "2026-12-13-PH"
with zipfile.ZipFile(reference / "PCB1-PH.zip") as original:
    old = json.loads(original.read("FlyingProbeTesting.json"))
    for r in old["pins"]["rows"]:
        if r[1].split("_")[0] in {"R32", "R33"}:
            r[2] -= 2.9

    def normalized(rows):
        return sorted((r[1], round(r[2], 3), *r[3:]) for r in rows)

    assert normalized(pins) == normalized(old["pins"]["rows"])
assert len(via) == 356 and len(pins) == 387
parent = {}


def find(a):
    parent.setdefault(a, a)
    while parent[a] != a:
        a = parent[a]
    return a


groups = {}
for k, name in enumerate(
    ["TopLayer.GTL", "InnerLayer1.G1", "InnerLayer2.G2", "BottomLayer.GBL"]
):
    labels = render("Gerber_" + name)
    for i, (x, y) in enumerate(via):
        tag = int(labels[y, x])
        if tag:
            parent[find((k, tag))] = find(("v", i))
    for _, key, x, y, layer, typ, net, *_ in pins:
        if k != {"T": 0, "B": 3}[layer]:
            continue
        x, y = pix(x * 0.0254, y * 0.0254)
        assert labels[y, x], key
        groups.setdefault(net, []).append((key, (k, int(labels[y, x]))))
    del labels
a = collections.defaultdict(set)
for n, values in groups.items():
    for key, v in values:
        a[find(v)].add(n)
    if len(set(find(v) for _, v in values)) != 1:
        print("split", n, [(p, find(v)) for p, v in values][:9])
print(
    "vias",
    len(via),
    "pins",
    len(pins),
    "nets",
    len(groups),
    "islands with pins",
    len(a),
    "merges",
    [x for x in a.values() if len(x) > 1][:8],
)
assert len(a) == len(groups) and all(len(t) == 1 for t in a.values())
