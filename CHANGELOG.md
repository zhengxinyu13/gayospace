# Changelog

格式参考 [Keep a Changelog](https://keepachangelog.com/zh-CN/1.1.0/)，版本号遵循 [SemVer](https://semver.org/lang/zh-CN/)。
本项目尚未发布正式版本（无 tag）；以下记录含文档与代码合并，以【合并】标记代码合入（对应 AGENTS.md 第十二节变更管理）。

## [未发布]

### GUI 骨架（feature/gui-shell，PR #29；批准人：Grayson，2026-12-05）

- 2026-12-05 【变更】GUI 骨架落地（影响版本 v0.1）：无边框主窗口 + 自绘标题栏（☀/🌙 主题、▦ 布局菜单、⚙ 设置、—/□/× 窗口键）、真玻璃背景（抓桌面→降采样→模糊→圆角绘制，移动/缩放/显示时重抓）、三版布局 A/B/C（B 版日志 35% / 波形 65%）、设置弹层（主题 / 布局 / 玻璃浓度 / 性能模式）、状态栏（含界面底部署名）；`ThemeManager` 输出 Dark Modern / Light Modern 双主题 QSS 令牌，`AppSettings` 走便携模式 `./config/gayospace.ini`（无 BOM）。测试 exe 从 0 起：tst_theme / tst_settings 在 `e05ed05` 加入（ctest 186 → 188），tst_layout 在本批次 `b107f5a` 加入（188 → 189）。
- 2026-12-05 【变更】**尚未接 core**（影响版本 v0.1）：串口打开/关闭、收发、计数、波形均为占位——连接按钮文案"● 未连接"，点开/关只切视觉状态不碰串口；状态栏端口取自端口模型，计数一律占位符；发送区预览标注"未接 core，点发送不会真正下发"，未接线的动作按钮统一禁用；波形为 QPainter 正弦占位，面板标签"F-05 · 自绘"，Qwt 未引入（TS-SW §5.1 spike 顺延至接 core 前）。接线按"SessionController 骨架 → 端口枚举/开关 → 日志流 → 发送 → 波形"逐段落地，每段可单独跑通、单独提交。
- 2026-12-05 【变更】第 67 轮评审（R-350…R-361）修复（影响版本 v0.1）：假状态诚实化（R-350）、Qwt 标签与 TS 回填（R-351）、玻璃随 move/show 刷新（R-352）、模糊图只存 1/12 小图（R-353）、版本号收敛到 `applicationVersion()`（R-354）、layoutId 归一（R-355）、圆点/确认条/状态栏色走 QSS 令牌（R-356）、确认条预览与端口下拉联动（R-357）、文档同步（R-358）。
- 2026-12-05 【变更】第 68 轮评审（R-362…R-374）修复（影响版本 v0.1）：状态栏加界面底部署名 + `tst_credit` 逐字比对（R-362）；发送预览按 Text/Hex 真实字节数、未接线按钮禁用（R-363）；端口收敛为 `PortSelection` 单一模型、三版共用一个候选目录、状态栏初值从模型读（R-364/R-365）+ `tst_port`；通道读数全改 "—"（R-366）；连接按钮动态属性补 unpolish/polish（R-367）；玻璃拖动时按位移绘制、松手用"新抓图 + 旧图补重叠区"代替全透明抓屏（R-368）；CHANGELOG 补批准人与影响版本（R-369）；按钮文案压短（R-370）、tooltip 指向 §5.1（R-371）、`centerOnParent` 注释纠偏（R-372）、死规则补注（R-373）、计数口径 186→188→189（R-374）。ctest 189 → 191。
- 2026-12-15 【合并】`feature/gui-shell` → `main` 经 PR #29 合入（merge `0627608`，8 commit、63 文件 **+4320/−17**）；main CI 全绿（run `49495293412`，`build-test` 两遍 `191/191` + `core-portability` 117/117）。合并后分支已删除。

### CLI 端口占用提示统一实现（R-132，PR #25；批准人：Grayson，第 59 轮评审建议按第 40 轮口径走独立分支）

- 2026-12-01 【变更】`formatOpenError(port, kind, detail)` 纯函数落地（cli-core，可单测）——TS:289"打不开端口注明可能被 GUI 或其他程序占用"契约的实现面：占用提示只在 `AccessDenied` 附带（其他错误类型下提示会误导排查方向）；`detail` 为空不产生空括号残迹。**capture 存量违约同笔补齐**（main.cpp 开口失败行改走同一实现，capture 文案会从"capture: cannot open port X (detail)"变为含占用提示的统一行——影响面：仅 stderr 文案，退出码不变）。5 条单测（红笔 b31896a → 绿笔 0ab7ad6；R-316 勘误：原"6 条"误把 test_serial_params.cpp 既有用例的注释改写计入）。④ send 接线将直接调用本函数（open 失败不得走会话兜底文案，R-299）。
- 2026-12-01 【变更】第 60 轮评审 R-301/R-302 修复（红笔 8bcd24e → 绿笔 13e5fb4，CI run 46641439404 双绿）：R-301（P1）——`userMessage(AccessDenied)` 去"（可能被 GUI 或其他程序占用）"括注改"端口被占用或权限不足"，占用提示唯一产出点收敛到 `formatOpenError`（原实现真机上提示打两遍、括号三层嵌套；夹具 detail 是英文串拦不住生产中文整句——回归锁用 count==1 直传真实链路形状，contains 对重复无感）；R-302——capture 开口失败行补 `"capture: "` 前缀，返回值不含命令前缀、由调用点拼。ctest 149→150。
- 2026-12-01 【文档】TS:304（两参→三参实况）与 DoD ②（占用提示全串子串）两处文档侧修正随 PR #24 同步（跨 PR hunk 冲突，merge-tree 干跑实证）。

### CLI send 路径（批次③，PR #24；批准人：Grayson，2026-12-03）

- 2026-12-03 【合并】feature/cli-send-queue → main 经 PR #24 合入（merge 332d4d0）；**main CI 全绿（run https://github.com/zhengxinyu13/gayospace/actions/runs/47081580584，4m01s）**——批次③ send 路径全链落地：SendQueue 深度 64 队列（拒绝时 `write()` 即返 `QueueFull`，R-124）、SerialChannel 写路径下沉（部分写续写不跨条目交错 R-181、pendingWriteBytes 单一权威、五值 `WriteResult` 含 `NotConnected` R-250）、SendSession 会话编排（逐轮排程方案 A、每轮总量截止唯一上限 R-215、`sent N of M rounds` 以观测 Settled 计 N R-292、Ctrl+C 不 close R-286）、`formatOpenError` 三参纯函数（占用提示唯一产出点 R-301/R-311、stderr 全 ASCII R-331、三因并列单括号 R-335/R-337）、main `runSend` 接线（校验先于 open R-128 无硬件判据 R-334、禁自动重连 R-159、while(tick)+msleep 驱动 R-290/R-317）。ctest **186/186**（185 TEST_CASE + 1 QTest；SendSession 矩阵 16 用例 A~K 全集）。**DoD send 契约八项真机/矩阵闭环**：① 组合判据（含无硬件首选判据）、④ 冒烟、⑤ 部分完成计数、⑥ 双 USB-TTL 回环 2 簇 333 ms 逐字节相等（R-226 关闭）、⑦ 拔线 `connection lost during send`、⑧ G/G′/H 三时机 130。评审 64 轮（R-132 起挂账 25 轮）至 R-334 可闭环项全闭环；挂账移交：R-333b（`prefixLines` 抽纯函数）、R-335b（`open()` 前判端口存在性）随 TODO-010 排下一批次（R-340：TS §13 落位表已补 TODO-010 行）。**PR #26 merge 后 main CI `47083865274` 双绿**（R-347 补痕）。
- 2026-12-03 【修订】第 64 轮（**批准人：Grayson，第 64 轮评审建议，全部按推荐项落地**；评审判定"同意合并"）：R-334（P2，合并前建议项）选 a——CHANGELOG"勘误"段改写（12-02 占用期 `--hex --data z1` 实测恢复为有效证据；"由助手在 COM4 上补验"归属不明删），`DoD ①` 以**无硬件判据**为首选项（`--port COM99 --hex --data z1` → 2 且无 `cannot open port`；同端口好参数 → 3，行为级钉死校验先于 open），占用判据降为补充；R-333 选 a——B 组补 `err.count('\n') == 1` 回归锁（`errorText()` 恰两行是 main 逐行加前缀 R-332 的根因，main.cpp 不进测试二进制、只有这里锁得住）；R-335 选 a + R-337 一并——`formatOpenError` AccessDenied 描述改三因并列（Windows 对不存在的 COM 名也报 PermissionError，"可能被占用"对"根本没插"也照打）、提示并入单括号不再追加第二组，count==1 锁继续生效；DoD ⑥ 簇间隔改 `∈ [250, 1000] ms`（目的证明两轮分开，非测时精度）；R-336——DoD ⑥ "未提交改动"改"已提交（38fc224）"。ctest 186/186 全绿。
- 2026-12-03 【变更】第 63 轮收尾（红笔 38fc224 + 文档笔 4aad43a，CI run 47070098833 双绿）：R-331（P1）——CLI stderr 诊断全 ASCII（参数/词法/编码/open 失败/落盘失败一律英文，与 R-135 stdout 同源——中文文案在 936 控制台乱码、断言子串跨 chcp/重定向/CI 不可移植；`formatOpenError` 按 kind 自产 ASCII 描述、`detail` 刻意不回显，GUI 中文走 `userMessage`，R-311 口径不变）；R-332——`main` 两行 `errorText` 逐行加 `send: ` 前缀（R-312 逐行口径）+ 矩阵补 **G′ 用例**（第 2 轮排空后 Ctrl+C → 130 + `sent 2 of 3`，锁 N 累加——DoD ⑧ 正文所指时机此前无矩阵覆盖）。同笔：R-325 注释修正（删 FakeTransport `open()==0` 表述，改指 DoD ① 组合判据）、R-324 拍板回填 DoD ⑧（H 组参数改 `--baud 1200` + ≥200 B + `--repeat 1`）、R-326 DoD ① 执行顺序三步、R-327 PRD TODO-010（send 驱动下沉 cli-core，v1.1）、R-328（TS:302 校验主体改 `encodeSendPayload`）、R-329（拍周期改"名义 55 ms，不作硬判据"）。**DoD 真机回填**：⑥ 回环 2026-12-03 通过（COM4 发 / COM5 收 @115200，`--repeat 2 --interval 300` → 退 0、收端 2 簇间隔 333 ms、每簇 10 B hex 逐字节相等——R-226"字节真到达"唯一证伪项关闭依据取得）；⑦ 拔线 2026-12-02 通过；⑧ G/H 组 2026-12-02 通过 + G 组合法结果集口径（N 随按键时刻变化，手测须记录按键时刻）。**R-334 修正见上方 2026-12-03【修订】条**（R-346，2026-12-03：原文在本条末尾重复一段且措辞与主记录不一致，收敛为指针；要点——12-02 占用期 `--hex --data z1` 实测为有效证据、"由助手在 COM4 上补验"归属不明删、DoD ① 以无硬件判据为首选项）。
- 2026-12-02 【修订】第 62 轮（**批准人：Grayson，第 62 轮评审建议，全部按推荐项落地**；ctest 183 全绿）：R-317（P1）——TS:301 可复制驱动骨架补 `requestStop` 桥（原 `while (tick)` 单行照抄即静默丢 130，G/H/K 与 DoD ⑧ 全失效），并写明"全局标志 → requestStop 的桥只能由 main 承担"（SendSession 不读全局态，R-286；不违反"排程器不写 main"）；R-318（P1）——DoD ① 判据改组合判据（占住端口 + 坏参数 → 退 2 且 stderr 无 `cannot open port`，原"FakeTransport open()==0"在 ④ 架构下无载具、空闲端口上无分辨力；时序断言下沉 cli-core 后补，TODO）；R-319——TS §6 R-312 句补例外（参数/词法层统一 `gayospace-cli: `，运行期统一 `<子命令>: `）；R-320——TS:301 补拍周期上界 55 ms 与 `--interval` 实测区间 `[interval, interval+110]`；R-321——TS:302 `SendCodec::decode()` 改 `cli::encodeSendPayload()`（原符号不存在）；R-322——main.cpp 三处自述修正（引 TS:301/DoD 替代悬空的评审清单引用、文件头补 capture/send 驱动区分、`runSend` 删无用 `app` 形参与 `(void)`）；R-323——DoD ⑥ 补"需两个独立端点"前置。
- 2026-12-02 【变更】**④ send 主链接线**（main.cpp `runSend`，评审 §6 八步；ctest 183 全绿）：参数校验（`--hex` 词法 `encodeSendPayload`）先于开端口，错误退 2 不碰串口（R-128）；`setAutoReconnect(false)` 在 `open()` 前（R-159）；open 失败走 `formatOpenError` + `"send: "` 前缀退 3（R-132/R-301/R-312）；驱动形状按 R-290 拍板 b——`while (tick)` + `msleep(5)` + main 注入泵 `processEvents(AllEvents, 50)`，不用 QTimer + `app.exec()`；退出分流 Ok→stdout `summaryLine()`、3/130→stderr `errorText()`、退 2 不打 `errorText()`（R-295）；Ctrl+C 原子标志在拍首转 `requestStop()`（R-286 不 `close()`）。"not implemented" 占位撤除。同笔：第 61 轮登记类 R-310/311/312/314/316（TS B′/C′ 归属括注、占用提示唯一产出点契约句、stderr 前缀契约句、D′ 注释旧子串、CHANGELOG 单测数 6→5）。
- 2026-12-01 【文档】第 60 轮（**批准人：Grayson，第 60 轮评审建议，全部按推荐项落地**）：R-303——TS:304 `formatOpenError` 两参改三参实况、删过期"存量违约"表述（capture 已随 PR #25 接线补齐）；R-304——DoD ② 断言子串改全串"可能被 GUI 或其他程序占用"（旧文案"可能被占用"不在实现输出中，grep 假阴性曾令 R-132 挂 20 轮）；R-305——TS:297 字母表 C 与 test_send_session.cpp 文件头"部分写停滞"改"零接受停滞"（R-296 只改了散文，标题残留）；R-307——test_send_session.cpp:2 "A~J"改"A~K"（K 组 R-292 已入字母表）；R-308——TS:301 括注"含 A′/B′/C′/D′/E2/E3"改"字母表全集（含派生组）"（枚举即漏点，R-298 同规矩）。纯文档笔 + 注释，无代码行为变化。
- 2026-11-30 【变更】`WriteResult` 四值 → 五值：增 `NotConnected`（第 53 轮 R-250，P1；**批准人：Grayson，第 53 轮评审"修法建议 b 为主"、第 54 轮确认定稿**）——`SerialChannel::write()` 在非 `Connected` 时**入队之前**即返，杜绝"断线期间入队的字节在重连后被补发"（补发即错发，R-143 同源）；CLI 映射 `connection lost during send`（DoD ③ 同文案，R-221 三关键词不变），GUI 据此置灰发送。影响面：`SerialChannel.h/.cpp`、新测试 2 条、TS-SW §6.1/§8.1、DoD ⑦；不影响已发布设备（项目未发布）、无需硬件改板。同轮顺带：R-253（`write()` 隐含结束上一轮，`m_roundActive` 首行复位）、R-257（SendQueue 失败态早退注释）、R-258（探针参数解析防护）。
- 2026-11-30 【变更】R-261 清场 API 拍板选 a（契约改口，不补 `clearOutbound()`；**批准人：Grayson，第 54 轮评审建议 a**）——CLI 单轮超时与 GUI 超窗的清队列统一由 `close()` 承担（清队列唯一公开入口），GUI"超窗不拆连接"承诺撤回（驱动写停滞时只能重开）；影响 TS-SW §6.1/§8.1 文案与 SendSession 超时组用例口径，无代码行为变化。同轮顺带：R-260（红笔三条括号改 NotConnected）、R-262（跨轮因果改写 + 禁"轮活动拒绝"闸门）、R-263（NotConnected 前提"本会话曾 Connected" + 矩阵 D 用例）、R-264（ISerialTransport 确认异步派发实现契约注释）、R-265~R-271（连发两轮用例、注释口径对齐、探针 timeout 防护等）。

- 2026-12-01 【修订】第 59 轮（**批准人：Grayson，第 59 轮评审建议，按推荐项落地**）：R-296——TS:297 散文 A/C 与字母表对齐（A 改"入队后不推进确认直接判定"；C 改**零接受停滞**——limit > 0 的部分接受会被 `drain()` 单拍追平、在 fake 上不可构造，照散文写用例必得恒真假证据）；R-297——TS:301 泵注入句勘误（删"默认 = `processEvents(AllEvents, 0)`"括注，`pumpEvents()` 改"构造注入的 PumpFn、必须由 main 注入"，**maxtime 禁传 0**——忙等空转"绿但不该绿"）；R-298——TS:301 矩阵枚举（只点 7 组、漏 10 组）改字母表指针，与 TS:305 同规矩"本段只增不改"；R-299——D′ 用例头补注"main 必须先 open() 走 formatOpenError（R-132），open 失败不得走到会话"；R-300——`SendSession.cpp` 补 `<utility>`。R-132（`formatOpenError`）按第 40 轮口径走**独立分支**。三处均为"④ 唯一依据行（TS:301）"的字面修正，无代码行为变化。
- 2026-12-01 【修订】第 58 轮（**批准人：Grayson，第 58 轮评审建议，按推荐项落地**）：R-290（P1）拍板**选 b**——④ send 驱动形状 = `while (tick)` + 注入泵（**不用 QTimer + `app.exec()`**，事件循环常驻会令 `pump_` 沦为死代码）；`PumpFn` 注释改实话（必须由 main 注入，空泵 = R-175 复发）+ **删默认实参 `{}`**（不留"漏注入也能编译"的口子），驱动形状写进 TS:301；R-291——`roundDeadline_` 注释"时刻"改"时长"（量纲写反会让第 2 轮起提前误杀 = R-215 同族），字母表增 **E2 组**（第 2 轮起点非零的截止量纲锁，唯一探测器）；R-292 **文档化不改实现**——TS:299 补"N 以会话观测到的 `Settled` 为准（与 R-287 观测拍同源）"，字母表增 **K 组**锁现状（pump 后不 tick 先 requestStop → `sent 0 of 1`）；R-293——删 E 组零接受注入下恒真的 `m_pendingWrittenBytes==0`（第 3 次同族假证据），字母表增 **E3 组**（全收未 pump → pending 非零 → close 归零），纪律①收紧为"`==0` 须配同用例内非零先行"；R-294——字母表 A 改"已接受未确认不得判成功"（零接受归 E），A 组补 `pendingWriteBytes()==10`；R-295——`RejectedEmpty` 不进 `finishFail`（退 2 裸文案、不带发送计数，参数文案归 CliOptions），`errorText()` 注明两条防御分支不属三关键词。测试 175 → **178**（177 TEST_CASE + 1 QTest；增 E2/E3/K）。
- 2026-12-01 【修订】第 57 轮（**批准人：Grayson，第 57 轮评审建议，全部按推荐项落地**）：R-286——规格钉死 **Ctrl+C 不 `close()`**（`close()` 是超时清场的专名，Ctrl+C 即退进程由析构兜底，实现细节不入契约；H 组括注进 TS §6.1 第 5 条字母表，`SendSession.h` 头注释同口径）；R-287——**I 组间隔零点 = 观测拍**（`roundSettled()` 首次非 NotYet 那拍传入的 nowMs，假时钟下两种读法收敛为一种）；R-288——**C 组观测载具 = `m_writeCalls` 增量**写进 TS（bare `drainOutbound()==0` 是恒真陷阱：队列空、零接受都返 0）；R-289——本条目另就地修正第 55 轮条目中 `m_closeCount` 的不实描述。同轮正餐：SendSession 红笔（14 组矩阵 12 条会话用例 A/B/C/D/E/F/G/H/I/J/A′/D′，B′/C′ 由既有写路径用例覆盖）+ 绿笔实现（321f34b → 0f891d7，ctest 163 → 175）。
- 2026-12-01 【修订】第 56 轮（**批准人：Grayson，第 56 轮评审建议**）：R-281（P1）——SendSession 矩阵字母表（A~J 共 14 组）落进 TS §6.1 第 5 条末尾作为唯一契约载体，TS:296/排程器条/DoD ⑧ 三处"矩阵第 N 组"数字引用改字母（数字序号已实证漂移一次）；R-282——#4 用例断言改 `m_writeCalls.size()` 不变（acceptedSinceMark 在零接受注入下恒真，R-279 修法作废）；R-283——DoD ⑧ 示例计数改 `sent 2 of 3`（原 1 of 3 照字面手测必假红）、手测 `--interval` 改 3000；R-285——主引改 R-164；R-284——三处"看门狗用例"注释残留清为"零接受注入面"。无代码行为变化。
- 2026-11-30 【变更】第 55 轮规格勘误与验收补齐（**批准人：Grayson，第 55 轮评审建议**）：R-272（P1）——`SendSession` 规格行"双截止"勘误为"唯一上限 = 每轮总量截止"（5 s 看门狗已被 R-215 删除，照旧规格实现会把 1200 baud/800 B 合法发送误杀退 3，实测误杀线 650 B），矩阵引用从历史编号 R-142 改指现存条款，补 `tick` = 一拍的正交性约束；R-273 选 a——写失败路径**不**归零 pending（归零只做 open/close/closed 三处，文档描述了不存在的行为）；R-274——DoD 增 ⑧ Ctrl+C 验收（轮间 130 + `sent N of M`、轮内半轮 130）；R-275——三关键词与成功行文案归属 `SendSession`（结构化结果 + `errorText()`/`summaryLine()`），`main` 只写流；R-276——写路径 11 条用例改 `setAutoReconnect(false)`（CLI 实况），#7 补 `Disconnected` 断言（`m_closeCount` 断言与 R-185 fake 语义冲突，落地时撤）。无固件/硬件影响（项目未发布）。

### CLI capture 主链合并（批次②，PR #17；批准人：Grayson，日期 2026-11-25）

- 2026-11-25 【合并】feature/cli-capture → main 经 PR #17 合入（merge 10af3e5）；**main CI 全绿（run https://github.com/zhengxinyu13/gayospace/actions/runs/45588705278）**——CLI 批次②落地：`platform::replaceFile` 原子替换（R-103：Windows `MoveFileExW(MOVEFILE_REPLACE_EXISTING)`，POSIX `rename`；platform 由 INTERFACE 改 STATIC 编译型库，Windows API 全部 `#ifdef _WIN32` 包裹）、`CaptureWriter` JSON/CSV 流式写（`<out>.tmp` 流式追加不全量驻留，finish 原子替换；`t_ms = round(idx×1000/rate)`，rate 缺省改 `t_index` 且 meta 省略 rate（R-106）；`rx_bytes = ringBytes + rxDropped` 组装点在 Writer（R-86）；RAII 析构防临时句柄泄漏）、`CaptureSession` 会话编排（单线程步进 tick = drain → store 增量读 → 落盘 → 停止判定，优先级 Ctrl+C > samples > duration；退出码映射 0/3/5/130，parse_errors 不降退出码（R-105））、`platform::Interrupt` 控制台中断收敛层（SetConsoleCtrlHandler / SIGINT+SIGTERM，callback 仅原子写）、cli/main.cpp capture 主链接线（QTimer 10ms 轮询单线程事件循环，不引 PipelineThread；SerialChannel 直连 ring；自动重连排程；Failed 终态 → 落盘 + 退出码 3）+ list-ports JSON 输出落地（TS §6:257，`PortLister::portsToJson`）。**JSON 语义裁决（第 33/34 轮 Grayson 批准）：通道值 NaN/±Inf 输出 `null`**（JSON 标准不允许 NaN 字面量，与 CSV 空字段对齐，TS §6 已补一行）。经三轮评审：第 34 轮 R-114（P2，list-ports TSV 违约改 JSON）/R-115（P2，三测试文件补 `<chrono>`）/R-116（P2，NaN→null 文档落地），第 35 轮 R-118（P2，VID/PID 有效性判断改 `hasVendorIdentifier()/hasProductIdentifier()`——quint16 恒 `!= -1` 恒真缺陷）/R-119（nit，ctest 数字 126→127），第 36 轮复评批准合并（R-120 nit：同行新旧数字并存——本条目已清，数字统一 127）。ctest dev **127** / core-only 99；真机冒烟退出码 0/0/3/2 符合契约。挂账：R-117（落盘背压物理丢帧静默，V2 三选一已在 TODO 池）。
- 2026-11-24 【变更】批次②落地与 NaN→null 裁决原始记录（PR #17 评审中时点）：`platform::replaceFile` 原子替换收敛（R-103）、`CaptureWriter`/`CaptureSession`/`platform::Interrupt` 与 main.cpp capture 主链接线、list-ports 初版落地；JSON 通道值 NaN/±Inf 输出 `null` 语义经 Grayson 批准（TS §6 同步补一行，版本号不升）；单线程事件循环（QTimer 10ms 直连，不引 PipelineThread）、script/send 显式拒绝退出 2、ring 4 MB / store 600000 帧、落盘背压 TODO(v2.0) 四项挂单点均获批准。
- 2026-11-24 【修订】第 34 轮评审必修三项随 PR 修：R-114（P2，list-ports 输出 TSV 违反 TS §6:257 JSON 契约——抽 `PortLister::portsToJson` 纯函数 + 单测，字段 device/system_location/description/vendor_id/product_id hex/serial_number）、R-115（P2，三个测试文件补 `#include <chrono>`，第 33 轮 R-110 未闭环且扩散第三个文件）、R-116（P2，NaN→null 文档落地：TS §6 一行 + 本 CHANGELOG 记录，批准人 Grayson）。

### CLI 批次①参数模型合并（PR #15；批准人：Grayson，日期 2026-11-24）

- 2026-11-24 【合并】feature/cli-options → main 经 PR #15 合入（merge 0bc5718）；**main CI 全绿（run https://github.com/zhengxinyu13/gayospace/actions/runs/45359747785）**——CLI 批次①落地（第 29 轮评审 §2 点头开工，R-102 拍板：切法稿"脚本/文件发送"系笔误，send 收敛契约内 `--data/--hex/--repeat/--interval` 不加需求）：新增 `gayospace-cli-core` 静态库（exe 与测试共用）——`CliOptions` 参数模型（R-104 全集：capture `--port/--baud/--protocol/--script/--channels/--rate/--duration|--samples/--out/--hex-echo` + send `--data/--hex/--repeat/--interval` + list-ports）、`CliExitCode` 六码枚举（TS §6：0/2/3/4/5/130）、退出码 2 边界全测（`--duration|--samples` 二选一互斥、`--out` 必选、`--duration ≤3600s`、`--channels ∈[1,32]`、`--port/--baud` 走 `SerialParams::validationErrors()` 校验面）。测试先行（commit1 测试、commit2 实现），ctest **109**（97→109，+12 CLI 用例，新目录 `tests/cli/`）。经两轮评审：第 30 轮 R-108（P0：tests/cli 无条件接入 core-only 构建致 Linux job 失败——加 `if(NOT GAYOSPACE_CORE_ONLY)` 守卫，两 job ctest 数字 96/109 印证守卫生效）/R-109（nit：--port 缺失重复报错），第 31 轮复评通过。main.cpp 接线随批次②（capture 执行链，已并入 R-103 原子写 / R-105 退出码 0·4·5 / R-106 t_index）。挂账：R-72（发布打包前）、R-95（GUI 前）、R-67/R-73/R-74。

### 第 26 轮评审修复闭环（PR #13；批准人：Grayson，日期 2026-11-23）

- 2026-11-23 【合并】fix/review-cleanup-r96-99 → main 经 PR #13 合入（merge 3dfff8f）；**main CI 全绿（run https://github.com/zhengxinyu13/gayospace/actions/runs/45189338794）**——第 25/26 轮评审四项收尾：R-96（P2，`PipelineThread::stop()` 改持锁置位 + wakeAll，与 R-90 写侧口径统一，消除"复测后、wait 前"丢唤醒窗口，50ms 兜底保留）、R-97（P2，README 中英 Status 段更新为四批核心已合入、CLI/GUI 为下一步）、R-98（nit，`SerialWorker::onBytes` 删冗余判空与未用变量）、R-99（nit，CHANGELOG 头部断言改中性表述）。本地 ctest 97/97；CI run 45188147086（PR #13）。R-96/R-97/R-98/R-99 关闭归档。

### 管道胶水层合并（PR #11；批准人：Grayson，日期 2026-11-23）

- 2026-11-23 【合并】feature/pipeline-glue → main 经 PR #11 合入（merge cea33da）；**main CI 全绿（run https://github.com/zhengxinyu13/gayospace/actions/runs/45179511663）**——胶水层落地："串口 → SpscRingBuffer → 解析器 → ChannelStore"接成可测数据链：`PipelineStats`（缓存式原子快照，CLI §6 stats 数据源）、`PipelinePump`（pumpOnce/drain 显式步进、失败路径统一 cancelBatch + BatchGuard RAII（R-91）、ch_count 变化重建 store、switchParser 按 TS §4.4 字面序 + stop-then-call 约束（R-87））、`SerialWorker`（transport unique_ptr 所有权（R-84 修法 A）、bytesReceived → ring.write → 持锁 notify（R-90））、`PipelineThread` 薄封装（50ms 兜底超时、停止后末次 drain）；`SpscRingBuffer::clear()` API 扩展（TS §3.2 契约条目 + Debug assert owner Idle，R-88）。测试先行（commit1 测试、commit2 实现），ctest **97**（96 Catch2 + 1 Qt），含并发压测（1 pump + 1 高频 stats，store 反复重建压 UAF 路径）。经四轮评审：第 22 轮 R-84（P1 transport 泄漏）/R-85（P1 stats 跨线程 UAF）+ R-86~R-92（rx_bytes 口径、switch 时序、clear 契约、通道数上界、持锁唤醒、异常安全），第 23 轮 R-93/R-94（TS 标题 v1.5、rxBytes→ringBytes 防呆改名），第 24 轮残留两处旧名，第 25 轮闭环批准。TS-SW 升 v1.5（§3.2 clear 契约、§6 `rx_bytes = ringBytes + rxDropped`）。挂账：R-95（store() 裸引用 UAF，GUI 前）、R-96/R-97/R-98（已于 PR #13 闭环）、R-72（发布打包前）、R-67/R-73/R-74。

### 协议引擎首批合并（PR #9；批准人：Grayson，日期 2026-11-22）

- 2026-11-22 【合并】feature/protocol-parsers → main 经 PR #9 合入（merge d93d60a）；**main CI 全绿（run https://github.com/zhengxinyu13/gayospace/actions/runs/45039970540）**——协议引擎首批落地：`IProtocolParser` 接口（TS §4.0）+ `kMaxChannels=32` 共享头 + JustFloatParser（帧距对齐重同步状态机、有界缓冲 4×帧长、feed 先解析后截断）+ FireWaterParser（行缓冲 512 B 上限、strtof 前缀判定、字段数上界）；测试向量先行（commit1 接口+全量向量，commit2 实现），ctest **82**（81 Catch2 + 1 Qt），`src/core/protocol` 覆盖率 97.44%（阈值 80%，195 行）。经三轮评审：第 18 轮 R-75（P0 批量 feed 丢帧）/R-76（P1 通道数上界）/R-77/R-78 + uint64 下溢 UB 修复，第 19 轮 R-80（TS-SW v1.4 同步）/R-81/R-82/R-83，第 20 轮终审批准合并。挂账：R-67（GUI 前）、R-72（发布打包前）、R-73/R-74（nit）；R-83 性能注记已在代码注释。

### 协议引擎 TS 同步修订（PR #9 内；批准人：Grayson，日期 2026-11-22）

- 2026-11-22 【修订】TS-SW v1.3 → v1.4（第 19 轮评审 R-80）：§4.0 `ParseStats.bytes_dropped_sync` 口径定稿（仅 JustFloat：缓冲超限丢最旧 + 确认帧帧前垃圾；FireWater 恒 0）、JustFloat 构造契约（`N ∉ [1,32]` 抛 `std::invalid_argument`，调用方先行校验）；§4.1 重同步第 3 条改**锚点重置重扫**（废止 v1.3"半字节步进"文案，等价相位重试）、负载不全候选跳过不计错、首个可校验候选直接确认、有界缓冲 4×帧长且 feed **先解析后截断**（R-75 P0）、uint64 下溢防御注记；§4.2 计数归属与上界清单（行上限 512 B、>32 字段整行拒 R-82、空行/空数据行忽略、坏字段 parse_errors、通道基准恒 ≤32）。代码随同修复 R-82（先判上界再解析）、R-83 挂账注释（consume_front O(n)，36 kB/s 不构成瓶颈）。

### 管道核心首批合并（PR #6；批准人：Grayson，日期 2026-11-22）

- 2026-11-22 【合并】feature/pipeline-core → main 经 PR #6 合入（merge af892ae）；**main CI 全绿（run https://github.com/zhengxinyu13/gayospace/actions/runs/45001224496）**——管道核心首批落地：SPSC 环形字节缓冲（owner CAS 串行化覆盖决策 R-59、readPos 双方 CAS-max R-64、整块边界校验 R-65.2、满载双分支 droppedBytes/rxDropped 计数）、ChannelStore 帧级单索引（std::atomic_ref<float> relaxed + frameIndex release/acquire + 复测前 acquire fence R-61/62）；Catch2 用例 50 + Qt 冒烟 1 = ctest 51，`src/core/pipeline` 覆盖率 88.36%（阈值 80%，有效行 146）。经第 14 轮评审修订（R-66 P0 ChannelStore 接入构建、R-67 实测数字入 TS-SW §3.3、R-68 copyFrames 边界检查、R-69 矩阵 #4 改 CAS 结果分支口径、R-70 testSetForceRecheckFailure 确定性降级接缝、R-71 Batch move-only + 测试钩子收进 GAYOSPACE_TESTING），第 15 轮复审批准；R-72（测试宏接线与声明不符，发布打包前必须）、R-73/R-74（nit）挂账，R-67 GUI 快照方案三选一挂账至 GUI 开工前。

### 管道并发契约定稿合并（PR #4；批准人：Grayson，日期 2026-11-20）

- 2026-11-20 【合并】docs/ts-pipeline-concurrency → main 经 PR #4 合入（merge 68a1eb6）；**main CI 全绿（run https://github.com/zhengxinyu13/gayospace/actions/runs/44718223651）**——R-33/R-34 管道并发契约随合并关闭，连同第 10~12 轮评审项 R-59（owner CAS 串行化）、R-60（容量口径）、R-61（复测前 acquire fence）、R-62（帧级单索引）、R-63（版本状态）、R-64（readPos CAS-max）、R-65（writePos 读侧 acquire / 整块边界校验 / 措辞）全部闭环。`feature/pipeline-core` 自本条起按契约开工（测试先行，矩阵 14 项，core/pipeline 覆盖率门槛 80%）。

### 管道并发契约定稿（docs/ts-pipeline-concurrency PR；批准人：Grayson，日期 2026-11-19）

- 2026-11-20 【修订】第 12 轮评审条件批准（R-59/R-61/R-64 设计闭合），合并前补 R-65 三处契约细节：`writePos` 补读侧 acquire 内存序 + 批次 k 来源改临界区内 `k = min(k_max, writePos − readPos)`（不得拷贝未发布区间）；写侧未满直写改**整块边界校验**（`writePos + len − capacity ≤ readPos`，仅校验起始槽对多字节块不够）；"无锁"措辞改"写侧无阻塞、读侧有界自旋"（owner 非严格 lock-free）。测试矩阵扩至 14 项（#14 块尾边界值）。影响：docs/ts-pipeline-concurrency.md v1.2、TS-SW v1.3（§3.2）；协议与管道代码未开工，无已发布设备。
- 2026-11-20 【修订】第 11 轮评审（R-59 复审未闭合、R-64 新增、R-61 论证方向修正）：SPSC 引入单写者/单读者 `owner` 原子 CAS（0 空闲/1 读侧拷贝/2 写侧覆盖决策）串行化"写侧覆盖决策"与"读侧 begin+copy"——ceiling 方案存在 Dekker 式 TOCTOU（写侧先读空闲后覆盖，恰好覆盖读侧拷贝起点），owner 互斥消除该窗口且写侧不阻塞（CAS 失败即丢新计 `rx_dropped`）；`readPos` 改双方 CAS-max 推进（R-64：普通 store 会被写侧 CAS 挤回致序号回退）；ChannelStore 复测内存序改"窗口读 → atomic_thread_fence(acquire) → 复测"（原末端 load-acquire 论证方向反了，acquire 不保证其前操作不被后移）；测试矩阵扩至 13 项（#4 重写为 TOCTOU 交错、新增 #12 单调性、#13 fence 评审检查点）。影响：docs/ts-pipeline-concurrency.md v1.1、TS-SW v1.2（§3.2/§3.3/§6）；协议与管道代码未开工，无已发布设备。
- 2026-11-19 【变更】R-33/R-34 定稿（CODE-REVIEW 第 9 轮 §3 第 1 步，第 10 轮 R-59~R-63 修订）：ChannelStore 并发方案三选一定为 `std::atomic_ref<float>`（relaxed）+ `writeIndex` release/acquire + 读侧复测重试（**帧级单索引**保证跨通道同帧对齐，单份存储，内存上界 76.8 MB 不变，废止裸 seqlock 与双缓冲）；SPSC `readInFlight` 定为**批次末序号（ceiling），拷贝前先发布**（R-59：v0.9 起点定义会致拷贝区间被覆盖，data race）；满载两分支——读侧空闲丢最旧（`droppedBytes`）、读侧在飞丢新到（`rx_dropped`），废止"零拷贝"表述统一为拷贝快照；启动未满窗 clamp 到 0（R-60）；CLI JSON stats 同步增 `rx_dropped`。TS-SW 升 v1.1（§3.2/§3.3/§6），设计论证与 11 项测试矩阵见 docs/ts-pipeline-concurrency.md。影响：TS-SW 3/6 节；`feature/pipeline-core` 依此开工（协议与管道代码未开工，无已发布设备）。
- 2026-11-19 【补强】第 9 轮第 0 步测试卫生（chore/test-hygiene PR）：R-57 FakeTransport 加 closeOnOpen（重配回归测试真正覆盖先关旧口路径）；R-58 覆盖率门禁 `_autogen` 排除改按路径组件匹配（自测 11/11）。

### 串口层首批合并（PR #1；批准人：Grayson，日期 2026-11-19）

- 2026-11-19 【合并】feature/serial-core → main 经 PR #1 合入（merge 1bb81f1）；**main CI 全绿（run https://github.com/zhengxinyu13/gayospace/actions/runs/44503338983）**——串口层首批落地：SerialParams 参数校验、SerialErrorKind 领域错误映射（占用不重试）、ReconnectPolicy 退避策略（1s→2s→4s→5s 封顶 ×10）、ISerialTransport 最小传输接口 + QSerialTransport 封装、SerialChannel 四态状态机与自动重连编排；`src/core/serial` 覆盖率 71.98%（阈值 60%），31 Catch2 + 1 Qt 用例全绿。
- 2026-11-19 【里程碑】评审第 5~8 轮闭环：R-46（CMP0135）、R-51~R-56（关闭/重配误触发重连、openFailed 契约统一、断开同步关端口、open 错误信号去重、QSerialTransport 行为测试、端口名 trim）全部修复关闭；R-57/R-58 留下一轮。
- 2026-11-19 【补强】CI 随串口层调整（590d97c、53f74df）：两个 job 的 Qt 安装补 SerialPort 模块；AUTOMOC 生成文件（`*_autogen`）不进覆盖率分母（门禁自测 10/10）。

### 第 3 轮评审合入（本地评审记录，未随仓库发布；批准人：Grayson，日期 2026-11-19）

- 2026-11-19 【合并】bugfix/review-r3-gates → docs/review-r3-sync --no-ff 合入 main（merge 1c6b089 / 1bde1db）；feature/test-framework 确认是 main 祖先后删除远端与本地分支。**main CI 全绿（run https://github.com/zhengxinyu13/gayospace/actions/runs/44477041081）——第 4 轮评审"编码准入"达成，自本条起允许进入编码**（Qwt 透明 spike 仍为 GUI 模块开工前硬前置；R-33/R-34 为管道 PR 验收项）。

### 第 3 轮评审修复（本地评审记录，未随仓库发布；批准人：Grayson，日期 2026-11-19）

- 2026-11-19 【修正】R-41 覆盖率跨模块重复行按 (文件, 行号) 去重取 max 命中（静态库被多测试 exe 链入时原口径会重复计数→假红）；R-43 src/core/ 根级源文件归入 core 桶；门禁自测扩至 9/9。
- 2026-11-19 【补强】R-42 覆盖率门禁自测接入 CI（gate 之前 fail fast，同 R-38 口径）。
- 2026-11-19 【修正】R-44 自有 MSVC 编译选项收敛为 /W4 /WX（/utf-8 /permissive- /Zc:__cplusplus 由 Qt6::Platform interface 提供，去重）。
- 2026-11-19 【修订】R-37 FireWater 前缀判定二次收窄：冒号前片段能被 strtof 完整解析为数字 → 数据；否则 → 前缀剔除（TS-SW §4.2；FireWater 解析器开工前生效）。
- 2026-11-19 【验证】仓库外干净目录构建 C:\GayoSpace-build-clean\r3：自有 target FLAGS = /W4 /WX + Qt 自带三开关各一次，0 warning C，ctest 3/3；**证据入口 = 构建目录内 build-r3.log（R-45：构建日志不再放 %TEMP%，随构建目录留档）**。

### 第 2 轮评审修复与合入（本地评审记录，未随仓库发布；批准人：Grayson，日期 2026-11-18）

- 2026-11-18 【修正】R-29 CI 覆盖率步骤续行+行内注释语法错误（pwsh 解析 4 errors，job 必红）→ 命令改单行；R-38 扫描器自测先于扫描执行（2900f96）。
- 2026-11-18 【修正】R-30 覆盖率门禁改按 class filename 目录聚合（OpenCppCoverage 的 package=模块名，原口径永不生效）；新增自测 7/7（20f13e3）。
- 2026-11-18 【补强】R-31 扫描规则补 TS §11 五符号 + LoadLibrary/ShellExecute/Sleep/#pragma comment，自测扩至 27 项（5992416）。
- 2026-11-18 【修正】R-12 Catch2 依赖锁改 URL tarball + SHA256（GIT_SHALLOW 与 commit hash 组合被 CMake 禁止，全新 configure 必挂）；R-35 删死文件 src/CMakeLists.txt；R-36 版本注释口径对齐 TS（d562153）。
- 2026-11-18 【修正】R-39 悬空引用改"本地评审记录"；R-40 CLI usage --rate 方括号与 CSV t_index 改名规则统一（1756f87）。
- 2026-11-18 【合并】三分支 docs/review-r1-sync → fix/review-r1-ci-gates → fix/review-r1-build --no-ff 合入 main（0 冲突，实测）；chore/local-dev-env 远端分支删除。
- 2026-11-18 【验证】本机仓库外全新目录构建：132 步、/utf-8 /W4 /permissive- /WX 下 0 warning、ctest 3/3、`gayospace-cli --version` = `build clean-4492fd3`；main CI 全绿（run https://github.com/zhengxinyu13/gayospace/actions/runs/44284960092）。

### 第 1 轮全面评审修订（R-01～R-28，本地评审记录，未随仓库发布；批准人：Grayson，日期 2026-11-18）

- 2026-11-18 【变更】R-01 便携路径采用方案 A（Grayson 拍板）：默认便携模式，配置/转储写解压目录内，不可写回落 %LOCALAPPDATA% 并提示（影响：PRD 5 节、TS-SW 7/10 节、DoD 4.3 节；无已发布设备）。
- 2026-11-18 【修正】R-04 七处文档契约漂移同步（CLI 定名 gayospace-cli.exe、app/ 形态、TODO 池 9 条、DoD 文档状态表、版本常量描述、F-07 stdout 收窄、LGPL 许可口径）。
- 2026-11-18 【变更】R-06~R-09 波形数据模型四项：时间基准（t0+index/fs + --rate）、SPSC 并发契约（readInFlight 批次登记）、降采样改每像素桶 min/max、内存上界修正 float/76.8MB（影响：TS-SW 3/4/6/10 节；协议与管道代码未开工）。
- 2026-11-18 【修正】R-13/R-14/R-25/R-26/R-27 CLI 契约落地前提、脚本引擎 spike 与信任边界、FireWater 前缀规则收窄、JustFloat 重同步状态机、崩溃钩子覆盖面。
- 2026-11-18 【修正】R-21/R-22 Qt LTS 论断补出处并新增待核 #6；PRD 悬空引用改为"本地调研资料"。

### 脚手架阶段变更（2026-11-17，对应提交 e38e3cf~aa65904；批准人：Grayson）

- feat(build)：CMake 骨架——Qt 6.8 LTS / C++20 / MSVC 2022 基线，core/cli/gui/platform/app 五层目录，版本编译期注入（e38e3cf）。
- test(framework)：Catch2 v3.7.1（FetchContent）+ Qt Test 冒烟接入，版本注入链路断言（0f68483，DoD 2.1 硬前置）。
- ci：GitHub Actions workflow——构建 + ctest + OpenCppCoverage（Cobertura）+ Win32 词法扫描 + UI 合规字符串检查（4460b45）。
- fix(ci) ×3：install-qt-action 动态解析 6.8 最新补丁与架构名修正；aqt 3.x 语法修正并锁 aqtinstall==3.3.0；强制 MSVC 工具链（msvc-dev-cmd）+ catch_discover_tests 引入（c37c7b5、e41812a、7c90ad0）。
- fix(build)：版本头唯一命名 generated/gayospace_version.h 消除同名遮蔽 + configure 期自检（8a2bdfc）；cli/gui 入口补齐包含（7cf1275）。
- 【里程碑】feature/test-framework 经 Grayson 批准合入 main（merge aa65904），CI 全绿（run 43855830194：3/3 用例通过 + coverage.xml 产出 + 双扫描通过）。

### 文档阶段变更（批准人：Grayson，日期 2026-11-16）

- 2026-11-16 PRD 定稿为共识版 v1.0（含 CLI 需求 F-07、跨平台硬约束、TODO 池 9 条）。
- 2026-11-16 DoD 定稿为共识版 v1.0 → v1.1（v0.2 补 10 项 review 缺口，v0.3 细化 4 项，v1.1 随 TS 决议修订发布形态）。
- 2026-11-16 TS-SW 草稿 v0.1：架构分层、线程模型、协议引擎（JustFloat/FireWater 官方原文核对）、波形渲染选型（Qwt，License 已核对）、CLI 输出契约、平台层与 Win32 扫描规则、测试策略。
- 2026-11-16 【变更】PRD F-03 JustFloat 帧尾由草稿占位值更正为官方值 `00 00 80 7F`（影响：PRD F-03、TS-SW 4.1；不影响已发布设备——无）。
- 2026-11-16 【变更】发布形态 v1.0 改为仅便携 zip，NSIS 安装包进 PRD TODO-009（影响：PRD 5 节、DoD 1/4.3 节；无已发布设备）。
- 2026-11-16 【变更】CLI 新增 `list-ports` 子命令（影响：TS-SW 6 节、F-07 实现范围；无已发布设备）。
- 2026-11-16 【需求】GUI 视觉规范定为 Glassmorphism 真玻璃拟态（无边框自绘标题栏、抓桌面模糊背景、玻璃浓度可调、性能模式降级），TS-SW 新增 5.1 节（Grayson 指定，参照其 git-helper 项目实现）。
- 2026-11-16 TS-SW 升 v0.2：依据外部评审（DeepSeek，Grayson 提交）补 6 处阻塞缺口（发送路径 8.1 / 失效模式 7 行逐行对策 10 / ChannelStore 数据模型 3.3 / IProtocolParser 接口 4.0 / 协议热切换跨线程同步 4.4 / 串口重连策略 8.3）及重要与细节项（Qwt 透明 spike、全特效降级路径、CLI --out 必选与退出码边界、接收区显示模型、带宽修正 36kB/s、扫描词法匹配、待核项清单化）；章节重排。
- 2026-11-16 【决策】待核三项关闭（Grayson）：① Qt 锁定 6.8 LTS；② OpenCppCoverage 上游已归档，选项 A——v1.0 沿用、v1.1 评估迁移 VS 内置覆盖率；③ FireWater any: 判定规则经核对与官方一致并回填出处。TS-SW 升 v0.3。
- 2026-11-16 【里程碑】TS-SW 定稿为共识版 v1.0（Grayson 确认）：三项待核关闭，两项（com0com 签名安装、Qwt 透明背景 spike）转入编码阶段执行。至此 PRD v1.0 / DoD v1.1 / TS-SW v1.0 三文档齐备，满足 AGENTS.md 编码前置条件；下一步按 DoD 2.1 先搭测试框架工程。
