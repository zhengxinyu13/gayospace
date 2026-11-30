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
build\loopback_probe <COM口> <波特率> [载荷字节，默认 256]
```

TXD↔RXD 短接即回环。输出字段：`accepted`（write 返回）、`sumWritten`（Σ bytesWritten）、
`cbCount`（回调次数）、`writeCallUs`（write 调用耗时）、`firstCbUs`（首确认延迟）、
`drainUs`（排空耗时）、`echoMatch`（回环内容比对）。

## 2026-11-30 实测（CH340 COM3，详见 TS §6.1 第 5 条）

| 场景 | 首确认/排空 | 理论线速 | 比值 |
|---|---|---|---|
| 256B @115200 | 17.2~18.6 ms | 22.2 ms | ≈0.75 |
| 256B @9600 | 201 ms | 266.7 ms | ≈0.75 |
| 1024B @1200 | 8.02 s | 8.53 s | ≈0.94 |
| 800B @1200 | 6.15 s | 6.67 s | ≈0.92 |
| 1MB @9600 | 8 s 内零回调 | — | 首确认块 ≥ 7.7 KB |

结论：确认 ≈ 递交完成（尾部约一个 FIFO 仍在片内）；`write()` 1 MB 全量接受（部分写真机不可达）；
固定 5 s 看门狗在低波特率下误杀合法发送（R-215）。
