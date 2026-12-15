"""后盖支脚下方进入颈芯，坐标跟随转盘，入口止于活动环。"""
import sys
import json
import numpy as np
from harness import mesh, curve, dist


def check_neck(file):
    d = mesh(file, (-5, -4, 40), (5, 21, 55))
    assert {"颈芯", "转盘", "后盖支脚", "后走线盖", "遮线裙边"} <= d.keys()
    t = np.linspace(0, np.pi / 2, 101)
    wires = []
    for x in np.arange(-1.5, 2) * 1.17:
        u = curve([[x, 18, 43], [x, 18, 46.15], [x, 13.2, 49], [x, 10, 49]], 251)
        v = curve([[x, 10, 49], [x, 3, 49]], 151)
        r = np.stack([np.full_like(t, x), 3-3*np.sin(t), 52-3*np.cos(t)], axis=1)
        wires.append(np.vstack([u[:-1], v[:-1], r]))
    dp = np.diff(wires[0], axis=0)
    ds = np.linalg.norm(dp, axis=1)
    assert ds.max() < 0.1
    curv = np.linalg.norm(np.diff(dp / ds[:, None], axis=0), axis=1)
    radius = ((ds[1:] + ds[:-1]) / 2 / np.maximum(1e-10, curv)).min()
    gaps = {n: round(float(dist(np.vstack(wires), m))-0.52, 3)
            for n, m in d.items() if n != "线束活动预留环"}
    assert min(gaps.values()) > 0, gaps
    return dict(min_radius=round(float(radius), 3), length=round(float(ds.sum()), 3),
                surface_gap=min(gaps.values()), nearest=min(gaps, key=gaps.get))


if __name__ == "__main__":
    print(json.dumps(check_neck(sys.argv[1]), ensure_ascii=False, indent=2))
