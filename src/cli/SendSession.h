// SendSession：send 会话编排（批次③；TS-SW §6.1 第 5 条排程器结构 + 每轮总量截止契约）。
// 单线程步进类（非 QObject，与 CaptureSession 同形）：main.cpp 以 QElapsedTimer 驱动 tick()。
//
// 逐轮排程（方案 A）：入队第 N 轮 → 等排空 → 等间隔 → 入队第 N+1 轮；队列同时在飞 ≤ 1 条。
// 唯一时间上限 = 每轮总量截止（R-215：无看门狗、无双截止）。截止公式：
//   max(1000, 本轮字节 × 10 × 1000 × 2 / baud + 500) ms，baud 取 channel params（8N1）。
// 间隔起算点 = 观测拍（R-287）：roundSettled() 首次非 NotYet 那拍传入的 nowMs。
// 超时清场调 channel.close()（R-261 选 a：m_closeCount == 1，清空残留后退出 3）。
// 文案归属（R-275）：summaryLine()/errorText() 由本类产出，main.cpp 只写流。
//
// Ctrl+C 不 close()（R-286）：close() 是超时清场的专名；中断时进程随即退出，由
// SerialChannel/transport 析构回收——H 组断言 m_closeCount == 0。
#pragma once

#include <QByteArray>
#include <QString>

#include <functional>

#include "cli/CliOptions.h"
#include "serial/SerialChannel.h"

namespace gayospace::cli {

class SendSession {
public:
    // 每拍一次的泵——**必须由 main 注入** processEvents(AllEvents, ≤50ms)（R-290 拍板 b：
    // 空泵 = bytesWritten 永不派发 = R-175 原样复发）；无默认实参，调用点显式交代。
    // 测试传 {} 空函数（测试靠 transport.pump() 手动推进确认，不经事件循环）。
    using PumpFn = std::function<void()>;

    SendSession(serial::SerialChannel& channel, QByteArray payload, int repeat,
                qint64 intervalMs, PumpFn pump);

    // Ctrl+C：置位后下一拍收尾（退出码 130），不 close()（R-286）。幂等。
    void requestStop() noexcept;

    // 单拍步进。返回 false = 会话已终结（exitCode/error 此刻有效，且此后恒定）；
    // 返回 true = 继续下一拍。终结后重复 tick 不篡改结果（与 CaptureSession 同义）。
    bool tick(qint64 nowMs, CliExitCode& exitCode, QString& error);

    [[nodiscard]] bool finished() const noexcept;
    // 已完整结算（Settled）的轮数——"sent N of M rounds" 的 N。
    [[nodiscard]] int roundsSettled() const noexcept;

    // stdout 成功行："sent <N> bytes x<M>"。
    [[nodiscard]] QString summaryLine() const;
    // stderr 失败行：三关键词之一（write failed / connection lost during send /
    // drain timed out after <N> ms，互斥）+ 换行 + "sent N of M rounds"；
    // 中断（130）时只有 sent 行。另两条文案 empty payload（退 2，不带发送计数）/
    // send queue full 为防御分支（按 TS 不可达），不属三关键词（R-295）。
    [[nodiscard]] QString errorText() const;

private:
    void finishFail(const QString& keyword, CliExitCode code);
    void finishInterrupted();
    void finishOk();
    [[nodiscard]] qint64 roundDeadlineMs(int payloadBytes) const;

    serial::SerialChannel& channel_;
    PumpFn pump_;
    QByteArray payload_;
    int repeat_;
    qint64 intervalMs_;

    bool finished_ = false;
    bool stopRequested_ = false;
    bool roundActive_ = false;      // 已入队、未结算/未超时的轮
    bool inInterval_ = false;       // 上一轮已结算，处于轮间隔
    int roundsWritten_ = 0;         // 已入队的轮数
    int roundsSettled_ = 0;         // 已 Settled 的轮数
    qint64 roundStartMs_ = 0;       // 当前轮入队拍（超时计时的零点）
    qint64 roundDeadline_ = 0;      // 当前轮截止**时长**（nowMs - roundStartMs_ >= 本值 即超时；
                                    // 与时刻无关——写成绝对时刻会让第 2 轮起提前超时，R-291/E2 组锁）
    qint64 intervalStartMs_ = 0;    // 观测拍（R-287）
    CliExitCode exitCode_ = CliExitCode::Ok;
    QString error_;
    QString summary_;
};

} // namespace gayospace::cli
