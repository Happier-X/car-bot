import csv, zipfile, json, math
from pathlib import Path

root = Path(__file__).resolve().parent
release = root.parents[1] / "release/01-Head"


def write(filename, rows):
    with (root / filename).open("w", encoding="utf-8-sig", newline="") as f:
        csv.writer(f).writerows(rows)


z = zipfile.ZipFile(release / "Head-Gerber.zip")
probe = json.loads(z.read("FlyingProbeTesting.json"))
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
