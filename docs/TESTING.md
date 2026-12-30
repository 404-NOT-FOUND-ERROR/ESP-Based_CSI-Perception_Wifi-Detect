# 在电脑上重现一次回座

下载仓库后双击 [index.html](index.html)。选「回到桌前」，在第 5 秒切换为「冥想中」。雷达和确认状态相同，动作由一次抬眼变成保持安静。

## 完整检查

在仓库根目录运行。Python 3.10+，标准库。编译部分任选 GCC、Clang 或 Zig。

```sh
python tools/test.py --cc gcc
./.build/desk-demo
```

Windows PowerShell 可用

```powershell
python tools/test.py --zig 'C:\tools\zig\zig.exe'
.\.build\desk-demo.exe
```

`tools/test.py` 使用 C11 并将警告视为错误。它编译三个喵伴组件，重跑七个场景，逐项核对嵌入页面的数据，再跑 N1、S31、配对比较、实测汇总和文件校验。Windows 另测旧版 CSI 队列并发。每次运行覆盖 `.build/test-results.json`。GitHub Actions 使用 Linux 和 GCC。

## 只跑 Python 或单项

```sh
python tools/test.py
python tools/verify_replay.py
python tools/field_trials/compare.py tools/field_trials/simulated.json
python docs/evidence/check.py
python tools/verify_package.py
python tools/verify_s18.py
```

第一条运行全套 Python 检查，使用已提交的模拟输入。第二条检验现有页面。第三条输出[配对比较](../tools/field_trials/README.md)的逐段结果。第四条检查[实机数据摘要](BENCHMARKS.md)，可追加 `--hardware ../DeskBot-Hardware` 复核固定提交的四份源文件。

## S18 数字样机与下载包

默认测试对照[版本清单](hardware/s18/release.json)核对装配图、来源文件、S17 基准摘要、装入路径和转台采样记录。这里复核已保存的结果，几何计算在制作模型时完成。

下载 [S18 完整包](https://github.com/404-NOT-FOUND-ERROR/ESP-Based_CSI-Perception_Wifi-Detect/releases/download/s18-ld2402l-v1/DeskBot-S18-LD2402L.zip) 后，运行下面的命令。工具直接读取压缩包，核对整包和内部 15 个文件的大小与 SHA-256。

```sh
python tools/verify_s18.py DeskBot-S18-LD2402L.zip
```

## 更新回放

先改 [C 示例](../examples/desk_demo.c)和对应的情境断言。完整编译后，即使网页比对失败，新的 `.build/desk-replay.json` 仍可用于核对。确认变化后运行以下命令，再重跑完整检查。

```sh
python tools/verify_replay.py .build/desk-replay.json --update
node tools/check-browser.mjs
```

浏览器检查使用已安装的 Node.js 与 Playwright。可将 `PLAYWRIGHT_MODULE` 指向 Playwright 的 `index.mjs`，`EDGE_PATH` 指向 Edge。脚本验证桌面和 390 px 窗口的选择、播放、暂停、进度和键盘操作，更新首页截图并写入 `.build/browser-results.json`。

## 目标与现场

- [目标检查](TARGETS.md)使用 Espressif GCC，复核对象大小、调用方状态和静态栈帧。
- [桌前试验](DEVELOPMENT_PLAN.zh-CN.md)把原始场次留在 `data/local/`，用同一份标签比较两路提议。
- [早期无线工具](RADIO_LAB.md)按独立的 N1 与 S31 记录格式生成离线报告。
