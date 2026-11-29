# cad/ — 3D 结构模型

车载机器人的机械结构全在这里，用 SolidCraft 建模。`documents/` 只放文档，模型不放那边。

**当前只有一个 3D 工程：**

| 主题 | 入口 | 说明 |
| --- | --- | --- |
| **圆润细颈两轴机构（最终）** | [2026-11-28-圆润细颈外观探索/](2026-11-28-圆润细颈外观探索/README.md) | 圆润显示头 + 窄立身 + 加高底座；偏航/俯仰两轴、隐藏支架、可拆底盖。头壳 64×40×46、底座 70×54×30；工作俯仰 −26…+25° |

交付目录里同时放唯一参数脚本、生成的 `.json`、`.sc` 原生工程、`.step` 导出、渲染图、检查汇总和 `SHA256SUMS`。旧的两轴头部机构、机壳紧固版、细颈草模和 mechanism-vN 已从工作树移除，需要时从 git 历史取：

```
git log --oneline -- cad/
git show <commit>:cad/<旧目录>/<文件>
```

## 生成约定

- **一个模型只有一个工程文件。** 改动直接覆盖同一个 `.sc`，不出现 `-v2`、`-final`、日期后缀这类并行工程。
- **脚本是唯一入口。** 改 `gen-*.py` → 重新生成覆盖 `.sc`，保证脚本和工程一致；不要在 GUI 里改 `.sc` 却不回写脚本。
- 生成工程**必须带 `--save`**：

```
python gen-unified.py
solidcraft-cli run car-bot-rounded-2axis.json \
  --out car-bot-rounded-2axis.step \
  --save car-bot-rounded-2axis.sc \
  --results --json-out car-bot-rounded-2axis-check.json
```

只给 `--out` 只产出 STEP，没有能双击打开的 `.sc` 工程。

## 装配前提

两颗 9 g 塑料齿轮舵机（SG90 类，22.5 × 22.8 × 12.2）。俯仰轴用原装舵盘花键套压入头壳舵臂；偏航轴用 Ø6 轴和 Ø7.8 联轴器连接底座舵机与 Ø14 中空管。

**模型没有实物验证过**——没打印、没装配、没跌落。详细缺口见工程目录的 `README.md`。
