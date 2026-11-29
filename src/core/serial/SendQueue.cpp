#include "serial/SendQueue.h"

#include <QtGlobal>

namespace gayospace::serial {

SendQueue::SendQueue(ISerialTransport* transport)
    : m_transport(transport)
{
    Q_ASSERT(m_transport != nullptr);
}

bool SendQueue::enqueue(const QByteArray& payload)
{
    if (payload.isEmpty()) {
        return false;
    }
    if (depth() >= kMaxDepth) {
        return false;
    }
    m_pending.append(payload);
    return true;
}

qint64 SendQueue::pendingBytes() const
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
        return -1; // 失败态未经 clear() 不得继续写（SerialChannel 收 -1 上报后清）
    }

    qint64 acceptedTotal = 0;
    for (;;) {
        if (m_current.isEmpty()) {
            if (m_pending.isEmpty()) {
                break;
            }
            // R-181①：只有当前条目写满/不存在时才取下一条——游标始终对准单一条目
            m_current = m_pending.takeFirst();
            m_cursor = 0;
            Q_ASSERT(!m_current.isEmpty()); // enqueue 已拒空条目，防御不变式
        }

        const qint64 accepted =
            m_transport->writeBytes(m_current.mid(static_cast<int>(m_cursor)));
        if (accepted < 0) {
            // 写失败（含未打开，R-177）：清队列 + 置标志；pendingWriteBytes 归零
            // 由 SerialChannel 在错误路径兑现（R-176），本类只管条目账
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
    m_pending.clear();
    m_current.clear();
    m_cursor = 0;
    m_writeFailed = false;
}

} // namespace gayospace::serial
