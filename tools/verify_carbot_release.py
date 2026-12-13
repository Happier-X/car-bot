"""核对唯一交付目录中的工程、Gerber 飞针、BOM 与贴装坐标。"""
import csv
import hashlib
import json
import re
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1] / "release"


def rows(path):
    with path.open(encoding="utf-8-sig", newline="") as f:
        return list(csv.DictReader(f))


def check(folder, name, dnp, count):
    base = ROOT / folder
    assert {p.name for p in base.iterdir()} == {
        name + suffix for suffix in ("-Gerber.zip", "-SMT.csv", "-BOM.csv")
    }
    with zipfile.ZipFile(base / f"{name}-Gerber.zip") as z:
        assert z.testzip() is None
        probe = json.loads(z.read("FlyingProbeTesting.json"))
    assert probe["lengthUnit"] == "mil"
    parts = {r[1]: r[2:] for r in probe["components"]["rows"]}
    smt = rows(base / f"{name}-SMT.csv")
    bom = {}
    for row in rows(base / f"{name}-BOM.csv"):
        refs = (row.get("位号") or row["Designator"]).split(",")
        assert len(refs) == int(row.get("Quantity", 1))
        for ref in refs:
            assert ref not in bom, ref
            bom[ref] = row
    assert len(smt) == len(bom) == count
    assert {r["Designator"] for r in smt} == bom.keys()
    assert parts.keys() - bom.keys() == set(dnp.split())
    for r in smt:
        ref = r["Designator"]
        layer, x, y, angle = parts[ref]
        assert r["Layer"] == layer and (float(r["Rotation"]) - angle) % 360 == 0, ref
        for axis, mil in (("X", x), ("Y", y)):
            assert abs(float(r["Mid " + axis].removesuffix("mm")) - mil * .0254) < .002, ref
        assert r["Footprint"] == (bom[ref].get("封装") or bom[ref]["Footprint"]), ref
    if name == "Base":
        assert bom["U15"]["Supplier Part"] == "C2155775"
        assert parts["U15"][-1] == 90 and bom["U15"]["Footprint"].endswith("-TL-EP")
    print(name, count, "OK")


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("请勿在 Python 优化模式下跳过断言")
    manifest = dict(line.split("  ", 1)[::-1] for line in
                    (ROOT / "SHA256SUMS.txt").read_text().splitlines())
    files = {p.relative_to(ROOT).as_posix() for p in ROOT.rglob("*")
             if p.is_file() and p.name not in {".gitattributes", "README.md", "SHA256SUMS.txt"}}
    assert files == manifest.keys() and len(files) == 7
    for path, digest in manifest.items():
        assert hashlib.sha256((ROOT / path).read_bytes()).hexdigest() == digest, path
    with zipfile.ZipFile(ROOT / "CarBot.epro2") as z:
        assert z.testzip() is None
        data = z.read(next(k for k in z.namelist() if k.endswith(".epru")))
        for kind in (b"BOARD", b"PCB", b"SCH", b"SCH_PAGE"):
            assert data.count(b'"docType":"' + kind + b'"') == 2
    for link in re.findall(r"\]\(([^)]+)\)", (ROOT / "README.md").read_text(encoding="utf8")):
        assert link.startswith("https://") or (ROOT / link).exists(), link
    check("01-Head", "Head", "C57 C58 C59 R35 TP1 U16 R55 R56", 97)
    check("02-Base", "Base", "J8 J10 J13 J14 J15 J16 J17", 53)
