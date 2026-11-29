# car-bot 圆润细颈两轴机构（最终 3D 工程）

这是仓库里唯一的 3D 建模工程。旧的两轴头部机构、机壳紧固版、细颈草模和各版 mechanism-vN 已从工作树移除，需要时从 git 历史取。

## 唯一入口

```
gen-unified.py
  → car-bot-rounded-2axis.json
  → car-bot-rounded-2axis.sc / car-bot-rounded-2axis.step
```

`car-bot-rounded-2axis.sc` 是同一 SolidCraft 工程：圆润显示头、窄立身、加高底座和多 body 内部机构都在里面。只改 `gen-unified.py`，不要在 GUI 里改 `.sc` 却不回写脚本。

重新生成：

```
python gen-unified.py
solidcraft-cli run car-bot-rounded-2axis.json \
  --out car-bot-rounded-2axis.step \
  --save car-bot-rounded-2axis.sc \
  --results --json-out car-bot-rounded-2axis-check.json
```

## 目录内容

| 文件 | 用途 |
| --- | --- |
| `gen-unified.py` | 唯一参数化入口 |
| `car-bot-rounded-2axis.json` | 生成的 SolidCraft 命令流 |
| `car-bot-rounded-2axis.sc` | 原生工程（CLI 实际 `--save`） |
| `car-bot-rounded-2axis.step` | STEP 导出 |
| `car-bot-rounded-2axis-iso.png` | 整体透视 |
| `car-bot-rounded-2axis-front.png` | 正视 |
| `car-bot-rounded-2axis-section.png` | x=0 纵剖 |
| `car-bot-rounded-2axis-pose-neg.png` | yaw −90° / pitch −26° |
| `car-bot-rounded-2axis-pose-pos.png` | yaw +90° / pitch +25° |
| `preview.html` | 内联图片的手机预览页 |
| `car-bot-rounded-2axis-check.json` | 零位干涉检查 |
| `dense-pitch-summary.json` | 俯仰逐 1° 扫描汇总 |
| `combo-summary.json` | 偏航/俯仰组合扫描汇总 |
| `scan-unified-summary.json` | ±36° 扩展扫描汇总 |
| `SHA256SUMS` | 上述交付文件的校验和 |

## 结构要点

- 头壳 64×40×46 mm，显示轮廓 45.5×37.3 mm，PCB 50×36 mm。
- 头壳、偏航载架、底盖分别是连通单实体；头壳侧耳、PCB 托盘/侧轨、右耳桥接都真正并入壳体。
- 偏航柱 4×12 mm，Ø8.6 打印轴承孔两侧各留 1.7 mm；柱顶 z=56.5 高于孔顶 55.3，孔封闭；柱前下角开让位避开旋转的 PCB 铜柱。
- Ø8 枢轴插入偏航柱孔，名义单边间隙 0.3 mm。
- 偏航横杆左右两段都伸入 Ø14 中空管，中央留 13 mm；载架、柱和俯仰颊板为同一连通体。
- 俯仰舵机由载架两侧颊板夹持；输出舵臂属于头壳，经右柱上方桥接到右耳。真实花键、舵臂螺钉和舵机安装耳未建模。
- 底座 70×54×30 mm，立身 30×30×30 mm；立身与底座合并为固定壳体，底盖可拆。
- 底盖承载偏航舵机四向定位轨和四条腿；偏航舵机竖装，Ø6 轴 + Ø7.8 联轴器。
- 底座 x=20 处有 Ø6 侧向过线孔；线束活动环和弯曲半径未设计。
- 俯仰止挡为几何块；工作范围 −26°…+25°，约 −28°/+26° 开始接触。

## 已核实结果

有限离散刚体干涉检查，仅覆盖下列采样姿态和检查实体：

- 零位 13 体：`checked=13`、`count=0`、`unchecked=[]`。
- 俯仰 −26…+25° 逐 1°：52 组，全部 `count=0`。
- yaw −90…+90°（15° 档）× pitch −26/−13/0/+13/+25°：65 组，全部 `count=0`，无 unchecked。
- 止挡起始：−28° 止挡压入 0.06 mm³；−30° 1.58 mm³；+26° 0.27 mm³；+27° 头壳/载架 0.45 mm³ 且止挡 1.6 mm³。
- 超出止挡：−36° 头壳/俯仰舵机 0.38 mm³；+28° 头壳/载架 2.49 mm³；+30° 头壳/载架 11.79 mm³、PCB 2.32 mm³、屏 0.27 mm³。

这不是连续扫掠、装配、线束、轴承/紧固件、强度、力矩或可打印验证。

## 设计与装配缺口

- 没有轴承/衬套/止推面、螺钉、卡扣、底盖紧固、屏压条、公差堆叠或强度校核。
- 没有线束活动环、弯曲半径、应变消除或线束扫掠；侧向 Ø6 孔只是路径开口。
- PCB 元件高度、USB-C、屏排线、2.54 mm 3pin 连体母头尚未按实物包络核定。
- 舵机真实安装耳、花键、舵臂螺钉与联轴器夹持未建模。
- 头部装配顺序“头壳下降时同时让枢轴入孔、舵臂入花键”未验证，可能需要分件头壳或独立舵臂。
- 止挡只是几何块，未设计软限位、防松或缓冲。
- 不能作为可打印版或量产版。

## 视频点头幅度结论

手持视频不能可靠反演机械点头度数；偏航、透视和轮廓缩短会混淆单目角度。全部 335 帧的逐帧记录已保存在 git 历史中。当前 −26°/+25° 工作范围和 −28°/+26° 止挡起始是工程包络，不是视频实测值。

## 取回旧版本

旧目录和旧脚本都在 git 历史里：

```
git log --oneline -- cad/
git show <commit>:cad/<旧目录>/<文件>
```
