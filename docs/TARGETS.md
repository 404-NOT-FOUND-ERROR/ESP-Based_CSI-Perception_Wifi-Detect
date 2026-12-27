# 双主控的组件开销

把雷达解码交给底座后，头部要留多少状态空间？用本仓库的 C11 组件各建一份实例，ESP32-S3 侧共 **116 B**，底座 RV32 侧 **36 B**。这是调用方持有的结构体大小，包含目标 ABI 的对齐填充。

## 目标编译结果

按 [检查脚本](../tools/check_targets.py) 逐文件编译。表中数值单位为字节。

| 目标 | 组件 | text | data | bss | 单实例状态 | 最大静态栈帧 | 对应函数 |
| --- | --- | ---: | ---: | ---: | ---: | ---: | --- |
| Xtensa S3 | [desk_csi_s3](../components/desk_csi_s3/) | 546 | 0 | 0 | 56 | 48 | `desk_csi_s3_open` |
| Xtensa S3 | [desk_presence](../components/desk_presence/) | 427 | 0 | 0 | 48 | 48 | `desk_presence_step` |
| Xtensa S3 | [desk_radar](../components/desk_radar/) | 861 | 0 | 0 | 12 RX | 64 | `desk_radar_read` |
| RV32 | [desk_radar](../components/desk_radar/) | 898 | 0 | 0 | 36 TX | 32 | `desk_radar_feed` |

- **对象体积。** GNU `size -B` 统计各段，`text` 包含只读常量。S3 三个对象合计 1,834 B。两端都编译完整雷达文件，实际固件链接时可能裁剪未使用的函数。
- **状态空间。** 单独编译长度为 `sizeof(状态类型)` 的数组，用目标 `nm -S` 读符号大小。对象的 `data` 和 `bss` 为零，因为应用持有状态。整机还要为串口缓冲、任务、队列、快照和 Wi-Fi 驱动留空间。
- **栈。** 取 GCC `.su` 文件中最大的单函数静态栈帧。任务栈预算另需计算嵌套调用、运行库和中断开销，并在设备上测低水位。

## 复现

两套编译器及其同前缀的 `size`、`nm` 放在同一工具链目录。使用 Python 标准库，在仓库根目录执行。

```sh
python tools/check_targets.py
```

编译器未加入 PATH 时可分别指定路径。

```sh
python tools/check_targets.py --target s3 --s3-cc /path/to/xtensa-esp32s3-elf-gcc
python tools/check_targets.py --target rv32 --rv32-cc /path/to/riscv32-esp-elf-gcc
```

| 编译器 | 本轮版本 | 目标参数 |
| --- | --- | --- |
| `xtensa-esp32s3-elf-gcc` | GCC 14.2.0，esp-14.2.0_20260121 | S3 编译器默认配置 |
| `riscv32-esp-elf-gcc` | GCC 14.2.0，esp-14.2.0_20250730 | `-march=rv32imac_zicsr_zifencei -mabi=ilp32` |

共用参数为 `-std=c11 -Os -Wall -Wextra -Werror -fstack-usage`。输出在 `.build/targets/s3.json` 和 `.build/targets/rv32.json`，记录编译器版本、参数、源文件与头文件 SHA-256 和逐项结果。

本轮的 [S3 记录](evidence/s3.json)与 [RV32 记录](evidence/rv32.json)可直接下载。`python tools/verify_package.py` 同步比对组件和头文件的摘要。修改源码或头文件后，用同一编译配置更新记录和上表。

这一轮验证到目标对象文件。集成时按[实机对照方案](BENCHMARKS.md)检查头部聆听时切页、底座转动和双传感器并发，分别报告整机延迟和内存余量。
