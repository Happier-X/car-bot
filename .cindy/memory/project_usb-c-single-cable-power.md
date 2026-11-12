---
title: 供电定版：一根 Type-C，不接 12V
description: 整机单根 Type-C 5V 供电，不接 12V；MP1584 降级为 5→3.3V
type: project
updatedAt: '2026-11-09T11:25:59.635Z'
---
整机只插一根 Type-C 线取电，**不接车身 12V**。因此：没有 12V→5V 那一级；MP1584 改用作 5V→3.3V（输入下限 4.5V，可用）；5V 直供两颗舵机 + MAX98357A；Type-C 母座 CC1/CC2 各 5.1k 下拉取 5V/3A，D+/D- 接 GPIO19/20 兼作烧录。没电池、无待机，随车机 USB 口上下电。面包板和杜邦线用户自备，不用买。
