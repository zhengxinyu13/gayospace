# GayoSpace 软件技术方案（TS-SW）v1.5（定稿）

> 状态：**定稿（共识版 v1.5）**——v1.5 变更：§3.2 增 `clear()` 契约条目（R-88）、§6 增 `rx_bytes` 组合口径（R-86），第 22 轮评审随 PR #11 修订；v1.4 协议引擎实现取舍与计数口径同步（§4.0/§4.1/§4.2，第 18/19 轮评审 R-80）；v1.1~v1.3 管道并发契约定稿（§3.2/§3.3/§6），论证与测试矩阵见 docs/ts-pipeline-concurrency.md；随该文档 PR 合入并经 Grayson 批准后生效。**批次③ 增补（2026-11-25，R-124/R-125，Grayson 拍板）：§6.1 send 契约七项 + §8.1 写路径下沉标注——版本号不升（R-116 先例：契约增补行不升版，随批次③ CHANGELOG 条目注明）；2026-11-25 批次③ 首批增补（R-124/R-125，Grayson 拍板）与 2026-11-28 起的逐轮增补**不再在头部逐条枚举 R 号**——枚举制已连续 4 次漏登（R-154→R-161→R-165→R-184，R-190 判定机制性失败），增补明细一律见 CHANGELOG 批次③条目，仍不升版**
> 日期：2026-11-16（v1.1：2026-11-19；v1.2：2026-11-20 第 11 轮；v1.3：2026-11-20 第 12 轮；v1.4：2026-11-22 第 19 轮；v1.5：2026-11-23 第 22 轮）
> 上游依据：docs/PRD.md（基础共识版 v1.0）、docs/DoD.md（定稿 v1.1）
> 本项目无硬件，无 TS-HW / HSI；本 TS 是唯一的"怎么做"事实来源。
> v0.2 变更：依据外部评审（DeepSeek，2026-11-16，Grayson 提交）补 6 处阻塞缺口（发送路径、失效模式 4 行、ChannelStore 数据模型、IProtocolParser 接口、协议热切换跨线程同步、串口重连策略）与全部重要/细节项；章节重排。
> v0.3 变更：待核项 #1/#2/#4 关闭——Qt 锁定 6.8 LTS（Grayson 2026-11-16 决策）；OpenCppCoverage 维持 v1.0 使用 + v1.1 评估迁移（选项 A，Grayson 确认）；FireWater any: 判定规则经核对与官方行为一致并回填出处。
> v1.0 定稿变更：按 Grayson 最终回填修订技术栈两行与待核清单口径；三项待核关闭，两项（com0com、Qwt spike）转入编码阶段执行。
> v1.1 变更（2026-11-19 定稿、2026-11-20 第 10 轮评审修订）：R-33/R-34 定稿——§3.2 删"零拷贝"、`readInFlight` 改批次末序号（ceiling）拷贝前先发布（R-59）、满载两分支（rx_dropped）；§3.3 并发模型定为 atomic_ref<float> 方案 + 帧级单索引（R-62）+ 复测 load-acquire（R-61）+ 存储时长术语修订（R-60）；§6 CLI stats 同步。
> v1.2 变更（2026-11-20 第 11 轮评审修订）：§3.2 SPSC 增 `owner` CAS 串行化（R-59 复审：消除"写侧覆盖决策 vs 读侧 begin+copy"TOCTOU）、`readPos` 改双方 CAS-max 推进（R-64 单调性）、满载分支判定改 owner CAS 结果；§3.3 复测内存序改"窗口读 → atomic_thread_fence(acquire) → 复测"（R-61 论证方向修正）；§6 `rx_dropped` 口径同步。
> v1.3 变更（2026-11-20 第 12 轮评审补充，R-65）：§3.2 `writePos` 补读侧 acquire 内存序与 k 来源（临界区内 k = min(k_max, writePos − readPos)）、写侧直写改**整块边界校验**（块尾别名 ≤ readPos）、"无锁"措辞改为"写侧无阻塞、读侧有界自旋"。
> v1.4 变更（2026-11-22 第 19 轮评审，R-80）：§4.0 `ParseStats.bytes_dropped_sync` 口径定稿（仅 JustFloat：缓冲超限丢最旧 + 帧前垃圾；FireWater 恒 0）、JustFloat 构造契约（`N ∉ [1,32]` 抛 `std::invalid_argument`）；§4.1 重同步第 3 条改**锚点重置重扫**（废止"半字节步进"文案）、补负载不全候选跳过不计错/首个可校验候选直接确认/有界缓冲 4×帧长且先解析后截断（R-75）/帧尾歧义自然消解；§4.2 补计数归属与上界清单（行上限 512 B、>32 字段整行拒、空行与空数据行忽略、坏字段 parse_errors）。

## 1. 技术栈总表

| 项 | 选型 | 说明 |
| --- | --- | --- |
| 语言 | C++20 | `std::span`、`std::atomic` 等现代设施；与参考项目 serial_debug_tool 同代 |
| UI 框架 | Qt 6.8 LTS（MSVC 2022 x64 工具链） | Widgets 优先于 QML；6.8 为 LTS；6.12 LTS 为最后一个支持 Win10 的版本（出处：Qt 官方邮件列表 Maurice Kalinowski 2026-09，https://lists.qt-project.org/pipermail/development/2026-September/047480.html ），列入 v2.0 + TODO-007 升级候选，不进 v1.0 基线。**LTS 补丁对商业客户开放**（同出处：LTS 5 年支持 + Extended Security Maintenance 仅商业订阅）——开源分发实际可得的 6.8 补丁范围与升级节奏预案见第 14 节待核 #6 |
| 构建 | CMake ≥ 3.21 | 前置依赖脚本化；MSVC x64 工具链 |
| 脚本引擎 | QJSEngine（**属 Qt6::Qml 模块**，打包计入 Qt6Qml.dll 数 MB） | Qt 自带零第三方依赖，仅用于协议解析（PRD F-04 边界） |
| 波形渲染 | Qwt | 已核对：Qwt License v1.0 = LGPL + 子类化/静态链接例外（出处 https://qwt.sourceforge.io/qwtlicense.html ，核对日 2026-11-16）；动态链接，列入 THIRD-PARTY-NOTICES。**骨架期未引入**：GUI 当前用 QPainter 正弦占位（标签「F-05 · 自绘」），Qwt 依赖尚未进工程，spike 顺延至接 core 前（见 §5.1、第 14 节 #5） |
| 单元测试 | Catch2 v3 | BSL-1.0 宽松许可；Qt 信号槽相关测试辅以 Qt Test（DoD 2.1 硬前置，随本 TS 定稿锁定） |
| 覆盖率 | OpenCppCoverage 0.9.9.0（CLI） | 生成 Cobertura 报告入 CI；上游仓库 2026-09 已归档（只读），CLI 在 VS 2022 构建产物上可正常工作，v1.0 不迁移；v1.1 评估迁移至 Microsoft.CodeCoverage.Console（需确认 CI 的 VS 许可层级），归档风险登记于第 14 节待核。**构建/测试期工具，License 与产品无关、不随产品分发**；THIRD-PARTY-NOTICES 分"运行时依赖"与"构建期工具"两节登记 |
| CI | GitHub Actions（windows-latest） | 构建 + 单测 + Win32 扫描 + UI 字符串检查 + 覆盖率 |
| 版本 | SemVer，编译期生成 `gayospace::kVersion` 常量（`cmake/version.h.in` → `gayospace_version.h`） | 运行时"关于"对话框与 CLI `--version` 可读出 |

## 2. 架构分层与目录结构

```
src/
├── core/                  # 无 UI、无平台 API 层
│   ├── serial/            # 串口封装：QSerialPort 包装、参数、热插拔、重连策略（第 8.3 节）
│   ├── protocol/          # 数据引擎：justfloat / firewater / script / rawdata + IProtocolParser 接口（第 4 节）
│   ├── pipeline/          # 环形缓冲、ChannelStore、丢弃计数（第 3.2/3.3 节）
│   ├── session/           # 会话配置读写（JSON）
│   └── applogic/          # 收发编排（第 8 节）、统计、日志
├── cli/                   # headless 前端：参数解析、输出格式化、退出码
├── gui/                   # Widgets 前端：主窗口、波形页、串口面板、脚本编辑器（第 5 节）
├── platform/              # 平台专属收敛层：唯一允许平台 API 的目录（第 11 节）；
│                          #   v1.0 含崩溃转储钩子（Win32 MiniDumpWriteDump 调用收敛于此，第 10.7 节）
└── app/                   # v1.0 不使用（目录预留）：未来若合流为单二进制，此处做 --cli 分流入口；
                             #   v1.0 实际为双二进制（gayospace-cli.exe + GayoSpace.exe），见 src/app/CMakeLists.txt
tests/
├── unit/                  # Catch2：core 全部
├── integration/           # 虚拟串口对捞
└── manual/                # 手工用例脚本与检查单
```

分层铁律：
1. `core/` 编译期不得依赖 `gui/`、`cli/`；反向依赖随意。
2. `core/` 仅用 Qt Core/SerialPort + C++ 标准库；平台差异一律进 `platform/`。
3. GUI 与 CLI 是 `applogic` 的两个平行前端，共享同一套会话配置与协议引擎。

## 3. 线程与数据流模型

### 3.1 线程拓扑

```
[串口 worker 线程] --QByteArray块--> [SPSC环形缓冲] --解析线程--> [IProtocolParser] --> [ChannelStore(seqlock快照)] --> [GUI 渲染定时器 30fps]
      (QSerialPort 宿主)                                      |                                        |
                                                              |                                        +--> [丢弃计数器 → 状态栏]
                                                              +--> [CLI 落盘]
[GUI 线程] --控制命令邮箱--> 解析线程（协议切换/通道数变更/脚本重载）
```

**QSerialPort 线程亲和性时序**：`QSerialPort` 实例在 worker 线程内构造（worker 对象 moveToThread 到专职线程，在其 `started` 信号槽里 `new QSerialPort(this)`），读写、readyRead、参数设置全部发生在该线程；主线程只通过队列连接的信号槽下发"打开/关闭/改参数"命令。一个端口一个 worker，杜绝跨线程访问。

### 3.2 SPSC 环形缓冲（R-07 并发契约 + R-34 定稿，2026-11-19）

- 存储：预分配连续 `std::byte` 数组（默认 4 MB，评审可调），读写位置用 `std::atomic<uint64_t>` 累计序号（单调递增，取模寻址）；**写侧无阻塞、读侧有界自旋**（R-65.3 措辞修正：owner 仅在覆盖决策瞬间持有，非 lock-free 严格含义，不作"无锁"性能承诺）。
- 传递单位：字节流。读侧按序号区间取**拷贝快照**（拷贝语义，处理与缓冲解耦；R-34：废止"零拷贝"表述）。
- **原子量与内存序**：
  - `owner`：单写者/单读者互斥原子（0=空闲，1=读侧拷贝中，2=写侧覆盖决策中；CAS 一律 acq_rel）——**把写侧"覆盖决策"与读侧"beginBatch+拷贝"串行化**（R-59 第 11 轮定稿：两个独立原子的 release/acquire 挡不住 Dekker 式"写侧先读空闲→覆盖"与"读侧发布 ceiling"的交错；缓冲满时写侧下一笔写的物理槽位恰为读侧拷贝起点，必须在覆盖前串行化，推演见 docs/ts-pipeline-concurrency.md §2.1）；
  - `writePos`：写侧独占写（release）；**读侧 acquire 读**（R-65.1：字节缓冲非原子，读侧必须与写侧 release store 构成同步关系才能看到已发布字节，弱序架构必要）；
  - `readPos`：读侧发布消费进度、写侧满载跳过时推进——**双方一律 CAS-max（acq_rel：仅当新值>当前值才成功）**，单调不减（R-64：publish 若为普通 store，写侧 CAS 推进到 R+d（d>k）后读侧会把它写回 R+k，序号回退、已丢弃区间重新变"未读"）；
  - `readInFlight`：读侧在飞批次的末序号（ceiling），owner 临界区内发布（release 写 / acquire 读）——保留为 ceiling 发布锚点与可观测状态；**写侧视角在飞判定 = CAS owner 失败**，`readInFlight > readPos ⟺ owner == 1`；不变量 `readPos ≤ readInFlight ≤ readPos + k`（写侧 skip 分支同步更新 `readInFlight`）；
  - `droppedBytes`（写侧跳过的未读字节）与 `rx_dropped`（写侧丢弃的新到字节）：relaxed 独立累加，读侧汇总显示；**两者独立计数、不相混**（R-34）。
- **读侧协议（R-59 第 11 轮定稿：owner 串行化 + ceiling）**：
  - `beginBatch(k_max)`（R-65.1：请求上限 k_max，实际 k 临界区内确定）：CAS `owner` 0→1（acq_rel；失败有界自旋+让步后重试，仍失败跳过本批次——写侧仅在覆盖决策瞬间持有）；临界区内 acquire 读 `writePos` 得 `k = min(k_max, writePos − readPos)`（不得拷贝未发布区间，k==0 立即释放 owner 返回空）；`readInFlight = readPos + k`（release）；
  - 拷贝 `[readPos, readPos + k)`；k 在 beginBatch 时确定（有界）且拷贝期间恒定；
  - `publish`：CAS-max 把 `readPos` 推进到 `readPos + k`（release；临界区内写侧无法推进，CAS-max 为纵深防御）；`cancelBatch`（放弃批次）：`readInFlight = readPos`（release）→ `owner = 0`（release）。
  - **`clear()`（R-88 新增契约条目，2026-11-23）**：协议切换/重配时清空缓冲——`readPos`/`readInFlight` 追平 `writePos`（读写序号对齐），未读字节计入 `droppedBytes`（丢"旧"口径）。**非并发安全方法**：调用前提 = 写侧与读侧均暂停（TS §4.4 暂停时序内）**且 `owner` 为 Idle**（无批次在飞，Debug 构建断言）；调用时刻为单线程，序号 store 无内存序要求。胶水层 `PipelinePump::switchParser` 是唯一调用点。
  - （v0.9/第 10 轮反例已废止：仅靠 ceiling 发布无法消除"写侧读到空闲后再覆盖"的 TOCTOU 窗口。）
- **满载策略（R-34 两分支，分支判定 = owner CAS 结果）**：
  - 写侧 CAS owner 0→2 **成功**（读侧空闲，此刻 `readInFlight == readPos` 由临界区保证）：推进 `readPos` 跳过最老未读区间再覆盖，跳过量计 `droppedBytes`（保留 PRD"丢最旧"），同步 `readInFlight = readPos`、`owner = 0`（release）；
  - 写侧 CAS owner **失败**（读侧拷贝中）：**丢弃新到字节块**，计 `rx_dropped`；不阻塞串口线程、不触碰 `[readPos, readInFlight)` 区间。
  - 写侧未满**整块**直写（R-65.2）：整块条件 `writePos + len − capacity ≤ readPos`（等价剩余空间 ≥ len）校验通过后写入，无需 owner；仅校验起始槽不够——块尾别名可能越过 `readPos` 落进拷贝区间；校验失败按满载流程走 owner 分支。
- 批量读 API 返回拷贝快照；区间为空立即返回，不阻塞。
- 深度：8ch×1kHz JustFloat 帧长 36 B（8×4+4），36 kB/s 下 4 MB ≈ **111 秒**缓冲深度，远超渲染周期。
- 设计论证与测试矩阵见 docs/ts-pipeline-concurrency.md（§2、§3）。

### 3.3 ChannelStore（核心数据模型；R-09 内存预算修订，2026-11-18）

- **通道数上限**：32 通道（v1.0 上限，编译期常量 `MAX_CHANNELS`；PRD F-05 要求 ≥8）。
- **存储类型：`float`**（协议引擎输出本就是 float，原文 double 纯属浪费——内存直接减半）。
- **内存预算表**（单份存储容量 = 通道数 × **存储时长** × 4 B；**存储时长可配**（R-60 术语修订：环形容量按存储时长计，与显示窗口区分——显示窗口 ≤ 存储时长，默认显示最近 10 s 可缩放到全缓冲），默认 600 s @1kHz）：

| 通道数 | 存储时长 600 s（默认） | 存储时长 60 s |
| --- | --- | --- |
| 8（典型） | 19.2 MB | 1.9 MB |
| 16 | 38.4 MB | 3.8 MB |
| 32（上限） | **76.8 MB（内存上界）** | 7.7 MB |

  原文"8 通道 ≈ 38 MB"按 double 误算且未覆盖 32 通道上限（double 口径实为 153.6 MB）；定稿口径：float + 按当前配置通道数分配 + 存储时长可调，上界 76.8 MB。环形缓冲**按当前配置的通道数分配，通道数变更时重建**（4.4 切换时序已覆盖）。
- **并发模型（R-33 定稿 + R-62 帧级单索引，2026-11-20；废止"双缓冲"、裸 seqlock 与每通道独立索引）**：**frame-major（帧主序）环形帧数组**——每帧 `ch_count` 个 float 连续存放，全部通道写完发布**同一个** `std::atomic<uint64_t> frameIndex`（release），单帧自带跨通道同帧对齐；样本读写经 `std::atomic_ref<float>`（relaxed）——**单写多读、无 UB、单份存储**（内存上界 76.8 MB 不变）。读侧 acquire 读 `frameIndex` → 读窗口（relaxed）→ **`std::atomic_thread_fence(std::memory_order_acquire)`** → 复测 `frameIndex`（R-61 第 11 轮修正：acquire 约束其**后**的操作不得上移，单独末端 load-acquire 不能阻止其**前**的窗口读被后移；标准 seqlock 读侧 = 窗口读 → acquire fence → 复测，fence 禁止复测读被提前到窗口读之前，保证复测判定建立在完整窗口读之上；论证见 docs/ts-pipeline-concurrency.md §1.2）：不变则快照有效，变化则有界重试 2 次，仍失败跳过本渲染周期（降级语义不变）。正确性论证、前提约束（显示窗口 ≤ 存储时长×fs 容量；启动未满窗 clamp 到 0）与降级说明见 docs/ts-pipeline-concurrency.md §1。解析线程**原地写入、不复制整块数据**；GUI/CLI 读侧无阻塞。
- **快照语义**：渲染每次取"最新完整状态"，按需回溯窗口（默认显示最近 10 秒，缩放可到全缓冲）；暂停模式下照常写入、仅渲染不推进（见 5.3）。
- **快照代价与全缓冲约束（R-67，2026-11-22 实测）**：8ch @1kHz 写侧、本机 MSVC RelWithDebInfo——窗长 10k 帧 ≈ 0.12 ms/次（20/20 成功）、60k 帧 ≈ 1.22 ms/次、**全缓冲 600k 帧 ≈ 24.34 ms/次、成功率 11/20**。30 fps 帧预算 33 ms，**渲染线程同步全缓冲快照不可行**。GUI 接线前必须决策（挂账 R-67，波形页开工前定）：① 渲染线程只请求有限窗长、全缓冲走分块/降频快照；② `readWindow` 移工作线程并接受跳帧；③ "全缓冲是低频操作"写进 GUI 验收。
- **协议差异的通道数语义**：JustFloat = 固定 N（用户配置）；FireWater = 按行字段数动态（以首行为基准，后续行字段数变化计错误）；Script = 按 `parse` 返回数组长度动态（上限 32，超限截断+计数）。通道数变化时 ChannelStore 重建列布局、波形页提示通道映射已重排。

### 3.4 时间基准与采样率（R-06 新增，2026-11-18）

- **问题**：USB 串口是批量到达的（典型 1~16 ms 一批），按到达时刻打点会让同批样本挤在同一时刻、下一批再跳变——x 轴抖动可达数十个百分点，"超调持续多久"这类 PID 关键读数直接失真。
- **fs 配置**：采样率由用户设置（字节流不携带）：GUI 波形页配置项；CLI `--rate FS`（Hz）。JustFloat 与 FireWater 均适用。
- **时间生成规则**：帧显示时间 = `t0 + frame_index / fs`（`frame_index` 为解析器产出的单调递增帧序号，绝不因到达批次重置）；`t0` 仅在两个时机校准为当前 `steady_clock`——①会话首帧；②串口空闲超时（≥100 ms 无新帧）后恢复。同一连续流内绝不重打点。
- **fs 未设置时的语义**：波形 x 轴显示"样本序号"（frame_index），**不假装时间**；CLI JSON 输出 `t_index` 字段替代 `t_ms`。宁可显式缺省，不可静默失真。
- CLI 契约联动见第 6 节（`--rate` 参数与 JSON meta `rate` 字段）。

## 4. 协议引擎

### 4.0 IProtocolParser 接口（阻塞项 #4 落实）

```cpp
struct ParseFrame {
    std::chrono::steady_clock::time_point t;   // 到达校准时间戳（仅用于 t0 校准，见 3.4；显示时间不用它）
    uint64_t frame_index;                      // 单调递增帧序号（显示时间 = t0 + index/fs，见 3.4）
    std::array<float, MAX_CHANNELS> ch;        // 仅前 ch_count 有效
    uint8_t ch_count;
};

struct ParseStats { uint64_t frames_ok, frames_bad, bytes_dropped_sync; uint64_t parse_errors; };
// parse_errors（第 17 轮评审 §2.3 新增）：FireWater 失败字段逐个计数（失败字段置 NaN、不丢整行），
// 独立于 frames_bad（坏帧/坏行）；JustFloat 恒 0。CLI stats.parse_errors 即取本字段（见 6 节）。
// bytes_dropped_sync（第 19 轮评审 R-80 口径定稿，仅 JustFloat 使用；FireWater 恒 0）：
//   ① 跨 feed 缓冲超限（4×帧长）丢最旧的字节；② 确认帧时帧头之前的垃圾字节（帧负载不计入）；
//   ③ 找不到帧尾时保留的跨块残尾不计数（它仍可能成帧）。

class IProtocolParser {
public:
    virtual ~IProtocolParser() = default;
    // 喂入到达的原始字节（顺序 = 串口到达顺序）；内部保持跨调用状态
    virtual void feed(std::span<const std::byte> bytes) = 0;
    // 取出一条已解析帧；无完整帧返回 std::nullopt。调用方循环取到空为止
    virtual std::optional<ParseFrame> pop_frame() = 0;
    // 清内部状态并重同步（协议切换/串口重开/通道数变更时由引擎调用）
    virtual void reset() = 0;
    virtual ParseStats stats() const = 0;
};
```

- 三个实现各自持有独立状态机，`feed` 只积累、`pop_frame` 只产出——单元测试无需真串口（喂标准字节序列 → 断言 pop 结果）。
- **JustFloat 的 CH_COUNT 来源**：字节流不含通道数，**由用户配置**（GUI 波形页配置项 / CLI `--channels N`，默认 4）。通道数变更路径：GUI 下发控制命令 → 解析线程暂停 → `reset()` + 清空环形缓冲 → 以新 N 重建 parser → 恢复（见 4.4）。配置错误（N 与实际不符）表现为持续 `frames_bad` 增长，状态栏提示"通道数与数据不匹配，请检查通道数设置"。**构造契约（第 18/19 轮评审 R-76/R-80）**：`N ∉ [1, 32]` 时构造函数抛 `std::invalid_argument`——调用方（CLI 参数解析 / GUI 配置项）必须先行校验，不提供静默钳制（钳制后按错误帧长解析比显式拒绝更危险）。

### 4.1 JustFloat（出处：https://www.vofa.plus/docs/learning/dataengines/justfloat/ ，核对日 2026-11-16）

```c
struct Frame {
    float ch_data[CH_COUNT];                        // 小端 IEEE754 float 数组
    unsigned char tail[4]{0x00, 0x00, 0x80, 0x7f};  // 帧尾（小端 +Inf），无帧头
};
```

- 解析策略：扫描字节流找帧尾 → 回推 `CH_COUNT×4` 字节为有效负载 → 重同步。
- **重同步状态机（R-26 修订，废止原文"连续失败 8 帧半字节步进"——JustFloat 无帧头无 CRC，帧尾扫描必然"成一帧"，不存在可计数的失败信号，原规则不可实现）**：
  1. 命中帧尾 → 回推区间做**帧距对齐校验**：本帧尾位置与上一确认帧尾的间距须为 `N×4+4` 的整数倍；
  2. 整数倍 → 确认帧，产出 `ParseFrame`；非整数倍 → 按**最老匹配优先**丢弃歧义帧并 `frames_bad` 计数（`frames_bad` 的精确定义 = 帧距非整倍数的丢弃次数），字节流继续扫描（跳过该候选首字节，不消费数据字节，后续真帧尾负载保持完整）；
  3. 连续歧义超过阈值（可配，默认 8）→ **锚点重置重扫**（v1.4，第 19 轮评审 R-80 定稿，废止 v1.3 前文案"半字节步进重扫"）：清空锚点，下一个命中的帧尾作为新锚重新做对齐校验——效果等价于按 float 宽度相位重试对齐（4 个可能相位由后续帧距校验自然裁决），实现简单且可测；此时它是**降级手段**而非触发规则本身。
- **负载不全候选（v1.4，R-80）**：帧尾命中但帧头不在缓冲内（流开头不足一帧 / 帧头已随此前确认被消费）→ 该候选永久无法重建，跳过不计错，继续找后续候选。回推偏移在流开头会下溢（无符号减法），实现必须先判帧尾位置 ≥ 帧长再做减法（第 18 轮修订实测踩坑：下溢绕过检查导致假确认 + 越界消费 UB）。
- **首个可校验候选直接确认**：无锚点时（首个完整候选）直接确认，无参照可校验（R-26"必然成一帧"）——配错通道数时表现为一次错位数据的假确认，其后持续 `frames_bad`。
- **有界缓冲（第 17 轮评审 §2.2，v1.4 补口径）**：跨 feed 缓冲上限 **4×帧长**；超限丢最旧计入 `bytes_dropped_sync`。`feed` 必须**先解析后截断**（第 18 轮评审 R-75 P0）：一次 feed 超 4 帧时，完整帧必须先产出，截断只作用于剩余无法成帧的尾巴。
- 帧尾歧义处理：负载中通道值恰为 +Inf 时字节序列与帧尾重合——并入上述对齐校验统一判定；负载内的假帧尾因负载不全被自然跳过（不计错）；真 +Inf 通道值本身在 PID 场景中即异常值，可从统计发现。
- **标准测试向量**（随单测落地）：正常帧流、残帧截断、粘帧（两帧连发）、帧尾字节在负载中重现（+Inf 构造帧）、帧尾错位后重同步、`CH_COUNT` 配错时的持续 `frames_bad`、批量 feed（≥10 帧，超缓冲上限）零丢弃、垃圾流触发缓冲上限、构造上界拒绝。

### 4.2 FireWater（出处：https://www.vofa.plus/docs/learning/dataengines/firewater/ ，核对日 2026-11-16）

- 格式：`"<any>:ch0,ch1,...,chN\n"`；`any` 与冒号可省略；`\n` 不可省略，兼容 `\r\n` 与 `\n\r`；`any` 不得为 `image`。
- **`any:` 前缀判定规则（R-25 收窄 + R-37 二次收窄，2026-11-19；字母/下划线白名单仍会误判带数字的合法前缀）**：行首至第一个 `:` 之间的片段，若**能被 `strtof` 完整解析为数字**（如 `1.0`、`2`）则不剔除，整行进入宽容解析；否则（字母/下划线/含数字的名称如 `channels`、`ch1`、`v2`、`pid1`、`#1`）视为前缀剔除。`image` 为前缀的行按官方约定整行丢弃并计数；空前缀与无冒号行按数据宽容解析。**判定依据**：`ch1:1,2,3` / `pid1:1,2` / `v2:1,2` / `#1:1,2` 的前缀都是"合法通道名"而非数据，白名单规则会把它们整行送进数据解析产出 NaN 通道；strtof 完整解析判据把"前缀 vs 数据"的分界统一到"这个片段像不像一个数"，对 `1.0:2.0,3.0`（前段是数据）与 `ch1:1,2`（前段是名字）都能正确归类。**`any` 为 `image` 的行按官方约定整行丢弃并计数**。待核 #4 spike 用例清单追加反例：`ch1:1,2,3` / `pid1:1,2` / `v2:1,2` / `#1:1,2` / `image:1,2` / `:1,2`（空前缀）/ `1.0:2.0,3.0` / 无冒号行。
- 解析策略：按行缓冲 → 前缀判定 → 逗号切分 → 逐字段 `strtof` 宽容解析（失败字段置 NaN 并计入错误计数，不丢整行）。
- **计数归属与上界（v1.4，第 19 轮评审 R-80 定稿）**：
  - **行缓冲上限 512 B**：超限整行丢弃（吞到下一个 `\n`）并 `frames_bad++`，防垃圾流无限增长（第 17 轮评审 §2.3）；
  - `image` 前缀行 → 整行丢弃并 `frames_bad++`（官方约定）；
  - 空行 → 静默忽略，不计错（采集流中常见心跳/空转）；
  - 前缀剔除后数据部分为空（如 `ch1:`）→ 忽略整行不计错，不产出 NaN 帧（第 18 轮评审 R-77）；
  - **字段数 > 32 → 整行丢弃并 `frames_bad++`**，`parse_errors` 不计该行字段（第 19 轮评审 R-82：先判上界再解析，已丢弃行的字段不参与计数）；通道数基准 = 首条有效数据行字段数，**恒 ≤ 32**，后续行字段数变化 → `frames_bad++` 不产出（§3.3）；
  - 坏字段（`strtof` 完全失败 / ERANGE 溢出）→ 置 NaN 并 `parse_errors++`，不丢整行；`strtof` 宽容取数（同字段内数字后接垃圾，如 `1.0:2.0`）不计错。
- 性能注记：行缓冲与字段扫描为线性；`feed` 分块调用不得改变结果（逐字节 feed 与整块 feed 逐字段一致，随单测落地）。

### 4.3 Script（自定义 JS 协议）

脚本契约（QJSEngine 全局函数，用户实现）：

```js
// 输入：bytes 为本次到达的原始字节（Uint8Array，跨调用保持状态由用户负责）
// 输出：本次解析出的通道数值数组；无完整帧返回空数组
function parse(bytes) { ... }
// 可选：清状态（协议切换/串口重开时由引擎调用）
function reset() { ... }
```

- 引擎侧保证：喂入顺序与串口到达顺序一致；错误即捕获、不崩溃；单次执行超时 100ms 强制中断（可配）。**超时中断的实现前提（R-14 spike，编码阶段验证）**：`QJSEngine::setInterrupted()` 仅在解释器安全点生效，且 Qt 未承诺跨线程调用安全——spike 必须实测 `while(true){}` 死循环能否被**解析线程内**的定时器中断；不可靠则降级方案二选一：独立进程执行脚本 + 超时 kill，或仅记录告警不强制中断（需 Grayson 确认取舍）。
- **信任边界**（R-14）：QJSEngine 无安全沙箱，脚本以进程权限运行。明确约定：**脚本由用户本人提供，视为可信输入**；产品不提供、不鼓励加载来历不明的脚本（写入 README 安全说明）。
- **依赖归属**（R-14）：QJSEngine 属 `Qt6::Qml` 模块而非 Core——技术栈与打包预算计入 `Qt6Qml.dll`（约数 MB），第 1 节技术栈表已同步。
- **QJSEngine 实例归属**：解析线程持有唯一的执行实例；GUI 脚本编辑器的语法检查使用 **GUI 线程内独立的临时 QJSEngine 实例**（只做 checkSyntax，不复用、不共享任何对象），两实例零交叉，杜绝跨线程访问。
- 编辑器提供错误行号定位与 2 个内置示例（固定 4 字节 float 帧 / ASCII CSV）。

### 4.4 协议热切换的跨线程同步（阻塞项 #5 落实）

- 切换入口只在 GUI 线程/CLI，切换动作只在解析线程执行：GUI 向**控制命令邮箱**（互斥锁保护的命令队列 + 条件变量）投递 `SwitchProtocol` 命令。
- 解析线程在每个批次边界检查邮箱：收到切换命令 → 停止取数 → 旧 parser `reset()` 并销毁 → **清空 SPSC 环形缓冲**（读写序号对齐，丢弃计数累加）→ 构造新 parser（Script 协议此时重建 QJSEngine 实例）→ 恢复取数。
- 通道数变更、脚本重载走同一命令通道，复用同一暂停-重建-恢复时序。

### 4.5 RawData

官方另有 RawData（不解析纯透传）。**v1.0 的"串口调试助手模式"等价实现为：协议选 RawData 时不建 ChannelStore、仅走接收区显示**（接收区显示模型见 8.2），随 F-01 自然覆盖。

## 5. GUI 设计与波形渲染

### 5.1 GUI 视觉规范（Glassmorphism，Grayson 2026-11-16 指定）

> 参照实现：Grayson 的 git-helper（PyQt6）——真玻璃拟态（抓桌面后模糊作为背景）、无边框、自绘标题栏。GayoSpace 沿用同一风格语言，C++/Qt6 Widgets 实现如下：

- **无边框 + 自绘标题栏**：`Qt::FramelessWindowHint`，自绘标题栏含拖拽、双击最大化、最小化/最大化/关闭，右键系统菜单保留；DWM 贴边分屏（Win+←/→）经 `platform/` 层适配（v1.0 可接受缺失，进移植清单）。
- **真玻璃背景**：窗口半透明（`WA_TranslucentBackground`），背景 = 抓取窗口后方桌面区域（`QScreen::grabWindow`）→ 高斯模糊 → 缓存为位图；触发重抓时机：窗口移动/缩放结束、系统壁纸或显示器变更，移动过程中复用旧背景（性能优先）。**多显示器 / DPI 缩放场景**：抓取目标屏为窗口所在屏（`screen()`），DPI 缩放按 devicePixelRatio 处理；HDR 场景按 SDR 抓取（色彩偏差可接受）；异常（抓取失败）回落纯色主题。
- **毛玻璃面板**：内容面板用 QSS `rgba` 背景 + 圆角 + 1px 半透明描边，叠在模糊背景上。
- **玻璃浓度可调**：沿用 git-helper 的"玻璃浓度"参数（模糊半径 + 面板透明度），写入会话配置。
- **性能模式降级**（PID 调参场景保命开关）：开启后停用实时重抓（用启动时缓存背景或纯色主题），波形页保持全速。开关与会话配置一起记忆。
- **全特效不达标的降级路径**（评审 D 项）：性能基准以**默认配置（全特效）**为判定基准；若不达标 → 依次执行 ①玻璃浓度默认值下调（模糊半径减半）②背景改为静态壁纸模糊缓存（启动抓一次）③默认开启性能模式——每级降级记录进测试报告，P99 < 50ms 判据本身不动。
- **Qwt × 透明背景兼容性 spike（验证项 #1，已顺延）**：Qwt canvas 默认不透明，需实测 `setCanvasBackground(Qt::transparent)` + `WA_TranslucentBackground` 在玻璃面板上的效果与性能；不满足则波形页局部降级为不透明底板（视觉让位性能，方向提前定死）。验证结论回填本节。
  **2026-12-05 状态（第 67 轮评审 R-351，方案 b）**：spike 在本轮未执行——GUI 骨架期未引入 Qwt，波形为 `QPainter` 正弦占位，面板标签写「F-05 · 自绘」。**Qwt 依赖与本节 spike 必须在接 core（SessionController 接线）之前完成**；在完成前，波形页不得对外声明已用 Qwt。
- UI 代码含合规字符串（AGENTS.md 第三节）。

### 5.2 波形渲染选型对比（结论：Qwt）

| 方案 | License | 实时性能 | 工作量 | 结论 |
| --- | --- | --- | --- | --- |
| QCustomPlot | **GPLv3 / 商业双许可** | 优 | 低 | **排除**：GPL 传染，与本项目 MIT 冲突 |
| Qt Charts | GPLv3（开源版） | 良 | 低 | 排除：同上 License 顾虑 |
| Qwt | **已核对**：Qwt License v1.0 = LGPL + 例外①子类化 Qwt 控件不构成衍生作品 ②静态链接不构成衍生作品（出处：https://qwt.sourceforge.io/qwtlicense.html ，核对日 2026-11-16） | 良（8ch@1kHz 实践充分） | 中 | **定稿采用**；动态链接，列入 THIRD-PARTY-NOTICES |
| QPainter/QOpenGLWidget 自绘 | 无依赖 | 优（上限最高） | 高 | 备选：Qwt 实测不达标时启动（DoD 2.3 性能基准不通过即触发） |

### 5.3 波形交互功能落点（PRD F-05 逐项）

| PRD 功能 | 实现落点 |
| --- | --- |
| 缩放/平移 | QwtPlot zoomer/panner，作用于时间窗与幅值轴 |
| 自适应 | 双击画布回到"跟随最新 + 自动幅值"模式 |
| 暂停/恢复 | **冻结显示、采集照常**（与接收区暂停语义一致）；恢复时跳到最新 |
| 通道开关/颜色 | 波形页侧栏开关 + 颜色选择，写入会话配置 |

## 6. CLI 输出契约（稳定契约，向后兼容承诺自此版起）

```
用法（v1.0 三类场景，对应 PRD F-07；list-ports 经 2026-11-16 Grayson 批准加入）：
  gayospace-cli capture --port COM3 --baud 115200 --protocol justfloat|firewater|script [--script file.js]
                    --channels N [--rate FS] (--duration SEC | --samples COUNT) --out data.csv|data.json [--hex-echo]
  gayospace-cli send --port COM3 --baud 115200 --data "01 02 03" [--hex] [--repeat N --interval MS]
  gayospace-cli list-ports    # 枚举可用串口（JSON 输出：设备名、描述、硬件 ID），供 Agent/脚本探测
  gayospace-cli --version
```

- **`--rate FS`**（R-06）：采样率 Hz，capture 可选；缺省时 JSON 输出 `t_index`（样本序号）替代 `t_ms`（时间基准语义见 3.4——宁可显式缺省，不静默失真）。

> 二进制定名 `gayospace-cli.exe`（2026-11-18 R-04）：与 GUI `GayoSpace.exe` 在 Windows 大小写不敏感文件系统上无法同目录共存，故 CLI 不得命名为 `gayospace.exe`。

- **`--out` 对 capture 为必选**（评审 #9）：省略 = 参数错误，退出码 2。理由：stdout 仅人类可读进度/日志，结构化数据只落文件，管道判读永不混入噪声。
- **带值选项词法（R-141/R-160，2026-11-28，capture/send 共用，实现在解析器 `takeValue`）**：带值选项的值不得以 `--` 开头，一律退出码 2（`--data --hex` 若吞值会按字面发送且 flag 失效 = 静默错发；负数值 `-1` 不受影响，仅拦双横线）。当前不提供转义写法；send 的特殊性仅在于 payload 可能真以 `--` 开头（§6.1 第 1 条）。
- JSON 输出 schema（capture）：

```json
{
  "meta": {"tool": "gayospace", "version": "1.0.0", "port": "COM3", "baud": 115200,
           "protocol": "justfloat", "channels": 8, "rate": 1000, "started_at": "2026-11-16T12:00:00+08:00"},
  "samples": [{"t_ms": 0, "ch": [1.0, 2.0]}, {"t_ms": 1, "ch": [1.1, 2.0]}],
  "stats": {"rx_bytes": 320000, "dropped_bytes": 0, "rx_dropped": 0, "parse_errors": 0}
}
```

- `dropped_bytes` = 写侧满载跳过的未读字节（丢旧）；`rx_dropped` = 写侧在读侧拷贝期间（owner CAS 获取失败）丢弃的新到字节（R-34/R-59 定稿，语义对照见 docs/ts-pipeline-concurrency.md §2.2）；`parse_errors` = 解析错误帧数。三者独立计数。
- **`rx_bytes` 口径（R-86，2026-11-23 定）**：= `ring.writePos() + ring.rxDropped()`，即**串口收到的总字节**（接纳入 ring + 满载被拒）。CLI/GUI 不得各自解释——组合规则以本节为准，`PipelineStats.ringBytes` 只含 writePos 部分，组装点在 CLI。

- `t_ms` = round(frame_index × 1000 / rate)（R-06 时间基准语义，见 3.4）；`--rate` 缺省时该字段改名为 `t_index`（原始帧序号）。
- **JSON 通道值 NaN/±Inf 输出 `null`**（R-116，2026-11-24 Grayson 批准）：JSON 标准不允许 NaN/Inf 字面量，输出 `null` 与 CSV 空字段语义对齐；调用方解析时需区分 `null`（无效样本）与数值。

- CSV：首行 `t_ms,ch0,ch1,...`；`--rate` 缺省时首列改名 `t_index`（与 JSON meta 同规则，R-40 统一口径），NaN 输出空字段。
- **退出码边界**（评审 #9）：`0` 成功（**个别帧 parse_error 是统计项，计入 `stats.parse_errors`，不影响退出码 0**）；`2` 参数错误；`3` 串口错误（打不开 / 中途断开——capture 且重连失败、send 即刻（见 §6.1 R-143），R-156 / **端口被 GUI 或其他程序占用** / **写失败或写超时（含 drain 超时，R-130，send 路径见 §6.1）**）；`4` 协议致命错误（**仅两类：脚本抛出未捕获异常、脚本执行超时被强制中断**）；`5` IO 错误（落盘失败）；`130` 用户中断（Ctrl+C，已收数据照常落盘后退出——**"落盘"仅 capture；send 无落盘**）。Agent 调用方判定：退出码 0 且 parse_errors 少量 → 可信数据；退出码 4 → 脚本问题，重试无效；退出码 3 → 环境/占用/写通路问题（capture 数据侧可换端口重试；send 写失败需区分端口与驱动状态）。
- **130 的实现约束**（R-13）：Windows 控制台 Ctrl+C 需 `SetConsoleCtrlHandler`——平台 API，实现收敛 `src/platform/` 并同步第 11 节符号表（已登记）；禁止在 core/cli 内联平台调用。
- **JSON 流式写**（R-13）：samples 不全量驻留内存（10 分钟 × 8ch × 1kHz ≈ 30~60 MB 文本）；实现为**流式分段写**——`meta` 行 → 逐帧 sample 行（JSON Lines 语义，外层包装保持单文件合法 JSON：逐段写 `"samples": [` + 行间逗号 + `], "stats": {...}` 收尾）。CSV 天然流式。`--duration` 上限 3600 秒（防呆，超出即参数错误退出码 2）。
- 完整性：异常退出时已解析数据必须落盘（**原子写语义修正，R-13**：临时文件写完 → `MoveFileEx(MOVEFILE_REPLACE_EXISTING)` 覆盖目标——原文"临时文件 + rename"在 Windows 上目标已存在时 `QFile::rename` 返回 false，重复执行 `--out data.csv` 必失败；`MoveFileEx` 调用收敛 `platform/`，符号表已登记）。
- **端口占用提示**：CLI 打不开端口时错误信息注明 `(may be held by another program or the GUI)`（R-331 起英文，全 ASCII）。

### 6.1 send 契约（R-124，2026-11-25 Grayson 拍板七项；批次③）

1. **编码**：无 `--hex` 时 `--data` 按字面 UTF-8 原样发送（含空白字符），**不做**隐式 hex 识别——`"01 02 03"` 是 8 字符还是 3 字节属经典歧义，禁止靠猜（防静默错发）。**值以 `--` 开头**的通用词法限制见 §6（R-141/R-160，退出码 2，无转义写法）——send 是该限制最易触发的子命令（payload 可能真以 `--` 开头），需要该字面量时须另立 `--data=...` 立项，勿用吞值兜底。
2. **`--hex` 词法**：接受 `[0-9A-Fa-f]`，空白/逗号作分隔，`0x` 前缀可带；**奇数位（每字节须 2 位）拒绝**——退出码 2，报"每字节须 2 位"（`1` 究竟补位成 `0x01` 还是截断有歧义）；空串/只剩分隔符 → 退出码 2。
3. **`--repeat` / `--interval` 边界**：`--repeat` ∈ [1, 100000]，越界退出码 2；`--interval` ∈ [0, 86400000]（24 h 防呆上界，R-157——`qint64` 收、下游 `QTimer::setInterval(int)` 用，无上界则越 int 窄化为负、定时器静默不启动；对照 `--duration` 3600s 防呆先例），越界退出码 2；`--interval` 缺省 0 且允许 0（连发不等待，**不沿用 GUI 的 100ms 下限**——CLI 无人工操作约束）；`--interval` 出现但 `--repeat` 缺省 = 只发 1 次，不报错。**计时起点（R-155 连带）**：`--interval` 从**上一轮排空确认后**起算——逐轮排程下"上一轮未排空就计间隔"会让间隔形同虚设。**实现约束（R-129）**：批次① 已合并解析器 `--repeat` 谓词仅有下限（`v >= 1`），批次③ 必须同步收紧为 `v >= 1 && v <= 100000` 并补上界向量（`--repeat 100001 → 2`、`--repeat 100000 → 放行`；解析层断言，不真跑发送）。
4. **写失败判定（R-139 修订，2026-11-25）**：**写路径上报写失败 → 退出码 3**（触发条件：底层 `writeBytes` 返回 < 0；**零进展不设独立窗口**——由第 5 条本轮截止统一兜底，见下，R-215/R-216）；部分写（< 待发长度）由写路径内部续写剩余，**不重发**已写部分——判定主体是 SendQueue/SerialChannel 写路径（§8.1），CLI 只消费其上报结果；`writeBytes` 返回值语义归 `ISerialTransport`（CLI 禁止直连，见本节写路径架构条）。**结构约束（R-181，2026-11-28）**：① 部分写续写**不得跨条目交错**——当前条目未写满前**不得**把后续条目的字节填进去（把队列拍平成大 ring 的实现会让新条目与未写完的尾巴交织 = 比"重发"更隐蔽的错发）；② `pendingWriteBytes` 单一权威在 `SerialChannel`，`SendQueue` 只持"当前条目 + 已写游标"，**不得**另存"在飞字节"计数（两处各算必漂移，且只在断线/超时低频路径暴露）。**零进展窗口已并入本轮截止（R-215 方案 a，2026-11-30 Grayson 批准；R-216 同批删除"总超时 5 s"表述）**：确认粒度随 payload 变化（256 B → 单次确认；1 MB → 首确认块不小于 19 KB，8s/20s 检查点均零回调，`tools/r170_probe --report-at` 可复现），任何固定窗口都会被某个 `(payload, baud)` 组合误杀（5 s @1200 baud 的误杀线实测 ≈650 B）——故 CLI 侧**不设**独立零进展窗口，**每轮总量截止（第 5 条公式）是唯一上限**；"确认永不来"由它兜底：超窗 → 清队列、退出码 3、stderr `drain timed out after <N> ms`（R-221）。GUI 通道层的零进展出口见 §8.1（窗口与截止同源同值，R-215 连带）。**R-179 的告诫保留有效**：任何"无增长即失败"的短窗实现都是必然误报——新方案下它的复发形式是"把窗口改回固定值"，SendSession 矩阵 **F 组**假时钟用例（1200 baud + 800 B，假时钟 6.2 s 处不得超时、推进到 13.8 s 才 drain timeout）是回归锁（R-281：字母表载体在本节第 5 条末尾，评审文件里的临时表不作为引用依据）。**stderr 三关键词（R-221，2026-11-30）**：写失败 `write failed`（驱动写错误 `drain() < 0`；**未打开经通道不可达**——`write()` 非 Connected 入队前即返 `NotConnected`（R-250）、`drainOutbound()` 自带 Connected 前置（R-237），仅 `SendQueue` 直调可达、不设验收用例，R-252）／轮内断线 `connection lost during send`（等待中 `closed()`，R-143；R-250 连带：`write()` 返 `NotConnected` 同映射本文案，不设新关键词）／本轮截止 `drain timed out after <N> ms`（截止到点且未排空）——三者**互斥**、退出码统一 3，靠文案区分端口与驱动状态（兑现 §6 表"send 写失败需区分端口与驱动状态"），fake 可测、无需真机。
5. **退出前 drain（R-127 修订，2026-11-25；R-155 排程口径 + R-162 每轮截止，2026-11-28）**：**repeat 逐轮排程（方案 A）——CLI 侧串行：入队第 N 轮 → 等排空 → 等间隔 → 入队第 N+1 轮；队列同时在飞 ≤ 1 条**（`--repeat 100000` 因此永不撞 §8.1 深度 64，队列满对 CLI 为不可达分支；批量入队方案 B 否决——`--interval` 语义崩坏 + Ctrl+C"已发出的不撤回"无可判定 + 内存峰值违背防呆初衷）。**每一轮入队后均循环等待至 `roundSettled() != RoundState::NotYet`，出循环后按三值分流：`Settled` → 计入 N、进下一轮；`WriteFailed` → `write failed`；`Disconnected` → `connection lost during send`**（R-251，2026-11-30：原写"等待至 `== Settled`"与同段骨架互斥——照首句实现，断线/写失败会被当成"还没排空"空转到截止、`drain timed out` 顶掉真因文案，R-237 刚修好的东西从文档侧复发；R-240 只换了判据出口，没发现"等它变成 Settled"这个谓词本身就是错的；五合一定式仍是唯一出口），截止时间 = `max(1000, 本轮字节 × 10 / 波特率 × 1000 × 2 + 500)` ms（8N1 每字节约 10 bit；**"总量"钉死为"本轮字节"**——按 `repeat × payload` 理解会把首轮截止放大到分钟级，如 100000×9 B @9600 ≈ 937 s，比不设截止更糟）。**实测锚点（R-170 回环手测，2026-11-30，CH340 COM3 TX↔RX 短接；探针源码与复现参数见 `tools/r170_probe/README.md`——8N1 / 单次 `write` / 计时起点 = `write` 返回，换芯片/驱动必须复测，R-224）**：256 B @115200 首确认 17.2~18.6 ms、@9600 201 ms、@1200（1024 B）8.02 s——**确认跟踪的是驱动→芯片的递交过程（≈75% 线速 @115200/9600、≈92~94% @1200），尾部恒定 ≈60 B——五组数据反推 56~63 B 自洽，正解是**一个 64 B USB 批量包尚在"驱动→芯片"递交途中**（非片内 FIFO：其容量不随波特率变化，且 32 B 量级解释不了 60 B；原"115200 ≈ 41 B"是首跑未扣 `write()` 调用耗时的产物，R-229/R-240 措辞勘误）；比值随 payload 变小而变小即由此而来：drain ≈ (payload − 60) × 10 / baud，256 B 得 0.77、1024 B 得 0.94，是同一条式（R-222/R-229 归因修正）**——把 `bytesWritten` 当"已上线"语义用（如 GUI"发送成功入历史"）时须按"递交完成"理解；256 B 触发**单次** `bytesWritten` 回调（无碎片确认，"本轮已接受"按累计记账不受回调次数影响）。**确认模型 = 整批一次回调（R-244，40 KB @9600 实测定型）**：每次 `port.write()` 对应一次 OS 写完成、Qt 整批发**一次** `bytesWritten`——40 KB 首确认 42.70 s ≈ 1.0× 线速（块模型预测 ~21.5 s，被否定；256 B 亦单次回调）。三个推论：① "首确认块 ≥19 KB"的正确读法是"20 s 内已递交 ≥19 KB、零确认"；② 大 payload 期间 `pendingWriteBytes()` 恒等 payload——GUI 勿拿它做进度条（或按"已递交估算"另算）；③ 截止公式的 ×2 **不是安全裕度、是必需的 2 倍**——大 payload 实测 ≈1.0× 线速，2 倍即全部头部余量，"优化"掉即 1 MB 级误杀；`write()` 传 1 MB 仍**全量接受**（Qt 内部写缓冲无上限）——**部分写路径真机不可达**，"续写不重发"用例仅服务 fake 注入面，SendSession 不再为其加码；1 MB @9600 下 `--report-at 8000` 与 20 s 超时点均零回调（rx 分别 7.6 KB / 19.1 KB）——**20 s 内已递交 ≥19 KB、零确认**（R-228/R-244 修订：整批模型下这不是"首确认块 ≥19 KB"——确认是整批一次、到点才来，20 s 零回调只说明"已递交未确认"）——**固定窗口对小 payload 之外的任何场景都不成立**（R-240 勘误：看门狗已删，本句原主语失效；总量截止公式随字节线性放大、恒保守，不受此限）；1200 baud 下 800 B 首确认 6.15 s，约 650 B 起 5 s 看门狗即误杀合法发送（实测；零进展窗口已并入本轮截止，见第 4 条，R-215 已落地）；**任一轮超时 → `close()`、退出码 3，最后一轮不单独叠加截止**（R-162 结论不变、理由随 R-215 更新，R-240：轮间与轮内现在都只有本轮截止一道闸——若中间轮无截止，"payload 进系统缓冲但 `bytesWritten` 不来"这一种卡死将永久挂住，Ctrl+C 之外无出口。**清场 API（R-261，2026-11-30 Grayson 拍板选 a：契约改口，不补 `clearOutbound()`）**：清队列的唯一公开入口是 `close()`——CLI 超时即 `close()` + 退 3（清队列由 `close()` 承担，进程随后退出）；GUI 超窗同样 `close()` 后由上层报错并重开；SendSession 超时组用例的清场亦为 `close()`。**`sent N of M rounds` 口径**：`Settled` 计入 N、半轮不计入；第 k 轮 `write()` 被 `NotConnected` 拒 → 等价 `sent (k-1) of M`（R-261/R-263）。）**实现约束**：不得以单次 `waitForBytesWritten(1000)` 判定排空——Qt 语义是"一次 payload 写出即返回"，多帧数据下会提前返回 true（正是要防的"报成功但没发出去"）；`flush()` 在前，仅用于把已入队数据推给内核。**等待形状（R-175，2026-11-28）**：等待期间**必须驱动事件循环**（`QCoreApplication::processEvents(QEventLoop::AllEvents, 切片毫秒)`）——`bytesWritten` 由串口 notifier 在事件循环中派发，**无事件循环则永不 emit**；**禁止纯 `sleep` 忙等**（fake 同步 emit 上全绿、真机每轮必等到截止退 3 = "报失败但其实能发"，R-127 的镜像）。切片 ≤ 50 ms，保证 Ctrl+C 与截止判定及时。**循环骨架（R-194，2026-11-29；R-220 每拍都要 drain；R-237 改正次序：先判据、后 drain）**：`while (!排空 && !超时) { 分流 roundSettled()（非 NotYet 即出循环，走各自成功/错误路径）; channel.drainOutbound(); processEvents(AllEvents, 切片≤50ms); QThread::msleep(1~5); }`——**判据在先、drain 在后**（R-237：若先 drain，断线后 `writeBytes` 返 −1 会把粘滞 `writeFailed` 置上，`roundSettled()` 的 Disconnected 判据被短路成 WriteFailed——DoD ③ 的 `connection lost during send` 文案不可达；`drainOutbound()` 自带 `state()==Connected` 前置，断线后调用幂等空转）。R-220 的真实要求是"**每拍都要 drain**"（真机 `write()` 全量接受、确认只把 pending 减到 0；fake 部分接受场景靠它把剩余字节续写完——没有这一拍，部分接受后剩余字节永远躺在 `m_current` 里等到截止退 3，"不得判成功"和"应该继续发完"是两件事），不是"drain 必须在判据之前"——"禁纯 sleep 忙等"指禁"只 sleep 不泵事件"，**不是禁 sleep**：不 msleep 会 100% 占满一核；"切片"是 `processEvents` 的 maxtime 参数，轮询间隔是 `msleep`，两者勿混。**`pendingWriteBytes()` 口径（R-167 定式，R-176 补语义，2026-11-28）**：语义 = 已接受字节 − 已确认字节；**但它是写路径独立维护的增量值**（接受 `+= n`、确认 `-= k`、关口 `= 0`），**不是两个累计量的 getter**——两个累计量若作为 getter 暴露必须**同会话生命周期**（同清同留），不得一清一留（否则重连后 pending 恒为负，`== 0` 永假，每轮必超时退 3）。`open()` 成功、`close()`、`closed()` 三处归零（GUI 重连成功后不清零会挂幽灵"待发"值）；**归零后迟到的 `bytesWritten` 一律丢弃**（R-193 钉死单选：clamp 会让后续确认继续参与计算、把口径漂移掩盖掉，更危险；clamp 仅作实现更省事时的等价兜底，且注明不得用于掩盖下溢。跨线程 queued connection 下"信号已 emit、投递未到"是常态。**R-254 收窄兑现口径**：实现只保证"`pending <= 0` 期间到达的确认丢弃"；跨连接迟到确认被真正隔离依赖**同线程亲和**（§8.1 已要求——同线程信号是直接调用，不存在投递延迟），跨线程 queued connection 的投递窗口不在本契约内，GUI 不得依赖它；如需更强隔离须引入连接代号（epoch），`bytesWritten` 不带 epoch 时只能做到"每次归零后丢弃第一颗"，不精确，暂不做）。**排空判据写 `<= 0` 而非 `== 0`**（防御性：任何漏算退化成"提前判排空"而非"永远判不空"——前者可被发现，后者只能靠用户投诉）。**排空成功判定（R-186 + R-195 合并定式，2026-11-29，P1）**：一轮"排空成功" ⟺ **本轮已被接受的字节数 == 本轮 payload 长度** ∧ `SendQueue::empty()` ∧ `pendingWriteBytes() <= 0` ∧ `state() == Connected` ∧ `!writeFailed()`。**首项是主判据**（记账在 `SerialChannel`，R-181②——`SendQueue` 只报 `drain()` 返回值，不另存计数）：`pending <= 0` 是"差值等于零"，在三种场景下为真而**并没发完**——① 断线归零（R-186：等待循环 `processEvents()` 派发 `closed()`，R-176 随之把 pending 清成 ≤ 0）；② 本轮还没有字节被接受（接受 0 − 确认 0 = 0，第一次判定即成立 → **零字节发出、退 0、`sent 1 of 1 rounds`**）；③ 写失败已清场（`drain()` 返 −1 → `clear()` 清队列并置标志——**错误路径不动 pending**：归零只做 open 成功/close/closed 三处，不给"同一次连接内的对账"开第四处写入口（R-273 选 a，2026-11-30 Grayson 评审推荐：原"错误路径归零 pending"描述的是不存在的行为，实现从未清过；半路失败残留的待发值由 GUI 收到 `WriteFailed` 后置灰提示重开兜底），写错误不拆连接、state 仍 `Connected`——此时 `writeFailed()` 是唯一知道真相的人，**`!writeFailed()` 独立排除 ③、与 pending 无关**）。首项同时排除 ②③；**`state() == Connected` 排除 ①**（断线归零只靠它排除，`!writeFailed()` 对 ① 无作用）；**`!writeFailed()` 排除 ③，并兼作"上一轮失败后尚未 `resetFailure()`"的闸门**（标志粘滞跨轮，R-198①——勿以"本轮"修饰它，R-214）；`empty() ∧ pending <= 0` 是对账复核。**首项记账的复位点（R-208，2026-11-30）**：① 每轮 `enqueue` 前清零；② 只累计 `drain()` 返回值 ≥ 0 的部分（−1 不计入，写失败清场后不得残留上轮余量）；③ 判据**保留 `==` 不是笔误**——它是复位 bug 的探测器：记账若写成"自 `open()` 起累计"，第 2 轮起每轮必等到截止、退 3、`sent 0 of M`（响亮失败，一条多轮用例即暴露）；若为"容错"改成 `>=`，同一 bug 翻成第 2 轮零字节判成功（静默假成功，CI 与 DoD ④ 均抓不住）。**不得只看 pending**——后果 = "什么都没发、报成功、退出码 0"（R-127/R-186/R-195 同类，本项目最贵的一类错，CI 与 DoD ④ 均抓不住，只能靠判据写对）。**配套用例（进 SendSession 矩阵，无需真机；口径以本条末尾字母表为准，R-296 勘误）**：A) 入队后**不推进确认**直接判定 → 不得判成功（防"`write()` 返回 Accepted 即算完"；零接受归 E 组，R-294）；B) `m_writeFails` → `drain()` 返 −1 → 退 3、不得判成功（防 ③）；C) **零接受停滞**：`m_writeAcceptLimit = 0`——部分接受（limit > 0）会被 `drain()` 单拍内追平（accept > 0 不 break）、**不构成跨拍停滞**（R-191/R-296：原"只接受 N < size、pump(N) 确认追平"场景在 fake 上不可构造），**停滞期间每拍零进展、观测载具 = `m_writeCalls` 增量 = 拍数（R-288），置回 `kAcceptAll` + `pump(N)` 确认追平后判成功**（R-220：C 的语义是"继续发完"，不是"原地等截止"）；D) R-186 场景：第 2 轮写入一半、等待中途 `simulateDisconnect()` → 断言退 3、`sent 1 of 2 rounds`（非 2 of 2）、stderr 含 `connection lost during send`。**不得用 `QSerialPort::bytesToWrite()` 代替**——其语义是 Qt 内部缓冲、不含驱动内排队，部分平台驱动收下即归零，会重现 R-127 假成功。§8.1 中 `bytesWritten` 驱动逐块写出是 GUI 管道的**推进器**用法，与本条**对账器**用法并存不冲突（同源不同职）。**SendSession 矩阵字母表（R-281，2026-12-01；矩阵编号的唯一契约载体，评审文件临时表不作为引用依据）**：A 已接受未确认不得判成功（防"`write()` 返回 Accepted 即算完"——未排空的直接证据是 `pendingWriteBytes()` 非零；② 零接受归 E 组，R-294）／B 写失败／C 零接受停滞（观测载具 = `m_writeCalls` 增量——bare `drainOutbound()==0` 是恒真陷阱：队列空、零接受都返 0，R-288）／D 半轮断线／A′ 断线→写→重连（零补发，R-250）／B′ `Settled` 非终态（R-253，**归 test_serial_channel_write.cpp，不重复建置**）／C′ 连发两轮（R-265，**同上**；会话侧效果由 J 组体现）／D′ open 失败后写（R-263）／E 超时清场（R-261 选 a：`close()` 承担）／E2 第 2 轮截止量纲锁（第 2 轮起点非零时仍按"已过时长 ≥ 截止时长"判超时——量纲写成绝对时刻会让第 2 轮起提前误杀，R-291）／E3 超时清残留（全收未 `pump` → `pendingWriteBytes()` 先非零 → `close()` 后归零；CLI 级"清场清掉残留"的唯一有分辨力证据，R-293）／F 低波特率双检查点（1200 baud + 800 B，**R-215 回归锁**）／G 轮间 Ctrl+C（第 1 轮排空后）／G′ 轮间 Ctrl+C（第 2 轮排空后，R-332）／H 轮内 Ctrl+C（R-164/R-173；**不 `close()`**——`close()` 是超时清场的专名，Ctrl+C 即退进程由析构兜底，实现细节不入契约，R-286）／I 间隔起算点（R-155；**零点 = 观测拍**——`roundSettled()` 首次非 NotYet 那拍传入的 nowMs，R-287）／J stdout+泵（R-175）／K Ctrl+C 在已排空未观测窗口（`N` 以会话**观测到的** `Settled` 为准——确认已到但未观测的轮不计入，少计不假成功；与 R-287 观测拍同源，R-292）——本文件（TS:296 等）、排程器结构条、DoD ⑧ 的组引用一律用字母，禁用数字序号（数字序号已实证漂移过一次：低波特率组曾在第 51 轮排第 9、R-261 插入 E 组后变第 10，TS 没跟）。
6. **Ctrl+C（130）**：中断后续 repeat 轮次，已发出的不撤回，退出码 130（与 capture 一致：用户中断 ≠ 成功）。
7. **stdout**：仅人类可读一行（如 `sent 9 bytes x5`，全 ASCII——Windows 936 代码页下非 ASCII 字符乱码，R-135；**R-331（2026-12-02）：stderr 诊断同样全 ASCII**，参数/编解码/open 失败/落盘失败一律英文，理由同 R-135——本条原只约束 stdout，导致占用提示在 936 控制台乱码），**不加** `--out`/JSON（send 无结构化数据落盘需求，加即扩契约）。**失败路径计数（R-164）**：退出 3/130 时 stderr 须含 `sent N of M rounds`（已成功轮次/总轮次，单轮 = `1 of 1`）——**仅完整排空的轮次计入 N**（半轮 = "未完成轮"不计入，R-173；**且 N 以会话观测到的 `Settled` 为准，与 R-287 观测拍同源：已排空但未观测的轮不计入——少计只把调用方推回保守重发，不多计成假完成，K 组锁现状，R-292**；与"已发出的不撤回"并存：半轮字节已发出但不作完成轮计数，调用方重试策略据此区分）。**失败且零轮完整排空时输出 `sent 0 of M rounds`**（单轮失败 = `sent 0 of 1 rounds`，R-182——勿写成 `0 bytes of 1 round` 之类）。send 无落盘，失败后调用方唯一可观测面是 stderr；缺计数则"发到一半失败"只能整单重试 = 重复发送前 N 轮。
- **send 期间断线（R-143，2026-11-28）**：send 会话**禁用自动重连**——中途拔线即走写失败路径：立即清队列 → stderr 含 `connection lost during send` → 退出码 3，**不做重连**（设备复位后接着发剩余半截数据 = 静默错发，与"不重发已写部分"同源原则）。**接线约束（R-159）**：`SerialChannel` 默认 `m_autoReconnect = true`，CLI send 接线须**显式 `setAutoReconnect(false)`**，否则 DoD ③ 文案不可达（R-143 原样复发）。GUI 定时发送不受此条约束（§8.1：断线清队列 + 停定时）。
- **排程器结构（R-163，2026-11-28；R-272 修订，2026-11-30）**：repeat 排程循环（**每轮截止 + 轮间隔计时 + Ctrl+C + 退出码映射**——**唯一上限 = 每轮总量截止（§6.1 第 5 条），CLI 侧不存在第二个计时器**（R-215 方案 a 已删 5 s 零进展看门狗，照旧规格实现会把 1200 baud / 800 B 的合法发送在第 5 s 误杀退 3，实测误杀线 650 B））**不得写在 `main.cpp`**（`cli/` 不计行覆盖率、Catch2 拿不到，唯一验证手段会退化成"真机跑一遍"）——落地为 `SendSession`（cli-core，对齐 `CaptureSession` 形状：`tick(nowMs, exitCode, error)` + `requestStop()` + 假时钟注入 + 注入 `SerialChannel&`），用例矩阵 = **§6.1 第 5 条末尾字母表 A~K（字母表全集，含派生组）**（R-298：本段只做指针、不枚举成员——与 TS:305 同规矩，枚举即漏点、已实证漏过一次；**本段只增不改：新增组只加字母、不回写此处**；R-272：不引用历史编号 R-142——"五断言组"第三条就是已删的看门狗，引用现存条款；R-281：组号一律用字母表，不用数字序号）。**正交性（R-272）**：`tick` = **一拍**（与 `CaptureSession` 同形：非 QObject、返回 `bool`、`main` 轮询），**等待循环不塞进 `tick`**——若塞进去，`nowMs` 成了入参常量、截止永不触发（或死循环），F 组假时钟用例（须在一拍内推进时钟）根本写不出来。**文案归属（R-275）**：三关键词（`write failed` / `connection lost during send` / `drain timed out after <N> ms`）与 `sent N of M rounds` / `sent N bytes xM` 由 `SendSession` 产出（结构化结果 + `errorText()` / `summaryLine()`），**`main` 只写流**——`main.cpp` 拼串则 Catch2 断言不到，DoD ⑦ 的"fake 可测"退化成真机验（R-226 同族空转）；矩阵含三条关键词的逐字断言。**事件泵注入（R-175；R-297 勘误）**：`tick(nowMs, …)` 内部调**构造注入的 `PumpFn`——必须由 `main` 注入**（无默认实现，形状见下条驱动形状）；用例可注入计数泵，断言"每次 tick 都泵了"——把"忘调"变成红灯而非真机偶发。**泵的 maxtime 禁传 0**：只处理已排队事件、不等 notifier 就绪 = CPU 空转忙等（`bytesWritten` 仍会到，"绿但不该绿"，R-297）。**驱动形状（R-290 拍板 b，2026-12-01；R-317 补桥，2026-12-02）**：`main` 以 `while (true) { if (g_interrupted) session.requestStop(); if (!session.tick(elapsed.elapsed(), code, err)) break; QThread::msleep(5); }` 驱动——**全局标志 → `requestStop()` 的桥只能由 `main` 承担**（`SendSession` 不读全局态，R-286；照 `while (tick)` 单行骨架抄会静默丢 130，DoD ⑧/G/H/K 全失效），这不违反"排程器不写 main"——排程逻辑仍在 `SendSession`；**泵由 `main` 注入**（`processEvents(AllEvents, ≤50ms)`），**不用 QTimer + `app.exec()`**——capture 的事件循环常驻路径会令 `pump_` 沦为死代码，两路对注入面的要求正相反、只能留一条；`PumpFn` **无默认实参**，每个调用点显式交代（测试传 `{}` 空函数，靠 `transport.pump()` 手动推进确认）。**拍周期（R-320，2026-12-02）**：实际每拍 = `msleep(5)` + 泵 maxtime，**名义 55 ms**（不含线程调度抖动与 `msleep` 超时，**不作硬判据**）；`--interval` 的实测值落在 `[interval, interval+110]` 内均属正常（起点与终点各一次拍粒度），DoD ⑥⑧ 引用实测值时附该区间。
- **校验先于开端口（R-128）**：参数校验（含 `--hex` 词法，`cli::encodeSendPayload(data, hex)`——R-321 勘误：原文误写 `SendCodec::decode()`，该符号不存在）一律先于打开端口——任一参数错误即退出码 2，与端口是否可用无关（否则"坏参数 + 忙端口"组合下验收①永远测不出 2）。`encodeSendPayload` 的调用点钉死在 CLI 校验阶段（纯函数、可单测），不在写循环里。
- **写路径架构（R-125，2026-11-25 Grayson 拍板：下沉 core）**：send 写路径经 `SerialChannel::write()` 入队 + `pendingWriteBytes()` 查询，与 GUI §8.1 发送队列共用同一条写路径（队列机制见 §8.1）——CLI 只负责编码 + 排程 + 退出码映射，禁止 CLI 直连 `transport->writeBytes()`（两条写路径的失败语义必然漂移，R-86 同类教训）。
- **占用提示统一实现（R-132；R-303 修订，2026-12-01）**：TS §6 的占用提示由 `formatOpenError(port, kind, detail)` **三参**纯函数落地（`cli/` 内、可单测——`kind` 决定占用提示是否附带；**R-331（2026-12-02）：`detail` 刻意不回显**——它是 core 的 `userMessage(kind)` 中文原文（GUI 展示用），在 936 控制台下乱码，括号内描述改按 `kind` 自产 ASCII，形参保留只为不动三参调用约定），capture 存量路径已随 PR #25 接线补齐（本条原"存量违约"表述过期）；send ④ 接线直接调用同一实现，不各写一份（R-86/R-125 同一原则）。**R-311（2026-12-02）**：占用提示的**唯一产出点是 `cli/formatOpenError`**——`userMessage(AccessDenied)` 自 R-301 起不再带占用提示；GUI 展示打开失败须按 `AccessDenied` 自加同句，不得依赖 `userMessage`。**R-312（2026-12-02；R-319 补例外）**：stderr 诊断行统一 `<子命令>: ` 前缀（`capture: ` / `send: `），由调用点拼——共用函数（含 `formatOpenError`）返回值**不含前缀**（R-302 同源）；**参数/词法层**错误统一 `gayospace-cli: `（与 `CliOptions::parse` 同源，用户无需区分哪一层报的），运行期诊断才用 `<子命令>: `。
- **DoD 验收挂钩**：见 DoD 2.2 CLI 行 send 契约全部条目（R-236/R-246：本条只做指针，不复述、不枚举条数与编号——枚举即漏点，唯一事实源在 DoD.md）。

## 7. 会话配置

- **路径策略（便携模式，R-01 方案 A，2026-11-18 Grayson 拍板）**：v1.0 默认便携模式——会话配置存 **exe 同目录 `./config/`**，崩溃转储存 `./crash/`；启动时对 exe 目录做一次写探测（创建并删除临时文件），失败则回落 `%LOCALAPPDATA%/GayoSpace/` 并**状态栏提示"已切换到用户目录模式"**。注册表零写入、系统目录零写入（对应 DoD 4.3）。
- **回落路径的实现口径**：用 `QStandardPaths::AppConfigLocation`（Qt 6 实测语义：Windows 下为 `C:/Users/<USER>/AppData/Local/<APPNAME>`，**Local 而非 Roaming**——本节原文 `%APPDATA%` 为事实性错误，2026-11-18 修正）。
- **GUI 入口必须设置** `organizationName` / `applicationName` / `applicationVersion`（`main()` 开头），保证回落路径可预测；配一条单测打印实际路径断言前缀。
- 内容：串口参数、协议选择与通道数、玻璃浓度、性能模式开关、波形通道开关与颜色、窗口布局、发送历史（上限 20 条）、CLI 默认参数。
- 损坏容错：解析失败即备份坏文件（`.bad` 后缀）+ 回落默认值 + 状态栏提示（对应 DoD 2.2 会话配置用例）。

## 8. 收发路径设计（阻塞项 #1 落实：F-01/F-02 全量落点）

### 8.1 发送路径

- **发送队列**：`core/serial/` worker 线程内（与 QSerialPort 同线程亲和性）维护 FIFO 发送队列，`writeBytes()` 入队 + 唤醒；`bytesWritten` 信号驱动逐块写出，队列深度上限 64 条（超出拒绝并提示，**GUI 语义**——CLI 逐轮排程（§6.1 第 5 条 R-155 方案 A）同时在飞 ≤ 1 条，不触达此上限），写失败清队列并报错；**断线清队列（R-143，2026-11-28）**：Connected 态丢失（`closed()`）时发送队列立即清空——重连成功后**不补发**断线前积压数据（设备侧状态未知，补发即错发），GUI 定时发送同步停止。**批次③起写路径下沉 `SerialChannel`（R-125，2026-11-25 Grayson 拍板）**：`SerialChannel::write()` 入队 + `pendingWriteBytes()` 为 CLI/GUI 共用唯一写入口（CLI 契约见 §6.1），禁止两条写路径并存。**`write()` 契约（R-207；R-255 修订）**：`write() = 入队 →（仅 Accepted）开轮 →（仅 Connected）同步 drain()`——同一栈内完成，**不依赖 `bytesWritten` 确认信号驱动 drain**（若只由确认信号驱动，断线后无确认即永不 drain：`writeFailed` 永不置位、`enqueue` 一直返 true 堆到深度 64 才拒，R-197 要消灭的"队列满"误报原样复发）；返回值须能让调用方区分"队列满"与"写失败"。**返回值枚举（R-218 四值，2026-11-30 Grayson 批准；R-250 增第五值，同日变更批准）**：`enum class WriteResult { Accepted, RejectedEmpty, QueueFull, WriteFailed, NotConnected }`，`[[nodiscard]] WriteResult write(const QByteArray& payload)`——**值不可合并**：枚举的全部价值就是把 enqueue 的三条 false 拆开；空 payload 虽是 R-144 上游不变量但属二道闸，触发时必须可辨（接线错成 `payload.mid(1)` 后空串入队，报错若写成"队列满"，排查方向直接歪掉）。**`NotConnected`（R-250，P1）**：`write()` 在 `m_state != Connected` 时**入队之前**即返——断线期间/重连中/Failed 态的写入一个字节都不进队列，重连成功后零补发（补发即错发，R-143）。若只靠 `handleTransportClosed()` 清"那一刻的积压"，断线**之后**入队的字节会在重连后被第一条 `drain()` 发出去，且被计入下一轮 `m_roundAccepted` 使 `==` 判据恒假——CLI 表现为等到截止、退 3、`drain timed out`，真因"断线期间入队"被超时文案顶掉。**映射表（CLI 侧）**：`Accepted` → 进等待循环；`RejectedEmpty` → 退 2 + stderr `empty payload`；`QueueFull` → 退 3 + `send queue full`；`WriteFailed` → 退 3 + R-221 关键词；`NotConnected` → 退 3 + `connection lost during send`（**与 DoD ③ 同文案、不设新关键词**——R-221 三关键词区分的是端口与驱动状态，保持不变；GUI 据此把发送按钮置灰）。**`NotConnected` 的前提（R-263）**：它覆盖 `Disconnected / Reconnecting / Failed` 三态，映射到"发送中断"文案预设"**本会话曾 `Connected`**"——`open()` 未成功时调用方**不得进入写路径**（CLI：open 失败即退 3、不开轮；GUI：发送按钮此时应为禁用态），否则将来把 open 失败降级成"警告继续"时，"端口被占用"会被报成"发送中断"、排查方向歪到线缆上。配套用例（矩阵 D）：`open` 失败 → `write("X") == NotConnected` 且 `roundSettled() == Disconnected`（钉死 ① 判据）、不进等待循环。**硬约束：非 `Accepted` 一律不进等待循环**（本轮未开轮或未排空，`roundSettled()` 在整个截止窗口内都不可能 `Settled`，进等待必等到截止、退 3、文案变成 `drain timed out`——把参数错报成端口超时，R-221 的文案区分当场作废）；实现内先比深度再查标志（与 enqueue 同序：队列满 + 粘滞失败态并存时真因是"满"，R-218）。**判据单一权威（R-242）**：`SendQueue` 增 `enum class EnqueueResult { Ok, Empty, Full, Failed } tryEnqueue()`，`enqueue()` 保留为 `== Ok` 薄包装（既有 SendQueue 用例零改动）；`write()` 只做 1:1 映射，**禁止在通道层复刻 enqueue 的三条判据**（两处各算必漂移，R-181② 同型——将来调换 enqueue 判定序，两处立即分叉）。**五合一判据收敛（R-217 方案 A，2026-11-30 Grayson 批准）**：`enum class RoundState { NotYet, Settled, WriteFailed, Disconnected }`，`[[nodiscard]] RoundState roundSettled() const` **无参**——复位点唯一化：通道内部 `beginRound(expected)` 由 `write()` 自己调（`payloadLen` 作参进 `roundSettled()` 会造出第二个候选复位点，R-176 同型），`roundSettled()` 只读。**判据顺序钉死（R-237 修正，2026-11-30；R-259 补第五出口）**：① `Disconnected`（`state() != Connected`）→ ② `WriteFailed`（`queue.writeFailed()`，粘滞跨轮，R-198①/R-214）→ ③ 未开轮返 `NotYet`（R-238 门：`!m_roundActive || m_roundExpected <= 0`——**通往 `NotYet` 有两条路**，此门夹在 ② 与 `Settled` 之间，别把"未开轮"当成末尾兜底的那条，R-259）→ ④ `Settled`（`m_roundAccepted == m_roundExpected && queue.empty() && pendingWriteBytes() <= 0`）→ ⑤ `NotYet`——**Disconnected 必须在 WriteFailed 之前**：写错误不拆连接（R-198），两者同时成立时真因只能是断线；若 WriteFailed 在前，等待循环的每拍 drain（R-220）会在断线后把粘滞标志置上，把真因顶掉——DoD ③/⑤ 的 `connection lost during send` 文案与 R-221 三关键词互斥全作废。原"WriteFailed 在前防拔线后队列空返 Settled"的顾虑由 ① 排除，不依赖顺序。红笔四条（R-278 拆分：前三条验判据真假、第四条验两枚举各归各位）：① 五条全真才 `Settled`；② 断线清场后即使 `empty()` 也必须 `Disconnected`；③ 写失败后**连接仍在**才 `WriteFailed`；④ 断线后 `roundSettled()` 仍 `Disconnected`、`write()` 返 `NotConnected`——**`WriteResult` 里没有也不加 `Disconnected`**（R-250/R-260，勿为"对上文档"给五值枚举开第二次口子）。**R-238 开工前置补充**：`beginRound(expected)` **只在 `Accepted` 分支调用**（非 Accepted 时 `m_roundExpected` 保持 0），且 `roundSettled()` 加"未开轮"门（`m_roundActive` / `expected > 0`）返 `NotYet`——否则空 payload 的 `0==0 ∧ empty ∧ pending<=0` 必然假判 `Settled`（R-195 同族的零字节假排空，且是契约自己写进去的）；红笔补 `write("")` → `RejectedEmpty` 且 `roundSettled() != Settled`。**R-253 `Settled` 不是终态**：`write()` **首行** `m_roundActive = false`——轮的终点绑到下一次 `write()` 的起点（判定成功后不复位的话，`Settled` 之后 `write("")`/`QueueFull` 仍读到上一轮的 `Settled`——GUI 判"发送完成"读到假值）；调用方判排空须在两次 `write()` 之间完成。同根因第二面：**上一轮未排空就 `write()`** 属调用方违约（逐轮串行契约）——但因果要写准（**R-262**）：**仅当上一轮仍有未接受字节（队列非空）时**才可能 `accepted > expected` 永不 `Settled`；该状态**真机不可达**（`write()` 内同步 `drain()` 对真实传输全量接受，队列即刻清空），仅 fake 注入可达——**禁止**据此给 `write()` 加"轮活动期间拒绝"闸门：轮间 `pending > 0` 是 GUI 连发的合法窗口，闸门会把第二次发送**静默拒绝**。跨轮 `pending` 混算属**已知可接受行为**：新一轮的 `Settled` 会等到上一轮的确认（`pendingWriteBytes() <= 0` 是五合一项、通道级不分轮），判据不改。红笔补：`Settled` → `write("")` → `roundSettled() == NotYet`。**GUI 显示口径（R-280）**：完成/失败指示**按 `WriteResult` 与本轮确认判定，不按 `roundSettled()`**——`write()` 首行结束上一轮是预期副作用：断线时点一次发送，会把上一轮已 `Settled` 的"发送完成"打回 `NotYet`，GUI 不应因此回退状态。**接线义务（R-219）**：`SerialChannel` 持有 `SendQueue`，`open()` 成功路径调 `queue.resetFailure()`，配用例"写失败 → `close()` → `open()` 成功 → `drain()` 能写"（`resetFailure()` 当前零调用点，粘滞标志唯一出口是进程重启）。**通道层零进展窗口（GUI 义务，R-215 连带）**：`window = max(1000, pendingWriteBytes() × 10 / baud × 1000 × 2 + 500)`；**重算时机（R-239）**：每次 `write()` 成功时取 `max(当前截止, now + window)`——pending 从 A 涨到 A+B+C 时窗口必须跟着涨（只按 A 算会在字节正常走的时候提前超窗 → 清队列 = **丢用户数据**），确认字节增长时同样取 max：**只放宽、永不提前**；`state() != Connected` 或 baud 未知时不计算（除零防护）。超窗 → `close()` 后由上层报错并重开（**R-261 拍板 a，2026-11-30：原"清队列 + 报错（不拆连接）"承诺撤回**——清队列唯一公开入口是 `close()`，"不拆连接"履不了约；等于承认"驱动写停滞时只能重连"，界面按断开→重开呈现）。CLI 的每轮截止与该式同源同值，**CLI 上永不先触发**——对 CLI 是冗余判据，对 GUI 是唯一挂死出口（GUI 无"轮"概念：一次入队后流控停滞时 `closed()`/`errorOccurred()`/负返回值都不会来，无此窗口则发送永久卡"发送中"）。**GUI 粘滞出口（R-243，产品义务）**：写失败不拆连接、不触发重连——GUI 一旦写失败，`state()` 仍 `Connected`、之后每次发送都 `WriteFailed`、`write()` 一进即返；状态栏/发送面板须显示"发送已停用（写失败），需重开端口"并提供一键重开；`resetFailure()` 在 `opened()` 路径统一调用（**粘滞的是同一次连接**，重连成功亦清——不设第二调用点，避免两处各算）。
- **Hex 输入校验**：输入框实时校验——仅允许十六进制字符与空白分隔；非法字符红显且**发送按钮禁用**（PRD 失效表"误发送"行）。Text 模式按所选编码（UTF-8 / GBK）转字节。
- **SendQueue API 契约（批次③已实现，R-206②，实现即契约的对照表）**：`enqueue(payload) → bool`（拒绝返 false 三来源：空 payload / 失败态（R-197）/ 深度达 64——bool 不辨因，**调用方先查 `writeFailed()` 再解释 false**，接写路径契约 R-207）；`unwrittenBytes()`（尚未交给传输层的字节 = 条目和 − 游标；与 `SerialChannel::pendingWriteBytes()`（接受−确认）**语义正交、勿混用**，R-206①）；`depth()`（队列条目数，**含写出中的条目**）；`empty()`（无条目 = 已排空；游标随条目写满/清空归零，不单独判——与实现同义，R-223；与 `depth()` 正是"队列满 vs 已排空"这对相反判据）；`drain() → qint64`（循环 `writeBytes` 推进至当前条目写满；返回本轮新接受字节总数；< 0 = 写失败，**首次失败清队列并置失败标志**——失败态下重复 `drain()` 为早退，不清队列也不动标志，R-213；0 = 零接受，断循环不忙等——唤醒源只有两个：确认信号、调用方的每拍 `drainOutbound()`（R-220），上限为本轮截止（**不存在看门狗**，R-215/R-272））；`clear()`（**只清数据、不动失败标志**，R-198①）；`resetFailure()`（仅重开路径调用，SerialChannel `open()` 成功时）。**线程亲和**：`SendQueue` 必须与 transport 同线程——CLI 单线程天然满足；GUI 经 `SerialWorker` 队列化调用，**禁止从 GUI 线程直调**。
- **定时发送**：状态机 `Idle → Armed → Running → Stopped`；**Running 状态在标题栏和发送面板双处红点呼吸标识 + 可一键停止**；启动前弹出确认条显示目标端口与内容摘要（发送前二次校验）。周期范围 100ms～60s（**仅约束 GUI 定时发送**；CLI `--interval` 见 §6.1 第 3 条——缺省 0、允许 0，R-131）。
- **发送历史**：成功发送的内容自动入历史（去重），上限 20 条，持久化到会话配置；历史条目一键回填输入框。
- **快捷发送**：用户可把任意历史条目固定为快捷按钮（最多 8 个）。

### 8.2 接收区显示模型（评审 #10）

- **原始字节环形缓冲**（独立于数据引擎缓冲，4 MB 上限）：Text/Hex 双模式切换时**从原始字节重渲染**，不做增量转换，保证切换无损。
- **定时批量刷新**：GUI 线程 50ms 定时器批量 append（单次上限 4 KB 文本），杜绝逐字节 append 的性能瓶颈。
- **行数上限**：接收区最多保留 5000 行，超出丢最旧并提示计数；"冻结滚动"开关（用户上翻阅读时不自动跳底）。
- 时间戳：每批次首字节打点（可选开关），格式 `[HH:mm:ss.zzz]`。

### 8.3 串口重连策略（阻塞项 #6 落实）

- 触发：已打开状态下 read/write 错误或设备消失（热插拔事件）。
- 策略：自动重连开关开启时，**指数退避 1s → 2s → 4s → 5s（封顶）× 共 10 次**；任一次成功即清计数回到正常。
- 上限后行为：停止自动重连，状态栏常驻红显"已断开（自动重连失败 10 次）"+ "重连"按钮；不发通知弹窗（避免骚扰）。
- 限制：自动重连仅重试同参数同端口；端口被占用（错误码判定）不重试，直接进入上限后状态（避免无限刷，PRD 硬要求）。

## 9. 性能指标分配（对齐 PRD F-05 / DoD 2.3）

| 指标 | 目标 | 分配 |
| --- | --- | --- |
| 数据面吞吐 | 8ch × 1kHz（JustFloat ≈ **36 kB/s 含帧尾**） | 串口层 ≥ 1 Mbit/s 不丢字节；解析线程单核占用 < 20% |
| 渲染面 | P99 UI 事件循环延迟 < 50ms | 渲染定时器 30fps + seqlock 快照；绘制耗时单帧 < 15ms |
| 丢包 | 丢弃计数 = 0（DoD 组合判据） | 环形缓冲 4MB ≈ 111 秒缓冲深度 @1kHz |
| 启动 | GUI 冷启动 < 2s，**含玻璃背景首次抓屏与模糊（预算 ≤ 300ms）** | 延迟加载脚本引擎与波形页 |

校准：DoD 2.3 要求阈值经真实 PID 场景感知验证（Grayson 参与）后锁定。

## 10. 失效模式设计对策（阻塞项 #2 落实：PRD 第 4 节 7 行逐行落点）

| # | 失效行 | 设计落点 | 测试形态（预标注） |
| --- | --- | --- | --- |
| 1 | 串口意外断开 | 8.3 重连策略（指数退避 ×10 上限 + 占用不重试） | 自动化（虚拟串口拔出模拟）+ 手工（物理拔线） |
| 2 | 接收缓冲暴涨 | 3.2 环形缓冲丢最旧 + 丢弃计数 + 状态栏提示 | 自动化（灌数用例） |
| 3 | 异常/残缺帧 | 4.1 重同步、4.2 宽容解析、4.3 脚本超时 100ms | 自动化（标准畸形数据集） |
| 4 | 波形绘制过载 | 渲染侧降采样（**R-08 修订**）：绘制点数超出画布像素预算时按**每像素桶取 min/max 两点**——点数不变、尖峰不丢、包络视觉正确；**禁用步长抽稀**（会整帧跳过偶发尖峰，PID 调参要找的超调/振铃/毛刺恰是尖峰）。降采样只改变显示密度、不改变存储与落盘数据；超载时**状态栏提示"当前负载超出实时绘制能力，已降采样"**。验收断言：注入单点尖峰后缩放到全窗，该尖峰仍可见 | 自动化（超载灌数 + 断言 P99、提示出现、尖峰可见） |
| 5 | 误发送 | 8.1 Hex 实时校验 + 定时发送状态机（双处红点标识 + 启动确认条 + 一键停止） | 自动化（校验规则）+ 手工（UI 状态机） |
| 6 | 日志文件写入失败 | GUI 日志写失败：停写 + 内存缓冲保留（上限 10MB，超限丢最旧）+ 弹窗提示原因，恢复写路径后可续写；CLI 落盘失败 = 退出码 5 | 自动化（只读目录/配额盘模拟） |
| 7 | 软件崩溃 | `platform/` 层崩溃钩子（**R-27 覆盖面修订**）：`SetUnhandledExceptionFilter` → MiniDumpWriteDump 写转储（含版本号、异常码），**补 `AddVectoredExceptionHandler`（抓栈溢出/堆破坏的第一现场）+ `std::set_terminate`（catch abort/terminate 路径）**；明示 best-effort 边界：纯硬件级进程被杀、断电等场景抓不到，不承诺 100%。**转储路径（R-01 方案 A）**：便携模式写 exe 同目录 `./crash/`；回落用户目录模式时写 `%LOCALAPPDATA%/GayoSpace/crash/`。**下次启动检测到新转储即提示"上次异常退出，转储文件位置：…"**（仅提示，不自动上传）。Win32 调用收敛在 `platform/`，扫描规则豁免区；**实现时注意：`platform/` 库必须被 GUI 与 CLI 两个 target 显式链接（当前是空 INTERFACE 库、无 target 链接，接线遗漏会导致钩子不生效）** | 手工（注入空指针验证转储与提示） |

## 11. 平台层边界与 Win32 扫描规则

- **唯一豁免目录**：`src/platform/`（v1.0 已知内容：崩溃转储钩子、CLI Ctrl+C 处理、原子替换写；潜在：DWM 贴边适配）。
- **平台层符号表初始版**（新增/变更走维护机制，随实现同步扩充）：`SetUnhandledExceptionFilter`、`AddVectoredExceptionHandler`、`MiniDumpWriteDump`、`SetConsoleCtrlHandler`、`MoveFileEx`（原子替换语义）。
- **CI 扫描规则**（对 `src/core`、`src/gui`、`src/cli`、`src/app` 生效；命中即红）：
  - 头文件包含：`<windows.h>`、`<windowsx.h>`、`<winsock2.h>`、`<process.h>`、`<io.h>`、`<direct.h>`、`<conio.h>`
  - **API 调用形态匹配**（评审细节项：不做裸字符串匹配，避免误伤注释/日志文本）：`::CreateFile(`、`CreateFileW(`、`CreateFileA(`、`RegOpenKey`、`::MessageBox(`、`MessageBoxW(`、`CoInitialize`、`WaitForSingleObject`、`::GetLastError(`；对 `//` 与 `/* */` 注释内容及字符串字面量先行剔除后再匹配（词法级处理，CI 侧 Python 预处理脚本 + 规则表实现）。
- **维护机制**（DoD v1.1 2.3）：新增平台专属调用 → 先在 `platform/` 立项并同步更新符号表与扫描规则 → 变更走 AGENTS.md 第十二节流程，防止符号表腐化。

## 12. 测试策略（落实 DoD 第 2 节）

- **覆盖率统计目录（锁定覆盖率分母）与阈值论证**：`core/protocol/`、`core/pipeline/` ≥ 80%——纯算法、无外部依赖，可全自动化；`core/serial/`、`core/session/` ≥ 60%——论证：串口层错误路径依赖真机/虚拟串口环境，会话配置依赖文件系统边界场景，两类中约四成用例只能手工执行，故阈值放宽并强制手工用例可重复（DoD 2.4）；`gui/`、`cli/` 不计入行覆盖率，以集成与手工用例覆盖。
- 必测场景矩阵、失效模式逐行标注（第 10 节表已给出预标注）、flaky 规则按 DoD 执行，测试报告模板随框架工程一起搭建。
- 虚拟串口对捞：com0com（开源虚拟串口对，Win10/11 签名安装方式**待核 #3**）+ 一端喂标准数据集文件。

## 13. TODO 池架构预留（对齐 PRD 2.2，逐条落位）

| TODO | 本 TS 预留 |
| --- | --- |
| 001 自动化脚本 | QJSEngine 引擎插槽已隔离在 `protocol/script`，v2.0 扩 API 面不动架构 |
| 002 网络通道 | `core/serial/` 之上抽象 `IDataChannel` 接口（读写 + 状态信号），TCP/UDP 实现时新增 `core/net/` |
| 003 控制面板 | ChannelStore 双向预留"下行命令"消息接口（复用控制命令邮箱） |
| 004 多会话标签 | 前端会话对象化（Session 类），GUI 标签页 = 多实例，core 无需改动 |
| 007 跨平台 | `platform/` 目录 + 扫描机制（第 11 节），CMake 顶层按平台条件编译 |
| 009 安装包 | v1.0 仅便携 zip；打包脚本目录 `packaging/` 预留 |
| 010 send 驱动下沉 | `runSend(opts)` 预留 `runSend(opts, SerialChannel&)` 重载形态（R-340 补落位，2026-12-03）；`SerialChannel` 已可注入，下沉时只需抽 `cli-core` 并改调用点，不动 `SendSession`——R-333b（`prefixLines` 抽纯函数）与 R-335b（`open()` 前判端口存在性）随本条同批落地 |

## 14. 待核项清单（编码启动前硬前置 = 无；#3/#5 已转入编码阶段 spike）

| # | 项 | 说明 | 状态 |
| --- | --- | --- | --- |
| 1 | Qt 版本 | — | **已关闭**：Qt 6.8 LTS（MSVC 2022 x64）；6.12 LTS 为最后支持 Win10 的版本，列入 v2.0 + TODO-007 升级候选 |
| 2 | OpenCppCoverage | — | **已关闭**（选项 A）：0.9.9.0 CLI，上游已归档，v1.0 不迁移；v1.1 评估 Microsoft.CodeCoverage.Console（需确认 CI VS 许可层级） |
| 3 | com0com 签名安装方式 | Win10/11 验证 | **编码阶段 spike**（搭集成测试环境时执行） |
| 4 | FireWater 协议比对 | 规则已定（见 4.2，不再变更） | **收窄为边界案例 spike**：仅实测确认边界案例 |
| 5 | Qwt 透明背景 | 见 5.1，结论回填 | **已顺延（2026-12-05，R-351 b）**：GUI 骨架期用 QPainter 自绘占位、Qwt 未进工程；spike 顺延至**接 core 前**必须完成（Qwt × Glassmorphism 兼容性实测） |
| 6 | Qt 6.8 LTS 开源用户可得的补丁范围与升级节奏预案（R-21，2026-11-18 新增） | LTS 补丁面向商业客户（出处见第 1 节）；需核实开源用户能拿到的 6.8.x 补丁窗口，并给出安全补丁到期后的升级路径预案（如届时评估 6.12 LTS 或社区维护分支） | 编码阶段并行核实，结论回填第 1 节 |

## 15. 决议记录

- 2026-11-16：四项决议（帧尾更正 / 仅便携 zip / list-ports / Qwt 采用）经 Grayson 批准落地，详见 CHANGELOG。
- 2026-11-16：Glassmorphism 视觉规范经 Grayson 指定纳入 5.1 节。
- 2026-11-16：外部评审（DeepSeek）6 阻塞项 + 重要/细节项全部纳入本 v0.2，逐条落点见第 8、10 节及正文标注。
- 2026-11-16：待核项三项关闭（Grayson 提交结论）——Qt 6.8 LTS 锁定、OpenCppCoverage 选项 A（v1.0 沿用 + v1.1 评估迁移）、FireWater any: 规则核对一致。
- 2026-11-18：第 1 轮全面评审（Grayson × DeepSeek，本地评审记录，未随仓库发布）R-01/R-04/R-06~R-09/R-13/R-14/R-21/R-22/R-25/R-26/R-27 纳入本版：便携模式方案 A（Grayson 拍板）、波形数据模型四项修订、协议解析规则收窄、CLI 契约落地前提补齐、新增待核 #6（Qt 补丁范围）。
- 2026-12-05：第 67 轮评审 R-351 按**方案 b** 落定（GUI 骨架期不引入 Qwt）：§1 技术栈表、§5.1、第 14 节 #5 三处回填"骨架期 QPainter 自绘占位、Qwt spike 顺延至接 core 前必须完成"；GUI 波形面板标签写「F-05 · 自绘」，未做的验证不再对外声称已做。
