import json, collections
import zipfile, pathlib, csv

root = pathlib.Path(__file__).resolve().parent.parent
for p in [
    next(root.glob("2026-12-12-*/PCB1-fab.zip")),
    next(root.glob("2026-12-12-*/R4-Gerber.zip")),
]:
    z = zipfile.ZipFile(p)
    assert z.testzip() is None
    j = json.loads(z.read("FlyingProbeTesting.json"))
    head = p.name.startswith("PCB1")
    pos = p.parent / ("PCB1-pos.csv" if head else "R4-Placement.csv")
    net = (
        p.parent / "PCB1-netlist.csv"
        if head
        else next(
            q
            for q in p.parent.glob("*.csv")
            if q.read_text(encoding="utf-8-sig", errors="ignore")
            .splitlines()[0]
            .endswith("X mil,Y mil")
        )
    )

    def rows(path, sep=","):
        with path.open(
            encoding=(
                "utf-16" if path.read_bytes()[:2] == bytes([255, 254]) else "utf-8-sig"
            ),
            newline="",
        ) as f:
            return list(csv.reader(f, delimiter=sep))[1:]

    ref = {r[0]: r for r in rows(pos, "\t")}
    actual = j["components"]["rows"]
    assert len(actual) == len(ref)
    for _, k, layer, x, y, a in actual:
        r = ref[k]
        assert r[10] == layer and (float(r[11]) - a) % 360 == 0, (k, r, a)
        assert (
            max(
                abs(float(r[i].replace("mm", "")) - v * 0.0254)
                for i, v in ((3, x), (4, y))
            )
            < 0.002
        ), k
    expected = [
        (
            (r[0] + "_" + r[1], r[2], float(r[4]), float(r[5]))
            if head
            else (r[0].replace(".", "_"), r[1], float(r[2]), float(r[3]))
        )
        for r in rows(net)
    ]
    found = collections.defaultdict(set)
    for r in j["pins"]["rows"]:
        dist, i = min(
            (max(abs(x - r[2]), abs(y - r[3])), i)
            for i, (k, n, x, y) in enumerate(expected)
            if k == r[1]
        )
        assert dist <= 0.051, (r, dist)
        found[r[6]].add(i)
    wanted = collections.defaultdict(set)
    for i, (k, n, x, y) in enumerate(expected):
        wanted[n or ("nc", i)].add(i)
    assert sorted(map(sorted, found.values())) == sorted(map(sorted, wanted.values()))
    print(p.name, len(ref), len(expected), len(wanted))
    if head:
        source = rows(p.parent / "首样装配位号.csv")
        entries = [r for r in source if r[0] == "PCB1"]
        fit = {r[1] for r in entries if r[2] == "首装"}
        assert {r[1] for r in entries} == set(ref) and len(fit) == 100
        assert ref["J3"][1] == "SM02B-GHS-TB(LF)(SN)"
        suffix = {"U5": "_C3021082", "U10": "_C189961"}
        assert all(r[4] + suffix.get(r[1], "") == ref[r[1]][1] for r in entries)
        placed = rows(pos, "\t")
        directory = pathlib.Path(__file__).resolve().parent
        with (directory / "GH-SMT.csv").open(
            "w", encoding="utf-8-sig", newline=""
        ) as f:
            writer = csv.writer(f)
            writer.writerow(
                pos.read_text(encoding="utf-16").splitlines()[0].split("\t")
            )
            writer.writerows(r for r in placed if r[0] in fit)
        with (directory / "GH-BOM.csv").open(
            "w", encoding="utf-8-sig", newline=""
        ) as f:
            writer = csv.writer(f)
            writer.writerow(
                (p.parent / "首样装配位号.csv")
                .read_text(encoding="utf-8-sig")
                .splitlines()[0]
                .split(",")
            )
            writer.writerows(r for r in entries if r[1] in fit)
