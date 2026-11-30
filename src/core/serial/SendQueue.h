// 发送队列（批次③：§8.1 FIFO 写路径 + §6.1 第 4 条写路径判定主体；R-125 下沉 core）。
//
// R-181 结构约束（2026-11-28）：
//   ① 部分写续写不得跨条目交错——当前条目未写满前绝不从后续条目取字节
//     （把队列拍平成大 ring 会让新条目与未写完的尾巴交织 = 隐蔽错发）；
//   ② pendingWriteBytes 单一权威在 SerialChannel——本类只持
//     "条目队列 + 当前条目 + 已写游标"，不另存"在飞字节"计数
//     （两处各算必漂移，且只在断线/超时低频路径暴露）。
//
// 与 transport 的分工：本类驱动 writeBytes（写推进器），确认对账
// （bytesWritten → 接受−确认 → pendingWriteBytes）由持有方 SerialChannel 兑现；
// 断线清队列（R-143）也由 SerialChannel 在 closed() 时调 clear()——重连不补发。
// 非 QObject（与 PipelinePump 同风格）：无自有信号槽，生命周期由 SerialChannel 管理。
#pragma once

#include <QByteArray>
#include <QQueue>

#include "serial/ISerialTransport.h"

namespace gayospace::serial {

class SendQueue {
public:
    // §8.1：队列深度上限 64 条，超出拒绝（GUI 语义——CLI 逐轮排程 R-155 方案 A
    // 同时在飞 ≤ 1 条，此上限对 CLI 为不可达分支）。
    static constexpr int kMaxDepth = 64;

    // 不持有所有权：transport 生命周期由持有方（SerialChannel）管理。
    explicit SendQueue(ISerialTransport* transport);

    // 入队判据的区分结果（R-242）：SerialChannel::write() 的四值 WriteResult 与本枚举
    // 1:1 映射——禁止在通道层复刻 enqueue 的三条判据（两处各算必漂移，R-181②/R-206② 同型）。
    enum class EnqueueResult { Ok, Empty, Full, Failed };
    [[nodiscard]] EnqueueResult tryEnqueue(const QByteArray& payload);
    // bool 薄包装：既有 7 组 SendQueue 用例与 GUI 语义继续使用，零改动（R-242）。
    [[nodiscard]] bool enqueue(const QByteArray& payload)
    {
        return tryEnqueue(payload) == EnqueueResult::Ok;
    }

    // 尚未交给传输层的字节 = 各条目长度和 − 当前条目已写游标（R-206① 更名，
    // 与 SerialChannel::pendingWriteBytes()（接受−确认）语义正交、防看错）。
    // 注意：这不是 pendingWriteBytes（那是"接受−确认"，权威在 SerialChannel）。
    [[nodiscard]] qint64 unwrittenBytes() const;

    // 队列内条目数（含写出中的当前条目）。
    [[nodiscard]] int depth() const;

    [[nodiscard]] bool empty() const;

    // 写推进：循环 writeBytes 把条目逐个写满。返回本次新接受字节总数（>=0）；
    // 传输报错（writeBytes < 0，含 R-177 未打开路径）→ 清队列、置失败标志、返回 -1。
    // 零接受（返回 0）即停：驱动缓冲满，剩余字节等确认或调用方每拍 drainOutbound()
    // 推进（R-220），上限为本轮截止——不存在看门狗（R-215 已删/R-272 措辞勘误），不忙等。
    // 失败态（未 resetFailure）下直接返回 -1（R-197 同源：失败态不写）。
    qint64 drain();

    // 清队列：断线（R-143）/超时/上层收尾用。**只清数据、不动失败标志**（R-198①）：
    // 标志粘滞到显式 resetFailure()——若 clear 兼作重置，R-143 断线清场会顺手
    // 抹掉 R-139 的写失败上报（清场后 writeFailed() 恒假 = 判据失效）。
    // pendingWriteBytes 归零不在此处（权威在 SerialChannel，R-176 三处归零：
    // open 成功/close/closed）。
    void clear();

    // 解除失败态，仅由重开路径调用（SerialChannel open() 成功时；R-198①）。
    void resetFailure() { m_writeFailed = false; }

    // 上一次 drain 是否因写失败终结（SerialChannel 据此映射退出码 3，R-139）。
    [[nodiscard]] bool writeFailed() const { return m_writeFailed; }

private:
    ISerialTransport* m_transport;
    QQueue<QByteArray> m_pending;   // 等待写出的条目（FIFO）
    QByteArray m_current;           // 写出中的当前条目（空 = 无在飞条目）
    qint64 m_cursor = 0;            // 当前条目已交给传输层的前缀长度（R-181②：唯一游标）
    bool m_writeFailed = false;
};

} // namespace gayospace::serial
