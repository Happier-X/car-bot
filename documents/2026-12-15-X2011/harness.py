"""传入 SolidCraft 导出的中位整机 OBJ。单位为 mm，输出七个姿态的几何检查。"""

import sys, json
import numpy as np


def rot(a):
    c, s = np.cos(np.radians(a)), np.sin(np.radians(a))
    return np.array([[1, 0, 0], [0, c, s], [0, -s, c]])


pivot = np.array([0, -1, 85])


def turn(p, a):
    return (np.asarray(p) - pivot) @ rot(a) + pivot


def curve(p, n=51):
    p = np.array(p, float)
    t = np.linspace(0, 1, n)[:, None, None]
    p = p[None, :, :]
    while p.shape[1] > 1:
        p = (1 - t) * p[:, :-1] + t * p[:, 1:]
    return p[:, 0, :]


def wire(i, a):
    # 从下到上为 4、3、2、1 脚，出壳后转为横排进入颈芯
    k = i - 1.5
    z = 63.3664 + 2.0 * k
    x = 1.16 * k
    u = curve([[16.96, -21.9, z], [18.48, -21.9, z], [20.0, -21.9, z]])
    v = curve(
        [
            [20.0, -21.9, z],
            [25.5, -21.9, z],
            [25.5, -10 - max(0, a) * 0.19, 64 + 1.2 * k],
            [20.0, -10 - max(0, a) * 0.19, 64 + 1.2 * k],
        ]
    )
    e = np.array([x, -5, 66.4])
    s = max(0, a) / 18
    w = curve(
        [
            turn(v[-1], a),
            turn([13 - 1.5 * s, -10 - max(0, a) * 0.19, 64 + 1.2 * k], a),
            [
                5.8 + 3.3 * s + (1.9 - 0.47 * s) * k,
                -16.6 + 3.3 * s + (2.1 + 0.35 * s) * k,
                66.5 + 1.1 * k,
            ],
            [x, -10.6 - 0.46 * s + 0.25 * k, 66.4],
            e,
        ]
    )
    t = np.linspace(0, np.pi / 2, 51)
    r = np.stack([np.full_like(t, x), -5 + 5 * np.sin(t), 61.4 + 5 * np.cos(t)], axis=1)
    return np.vstack(
        [
            turn(np.vstack([u[:-1], v[:-1]]), a),
            w[:-1],
            r,
            curve([r[-1], [x, 0, 52]])[1:],
        ]
    )


def dist(p, tri):
    lo = tri.min(1)
    hi = tri.max(1)
    mask = ((lo <= p.max(0) + 3) & (hi >= p.min(0) - 3)).all(1)
    if not mask.any():
        return 999
    tri = tri[mask]
    lo = lo[mask]
    hi = hi[mask]
    best = 999
    for pts in np.array_split(p, 10):
        i, j = np.where(((lo <= pts[:, None] + 3) & (hi >= pts[:, None] - 3)).all(2))
        if not len(i):
            continue
        a, b, c = tri[j].transpose(1, 0, 2)
        q = pts[i]

        def dot(x, y):
            return np.einsum("ij,ij->i", x, y)

        n = np.cross(b - a, c - a)
        inside = True
        for x, y in ((a, b), (b, c), (c, a)):
            v = y - x
            r = q - x
            inside = inside & (dot(np.cross(v, r), n) >= 0)
            vec = (
                r - v * np.clip(dot(r, v) / np.maximum(dot(v, v), 1e-14), 0, 1)[:, None]
            )
            best = min(best, dot(vec, vec).min())
        g = dot(n, n)
        inside &= g > 1e-14
        if inside.any():
            best = min(best, (dot(n, q - a)[inside] ** 2 / g[inside]).min())
    return np.sqrt(best)


moving = [
    "头罩",
    "俯仰角度板",
    "俯仰读头",
    "左轴套",
    "轴套支撑",
    "前框",
    "黑色盖板",
    "显示模组",
    "PCB1 轮廓",
    "扬声器",
    "表情眼-10",
    "表情眼10",
    "俯仰输出盘",
    "输出盘背梁",
    "侧置扬声器托",
    "Body1",
    "Body2",
    "Body3",
    "Body4",
    "Body5",
    "SW2 SKRTLBE010",
    "SW2 EN",
    "J9 PCB",
]


def mesh(file):
    v = []
    d = {}
    for l in open(file, encoding="utf8"):
        if l.startswith("v "):
            v.append(list(map(float, l.split()[1:])))
        if l.startswith("o "):
            name = l[2:].strip()
            d[name] = []
        if l.startswith("f "):
            d[name].append([int(i.split("/")[0]) - 1 for i in l.split()[1:]])
    v = np.array(v)
    out = {}
    for n, ix in d.items():
        a = v[ix]
        a = a[((a.min(1) < [27, 4, 82]) & (a.max(1) > [-8, -32, 48])).all(1)]
        if len(a):
            out[n] = a
    return out


def check(d, a):
    paths = [wire(i, a) for i in range(4)]
    lengths = []
    radius = []
    for p in paths:
        dp = np.diff(p, axis=0)
        ds = np.linalg.norm(dp, axis=1)
        lengths.append(round(float(ds.sum()), 3))
        curv = np.linalg.norm(np.diff(dp / ds[:, None], axis=0), axis=1)
        radius.append(float(((ds[1:] + ds[:-1]) / 2 / np.maximum(1e-10, curv)).min()))
    p = np.vstack(paths)

    # 线段间加密到 0.10 mm 以下，距离下界另扣采样误差
    def dense(u):
        return np.vstack(
            [
                np.linspace(
                    x, y, int(np.ceil(np.linalg.norm(y - x) / 0.10)), endpoint=False
                )
                for x, y in zip(u, u[1:])
            ]
            + [u[-1:]]
        )

    wires = [dense(u) for u in paths]
    sep = min(
        float(np.linalg.norm(u[:, None] - v, axis=2).min())
        for i, u in enumerate(wires)
        for v in wires[:i]
    )
    p = np.vstack(wires)
    q = turn(p, -a)
    # 插头出线面为接触界面，单独检查离开该面约 1.2 mm 后的回绕段
    distances = {
        n: float(dist(q if n in moving else p, t)) for n, t in d.items() if n != "Body2"
    }
    distances["Body2"] = float(
        dist(turn(np.vstack([dense(u[20:]) for u in paths]), -a), d["Body2"])
    )
    near = min(distances, key=distances.get)
    gap = distances[near] - 0.47 - 0.05
    pair = sep - 0.94 - 0.1
    assert gap > 0 and pair > 0, (a, gap, pair)
    return dict(
        pitch=a,
        length_pin1_to_4=lengths[::-1],
        min_radius=round(min(radius), 3),
        nearest=near,
        surface_gap=round(gap, 3),
        wire_gap=round(pair, 3),
    )


if __name__ == "__main__":
    d = mesh(sys.argv[1])
    assert {"头罩", "Body2", "一体内叉", "颈芯", "俯仰3205B", "J9 PCB"} <= d.keys()
    print(
        json.dumps(
            [check(d, a) for a in range(-18, 19, 6)], ensure_ascii=False, indent=2
        )
    )
