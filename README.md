# DeskBot Perception · 喵伴主动感知

[English](README.en.md) · [S18 雷达底座](docs/hardware/s18/) · [架构](docs/ARCHITECTURE.md) · [性能实测](docs/BENCHMARKS.md) · [实验路线](docs/DEVELOPMENT_PLAN.zh-CN.md) · [运行测试](docs/TESTING.md)

你起身去倒水。回来时，喵伴抬了一下眼。隔壁同事从桌旁走过，它继续安静地待着。

**一只没有摄像头的桌宠，怎么知道什么时候该回应？**

这个仓库研究 ESP32-S3 头部与 ESP32-C61 底座如何配合。底座观察桌前有没有人，头部结合机身动作、触摸、语音和当前任务，决定是否发出一次无声抬眼的提议。

[![七个桌前情境的离线回放。第五秒确认在场，喵伴提议抬眼](docs/assets/roadmap-desktop.png)](docs/index.html)

### 先玩十秒

下载 [单文件回放](https://raw.githubusercontent.com/404-NOT-FOUND-ERROR/ESP-Based_CSI-Perception_Wifi-Detect/main/docs/index.html) 保存为 HTML，或在克隆后双击 [docs/index.html](docs/index.html)。试着把「回到桌前」切换为「冥想中」，将时间轴拖到第 5 秒。两次都确认有人，只有第一次抬眼。

页面中的 7 个场景来自 [C11 示例](examples/desk_demo.c) 的模拟输出。每段 10 秒，共 147 个时间点。自动测试逐项比对 C 程序和网页数据。

## 一次抬眼经过哪些判断

| 位置 | 线索 | 交给下一步的结果 |
| --- | --- | --- |
| 固定底座 · ESP32-C61 | [LD2402 毫米波](components/desk_radar/) | 解析串口读数，每秒最多发两份带序号和年龄的摘要 |
| 旋转头部 · ESP32-S3 | [Wi-Fi CSI](components/desk_csi_s3/) | 限时提取 8 组功率，给每帧标注机身是否静稳 |
| 头部应用 | 底座心跳、IMU、电机命令、触摸、对话和工具状态 | 判定读数是否可用，当前能否打招呼 |
| [在场策略](components/desk_presence/) | 新鲜读数和交互上下文 | 输出未知、空置或在场，必要时提议抬眼一次 |

初始策略等待连续空置 3 秒，再等连续有人 1.5 秒。触摸、对话、冥想优先。失联后回到未知，重连时已经坐在桌前的人不会被重复招呼。CSI 默认关闭，实验中只作辅助标记。

## 为什么先测雷达

[早期 CSI 实验](docs/BENCHMARKS.md)里，在一组按摆位校准的回放中，穿过热点与桌宠之间触发了 4/4 次，伸手和走过桌边各为 0/3。于是我们把问题拆开，让雷达观察桌前在场，再用相同片段检验无线变化能否减少误判。

头部也有自己的预算。R1 冥想版在聆听中打开菜单时，内部空闲内存最低为 **24,823 B**，比项目底线多 **4,343 B**。所以每个候选都要同时检查语音、送屏和内存。[查看四组链接对照与实机记录](docs/BENCHMARKS.md) · [比较现场片段](tools/field_trials/)

## S18 · 转头时，雷达仍朝向座位

把 LD2402-L 放在固定底座的前壁，三根线绕过电机接到 C61。沿用 S17 的头部和底座外形，换底座壳与底盖两件。两颗磁铁移到后壁，原前置磁滑块无法直接沿用。

[![S18 透视图，前壁雷达与后壁磁座](docs/hardware/s18/layout.png)](docs/hardware/s18/)

[图解与接线](docs/hardware/s18/) · [装配演示](https://github.com/404-NOT-FOUND-ERROR/ESP-Based_CSI-Perception_Wifi-Detect/releases/download/s18-ld2402l-v1/S18-assembly.mp4) · [完整包，含 Blender、3MF 和 STL](https://github.com/404-NOT-FOUND-ERROR/ESP-Based_CSI-Perception_Wifi-Detect/releases/download/s18-ld2402l-v1/DeskBot-S18-LD2402L.zip)

目前完成数字装配和试切片。准备试装时，先用 A1 mini 打印 **2.48 g 的前壁与磁座小样**，核对实物再打印整座。

## 从源码运行

需要 Python 3.10+ 和 C11 编译器。以下命令会编译组件、运行测试，并打印七个场景的结果。

```sh
python tools/test.py --cc gcc
./.build/desk-demo
```

Windows 可运行 `python tools/test.py --zig C:\tools\zig\zig.exe`，再运行 `.\.build\desk-demo.exe`。只读回放和证据核验可用 `python tools/test.py`。

## 研究进度

- **可运行**　雷达协议、S3 特征提取、在场策略、离线回放与配对比较。组件各自提供 ESP-IDF 构建入口。[目标编译](docs/TARGETS.md)中，S3 三个组件各一份状态共 116 B，RV32 雷达发送状态 36 B。
- **已测量**　[DeskBot-Hardware](https://github.com/404-NOT-FOUND-ERROR/DeskBot-Hardware) 的头部实机基线、历史 CSI 窗口和前期接收原型的链接开销。证据按版本分开保存。
- **下一步**　试装 S18，核对 H1 电压和串口上报，比较裸模块与带壳读数，重测磁场基线，再做[四组功耗与共存实验](docs/POWER_PLAN.md)。
- **早期无线研究**　[S31 CSI 与 N1 热点 RSSI](docs/RADIO_LAB.md) 保留原始格式、样例、工具和第一份现场记录。

[数据格式](docs/DATA_FORMATS.md) · [验证记录](docs/VALIDATION.md) · [参考与来源](docs/SOURCES.md)

新组件与文档采用 [MIT](LICENSE)。原无线组件保留各文件的 SPDX 声明及 [Apache-2.0](LICENSES/Apache-2.0.txt) 许可。
