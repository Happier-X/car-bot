"""Check saved EasyEDA PCB pad nets for the YM007-06 interface.

Run with Python 3.9 or newer. This reads the board files without launching
EasyEDA. Physical copper continuity and clearance require native DRC.
"""

import json
from pathlib import Path


EXPECTED = {
    "PCB1": {
        "J9": dict(enumerate(("+5V", "GND", "NECK_RX", "NECK_TX", "", "", "", ""), 1)),
        "U1": {10: "NECK_TX", 11: "NECK_RX", 13: "USB_DM", 14: "USB_DP"},
        "TP2": {1: "USB_DP"},
        "TP3": {1: "USB_DM"},
        "TP4": {1: "GND"},
    },
    "PCB2": {
        "J8": dict(enumerate(("5V_MAIN", "GND", "NECK_RX", "NECK_TX", "", ""), 1)),
        "J10": dict(enumerate(("5V_MAIN", "GND", "NECK_RX", "NECK_TX", "CC1_SENSE", "CC2_SENSE"), 1)),
        "J7": {"A5": "USBC_CC1", "B5": "USBC_CC2"},
        "R50": {1: "USBC_CC1", 2: "CC1_SENSE"},
        "R51": {1: "USBC_CC2", 2: "CC2_SENSE"},
    },
}


def read_pad_nets(path):
    records = {}
    in_pcb = False
    with path.open(encoding="utf-8-sig") as board:
        for line in board:
            if not line.strip():
                continue
            header, body = line.rstrip("\r\n").split("||", 1)
            header = json.loads(header)
            kind = header["type"]
            body = body.removesuffix("|")
            if kind == "DOCHEAD":
                in_pcb = json.loads(body)["docType"] == "PCB"
            elif in_pcb and kind in {"ATTR", "PAD_NET"}:
                key = (kind, header["id"])
                # An empty body deletes the preceding record with this ID.
                if body:
                    records[key] = json.loads(body)
                else:
                    records.pop(key, None)

    designators = {
        record["parentId"]: record["value"]
        for (kind, _), record in records.items()
        if kind == "ATTR" and record["key"] == "Designator"
    }
    pad_nets = {}
    for (kind, record_id), record in records.items():
        if kind == "PAD_NET":
            _, component, pad, _ = json.loads(record_id)
            if component in designators:
                pad_nets.setdefault((designators[component], pad), set()).add(record["padNet"])
    return pad_nets


def main(board_dir):
    passed = failed = 0
    for board, components in EXPECTED.items():
        pad_nets = read_pad_nets(board_dir / f"{board}.epcb2")
        for designator, pads in components.items():
            for pad, expected in pads.items():
                actual = pad_nets.get((designator, str(pad)))
                if actual == {expected}:
                    passed += 1
                else:
                    failed += 1
                    found = repr(sorted(actual)) if actual else "missing pad record"
                    print(f"{board} {designator}.{pad}: expected {expected!r}, found {found}")
    print(f"Slip-ring PCB pad nets: {passed} passed, {failed} failed")
    return int(failed > 0)


if __name__ == "__main__":
    raise SystemExit(main(Path(__file__).resolve().parents[1] / "pcb"))
