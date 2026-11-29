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

    // 入队。payload 为空拒绝（encodeSendPayload 失败时 bytes 为空，R-144 上游
    // 已挡，此处兜底防静默零字节条目）；深度达 kMaxDepth 拒绝（§8.1：超出拒绝）。
    [[nodiscard]] bool enqueue(const QByteArray& payload);

    // 尚未交给传输层的字节 = 各条目长度和 − 当前条目已写游标。
    // 注意：这不是 pendingWriteBytes（那是"接受−确认"，权威在 SerialChannel）。
    [[nodiscard]] qint64 pendingBytes() const;

    // 队列内条目数（含写出中的当前条目）。
    [[nodiscard]] int depth() const;

    [[nodiscard]] bool empty() const;

    // 写推进：循环 writeBytes 把条目逐个写满。返回本次新接受字节总数（>=0）；
    // 传输报错（writeBytes < 0，含 R-177 未打开路径）→ 清队列、置失败标志、返回 -1。
    // 零接受（返回 0）即停：驱动缓冲满，剩余字节等确认/看门狗推进，不忙等。
    qint64 drain();

    // 清队列：断线（R-143）/超时/上层收尾用。同时重置失败标志（重开后队列可用，
    // 重连不补发旧条目）。pendingWriteBytes 归零不在此处（权威在 SerialChannel，
    // R-176 三处归零：open 成功/close/closed）。
    void clear();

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
