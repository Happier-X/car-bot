# 外置双麦的两套采购与组装方案

核算日期 2026-11-23，人民币。1 套包含 1 块候选主板、2 块同款麦板、2 根线束、2 个密封件与麦板紧固件。按 5 套打样和 100 套估算。表中不含屏幕、舵机、喇叭、外壳、运费、税和返工损耗。￥7.20/USD 仅是比较用的预算换算系数。

- **A · 现成锁扣线束**。两条 ModalAI MCBL-00031-1，JST GH 6P 双母壳、100 mm。厂商图逐针给出 1→1 到 6→6，首件仍须测通断。
- **B · 定制压接线束**。板子、接口与 A 共用。每根两颗 JST GHR-06V-S、12 枚 SSHL-002T-P0.2、6 芯 28 AWG，按 JST 合规线径及绝缘外径询价。先用 100 mm 等长，机械样确认后可等长缩短。单独报价首件、压接、1→1 导通、拉力和留样。

## 可查料号与报价依据

| 用途 | 型号及每套用量 | 公开依据 | 核算口径 |
|---|---|---|---|
| 主板 J6/J7 | JST BM06B-GHS-TBT(LF)(SN)(N)，2 | [嘉立创 C485353](https://jlcpcb.com/partdetail/JST-BM06B_GHS_TBT_LF_SN_N/C485353) · [DigiKey 原厂件](https://www.digikey.com/en/products/detail/jst-sales-america-inc/BM06B-GHS-TBT/807804) | DigiKey 公开 100 件约 USD 0.3411/只。嘉立创扩展料，实时可贴库存和采购损耗待核 |
| 麦板 J1 | JST SM06B-GHS-TB(LF)(SN)，2 | [嘉立创 C133065](https://jlcpcb.com/partdetail/SM06B-GHS-TB%28LF%29%28SN%29/C133065) · [DigiKey 原厂件](https://www.digikey.com/en/products/detail/jst-sales-america-inc/SM06B-GHS-TB/807836) | DigiKey 公开 USD 0.49/只，100 件 USD 0.3532/只。计入连接器估算 |
| MK1 | TDK ICS-43434，2 | [TDK 停产状态](https://www.invensense.tdk.com/en-us/products/microphone/ics-43434) · [嘉立创 C5656610](https://jlcpcb.com/partdetail/TDKInvenSense-ICS43434/C5656610) | 嘉立创历史页面快照 10+ USD 3.5807/只，100+ USD 2.9748/只，作预算锚点。较新的立创商城索引标为无货/停产，当前可贴库存未坐实 |
| 麦板 C1 / R1 | CL05B104KB54PNC / 0402WGF1003TCE，各 2 | [LCSC C1525](https://www.lcsc.com/product-detail/C1525.html) · [LCSC C25741](https://www.lcsc.com/product-detail/C25741.html) | 100 nF 50 V X7R 与 100 kΩ 1% 0402，按常规采购估算 |
| 方案 A 线束 | ModalAI MCBL-00031-1，2 | [ModalAI 直通线零售](https://www.modalai.com/products/mcbl-00031) · [厂商线束图](https://storage.googleapis.com/modalai_public/modal_drawings/MCBL-00031-1%20Drawing%20v3.pdf) | USD 8.99/根。200 根按同零售价估算，批发折扣与库存待核 |
| 方案 B 线束 | GHR-06V-S，4；SSHL-002T-P0.2，24 | [JST GH 系列](https://www.jst.com/wp-content/uploads/2025/06/cGH.pdf) · [LCSC 壳 C190122](https://www.lcsc.com/zh-CN/product-detail/Rectangular-Connectors-Housings_JST-GHR-06V-S_C190122.html) · [LCSC 端子 C189897](https://www.lcsc.com/product-detail/Housing-Contact_JST-SSHL-002T-P0-2_C189897.html) · [DigiKey 端子](https://www.digikey.com/en/products/detail/jst-sales-america-inc/SSHL-002T-P0-2/27687541) | 端子公开 1000 枚约 USD 0.06808/枚。绝缘外径 0.76–1.00 mm，带线和压接成品价是估算 |
| 密封和固定 | 闭环垫圈 × 2，M2 紧固件 × 4 | [Rogers PORON 4701-30 候选材料](https://www.rogerscorp.com/elastomeric-material-solutions/poron-industrial-polyurethanes/poron-4701-30-very-soft) | 可用 1.0 mm 档闭孔硅胶泡棉或经过密封验证的软泡棉。密封圈内外径、厚度及压缩需按实物定，报价为模切和紧固件估算 |
| 两种 PCB | 主板 4L/1.2 mm/ENIG，麦板 2L/1.0 mm/FR-4 | [JLCPCB PCB 能力](https://jlcpcb.com/capabilities/pcb-capabilities) · [JLCPCB SMT 定价](https://jlcpcb.com/help/article/pcb-assembly-price) | 小板先按单一设计拼板询价，预留工艺边，板价和拼版费估算 |

主板背面新增两个 SMT 插座，正面仍有原贴片件，预算采用嘉立创标准双面 SMT。C5656610 在嘉立创标为标准 SMT、高难度、需 X 光，麦板按标准单面计。嘉立创公开页面的开机与钢网合计分别为主板 USD 67.54、麦板 USD 33.77，合计折约 729 元，另外预留扩展料上料、工艺/拼板及可能的寄料固定费。会员优惠、按面收费、SMT 旋转校准、最小采购量和实际损耗按订单再核。底部声孔须保持畅通，需确认声孔区域钢网开口与保护，避免洗板液、胶及密封材料进入麦克风。

## 每台的变动成本

| 项目 | 打样 5 套，元/套 | 100 套，元/套 |
|---|---:|---:|
| 1 片主板裸板 | 14–35 | 7–17 |
| 原主板其余物料，含 ESP32 模组，按现有 BOM 估算 | 45–70 | 38–60 |
| 2 片麦板裸板 | 8–18 | 2–6 |
| 4 个 JST 板端接座 | 12–23 | 10–18 |
| 2 个 ICS-43434，按历史报价作可供情景 | 48–60 | 40–48 |
| 2 套麦板去耦与下拉 | 0.2–0.8 | 0.1–0.4 |
| 嘉立创变动贴装与检测 | 6–16 | 4–12 |
| 两个密封件及紧固件 | 2–7 | 1.2–4 |
| 安装、线束核对和基础电测 | 8–18 | 4–10 |
| **共用小计** | **143.2–247.8** | **106.3–175.4** |
| A · 2 根现成线束 | 129.5 | 129.5 |
| B · 2 根定制线束 | 28–56 | 18–32 |

## 批次固定费与总价

| 方案 | 数量 | 固定费，元/批 | 变动费，元/套 | 含固定的总价，元/批 |
|---|---:|---:|---:|---:|
| A · 现成线束 | 5 | 740–1,150 | 272.7–377.3 | 2,103.5–3,036.5 |
| A · 现成线束 | 100 | 780–1,250 | 235.8–304.9 | 24,360–31,740 |
| B · 定制线束 | 5 | 890–1,500 | 171.2–303.8 | 1,746–3,019 |
| B · 定制线束 | 100 | 1,030–1,850 | 124.3–207.4 | 13,460–22,590 |

A 的固定费是两种 PCB 的工艺、钢网、开机和料站等预算合计。B 增加定制压接首件与工装预算，打样 150–350 元，100 套 250–600 元。台阶价有明确出处的行用于锚定估算，表格合计按未取得正式订单报价的预算情景计算。原麦停产是两套方案共用的供货前提。若无可靠现货，需要另开替料与电声验证，成本重算。
