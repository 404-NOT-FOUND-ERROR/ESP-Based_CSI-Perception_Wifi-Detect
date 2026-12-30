# 研究依据与版本

## 喵伴 · ESP32-S3 与 ESP32-C61

- [DeskBot-Hardware 固件快照](https://github.com/404-NOT-FOUND-ERROR/DeskBot-Hardware/tree/082bdf1841189ebe73c39b36570b16e6e8181e95)提供板级采样、历史 CSI 试验及交互预算。[测量索引](evidence/deskbot-s3.json)列出文件 SHA-256 和独立的本机实测摘要。[核验方法](BENCHMARKS.md)可复核数字和分母。
- S3 基线使用 [ESP-IDF v5.5.5 固定提交](https://github.com/espressif/esp-idf/tree/b774170ff46c393eeb5e495ea37936038d3f4f4f)。[Wi-Fi Kconfig](https://github.com/espressif/esp-idf/blob/v5.5.5/components/esp_wifi/Kconfig#L166-L172)解释 CSI 编译配置带来的内存开销。[目标编译](TARGETS.md)单列两套 GCC 版本和架构参数。
- [底座原理图第 2 页](https://gitee.com/esp-friends/esp-vocat-base/raw/1a9ca16d4710394755f841f94b7de8c2dd476fb1/hardware/SCH_SCH-ESP-VoCat-Base-MainBoard-V1_0_2026-03-11.pdf#page=2)与 [C61 引脚说明](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32c61/esp32-c61-devkitc-1/user_guide.html)用于核对 H1 和 GPIO7 上电配置。乐鑫的 [C61 串口指南](https://docs.espressif.com/projects/esp-idf/en/stable/esp32c61/api-reference/peripherals/uart.html)列出了三个 UART 控制器和驱动所需的缓冲区。
- [海凌科 LD2402](https://www.hlktech.com/Goods-248.html)的 V1.09 手册给出供电版本、引脚、串口和正常模式。头底链路 `0x08` 的[试验载荷](../components/desk_radar/)由本项目定义。
- 新增的三个 `desk_*` 组件与桌面工具采用 MIT。场景回放与[配对样例](../tools/field_trials/simulated.json)均为模拟。公开资料中的历史测量单独注明版本。

## S18 · 机械与接线依据

- [原厂板框 DXF 压缩包](https://r0.hlktech.com/download/HLK-LD2402-24G/1/2402CAD.zip)与海凌科手册的[表 3-2](https://atta.szlcsc.com/upload/public/pdf/source/20250515/2F54FDFC32D6B8E27DC7AF033802AF20.pdf#page=6)、[图 7-1](https://atta.szlcsc.com/upload/public/pdf/source/20250515/2F54FDFC32D6B8E27DC7AF033802AF20.pdf#page=30)用于确定 LD2402 板框与针脚。LD2402-L 实际器件高度和焊点需对照实物。
- [天线罩设计指南第 7 页](https://r0.hlktech.com/download/HLK-LD2402-24G/1/毫米波传感器天线罩设计指南_海凌科.pdf#page=7)用于选择前壁方案。穿壳距离来自几何采样，射频效果待测。
- [底座 V1.0 元件面丝印](https://gitee.com/esp-friends/esp-vocat-base/raw/1a9ca16d4710394755f841f94b7de8c2dd476fb1/hardware/PCB_PCB-ESP-VoCat-Base-MainBoard-V1_0_2026-03-11.pdf#page=1)与上方原理图用于核对 H1 方向。[版本清单](hardware/s18/release.json)记录 S17 基准文件、六份参考输入和发布文件的 SHA-256。[设计来源和变更](hardware/s18/NOTICE.md)说明原件与改件。

## Earlier radio lab · AirBoat / ESP32-S31

### Fixed source delivery

The experiment was extracted from the AirBoat radio worktree at
`d99be2383cd7d3c1d67955c944b59121154585a3` on 2026-11-22. The source manifest lists
each imported file and its original SHA-256. Host tools and documentation were
adapted for this repository; embedded capture logic is retained.

- N1 source delivery: `9f81a8cf2a9133e9391e3035f09fdafe47527cc1`.
- R1 CSI source delivery: `076a77acfea9347029a2d8fe8840b45c254ce72b`.
- Offline replay: `9478f28a66188715a3e4933a61f8c7709f0eeefe`.
- Power design: `d99be2383cd7d3c1d67955c944b59121154585a3`.

These identify the experiment's history; the integrating application's current
commits, build settings and device acceptance are managed by its owner.

### SDK and research references

- [Espressif ESP-IDF](https://github.com/espressif/esp-idf/tree/7b9cc1ac79f865983f59bb8ff3ff43eb74ff1dbe): fixed local S31 SDK revision used in the source delivery, version macros 6.2.0.
- [Espressif esp-csi](https://github.com/espressif/esp-csi/tree/8633d67152db2808f141cc1595970aa9cf406045): router sampling workflow; adapt ownership and S31 configuration before integration.
- [esp-radar 0.3.4](https://components.espressif.com/components/espressif/esp-radar/versions/0.3.4): research snapshot depended on binaries without the required S31/IDF 6.2 pair.
- [ESPectre core-only SDK](https://github.com/francescopace/espectre/blob/3bacdb786a39e269e2f3b27ed7f4ae47a780ad83/docs/SDK.md#core-only): detector candidate after real layout and normalization are known. No ESPectre source is included here; evaluate its GPL-3.0-only licensing when selecting that implementation.

Research references describe the versions reviewed. A newly released upstream
version is a separate compatibility decision.

### Package changes

- Moved the public AP observation header into header-only `app_radio_contract`.
- Adjusted the N1 CMake dependency to that contract. An integrating app with an
  existing owner uses its own authoritative header/component.
- Replaced workspace-specific build scripts with `tools/test.py` and a thin
  PowerShell wrapper; source fixtures are regenerated only under `.build/`.
- Added bilingual entry documents, explicit stage gates, power measurements,
  self-contained example reports and CI for portable cores / Python checks.
- Normalized text to LF for reproducible Git checkouts; the manifest records
  original and packaged byte hashes separately.
- Preserved imported Apache-2.0 SPDX markers; retained the target repository's
  existing MIT license for documentation and new project glue.

### Included data

Both fixtures were generated from the real C recorders on a computer. They carry
synthetic identities and `simulated=true`. The report screenshot shows these same
fixtures. Their purpose is to reproduce transport, validation and replay checks.
