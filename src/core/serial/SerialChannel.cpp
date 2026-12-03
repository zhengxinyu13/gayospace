#include "SerialChannel.h"

namespace gayospace::serial {

SerialChannel::SerialChannel(ISerialTransport* transport, QObject* parent)
    : QObject(parent)
    , m_transport(transport)
    , m_sendQueue(transport)
{
    Q_ASSERT(m_transport != nullptr);

    connect(m_transport, &ISerialTransport::opened, this, [this]() {
        m_attempt = 0;
        // R-219：open 成功（含自动重连成功）解除粘滞失败标志——粘滞的是"同一次
        // 连接"，重连成功即新连接；R-243：GUI 侧据此在重开后恢复发送可用。
        m_sendQueue.resetFailure();
        // R-176 三处归零之一（open 成功）：幽灵"待发"值不得跨连接存活。
        m_pendingWrittenBytes = 0;
        m_roundActive = false;
        setState(SerialChannelState::Connected);
        if (m_wasReconnecting) {
            m_wasReconnecting = false;
            emit reconnected();
        }
    });

    connect(m_transport, &ISerialTransport::errorOccurred, this, &SerialChannel::handleTransportError);
    connect(m_transport, &ISerialTransport::closed, this, &SerialChannel::handleTransportClosed);
    connect(m_transport, &ISerialTransport::bytesWritten, this, &SerialChannel::onWriteConfirmed);
    connect(m_transport, &ISerialTransport::bytesReceived, this, &SerialChannel::bytesReceived);
}

void SerialChannel::setAutoReconnect(bool on)
{
    m_autoReconnect = on;
}

void SerialChannel::setPolicy(const ReconnectPolicy& policy)
{
    m_policy = policy;
}

void SerialChannel::open(const SerialParams& params)
{
    m_params = params;
    m_attempt = 0;
    m_wasReconnecting = false;
    // R-51：重配场景（当前已连接/重连中再次 open）先把状态归位 Disconnected——
    // QSerialTransport::open 内部会先关旧口，若不归位，closed() 会被误判为
    // "会话中断"而进入重连。归位后 closed()/errorOccurred 均走初始打开路径。
    // Failed 终态同样允许归位重开（对应 GUI"重连"按钮的语义）。
    if (m_state != SerialChannelState::Disconnected) {
        setState(SerialChannelState::Disconnected);
    }
    // 打开失败时不自动重连（TS §8.3：重连触发条件是"已连接状态下的会话中断"）。
    m_openInProgress = true;
    m_transport->open(params);
    m_openInProgress = false;
}

void SerialChannel::close()
{
    // R-51：先归位 Disconnected 再关传输——阻断 transport 同步 closed() 对
    // "已连接会话中断"的误判（否则会闪一次 Reconnecting 并排程一次假重连）。
    m_attempt = 0;
    m_wasReconnecting = false;
    setState(SerialChannelState::Disconnected);
    // R-176 三处归零之一（close）；R-143：用户关闭同样清队列（不补发）。
    m_pendingWrittenBytes = 0;
    m_roundActive = false;
    m_sendQueue.clear();
    m_transport->close();
}

void SerialChannel::fireReconnectTimer()
{
    if (m_state != SerialChannelState::Reconnecting) {
        return; // close() 或进入 Failed 后残余定时器安全失效
    }
    m_transport->open(m_params);
}

void SerialChannel::setState(SerialChannelState next)
{
    if (m_state == next) {
        return;
    }
    m_state = next;
    emit stateChanged(next);
}

void SerialChannel::startReconnect()
{
    m_attempt = 0;
    m_wasReconnecting = true;
    setState(SerialChannelState::Reconnecting);
    scheduleNextAttempt();
}

void SerialChannel::scheduleNextAttempt()
{
    if (m_policy.exhausted(m_attempt)) {
        m_wasReconnecting = false;
        setState(SerialChannelState::Failed);
        emit errorOccurred(SerialErrorKind::ResourceLost,
            QStringLiteral("已断开（自动重连失败 %1 次）").arg(m_policy.maxAttempts));
        return;
    }
    ++m_attempt;
    emit reconnectScheduled(m_attempt,
        static_cast<int>(m_policy.delayBefore(m_attempt).count()));
}

void SerialChannel::handleTransportError(SerialErrorKind kind, const QString& message)
{
    emit errorOccurred(kind, message);

    if (kind == SerialErrorKind::None) {
        return;
    }

    // R-53：open() 发起的失败一律发 openFailed（无论可否重试），契约统一；
    // 随后按可重试性定状态——不可重试进 Failed，可重试保持 Disconnected 等上层决策。
    if (m_openInProgress) {
        emit openFailed(kind, message);
        if (!isRetryable(kind)) {
            setState(SerialChannelState::Failed);
        }
        return;
    }

    if (!isRetryable(kind)) {
        // 占用/不支持/未打开：直接终态（TS §8.3：占用不重试，避免无限刷）
        m_wasReconnecting = false;
        setState(SerialChannelState::Failed);
        return;
    }

    if (m_state == SerialChannelState::Connected && m_autoReconnect) {
        // 会话中断 → 进入自动重连（PRD 失效表：进入重连流程）
        startReconnect();
        return;
    }

    if (m_state == SerialChannelState::Reconnecting) {
        // 重连尝试本身失败 → 排程下一次或进入终态
        scheduleNextAttempt();
        return;
    }

    if (m_state == SerialChannelState::Connected && !m_autoReconnect) {
        // R-54：autoReconnect 关闭时断开须同时关端口——状态与传输保持一致，
        // 避免后续 open() 落在"已打开"的端口上。先归位再关，阻断 closed() 误判。
        setState(SerialChannelState::Disconnected);
        m_transport->close();
    }
    // Failed 状态下的迟到错误：已终态，只上报不迁移
}

void SerialChannel::handleTransportClosed()
{
    // R-143：Connected 态丢失 → 发送队列立即清空（重连成功后不补发，设备侧
    // 状态未知，补发即错发）；R-176 三处归零之一（closed）：未确认字节随断线蒸发，
    // 不归零则重连后 pending 恒非负残值（R-176 同源）；轮次记账一并失效。
    m_pendingWrittenBytes = 0;
    m_roundActive = false;
    m_sendQueue.clear();

    // 传输层 closed 与 errorOccurred 常成对到达（如 ResourceError）。
    // 断开迁移以 errorOccurred 为主路径；这里只在 error 未触发迁移时兜底，
    // 保证"设备消失但无错误码"的场景同样进入重连。
    if (m_state == SerialChannelState::Connected && m_autoReconnect) {
        startReconnect();
    } else if (m_state == SerialChannelState::Connected) {
        setState(SerialChannelState::Disconnected);
    }
}

WriteResult SerialChannel::write(const QByteArray& payload)
{
    // R-253：write() 隐含结束上一轮——Settled 不是终态，轮的终点绑到下一次
    // write 的起点（不复位的话，Settled 后 write("")/QueueFull 仍读到上一轮假排空）
    m_roundActive = false;

    // R-250：非 Connected 在入队之前即返——不入队、无残留，重连成功后不会被
    // drain 补发（补发即错发，R-143），也不会把残留字节计入下一轮 m_roundAccepted
    // 使 == 判据恒假、把"断线期间入队"误报成 drain timed out
    if (m_state != SerialChannelState::Connected) {
        return WriteResult::NotConnected;
    }

    // R-242：判据单一权威在 SendQueue::tryEnqueue，通道只做 1:1 映射
    const auto r = m_sendQueue.tryEnqueue(payload);
    if (r == SendQueue::EnqueueResult::Empty) {
        return WriteResult::RejectedEmpty;
    }
    if (r == SendQueue::EnqueueResult::Full) {
        return WriteResult::QueueFull;
    }
    if (r == SendQueue::EnqueueResult::Failed) {
        return WriteResult::WriteFailed;
    }

    // R-238：beginRound 仅在 Accepted 分支——空 payload 若也置 m_roundExpected=0，
    // roundSettled() 的 0==0 会判 Settled（零字节假排空，R-195 同族）
    beginRound(payload.size());

    // R-207：Connected 下同步 drain（同一栈内，不依赖确认信号驱动）。
    // （R-237 的"非 Connected 不 drain"已由上方 NotConnected 早退天然保证）
    if (drainOutbound() < 0) {
        // R-218 映射表：WriteFailed 不进等待循环（否则参数错被等到截止、
        // 文案变成 drain timed out，R-221 的文案区分当场作废）
        return WriteResult::WriteFailed;
    }
    return WriteResult::Accepted;
}

qint64 SerialChannel::drainOutbound()
{
    // R-237/R-270：非 Connected 不写（写了必返 -1 污染粘滞标志）。R-250 之后此前置
    // 已是**防御性**冗余——非 Connected 时队列必空（closed() 清、write() 早退不入队），
    // 没有它也会返 0；保留作最后一道闸，勿把它当成某条行为的唯一闸门来写用例。
    // 返回 0 让"每拍 drain"的调用方幂等空转，不产生假失败
    if (m_state != SerialChannelState::Connected) {
        return 0;
    }
    const qint64 acc = m_sendQueue.drain();
    if (acc < 0) {
        return -1; // 失败清场：pending 与本轮记账都不加（R-208②：-1 不计入）
    }
    m_roundAccepted += acc;       // R-208②：只累计 drain() >= 0 的部分
    m_pendingWrittenBytes += acc; // R-181②：pending 单一权威在此（接受 += n）
    return acc;
}

void SerialChannel::beginRound(qint64 expected)
{
    m_roundExpected = expected; // R-208①：每轮 enqueue（即 write）前复位
    m_roundAccepted = 0;
    m_roundActive = true;
}

RoundState SerialChannel::roundSettled() const
{
    // 判据顺序钉死（R-237 修正：Disconnected 在前——写错误不拆连接（R-198），
    // WriteFailed 与 Disconnected 同时成立时真因只能是断线；若 WriteFailed 在前，
    // 等待循环每拍 drain 会把断线报成 write failed，DoD ③/⑤ 与 R-221 互斥全作废。
    // 原顺序唯一的顾虑"拔线后队列空返 Settled"由 ① 排除，不依赖顺序）
    if (m_state != SerialChannelState::Connected) {
        return RoundState::Disconnected;
    }
    if (m_sendQueue.writeFailed()) {
        // 粘滞标志（R-198①）：兼作"上一轮失败后尚未 resetFailure"的闸门（R-214）
        return RoundState::WriteFailed;
    }
    // R-238：未开轮（空 payload 被拒 / 从未 write）不得判 Settled（0==0 假排空）
    if (!m_roundActive || m_roundExpected <= 0) {
        return RoundState::NotYet;
    }
    // 五合一定式（TS §6.1 第 5 条）：主判据保留 ==（R-208③ 复位 bug 探测器）
    if (m_roundAccepted == m_roundExpected && m_sendQueue.empty()
        && m_pendingWrittenBytes <= 0) {
        return RoundState::Settled;
    }
    return RoundState::NotYet;
}

void SerialChannel::onWriteConfirmed(qint64 n)
{
    // R-193：归零（open 成功/close/closed）后迟到的确认一律丢弃——不得参与后续
    // 计算（clamp 下溢会把口径漂移掩盖掉；此处 <=0 早退即"整段丢弃"单选）
    if (m_pendingWrittenBytes <= 0) {
        return;
    }
    m_pendingWrittenBytes -= qMin(n, m_pendingWrittenBytes);
}

} // namespace gayospace::serial
