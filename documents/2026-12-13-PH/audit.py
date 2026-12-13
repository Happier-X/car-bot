from pathlib import Path
import csv, json, zipfile, collections, itertools
import shapely as s
from shapely.geometry import LineString

out = Path(__file__).resolve().parent


def table(p, sep=","):
    with p.open(
        encoding="utf-16" if p.read_bytes()[:2] == b"\xff\xfe" else "utf-8-sig",
        newline="",
    ) as f:
        return list(csv.reader(f, delimiter=sep))


def save(name, rows):
    with (out / name).open("w", encoding="utf-8-sig", newline="") as f:
        csv.writer(f).writerows(rows)


z = zipfile.ZipFile(out / "PCB1-PH.zip")
assert z.testzip() is None
j = json.loads(z.read("FlyingProbeTesting.json"))
pos = table(out / "PCB1-PH.csv", "\t")
ref = {r[0]: r for r in pos[1:]}
assert len(ref) == len(j["components"]["rows"]) == 105
for _, k, l, x, y, a in j["components"]["rows"]:
    r = ref[k]
    assert r[10] == l and (float(r[11]) - a) % 360 == 0
    assert (
        max(
            abs(float(r[i].replace("mm", "")) - v * 0.0254) for i, v in ((3, x), (4, y))
        )
        < 0.002
    ), k
nets = table(next(out.parent.glob("2026-12-12-*/PCB1-netlist.csv")))[1:]


def group(rows):
    g = collections.defaultdict(set)
    for k, n in rows:
        g[n or ("nc", k)].add(k)
    return sorted(map(sorted, g.values()))


assert group((r[0] + "_" + r[1], r[2]) for r in nets) == group(
    (r[1], r[6]) for r in j["pins"]["rows"]
)
print("pins", len(j["pins"]["rows"]))
bom = table(out.parent / "2026-12-13-Fit/GH-BOM.csv")
fit = set()
for r in bom[1:]:
    k = r[1]
    a = ref[k]
    fit.add(k)
    if k == "J3":
        r[3:6] = ["PH-C280164", a[1], a[2]]
        r[-1] = "PH 2.0 mm, SPKP / SPKN"
    assert (
        r[4] + {"U5": "_C3021082", "U10": "_C189961"}.get(k, "") == a[1]
        and r[5] == a[2]
    ), k
    r[6:11] = ["顶" if a[10] == "T" else "底", a[3][:-2], a[4][:-2], a[11], a[12]]
assert set(ref) - fit == {"C57", "C58", "C59", "R35", "TP1"}
omit = {"U16", "R55", "R56"}
assert {r[0] for r in nets if r[2] in {"CC1_SENSE", "CC2_SENSE"}} == omit
fit -= omit
assert len(fit) == 97
save("PH-BOM.csv", [bom[0]] + [r for r in bom[1:] if r[1] in fit])
save("PH-SMT.csv", [pos[0]] + [a for a in pos[1:] if a[0] in fit])
lines = json.loads((out / "tracks.json").read_text())
tree = s.STRtree(
    [LineString([(x["startX"], x["startY"]), (x["endX"], x["endY"])]) for x in lines]
)
pairs = collections.Counter()
for i, a in enumerate(lines):
    for h in tree.query(tree.geometries[i]):
        b = lines[h]
        if (
            i < h
            and a["net"] != b["net"]
            and a["layer"] != b["layer"]
            and tree.geometries[i].intersects(tree.geometries[h])
        ):
            pairs[tuple(sorted((a["layer"], b["layer"])))] += 1
for n in [4, 6]:

    def cost(p):
        mapping = dict(zip([1, 2, 15, 16, 17, 18, 19, 20], [0, n - 1, *p]))
        return sum(v for (a, b), v in pairs.items() if mapping[a] == mapping[b])

    print(
        n,
        min(
            (cost(p), p)
            for p in itertools.product(range(n), repeat=6)
            if len(set(p) | {0, n - 1}) == n
        ),
    )
