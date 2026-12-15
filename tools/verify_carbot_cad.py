"""核对单轴全面屏 CAD 目录及配套 SHA-256。"""
import argparse
import hashlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
MANIFEST = ROOT / "documents/2026-12-15-Yaw/SHA256.txt"
CAD = ROOT / "cad"


def verify(full: bool) -> None:
    expected = {"README.md"} | {
        f"CarBot-{model}.{ext}" for model in ("Desk", "Hang") for ext in ("sc", "step")
    }
    actual = {p.name for p in CAD.iterdir()}
    if actual != expected:
        raise SystemExit(f"cad/ 缺少 {sorted(expected - actual)}，多出 {sorted(actual - expected)}")

    entries: dict[str, str] = {}
    for line in MANIFEST.read_text(encoding="utf-8").splitlines():
        digest, name = line.split("  ", 1)
        if name in entries:
            raise SystemExit(f"重复路径 {name}")
        entries[name] = digest
    if {p for p in entries if p.startswith("cad/")} != {"cad/" + p for p in expected}:
        raise SystemExit("清单中的 CAD 路径与目录不符")

    checked = 0
    for name, digest in entries.items():
        if not full and not name.startswith("cad/"):
            continue
        path = ROOT / name
        data = path.read_bytes()
        if path.suffix not in {".sc", ".bin", ".elf"}:
            data = data.replace(b"\r\n", b"\n")
        if hashlib.sha256(data).hexdigest() != digest:
            raise SystemExit(f"SHA-256 不符 {name}")
        checked += 1
    print(f"CAD 目录及 {checked} 项 SHA-256 OK")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--full", action="store_true", help="同时核对装配记录、脚本及研发双板")
    verify(parser.parse_args().full)
