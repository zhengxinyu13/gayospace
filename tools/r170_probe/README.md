# R-170 回环手测探针

独立 Qt 探针（不入主构建、不进 ctest），用于虚拟回环/真机串口的写路径锚点测量。

## 复现参数（TS-SW §6.1 第 5 条实测锚点的前提，换芯片/驱动必须复测）

1. 适配器：CH340（换 CP2102/FT232 需重测并回填比值）
2. 线路配置：8N1、无流控
3. 载荷：256 B（0x00..0xFF 循环），单次 `write()` 全量投递
4. 计时起点：`write()` 返回那一刻（`QElapsedTimer::nsecsElapsed`）
5. 确认口径：`bytesWritten(n)` 累计达到 payload 长度即"排空"，回环校验读回内容比对

## 用法

```
cmake -G Ninja -B build -S . -DCMAKE_PREFIX_PATH=<Qt6.8 msvc 路径> -DCMAKE_BUILD_TYPE=Release
cmake --build build
build\loopback_probe <COM口> <波特率> [载荷字节=256] [report-at 毫秒 ...]
```

TXD↔RXD 短接即回环。`report-at` 可给多个，到点打 `PROGRESS` 行（用于大载荷确认块下界取证）。
输出字段：`accepted`（write 返回；小于载荷长度会先打 `PARTIAL` 行，R-231）、`sumWritten`
（Σ bytesWritten）、`cbCount`（回调次数）、`writeCallUs`（write 调用耗时，单列）、
`firstCbUs` / `drainUs`（**均相对 write() 返回时刻**，R-227 基准）、`echoMatch`（回环比对）。

## 2026-11-30 实测（CH340 COM3，详见 TS §6.1 第 4/5 条）

| 场景 | 首确认/排空（相对 write 返回） | 理论线速 | tail 反推 |
|---|---|---|---|
| 256B @115200 | 17.0~17.4 ms | 22.2 ms | ≈56~58 B |
| 256B @9600 | 201.3 ms | 266.7 ms | ≈63 B |
| 800B @1200 | 6.148 s | 6.67 s | ≈62 B |
| 1024B @1200 | 8.020 s | 8.53 s | ≈61.6 B |
| 1MB @9600 | `--report-at 8000` 与 20s 超时点均零回调（rx 7.6KB / 19.1KB）→ 20s 内已递交 ≥19KB、零确认 | — | 检查点复现（R-228） |
| 40KB @9600 | `--report-at 21000/42000` 均零回调（rx 20096 / 40192 B），**首（唯一）确认 42.70 s ≈ 1.0× 线速**，cbCount=1，echoMatch=YES | 42.7 s | 整批模型定模型（R-244） |

结论：**tail 恒定 ≈60 B = 一个 64 B USB 批量包尚在"驱动→芯片"递交途中**（非片内 FIFO；原 41 B 系首跑未扣
write 耗时的产物，R-229）；drain ≈ (payload − 60) × 10 / baud，比值随 payload 变小而变小。
`write()` 全量接受（1 MB 亦然）→ 部分写真机不可达；固定 5 s 看门狗在低波特率下误杀
合法发送（1200 baud 误杀线 ≈650 B，R-215，已并入本轮截止）。

**确认模型 = 整批一次回调（R-244，2026-11-30 定型）**：每次 `port.write()` 对应一次 OS
写完成、Qt 整批发一次 `bytesWritten`——40KB 首确认 42.70 s ≈ 1.0× 线速（块模型预测
~21.5 s，被否定）。推论：① 20s 零回调的正确读法是"已递交未确认"，不是"确认块大"；
② 大 payload 期间 pendingWriteBytes 恒等 payload（GUI 勿拿它做进度条）；③ 截止公式 ×2
不是裕度、是必需的 2 倍（大 payload ≈1.0× 线速，2 倍即全部余量）。
`--timeout=<ms>` 可放宽默认 20s 硬超时（R-244：大载荷排空需显式给足）。
`--report-at` 前缀仅作可读性，数值直接按位置参数给出。
