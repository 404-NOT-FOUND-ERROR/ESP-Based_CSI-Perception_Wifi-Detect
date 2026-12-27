# 无线实验室 · S31 CSI 与热点 RSSI

喵伴最早的问题是「房间里有变化吗」。早期实验分别从热点侧读取信号强度，从终端侧记录子载波。现在的 S3 项目沿用其中两条经验，先固定观测链路，再把桌宠自己的动作单列出来。

| 轨道 | 记录器 | 研究现场 |
| --- | --- | --- |
| N1 热点 RSSI | [app_radio_probe](../components/app_radio_probe/)、[输入契约](../components/app_radio_contract/) | [首次现场记录](FIELD_NOTES/2026-11-22-n1-run6.md)，170 次观测，88.207 秒，下一轮用[动作标注卡](N1_NEXT_CAPTURE.zh-CN.md) |
| ESP32-S31 CSI | [app_csi_probe](../components/app_csi_probe/)、[功耗策略](../components/app_csi_probe/POWER_POLICY.md) | ESP-IDF 6.2.0 对应的[固定 SDK 与导入清单](SOURCES.md)，按代际、摆位和运动状态回看 |

两条轨道有独立的输入格式。S3 使用 [desk_csi_s3](../components/desk_csi_s3/) 的 128 字节 LLTF 提取器。跨平台比较前先核实帧布局、带宽和增益。

## 重建早期报告

在仓库根目录运行，输出目录每次换一个新名字。

```sh
python tools/radio_review/review.py fixtures/simulated-hotspot.json fixtures/simulated-capture.jsonl --out .build/radio-review-01
```

浏览器打开 `.build/radio-review-01/report.html`。两份输入都是模拟记录。

[![热点与 CSI 的离线复核界面](assets/report-desktop.png)](../examples/report/report.html)

[回放工具](../tools/radio_review/) · [采集格式](DATA_FORMATS.md) · [原始研究路线](https://github.com/404-NOT-FOUND-ERROR/ESP-Based_CSI-Perception_Wifi-Detect/tree/fe4a8616a36eaa77e10d971c853c146a3d9ba98f) · [回到桌宠主线](../README.md)
