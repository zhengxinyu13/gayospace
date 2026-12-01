// SerialChannel 写路径单测（第 53 轮后契约：§8.1 write()/roundSettled()；
// 用例编号对应第 52 轮评审 §6 表 1~8 + 第 53 轮 R-250/R-253 新增）。
// 重连/状态机既有用例在 test_serial_channel.cpp，不在此重复。
#include <catch2/catch_test_macros.hpp>

#include <QByteArray>

#include "FakeTransport.h"
#include "serial/SerialChannel.h"

using gayospace::serial::SerialChannel;
using gayospace::serial::SerialChannelState;
using gayospace::serial::SerialErrorKind;
using gayospace::serial::WriteResult;
using gayospace::serial::RoundState;
using namespace gayospace::serial::test;

namespace {

// 打开并断言进入 Connected（FakeTransport 同步 emit opened）。
// R-276：显式关自动重连——与 CLI send 实况一致（R-159：接线须 setAutoReconnect(false)）；
// 默认 true 时断线走 Reconnecting（不关端口），矩阵照抄会测到 CLI 不会走的配置
void openConnected(FakeTransport& transport, SerialChannel& channel)
{
    channel.setAutoReconnect(false);
    channel.open(gayospace::serial::SerialParams{});
    REQUIRE(transport.isOpen());
    REQUIRE(channel.state() == SerialChannelState::Connected);
}

} // namespace

TEST_CASE("SerialChannel write accepted settles after confirm (#1/#2)", "[serialchannel]")
{
    FakeTransport transport;
    SerialChannel channel(&transport);
    openConnected(transport, channel);

    REQUIRE(channel.write("0123456789") == WriteResult::Accepted);
    REQUIRE(channel.roundSettled() == RoundState::NotYet); // 未确认不得判排空（R-195）
    REQUIRE(channel.pendingWriteBytes() == 10);            // 接受 10 − 确认 0

    transport.pump(10);
    REQUIRE(channel.roundSettled() == RoundState::Settled);
    REQUIRE(channel.pendingWriteBytes() == 0);
}

TEST_CASE("SerialChannel write empty payload: RejectedEmpty, never Settled (#3 R-238 empty payload)", "[serialchannel]")
{
    FakeTransport transport;
    SerialChannel channel(&transport);
    openConnected(transport, channel);

    REQUIRE(channel.write(QByteArray()) == WriteResult::RejectedEmpty);
    // R-238：空 payload 若置 m_roundExpected=0，0==0 会假判 Settled（零字节假排空）
    REQUIRE(channel.roundSettled() != RoundState::Settled);
    REQUIRE(channel.roundSettled() == RoundState::NotYet);
    REQUIRE(channel.pendingWriteBytes() == 0);
}

TEST_CASE("SerialChannel write queue full: QueueFull (#4 R-242 enum dispatch)", "[serialchannel]")
{
    FakeTransport transport;
    SerialChannel channel(&transport);
    openConnected(transport, channel);

    // 零接受让条目滞留队列（drain 每拍推进 0），64 次写满深度上限
    transport.m_writeReturnsZero = true;
    for (int i = 0; i < 64; ++i) {
        REQUIRE(channel.write(QByteArray(4, 'a')) == WriteResult::Accepted);
    }
    // R-282：真判据 = QueueFull 不触发 drain → writeBytes 调用数不变
    //（acceptedSinceMark 在 m_writeReturnsZero 下恒真——writeBytes 早退不计数，
    // R-279 给的修法不成立，评审已认账；红笔自检：把实现换成必然错的版本会红）
    const auto callsBefore = transport.m_writeCalls.size();
    REQUIRE(channel.write(QByteArray(4, 'b')) == WriteResult::QueueFull);
    REQUIRE(transport.m_writeCalls.size() == callsBefore); // 未入队 → 无 drain → 无 writeBytes
    // 满 ≠ 失败态：粘滞标志未置（若误报 WriteFailed 此处即红）
    REQUIRE(channel.roundSettled() == RoundState::NotYet);
}

TEST_CASE("SerialChannel write failure: WriteFailed, pending zero (#5)", "[serialchannel]")
{
    FakeTransport transport;
    SerialChannel channel(&transport);
    openConnected(transport, channel);

    transport.m_writeFails = true;
    REQUIRE(channel.write("X") == WriteResult::WriteFailed); // R-218：不进等待循环
    REQUIRE(channel.roundSettled() == RoundState::WriteFailed);
    REQUIRE(channel.pendingWriteBytes() == 0); // 失败清场，pending 不加（R-208②）
}

TEST_CASE("SerialChannel reopen clears sticky flag, write succeeds again (#6, R-219/R-256)", "[serialchannel]")
{
    FakeTransport transport;
    SerialChannel channel(&transport);
    openConnected(transport, channel);

    transport.m_writeFails = true;
    REQUIRE(channel.write("X") == WriteResult::WriteFailed);

    // R-256：契约场景是"写失败 → close() → open() 成功"（§8.1 接线义务）——
    // close() 那条分支（清队列 + 归零）必须真的走到，直接 open() 覆盖不到它
    channel.close();
    openConnected(transport, channel);
    transport.m_writeFails = false;
    REQUIRE(channel.write("fresh") == WriteResult::Accepted);
    REQUIRE(channel.roundSettled() == RoundState::NotYet); // 不是 WriteFailed（标志已解除）
}

TEST_CASE("SerialChannel disconnect during round: Disconnected wins, even after write (#7, R-237/R-250)", "[serialchannel]")
{
    FakeTransport transport;
    SerialChannel channel(&transport);
    openConnected(transport, channel);

    REQUIRE(channel.write("ABC") == WriteResult::Accepted);

    // 等待中断线：写错误不拆连接（R-198），两者同时成立真因是断线——
    // 顺序钉死 Disconnected 在前（R-237：WriteFailed 在前会把 DoD ③ 文案堵死）
    transport.simulateDisconnect();
    REQUIRE(channel.roundSettled() == RoundState::Disconnected);
    // R-276：autoReconnect=false（CLI 实况）下断线直达 Disconnected（不走 Reconnecting）。
    // 不断言 m_closeCount：simulateDisconnect 先置 m_open=false，通道回落的
    // transport->close() 被 R-185 早退吞掉（no-op，与真实 QSerialPort 语义一致）
    REQUIRE(channel.state() == SerialChannelState::Disconnected);

    // 断线后首次 write：R-250 改契約——非 Connected 入队之前即返 NotConnected
    // （不入队、无残留、重连后零补发），roundSettled 仍 Disconnected
    REQUIRE(channel.write("NEW") == WriteResult::NotConnected);
    REQUIRE(channel.roundSettled() == RoundState::Disconnected);
    REQUIRE(channel.pendingWriteBytes() == 0); // 断线归零（R-176）
}

TEST_CASE("SerialChannel close then late confirm is dropped (#8, R-193/R-176)", "[serialchannel]")
{
    FakeTransport transport;
    SerialChannel channel(&transport);
    openConnected(transport, channel);

    REQUIRE(channel.write("ABCDE") == WriteResult::Accepted);
    REQUIRE(channel.pendingWriteBytes() == 5);

    channel.close();
    REQUIRE(channel.pendingWriteBytes() == 0); // close 归零（R-176 三处之一）

    transport.pumpRaw(5); // 归零后迟到的确认——一律丢弃，不得把 pending 推成负/复活
    REQUIRE(channel.pendingWriteBytes() == 0);
    REQUIRE(channel.roundSettled() != RoundState::Settled); // close 后未开轮（R-238）
}

TEST_CASE("SerialChannel bytes enqueued while disconnected are never sent after reconnect (R-250)", "[serialchannel]")
{
    FakeTransport transport;
    SerialChannel channel(&transport);
    openConnected(transport, channel);

    // 断线 → 断线期间 write：入队之前即被拒（NotConnected），队列零残留
    transport.simulateDisconnect();
    REQUIRE(channel.write("ABC") == WriteResult::NotConnected);

    // 重连成功（opened 路径：resetFailure + pending 归零 + roundActive=false）
    REQUIRE(transport.open(gayospace::serial::SerialParams{}));
    REQUIRE(channel.state() == SerialChannelState::Connected);

    // 首拍 drain：残留字节一个都不发、不被接受（R-250：补发即错发，R-143）
    transport.markRound();
    REQUIRE(channel.drainOutbound() == 0);
    REQUIRE(transport.acceptedSinceMark() == 0);
    REQUIRE(channel.pendingWriteBytes() == 0);

    // 之后正常 write：账本没被残留带歪（旧实现此处 accepted=6≠3 永不 Settled）
    REQUIRE(channel.write("XYZ") == WriteResult::Accepted);
    transport.pump(3);
    REQUIRE(channel.roundSettled() == RoundState::Settled);
    REQUIRE(channel.pendingWriteBytes() == 0);
}

TEST_CASE("SerialChannel write ends previous round: Settled then empty write returns to NotYet (R-253)", "[serialchannel]")
{
    FakeTransport transport;
    SerialChannel channel(&transport);
    openConnected(transport, channel);

    REQUIRE(channel.write("0123456789") == WriteResult::Accepted);
    transport.pump(10);
    REQUIRE(channel.roundSettled() == RoundState::Settled);

    // R-253：write() 隐含结束上一轮（轮的终点绑到下一次 write 的起点）——
    // Settled 不是终态：不复位的话，随后的空 payload 仍读到上一轮的 Settled（假排空）
    REQUIRE(channel.write(QByteArray()) == WriteResult::RejectedEmpty);
    REQUIRE(channel.roundSettled() == RoundState::NotYet);
}

TEST_CASE("SerialChannel back-to-back rounds both settle (R-265)", "[serialchannel]")
{
    FakeTransport transport;
    SerialChannel channel(&transport);
    openConnected(transport, channel);

    // R-265：同一通道连发两轮——CLI --repeat N 的全部行为，也是 R-253（轮的终点）
    // 唯一可能弄坏的东西；兼防"轮活动期间拒绝 write"的错误闸门（R-262 误读的回归锁）
    REQUIRE(channel.write("AB") == WriteResult::Accepted);
    transport.pump(2);
    REQUIRE(channel.roundSettled() == RoundState::Settled);

    REQUIRE(channel.write("CD") == WriteResult::Accepted);
    transport.pump(2);
    REQUIRE(channel.roundSettled() == RoundState::Settled);
    REQUIRE(channel.pendingWriteBytes() == 0);
}

TEST_CASE("SerialChannel write after open failure returns NotConnected, never enters wait (R-263/D)", "[serialchannel]")
{
    FakeTransport transport;
    SerialChannel channel(&transport);

    // 占用：不重试 → openFailed + Failed 终态（本会话从未 Connected）
    transport.m_nextOpenError = SerialErrorKind::AccessDenied;
    channel.open(gayospace::serial::SerialParams{});
    REQUIRE(channel.state() == SerialChannelState::Failed);

    // R-263：NotConnected 的映射文案预设"本会话曾 Connected"——open 未成功时
    // 调用方不得进入写路径；write() 即返 NotConnected，无残留、不触发 drain
    REQUIRE(channel.write("X") == WriteResult::NotConnected);
    REQUIRE(channel.pendingWriteBytes() == 0);
    // R-263 红笔：open 失败后 roundSettled() 的返回值钉死为 Disconnected（① 判据）
    REQUIRE(channel.roundSettled() == RoundState::Disconnected);
}
