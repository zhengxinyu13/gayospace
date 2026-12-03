#include "serial/SendQueue.h"

#include <QtGlobal>

namespace gayospace::serial {

// R-205：null transport 后续必然解引用崩溃——Q_ASSERT_X 仅 debug 生效，
// release 下按"调用方契约"放行（头注释已声明不持有所有权、生命周期由
// SerialChannel 管理，SerialChannel 构造侧已有同样的非空前置条件）。
SendQueue::SendQueue(ISerialTransport* transport)
    : m_transport(transport)
{
    Q_ASSERT_X(m_transport != nullptr, "SendQueue::SendQueue",
        "transport must not be null (debug check; release relies on caller contract)");
}

SendQueue::EnqueueResult SendQueue::tryEnqueue(const QByteArray& payload)
{
    if (payload.isEmpty()) {
        return EnqueueResult::Empty;
    }
    if (depth() >= kMaxDepth) {
        return EnqueueResult::Full;
    }
    if (m_writeFailed) {
        return EnqueueResult::Failed; // R-197：失败态拒绝——Ok = "收下了，永不发"
    }
    m_pending.append(payload);
    return EnqueueResult::Ok;
}

qint64 SendQueue::unwrittenBytes() const
{
    qint64 total = m_current.size() - m_cursor;
    for (const auto& entry : m_pending) {
        total += entry.size();
    }
    return total;
}

int SendQueue::depth() const
{
    int count = m_pending.size();
    if (!m_current.isEmpty()) {
        ++count; // 写出中的当前条目仍占一个深度名额
    }
    return count;
}

bool SendQueue::empty() const
{
    return m_current.isEmpty() && m_pending.isEmpty();
}

qint64 SendQueue::drain()
{
    if (m_writeFailed) {
        // R-197/R-198①：失败态未经 resetFailure() 不得继续写（粘滞到重开）。
        // R-257：重复调用同返 -1（每拍 drainOutbound 都会看到 -1）——调用方
        // 判定失败必须先看 roundSettled()（判据在先，R-237 骨架），
        // 禁止"if (drainOutbound() < 0) → 报错"式写法（每拍重复报一次）。
        return -1;
    }

    qint64 acceptedTotal = 0;
    for (;;) {
        if (m_current.isEmpty()) {
            if (m_pending.isEmpty()) {
                break;
            }
            // R-181①：只有当前条目写满/不存在时才取下一条——游标始终对准单一条目。
            // enqueue 已拒空条目，此处不变式由入队侧保证（R-205：release 下
            // Q_ASSERT 为空语句，不作为防线）
            m_current = m_pending.takeFirst();
            m_cursor = 0;
        }

        const qint64 accepted =
            m_transport->writeBytes(m_current.mid(static_cast<int>(m_cursor)));
        if (accepted < 0) {
            // 写失败（含未打开，R-177）：先清数据再置标志——返回 -1 时队列已空，
            // 调用方看返回值即可一次收场；pendingWriteBytes 归零由 SerialChannel
            // 在错误路径兑现（R-176），本类只管条目账
            clear();
            m_writeFailed = true;
            return -1;
        }
        m_cursor += accepted;
        acceptedTotal += accepted;
        if (accepted == 0) {
            // 零接受：驱动缓冲满——停下等确认推进，循环即断（不忙等）
            break;
        }
        if (m_cursor >= m_current.size()) {
            m_current.clear();
            m_cursor = 0;
        }
    }
    return acceptedTotal;
}

void SendQueue::clear()
{
    // R-198①：只清数据——失败标志粘滞，解除仅经 resetFailure()（重开路径）
    m_pending.clear();
    m_current.clear();
    m_cursor = 0;
}

} // namespace gayospace::serial
