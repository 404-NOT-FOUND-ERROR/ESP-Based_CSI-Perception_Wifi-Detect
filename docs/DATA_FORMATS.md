# 数据格式与时间基准

## 头底摘要 v1

[雷达帧](../components/desk_radar/)每帧 12 B。区分是否有目标、距离原值、序号、来源年龄。接收时间按本机单调时钟记，年龄向上取整到 10 ms。离线、过期和损坏单独计数。

## 桌面回放

`deskbot.desk-replay.v1` 的顶层为 `schema`、`simulated=true`、`fields` 和 `scenes`。每个场景有 `id` 和等距的 `ticks`。第 5 秒正常回座的数组为 `[5000,2,2,1,0,0,1,0,0]`。

| 顺序 | 字段 | 取值 |
| --- | --- | --- |
| 0 | `ms` | 相对场景起点的毫秒数，0 至 10,000，间隔 500 |
| 1、2 | `radar`、`state` | 最新观测和确认状态，各取 0 未知、1 空置、2 在场 |
| 3 | `glance` | 本次调用是否提议抬眼 |
| 4 至 8 | `busy`、`moving`、`online`、`touch`、`csi_activity` | 忙碌、自运动、底座在线、触摸、模拟无线活动 |

标志位均为整数 0 或 1。以 [C 示例](../examples/desk_demo.c)为数据源，[核验脚本](../tools/verify_replay.py)逐场景检查网页内嵌值。

## 现场配对

`deskbot.field-trials.v1` 按独立片段记录同一头部时钟上的人工标注和两路提议。空列表表示完整观察下零次提议，`null` 代表该路缺测。`deskbot.field-comparison.v1` 逐段输出命中、误提议、延迟和排除原因。[输入说明和样例](../tools/field_trials/)

## S3 无线特征

[结构体](../components/desk_csi_s3/include/desk_csi_s3.h)按帧保存轮次、时间、网络和机身信息、接收参数、运动资格与八个功率值。记录中保留原始链路身份用于复核，公开时改用匿名编号。实机原始采集存入 `data/local/`，单独登记固件、SDK、布局和源文件摘要。S31 的原始记录由下方独立工具读取。

## Earlier radio lab · S31 and N1

### N1 hotspot JSON

Schema: `airboat.hotspot-probe.v1`. Export one stopped run. The report checks run identity, contiguous record IDs, overwrite and missed-read counters, parameter agreement, source validity and wrapping read time.

Useful fields:

- `sample_seq`, `read_ms`, `network_generation`: sample identity and local API-read time.
- `valid`, `read_error`, `rssi_dbm`: reading and driver result.
- `bssid`, `channel`, `ftm_responder`: associated AP identity/capability evidence.
- `paired`, `label`, `distance_mm`: pairing and manual annotation. Distance is a human-entered reference, not an RSSI conversion.
- `trend_parameters`, `trend`: exact candidate filter settings and device-reported output.
- `meta.simulated`: keeps generated fixtures distinct from device records.

The offline tool replays only the known historical profile: 500 ms reads, 8-sample window, first/last median of 3, 6 dB trend threshold, 2 dB stable threshold, 3 confirmations and a 1,000 ms gap reset. An unknown profile stays inspectable but does not get silently replayed with these constants. Ring truncation and omitted stale duplicate ticks can prevent exact reconstruction.

### R1 CSI JSONL

One capture has one `airboat.csi.session.v1` manifest, ordered `airboat.csi.raw.v1` records and one final `airboat.csi.end.v1` counters record.

Raw frames preserve:

- callback-local microseconds and wrapping hardware RX timestamp;
- network generation, BSSID, channel, format, RX sequence and RSSI;
- full original payload bytes, requested mode and `first_word_invalid`;
- label, IMU/body epoch and motion eligibility evidence.

Final counters must reconcile exported, accepted, queued and discarded frames. Incomplete exports are rejected. First-word invalid bytes are preserved and marked; the analyzer does not assign carrier meaning before the real S31 layout is confirmed.

### Common rules

- A changed input during analysis is rejected. Reports include SHA-256 and byte size.
- Simulated and real records cannot be mixed inside a CSI capture.
- Independent captures keep independent timelines.
- CSI plot points may be downsampled; record totals and label intervals use all validated frames.
- Record formats are versioned. Add a new explicit adapter and tests when firmware changes its schema.
