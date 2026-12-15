"""离线核对嘉立创 4.1.128 文件夹工程与试装坐标，另需在编辑器复查 DRC 和网表。"""
import csv
import json
from collections import Counter, defaultdict
from math import hypot
from pathlib import Path

if not __debug__:
    raise SystemExit("请关闭 Python 优化选项，启用断言")

here = Path(__file__).resolve().parent
pcb = here.parents[1] / "eda-project/bot/pcb/PCB1_1.epcb2"
items = defaultdict(dict)
active = False
with pcb.open(encoding="utf-8") as f:
    for line in f:
        header, sep, payload = line.rstrip().partition("||")
        if not sep:
            continue
        meta = json.loads(header)
        kind = meta["type"]
        if kind == "DOCHEAD":
            active = json.loads(payload.removesuffix("|"))["docType"] == "PCB"
        elif active and kind in {"COMPONENT", "ATTR", "LINE", "VIA", "REGION", "POLY", "POUR"}:
            if payload == "|":
                items[kind].pop(meta["id"], None)
            else:
                items[kind][meta["id"]] = json.loads(payload.removesuffix("|"))

names = {a["parentId"]: a["value"] for a in items["ATTR"].values() if a.get("key") == "Designator"}
with (here / "PCB1-placement.csv").open(encoding="utf-8") as f:
    parts = {r["ref"]: r for r in csv.DictReader(f)}
assert len(parts) == len(items["COMPONENT"]) == 105
assert {names[key] for key in items["COMPONENT"]} == set(parts)
for key, obj in items["COMPONENT"].items():
    row = parts[names[key]]
    assert int(row["layer"]) == obj["layerId"], names[key]
    assert float(row["deg"]) % 360 == obj["angle"] % 360, names[key]
    for axis in "xy":
        assert abs(float(row[axis + "_mil"]) - obj[axis]) < .001, names[key]

geometry = json.loads((here / "PCB1-geometry.json").read_text(encoding="utf-8"))["geometry"]
outline, = [v["path"] for k, v in geometry.items() if k.startswith("POLY")]
checked = set()
for kind in ("POLY", "REGION", "POUR"):
    for key, obj in items[kind].items():
        record = geometry.get(kind + key)
        if record is None:
            continue
        checked.add(kind + key)
        for field, value in record.items():
            if value == "outline":
                value = [outline]
            assert obj[field] == value, (kind, key, field)
assert checked == set(geometry)

audit, = [a for a in json.loads((here / "DRC.json").read_text(encoding="utf-8"))
          if a["scope"].startswith("PCB1_1 ")]
lines = list(items["LINE"].values())
vias = list(items["VIA"].values())
assert Counter(str(t["layerId"]) for t in lines) == audit["linesPerLayer"]
assert len(vias) == audit["vias"]
print("焊位、板框、禁布、铺铜与线段和过孔数量一致", len(parts), len(lines), len(vias))
for net in ("+5V", "P5V", "SW", "USB_DP", "USB_DM", "SPKP", "SPKN"):
    traces = [t for t in lines if t["netName"] == net]
    length = sum(hypot(t["startX"] - t["endX"], t["startY"] - t["endY"]) for t in traces)
    widths = [t["width"] for t in traces]
    print(net, round(length * .0254, 2), "mm", min(widths), "至", max(widths), "mil",
          sum(t["netName"] == net for t in vias), "孔")
