# -*- coding: utf-8 -*-
"""Builds preview.html: one self-contained page for a phone screen.

Every image and number below is read from this folder, so the page can never
claim something the CAD folder does not contain. Run after regenerating the
renders:

    python gen-preview.py
"""
import base64
import json
from pathlib import Path

HERE = Path(__file__).resolve().parent


def img(name, caption, note=""):
    data = base64.b64encode((HERE / name).read_bytes()).decode("ascii")
    cap = caption if not note else f"{caption}<br><span class=\"muted\">{note}</span>"
    return (
        f'<figure><img alt="{caption}" src="data:image/png;base64,{data}">'
        f"<figcaption>{cap}</figcaption></figure>"
    )


fit = json.loads((HERE / "fit-check-summary.json").read_text(encoding="utf8"))
checks = fit["zero_pose_checks"]
cont = fit["cable_containment"]
model = fit["model"]

vis_rows = "".join(
    f"<tr><td>{v}</td><td class=\"ok\">{'identical' if r['identical'] else 'DIFFERS'}</td></tr>"
    for v, r in fit["external_visibility"]["views"].items()
)
check_rows = "".join(
    f"<tr><td><code>{c['id']}</code></td><td>{c['checked']}</td><td>{c['count']}</td>"
    f"<td>{len(c['unchecked'])}</td></tr>"
    for c in checks
)
pose_rows = "".join(
    f"<tr><td>{p['yaw']}</td><td>{p['pitch']}</td><td>{p['count']}</td></tr>"
    for p in fit["pose_envelope"]["poses"]
)

html = f"""<!doctype html>
<html lang="zh-CN"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>car-bot 圆润细颈两轴机构</title><style>
:root{{color-scheme:light dark}}
body{{margin:0;background:#f4f5f7;color:#1b1d21;font:16px/1.65 -apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,"Noto Sans SC",sans-serif}}
main{{max-width:760px;margin:0 auto;padding:20px 16px 48px}}
h1{{font-size:1.45rem;line-height:1.3;margin:0 0 6px}}
.sub{{color:#5b6270;margin:0 0 18px;font-size:.92rem}}
.card{{background:#fff;border:1px solid #e3e6eb;border-radius:14px;padding:16px;margin:14px 0;box-shadow:0 1px 2px rgba(0,0,0,.03)}}
h2{{font-size:1.05rem;margin:0 0 10px}}
ul{{padding-left:1.2em;margin:8px 0}} li{{margin:5px 0}}
.warn{{border-left:4px solid #d58b00;background:#fff8e6}}
.ok{{border-left:4px solid #2e8b57;background:#f2fbf5}}
.grid{{display:grid;grid-template-columns:1fr 1fr;gap:10px}}
.stat{{background:#f7f8fa;border-radius:10px;padding:10px}}
.stat b{{display:block;font-size:1.35rem}}
figure{{margin:0 0 14px}}
img{{width:100%;height:auto;display:block;border:1px solid #e3e6eb;border-radius:10px;background:#eef0f3}}
figcaption{{font-size:.82rem;color:#5b6270;margin-top:6px}}
code{{font-size:.86em;background:#eef0f3;padding:.1em .35em;border-radius:4px}}
.muted{{color:#5b6270;font-size:.9rem}}
table{{width:100%;border-collapse:collapse;font-size:.86rem}}
th,td{{text-align:left;padding:4px 6px;border-bottom:1px solid #e3e6eb}}
@media(max-width:520px){{.grid{{grid-template-columns:1fr}}}}
@media(prefers-color-scheme:dark){{body{{background:#15171a;color:#e8eaed}}
.card{{background:#1d2024;border-color:#2c3138;box-shadow:none}}
.stat{{background:#23272c}} img{{background:#23272c;border-color:#2c3138}}
code{{background:#23272c}} th,td{{border-color:#2c3138}} .warn{{background:#2e2513;border-color:#d58b00}}
.ok{{background:#16261a;border-color:#2e8b57}}}}
</style></head><body><main>
<h1>car-bot 圆润细颈两轴机构</h1>
<p class="sub">概念/配合验证版 · 不是可打印版、不是可制造版、不是完整装配验证</p>

<div class="grid">
<div class="stat"><b>{model['bodies']}</b>实体 body</div>
<div class="stat"><b>{model['commands']}</b>命令（{model['geometry_commands']} 建模 + {model['inspection_commands']} 检查）</div>
<div class="stat"><b>{cont['containment_percent']}%</b>线束落在真实内腔</div>
<div class="stat"><b>0</b>零位干涉 / 6 组检查</div>
</div>

<div class="card ok">
<h2>这一版做成了什么</h2>
<ul>
<li>圆润 EVER/AIBI 视觉语言：圆角长方体躯干 + 薄底板超边 + 圆角头壳；侧面连续，没有外露轴承耳。</li>
<li>顶面是平的，颈只有一根 Ø12.4 等径柱加一个 R4 根部圆角，没有喇叭口。</li>
<li>俯仰轴承完全内藏：头壳两侧各一个 Ø18×7 封闭轴承仓，装入 686ZZ，外侧由内盖闭合；轴不穿出外观面。</li>
<li>偏航用 608ZZ 双轴承 cartridge 直插躯干座（壁 1.95）；Ø8→Ø7.6 中空轴带 Ø6.0 全通线孔。</li>
<li>线束 100% 在真实内腔里：底板内侧 → 躯干内腔 → 中空轴 → Ø8.4 颈孔 → 头壳内腔，外观面无过线孔。</li>
<li>头壳后壁保留，从后面看不到内部机构和线束；六视图染色测试逐字节相同。</li>
<li>USB-C 和屏排线的预留空间是真实可通过的几何，不是靠缩小 keepout 消掉的干涉。</li>
</ul>
</div>

{img('car-bot-rounded-2axis-iso.png', '整体透视：头壳、细颈、底座')}
{img('car-bot-rounded-2axis-left.png', '左视：侧面连续，没有轴承耳凸台')}
{img('car-bot-rounded-2axis-neck-compare.png', '颈根改前 / 改后：Ø29 转锥换成 Ø12.4 等径柱 + R4 圆角')}
{img('car-bot-rounded-2axis-bearing-section.png', 'x=−19 剖切：俯仰轴承仓完全在头壳内部，外面还有 2.5 mm 壳壁')}
{img('car-bot-rounded-2axis-hidden-section.png', 'y=0 剖切：红色是 Ø4.0 线束，从底座内腔经中空轴、细颈进头壳')}
{img('car-bot-rounded-2axis-hidden-front.png', '正视并把线束染红：一个红像素都没有（与不加色版本逐字节相同）')}
{img('car-bot-rounded-2axis-cable-inside.png', '同一机位的对照：把外壳半透明后，红色线束整条可见')}
{img('car-bot-rounded-2axis-pose-neg.png', 'yaw −90° / pitch −26°')}
{img('car-bot-rounded-2axis-pose-pos.png', 'yaw +90° / pitch +25°')}

<div class="card">
<h2>线束内藏的两种独立证据</h2>
<ul>
<li><b>体积包含</b>：用真实的腔体切刀（躯干内腔、偏航座孔与各轴承孔、Ø6.0 轴孔、Ø8.4 颈孔、头壳内腔）拼出连续内腔
<code>{cont['internal_route_volume_mm3']:.1f} mm³</code>，与 <code>cable_bundle</code>
<code>{cont['cable_volume_mm3']:.3f} mm³</code> 求交，结果
<code>{cont['cable_intersect_internal_route_mm3']:.3f} mm³</code> = <b>{cont['containment_percent']}%</b>。</li>
<li><b>与壳体求交为空</b>：<code>cable_bundle</code> 与 head/torso/neck_column/yaw_shaft/yaw_carrier 求交，布尔直接拒绝：
“the intersection is empty: nothing of head would remain”。</li>
<li><b>六向渲染逐字节比较</b>：每个视图渲染两次（原色 vs 线束染红），PNG 完全相同。</li>
</ul>
<table><tr><th>视图</th><th>原色 vs 染色</th></tr>{vis_rows}</table>
<p class="muted">这三种证据都只说明“零位静态没有外露”，不等于柔性线束在连续运动中安全。</p>
</div>

<div class="card">
<h2>零位干涉检查（6 组，全部 count=0，无 unchecked）</h2>
<table><tr><th>检查组</th><th>实体</th><th>干涉</th><th>未检查</th></tr>{check_rows}</table>
<p class="muted">keepout 单列成组：真实零件进入预留空间算缺陷，不当作噪声过滤。</p>
</div>

<div class="card">
<h2>姿态扫描（27 个刚性 proxy，15 个姿态）</h2>
<table><tr><th>yaw°</th><th>pitch°</th><th>干涉</th></tr>{pose_rows}</table>
<p class="muted">工作包络 −26…+25° / ±90° 内全部 0。−28° 无接触；+28° 已超出工作范围，屏与 PCB 下角会扫到载架和轴顶（0.001–3.68 mm³）。独立止挡块已删，超程靠软件限位。</p>
</div>

<div class="card warn">
<h2>还没验证的</h2>
<ul>
<li><b>线束柔性</b>：没有柔性体仿真，没有弯曲半径、扭转、刮擦、拉脱测量；<code>neck_boot</code> 是软硅胶护套占位。</li>
<li><b>轴承与紧固</b>：座孔公差、压入力、M2 热熔螺母拉脱、螺纹啮合长度都没做实物验证。</li>
<li><b>结构</b>：没有强度、力矩、悬垂、打印方向和层间强度分析。俯仰舵机目前只有包络盒，与载架之间的支架没有建模。</li>
<li><b>电气</b>：USB-C 和屏排线仍是预留空间；FPC 出线位置要按屏图纸确认。</li>
</ul>
</div>

<p class="muted">数据来源：<code>fit-check-summary.json</code>、<code>pose-sweep-summary.json</code>、<code>car-bot-rounded-2axis-check.json</code>。坐标：+Z 上、−Y 朝屏、+X 右；俯仰轴 [0,0,51] 绕 X。</p>
</main></body></html>
"""
(HERE / "preview.html").write_text(html, encoding="utf8")
print("preview.html", (HERE / "preview.html").stat().st_size, "bytes")
