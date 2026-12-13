import csv, zipfile, json, math
from pathlib import Path

root = Path(__file__).resolve().parent
old = root.parent / "2026-12-13-Head4L"


def read(path):
    with path.open(encoding="utf-8-sig", newline="") as f:
        return list(csv.reader(f))


def write(filename, rows):
    with (root / filename).open("w", encoding="utf-8-sig", newline="") as f:
        csv.writer(f).writerows(rows)


def pos(folder):
    with (folder / "Head4L.csv").open(encoding="utf-16", newline="") as f:
        h, *rows = csv.reader(f, delimiter="\t")
    return h, {r[0]: r for r in rows}


h, p = pos(root)
_, q = pos(old)
assert len(p) == 105 and p.keys() == q.keys()
assert {k for k in p if p[k] != q[k]} == {"R32", "R33"}
z = zipfile.ZipFile(root / "Head4L.zip")
probe = json.loads(z.read("FlyingProbeTesting.json"))
for _, name, layer, x, y, angle in probe["components"]["rows"]:
    r = p[name]
    assert r[10] == layer and (float(r[11]) - angle) % 360 == 0
    assert max(abs(v * 0.0254 - float(r[i][:-2])) for i, v in [(3, x), (4, y)]) < 0.002
bom = read(old / "PH-BOM.csv")
smt = [h]
for r in bom[1:]:
    a = p[r[1]]
    r[0] = "PCB1_1"
    r[7:10] = [a[3][:-2], a[4][:-2], a[11]]
    smt.append(a)
assert len(smt) == 98
write("PH-BOM.csv", bom)
write("PH-SMT.csv", smt)
nets = {row[1]: row[6] for row in probe["pins"]["rows"]}
fpc = "TP_VDD TP_SCL TP_SDA TP_INT TP_RST TP_GND VDD VBAT NC VDD_or_NC GND LCD_RST GND QSPI_D0 GND QSPI_CLK GND QSPI_D3 NC QSPI_D2 LCD_CS QSPI_D1 OLED_EN LCD_TE".split()
rows = [["FPC", "PY206", "J2", "PCB net"]]
for i, sig in enumerate(fpc, 1):
    j = 13 - i if i <= 12 else 37 - i
    rows.append([i, sig, j, nets["J2_" + str(j)]])
write("J2.csv", rows)
kt = 60 / (2 * math.pi * 260)
table = [["case", "holding_mNm", "phase_peak_mA_est", "copper_loss_mW_est"]]
for key, t in [
    ("light", 0.17),
    ("nominal", 0.41),
    ("heavy", 1.09),
    ("nominal_extra_3g", 0.41 + 3 * 0.00981 * 24.7),
    ("ideal_limit", kt * 0.3125 / 6.7 * 1000),
]:
    current = t / kt
    table.append(
        [key, round(t, 3), round(current, 2), round(1.5 * 6.7 * current**2 / 1000, 2)]
    )
write("pitch.csv", table)
print(table)
