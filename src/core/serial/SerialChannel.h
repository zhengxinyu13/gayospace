// 串口会话通道：状态机 + 自动重连编排（TS-SW §8.3；PRD 失效表"串口意外断开"行）。
// 仅依赖 ISerialTransport 抽象——单测用假传输驱动全部路径，无需真实端口。
//
// 状态语义：
//   Disconnected — 初始 / 用户主动关闭 / 打开失败（可重试错误且未开自动重连）
//   Connected    — 传输已打开，可收发
//   Reconnecting — 会话中断开后自动重连进行中（退避计次中）
//   Failed       — 终态：重连尝试耗尽，或不可重试错误（占用/不支持）→ 需用户干预
//
// 触发语义（对齐 TS §8.3）：自动重连仅由"已连接状态下的会话中断"触发；
// 初始打开失败只报错，不自动重连（CLI 场景退出码 3 由上层据 errorOccurred 判定）。
#pragma once

#include <QObject>
#include <QString>

#include "ISerialTransport.h"
#include "ReconnectPolicy.h"
#include "SendQueue.h"
#include "SerialError.h"
#include "SerialParams.h"

namespace gayospace::serial {

enum class SerialChannelState { Disconnected, Connected, Reconnecting, Failed };

// write() 的返回值（R-218，2026-11-30 拍板四值不可合并——枚举的全部价值就是把
// enqueue 的三条 false 拆开；空 payload 是二道闸，触发时必须可辨）。
enum class WriteResult { Accepted, RejectedEmpty, QueueFull, WriteFailed };

// 每轮排空判据的收敛结果（R-217 方案 A：判据与数据同处通道，SendSession 只消费枚举）。
enum class RoundState { NotYet, Settled, WriteFailed, Disconnected };

class SerialChannel : public QObject {
    Q_OBJECT
public:
    // 不持有所有权：transport 生命周期由调用方管理（worker 层）。
    explicit SerialChannel(ISerialTransport* transport, QObject* parent = nullptr);

    void setAutoReconnect(bool on);
    void setPolicy(const ReconnectPolicy& policy);

    // 用户请求打开。打开结果经 opened()/errorOccurred 异步回报（传输层同步实现时为同步回调）。
    // 契约（R-53）：凡 open() 发起的失败（无论错误可否重试）一律发 openFailed；
    // 可重试错误保持 Disconnected（由上层决定手动重试），不可重试错误进入 Failed。
    void open(const SerialParams& params);
    // 用户主动关闭：终止重连循环 → Disconnected。
    void close();

    // 重连定时器到点回调。worker 层把 reconnectScheduled(attempt, delayMs) 接到
    // QTimer::singleShot(delayMs, this, &SerialChannel::fireReconnectTimer)；
    // 测试直接调用本槽驱动重连时序，不经真实等待。
    // 状态非 Reconnecting 时为 no-op（close() 后残余定时器安全失效）。
    void fireReconnectTimer();

    [[nodiscard]] SerialChannelState state() const { return m_state; }
    [[nodiscard]] int reconnectAttempt() const { return m_attempt; }
    [[nodiscard]] SerialParams params() const { return m_params; }

    // ---- 写路径（批次③：R-125 下沉；契约见 TS §8.1）----

    // 唯一写入口（R-125/R-207）：enqueue + 同步 drain（同一栈内，不依赖确认信号驱动）。
    // 返回值四值枚举（R-218）；非 Accepted 一律不进等待循环。
    // R-237：非 Connected 时跳过 drain（写会返 -1 污染粘滞标志，把真因"断线"
    // 顶掉——roundSettled() 的 Disconnected 判据会被短路成 WriteFailed，DoD ③ 文案堵死）。
    [[nodiscard]] WriteResult write(const QByteArray& payload);

    // 等待循环每拍调用（R-220"每拍都要 drain"，R-237 改为判据在先、本函数随时可调）：
    // Connected 时推进写路径一轮；返回 drain() 原值（<0 = 写失败清场）。
    // 断言"本轮已接受"的记账只在此处与 write() 内发生（R-181② 单一权威）。
    [[nodiscard]] qint64 drainOutbound();

    // 已接受 − 已确认（R-167/R-176：增量记账，open 成功/close/closed 三处归零，
    // 归零后迟到的 bytesWritten 一律丢弃 R-193）。
    [[nodiscard]] qint64 pendingWriteBytes() const { return m_pendingWrittenBytes; }

    // 五合一排空判据（TS §6.1 第 5 条 R-186/R-195 定式 + R-237/R-238 修正）。
    // 顺序钉死：Disconnected → WriteFailed → Settled → NotYet（判据序见 .cpp）。
    [[nodiscard]] RoundState roundSettled() const;

signals:
    void stateChanged(gayospace::serial::SerialChannelState state);
    void errorOccurred(gayospace::serial::SerialErrorKind kind, const QString& message);
    // 自动重连已排程：第 attempt 次尝试、等待 delayMs。上层据此设置定时器。
    void reconnectScheduled(int attempt, int delayMs);
    // 自动重连成功回到 Connected。
    void reconnected();
    // 用户 open() 失败（含可重试与不可重试错误，R-53 契约统一；供 CLI/GUI 直接报错）。
    void openFailed(gayospace::serial::SerialErrorKind kind, const QString& message);
    // 收到原始字节（转发自传输层）。
    void bytesReceived(const QByteArray& data);

private:
    void setState(SerialChannelState next);
    void startReconnect();
    void scheduleNextAttempt();
    void handleTransportError(SerialErrorKind kind, const QString& message);
    void handleTransportClosed();
    // R-238：仅在 write() 的 Accepted 分支调用——空 payload 被拒时 m_roundExpected
    // 保持 0，roundSettled() 经 m_roundActive 门判 NotYet（0==0 假排空探测器）。
    void beginRound(qint64 expected);
    void onWriteConfirmed(qint64 n);

    ISerialTransport* m_transport;
    SendQueue m_sendQueue;           // 持有队列（R-219：open 成功路径调 resetFailure）
    ReconnectPolicy m_policy = ReconnectPolicy::defaultPolicy();
    bool m_autoReconnect = true;
    bool m_wasReconnecting = false;  // 本次 Connected 是否来自自动重连（区分首开与重连成功）
    bool m_openInProgress = false;   // 用户 open() 执行中（R-53：判定错误是否由打开发起）
    SerialChannelState m_state = SerialChannelState::Disconnected;
    SerialParams m_params;
    int m_attempt = 0; // 已执行的重连尝试次数（0 = 未在重连）
    qint64 m_pendingWrittenBytes = 0; // 已接受 − 已确认（R-167 增量记账；权威在此，R-181②）
    qint64 m_roundExpected = 0;       // 本轮 payload 长度（beginRound 置，R-208① 每轮复位）
    qint64 m_roundAccepted = 0;       // 本轮已接受字节（只累计 drain() >= 0，R-208②）
    bool m_roundActive = false;       // R-238：未开轮时 roundSettled() 判 NotYet
};

} // namespace gayospace::serial

Q_DECLARE_METATYPE(gayospace::serial::SerialChannelState)
