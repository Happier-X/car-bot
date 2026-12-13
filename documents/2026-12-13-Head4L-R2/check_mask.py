"""Measure via drill edge to mask aperture edge for this EasyEDA export."""

import re, zipfile, sys, csv
from pathlib import Path
from shapely.geometry import Point, MultiPoint, LineString

root = Path(__file__).resolve().parent
z = zipfile.ZipFile(root.parents[1] / "release/01-Head/Head-Gerber.zip")


def apertures(name):
    aps = {}
    for line in z.read(name).decode().splitlines():
        if line.startswith("%ADD"):
            code, kind, params = re.fullmatch(
                r"%ADD(\d+)(RoundRect|O),(.+)\*%", line
            ).groups()
            a = list(map(float, params.split("X")))
            if kind == "O":
                x, y = a
                r = min(a) / 2
                geom = LineString([(x / 2 - r, y / 2 - r), (r - x / 2, r - y / 2)])
            else:
                d, x, y, u, v = a
                r = d / 2
                geom = MultiPoint([(x, y), (u, v), (-x, -y), (-u, -v)]).convex_hull
            aps[int(code)] = (geom, r)
        elif line.startswith("G54"):
            g, r = aps[int(line[4:-1])]
        elif line.startswith("G01"):
            x, y = map(int, re.fullmatch(r"G01X(-?\d+)Y(-?\d+)D03\*", line).groups())
            from shapely.affinity import translate

            yield translate(g, x / 1e5, y / 1e5), r
        elif line.startswith("G02") or line.startswith("G03"):
            raise ValueError(line)


mask = [
    (side, g, r)
    for side in ["Top", "Bottom"]
    for g, r in apertures(
        "Gerber_" + side + "SolderMaskLayer.G" + ("TS" if side == "Top" else "BS")
    )
]
assert len(mask) == 387
tools = {}
rows = []
for line in z.read("Drill_PTH_Through_Via.DRL").decode().splitlines():
    if line.startswith("T"):
        if "C" in line:
            code, d = line.split("C")
            tools[code] = float(d)
        else:
            diam = tools[line]
    if line.startswith("X"):
        x, y = map(float, line[1:].split("Y"))
        p = Point(x, y)
        gap, side = min((p.distance(g) - r - diam / 2, side) for side, g, r in mask)
        rows.append((round(gap, 6), side, x, y, diam))
print(
    len(rows),
    len(mask),
    "hits",
    sum(row[0] <= 0 for row in rows),
    "closest",
    sorted(rows)[:5],
)
with (root / "mask-gap.csv").open("w", newline="") as f:
    w = csv.writer(f)
    w.writerow(["gap_mm", "side", "x_mm", "y_mm", "drill_mm"])
    w.writerows(sorted(rows))
assert min(rows)[0] > 0
