// SerialChannel 写路径单测（第 52 轮后契约：§8.1 write()/roundSettled()；
// 用例编号对应第 52 轮评审 §6 表 1~8，R-237/R-238 修正后的一次绿）。
// 重连/状态机既有用例在 test_serial_channel.cpp，不在此重复。
#include <catch2/catch_test_macros.hpp>

#include <QByteArray>

#include "FakeTransport.h"
#include "serial/SerialChannel.h"

using gayospace::serial::SerialChannel;
using gayospace::serial::SerialChannelState;
using gayospace::serial::WriteResult;
using gayospace::serial::RoundState;
using namespace gayospace::serial::test;

namespace {

// 打开并断言进入 Connected（FakeTransport 同步 emit opened）
void openConnected(FakeTransport& transport, SerialChannel& channel)
{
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
    REQUIRE(channel.write(QByteArray(4, 'b')) == WriteResult::QueueFull);
    // 满 ≠ 失败态：粘滞标志未置，判据只停在 NotYet（若误报 WriteFailed 此处即红）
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

TEST_CASE("SerialChannel reopen clears sticky flag, write succeeds again (#6, R-219)", "[serialchannel]")
{
    FakeTransport transport;
    SerialChannel channel(&transport);
    openConnected(transport, channel);

    transport.m_writeFails = true;
    REQUIRE(channel.write("X") == WriteResult::WriteFailed);

    // 重开成功路径必须调 resetFailure（R-219：粘滞标志唯一出口不是进程重启）
    openConnected(transport, channel);
    transport.m_writeFails = false;
    REQUIRE(channel.write("fresh") == WriteResult::Accepted);
    REQUIRE(channel.roundSettled() == RoundState::NotYet); // 不是 WriteFailed（标志已解除）
}

TEST_CASE("SerialChannel disconnect during round: Disconnected wins, even after write (#7, R-237)", "[serialchannel]")
{
    FakeTransport transport;
    SerialChannel channel(&transport);
    openConnected(transport, channel);

    REQUIRE(channel.write("ABC") == WriteResult::Accepted);

    // 等待中断线：写错误不拆连接（R-198），两者同时成立真因是断线——
    // 顺序钉死 Disconnected 在前（R-237：WriteFailed 在前会把 DoD ③ 文案堵死）
    transport.simulateDisconnect();
    REQUIRE(channel.roundSettled() == RoundState::Disconnected);

    // 断线后首次 write：不 drain（不污染粘滞标志），roundSettled 仍 Disconnected
    REQUIRE(channel.write("NEW") == WriteResult::Accepted);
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
