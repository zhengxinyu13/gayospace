// SendSession 单测（批次③第二步；测试向量先行，红笔）。
// 矩阵字母表 A~J 为唯一契约载体（TS-SW §6.1 第 5 条末尾；禁数字序号，R-281）。
// 覆盖：A 写后未排空不得判成；B 写失败退 3；C 部分写停滞观测拍载具 = m_writeCalls 增量
// （R-288）；D 半轮断线 sent 1 of 2；E 超时清场 close()（m_closeCount == 1）；F 低波特率
// 截止 13833 ms；G 轮间 Ctrl+C；H 轮内 Ctrl+C 不 close()（R-286）；I 间隔起算点 = 观测拍
// （R-287）；J stdout 行 + 泵计数；A′ 断线重连零补发（会话级）；D′ open 失败首拍终结。
// B′（Settled 非终态）/C′（连发两轮 Settled 判据）已在 test_serial_channel_write.cpp
// 的 R-253/R-265 用例覆盖，不重复建置；C′ 的会话侧效果由 J（x2 连发）体现。
// 驱动方式：假时钟逐拍 tick(nowMs += 拍距)，禁真 msleep。
#include <catch2/catch_test_macros.hpp>

#include <QByteArray>
#include <QString>

#include "cli/CliOptions.h"
#include "cli/SendSession.h"
#include "serial/SerialChannel.h"
#include "FakeTransport.h"

using gayospace::cli::CliExitCode;
using gayospace::cli::SendSession;
using gayospace::serial::SerialChannel;
using gayospace::serial::SerialChannelState;
using gayospace::serial::SerialParams;
using namespace gayospace::serial::test;

namespace {

struct Harness {
    FakeTransport transport;
    SerialChannel channel{&transport};
    SerialParams params;

    explicit Harness(qint32 baud = 115200)
    {
        params.baudRate = baud;
        channel.setAutoReconnect(false); // R-276：写路径用例对齐 CLI 实况
        channel.open(params);
        REQUIRE(channel.state() == SerialChannelState::Connected);
    }

    // 步进一拍：收尾出参落在本地，断言经由返回值与 Session 访问器完成
    bool step(SendSession& s, qint64 nowMs, CliExitCode* code = nullptr, QString* err = nullptr)
    {
        CliExitCode c = CliExitCode::Ok;
        QString e;
        const bool more = s.tick(nowMs, c, e);
        if (code != nullptr) {
            *code = c;
        }
        if (err != nullptr) {
            *err = e;
        }
        return more;
    }
};

} // namespace

// ---- A：write() 后未排空（未 pump），不得判成功 ----
TEST_CASE("[sendsession][A] write accepted without pump must not settle", "[sendsession][A]")
{
    Harness h;
    SendSession s(h.channel, QByteArrayLiteral("0123456789"), 1, 0);
    REQUIRE(h.step(s, 0));
    REQUIRE(h.step(s, 1));
    REQUIRE_FALSE(s.finished());
    // 纪律①：drainOutbound()==0 必配变化量断言——队列空时 drain 返 0 是恒真陷阱
    REQUIRE(h.channel.drainOutbound() == 0);
    REQUIRE(h.transport.m_writeCalls.size() == 1); // 排空后无续写调用
}

// ---- B：写失败（transport 拒写）→ 首拍终结、退 3 ----
TEST_CASE("[sendsession][B] write failed exits 3", "[sendsession][B]")
{
    Harness h;
    h.transport.m_writeFails = true;
    SendSession s(h.channel, QByteArrayLiteral("X"), 1, 0);
    CliExitCode code = CliExitCode::Ok;
    QString err;
    REQUIRE_FALSE(h.step(s, 0, &code, &err));
    REQUIRE(s.finished());
    REQUIRE(code == CliExitCode::SerialError);
    REQUIRE(err.contains(QStringLiteral("write failed")));
    REQUIRE(err.contains(QStringLiteral("sent 0 of 1 rounds")));
}

// ---- C：部分写停滞——载具 m_writeCalls 增量 = 拍数（R-288）----
TEST_CASE("[sendsession][C] stalled partial write observed via m_writeCalls", "[sendsession][C]")
{
    Harness h;
    h.transport.m_writeAcceptLimit = 4;
    SendSession s(h.channel, QByteArrayLiteral("0123456789"), 1, 0);
    REQUIRE(h.step(s, 0)); // 入队：内部同步 drain 接受 4（call #1）
    REQUIRE_FALSE(s.finished());

    // 停滞期：writeBytes 恒返 0，每拍 drainOutbound()==0 且调用数 +1
    h.transport.m_writeReturnsZero = true;
    REQUIRE(h.step(s, 1));
    REQUIRE(h.channel.drainOutbound() == 0);
    REQUIRE(h.transport.m_writeCalls.size() == 2); // 增量 = 拍数
    REQUIRE_FALSE(s.finished());
    REQUIRE(h.step(s, 2));
    REQUIRE(h.channel.drainOutbound() == 0);
    REQUIRE(h.transport.m_writeCalls.size() == 3); // 增量 = 拍数
    REQUIRE_FALSE(s.finished());

    // 解除停滞 + 确认追平 → 判成功
    h.transport.m_writeReturnsZero = false;
    h.transport.m_writeAcceptLimit = FakeTransport::kAcceptAll;
    REQUIRE(h.step(s, 3)); // drain 接受余下 6（call #4）
    h.transport.pump(10);
    CliExitCode code = CliExitCode::Ok;
    QString err;
    REQUIRE_FALSE(h.step(s, 4, &code, &err));
    REQUIRE(code == CliExitCode::Ok);
    REQUIRE(s.summaryLine() == QStringLiteral("sent 10 bytes x1"));
}

// ---- D：半轮断线 → 退 3、sent 1 of 2 rounds ----
TEST_CASE("[sendsession][D] disconnect mid round 2 reports 1 of 2", "[sendsession][D]")
{
    Harness h;
    SendSession s(h.channel, QByteArrayLiteral("AB"), 2, 0);
    REQUIRE(h.step(s, 0)); // 第 1 轮入队
    h.transport.pump(2);
    REQUIRE(h.step(s, 1)); // 第 1 轮 Settled → 间隔 0 → 第 2 轮入队
    REQUIRE(s.roundsSettled() == 1);
    REQUIRE(h.transport.m_writeCalls.size() == 2);
    h.transport.simulateDisconnect();
    CliExitCode code = CliExitCode::Ok;
    QString err;
    REQUIRE_FALSE(h.step(s, 2, &code, &err));
    REQUIRE(code == CliExitCode::SerialError);
    REQUIRE(err.contains(QStringLiteral("connection lost during send")));
    REQUIRE(err.contains(QStringLiteral("sent 1 of 2 rounds")));
}

// ---- E：超时清场 → close() 一 次（R-261）、残留归零、退 3 ----
TEST_CASE("[sendsession][E] deadline cleanup closes channel once", "[sendsession][E]")
{
    Harness h; // 115200 baud、3 B → 截止 = max(1000, …) = 1000 ms
    h.transport.m_writeReturnsZero = true;
    SendSession s(h.channel, QByteArrayLiteral("ABC"), 1, 0);
    REQUIRE(h.step(s, 0));   // 入队（零接受）
    REQUIRE(h.step(s, 1));   // 未到截止，继续等待
    REQUIRE_FALSE(s.finished());
    CliExitCode code = CliExitCode::Ok;
    QString err;
    REQUIRE_FALSE(h.step(s, 1000, &code, &err));
    REQUIRE(code == CliExitCode::SerialError);
    REQUIRE(err.contains(QStringLiteral("drain timed out after 1000 ms")));
    REQUIRE(err.contains(QStringLiteral("sent 0 of 1 rounds")));
    REQUIRE(h.transport.m_closeCount == 1); // R-261：超时清场 = close()
    REQUIRE(h.transport.m_pendingWrittenBytes == 0);
}

// ---- F：低波特率——1200 baud + 800 B，截止 13833 ms；未到不终结 ----
TEST_CASE("[sendsession][F] 1200baud 800B deadline is 13833ms", "[sendsession][F]")
{
    Harness h(1200);
    h.transport.m_writeReturnsZero = true;
    const QByteArray big(800, 'x');
    SendSession s(h.channel, big, 1, 0);
    REQUIRE(h.step(s, 0));
    REQUIRE(h.step(s, 6200)); // 6.2 s 拍：未终结
    REQUIRE_FALSE(s.finished());
    CliExitCode code = CliExitCode::Ok;
    QString err;
    REQUIRE_FALSE(h.step(s, 13833, &code, &err)); // 截止拍：终结
    REQUIRE(code == CliExitCode::SerialError);
    REQUIRE(err.contains(QStringLiteral("drain timed out after 13833 ms")));
    REQUIRE(h.transport.m_closeCount == 1);
}

// ---- G：轮间 Ctrl+C → 130、sent 1 of 3、不写第 2 轮 ----
TEST_CASE("[sendsession][G] ctrl-c between rounds stops without next write", "[sendsession][G]")
{
    Harness h;
    SendSession s(h.channel, QByteArrayLiteral("AB"), 3, 500);
    REQUIRE(h.step(s, 0)); // 第 1 轮入队
    h.transport.pump(2);
    REQUIRE(h.step(s, 1)); // Settled（观测拍 = 1，间隔 500 起）
    REQUIRE(h.step(s, 2)); // 间隔内
    s.requestStop();
    REQUIRE(h.transport.m_writeCalls.size() == 1);
    CliExitCode code = CliExitCode::Ok;
    QString err;
    REQUIRE_FALSE(h.step(s, 3, &code, &err));
    REQUIRE(code == CliExitCode::Interrupted);
    REQUIRE(err.contains(QStringLiteral("sent 1 of 3 rounds")));
    REQUIRE(h.transport.m_writeCalls.size() == 1); // 不写第 2 轮
}

// ---- H：轮内 Ctrl+C → 130、sent 0 of 1、不 close()（R-286）----
TEST_CASE("[sendsession][H] ctrl-c mid round leaves channel open", "[sendsession][H]")
{
    Harness h;
    SendSession s(h.channel, QByteArrayLiteral("ABC"), 1, 0);
    REQUIRE(h.step(s, 0)); // 入队、未确认
    s.requestStop();
    CliExitCode code = CliExitCode::Ok;
    QString err;
    REQUIRE_FALSE(h.step(s, 1, &code, &err));
    REQUIRE(code == CliExitCode::Interrupted);
    REQUIRE(err.contains(QStringLiteral("sent 0 of 1 rounds")));
    REQUIRE(h.transport.m_closeCount == 0); // R-286：Ctrl+C 不 close()，析构兜底
}

// ---- I：间隔起算点 = 观测拍（R-287）----
TEST_CASE("[sendsession][I] interval measured from observation beat", "[sendsession][I]")
{
    Harness h;
    SendSession s(h.channel, QByteArrayLiteral("AB"), 2, 100);
    REQUIRE(h.step(s, 0)); // 第 1 轮入队
    h.transport.pump(2);
    REQUIRE(h.step(s, 5)); // Settled 观测拍：nowMs = 5 → 间隔零点 5
    REQUIRE(s.roundsSettled() == 1);
    REQUIRE(h.step(s, 104)); // 5 + 100 - 1：不写
    REQUIRE(h.transport.m_writeCalls.size() == 1);
    REQUIRE(h.step(s, 105)); // 5 + 100：写第 2 轮
    REQUIRE(h.transport.m_writeCalls.size() == 2);
    h.transport.pump(2);
    CliExitCode code = CliExitCode::Ok;
    REQUIRE_FALSE(h.step(s, 106, &code));
    REQUIRE(code == CliExitCode::Ok);
    REQUIRE(s.summaryLine() == QStringLiteral("sent 2 bytes x2"));
}

// ---- J：stdout 行 + 泵计数（注入 PumpFn）----
TEST_CASE("[sendsession][J] summary line and pump count", "[sendsession][J]")
{
    Harness h;
    int pumps = 0;
    SendSession s(h.channel, QByteArrayLiteral("0123456789"), 2, 0,
                  [&pumps] { ++pumps; });
    REQUIRE(h.step(s, 0)); // 第 1 轮入队（write 内部同步 drain，不触发泵）
    h.transport.pump(10);
    REQUIRE(h.step(s, 1)); // Settled → 第 2 轮入队
    h.transport.pump(10);
    CliExitCode code = CliExitCode::Ok;
    QString err;
    REQUIRE_FALSE(h.step(s, 2, &code, &err));
    REQUIRE(code == CliExitCode::Ok);
    REQUIRE(err.isEmpty());
    REQUIRE(s.summaryLine() == QStringLiteral("sent 10 bytes x2"));
    REQUIRE(pumps == 3); // 泵计数 = 拍数
}

// ---- A′：断线 → 重连 → 新会话首拍零补发 ----
TEST_CASE("[sendsession][A2] reconnect then fresh session sends no stale bytes", "[sendsession][A2]")
{
    Harness h;
    {
        SendSession s(h.channel, QByteArrayLiteral("ABC"), 1, 0);
        REQUIRE(h.step(s, 0));
        h.transport.simulateDisconnect();
        CliExitCode code = CliExitCode::Ok;
        QString err;
        REQUIRE_FALSE(h.step(s, 1, &code, &err));
        REQUIRE(err.contains(QStringLiteral("connection lost during send")));
    }
    h.channel.open(h.params);
    REQUIRE(h.channel.state() == SerialChannelState::Connected);
    h.transport.markRound();
    SendSession s(h.channel, QByteArrayLiteral("XYZ"), 1, 0);
    REQUIRE(h.step(s, 10));
    // 纪律①：只接受了本轮自己的 3 字节，无断线残留补发
    REQUIRE(h.transport.acceptedSinceMark() == 3);
    REQUIRE(h.transport.m_pendingWrittenBytes == 3);
    h.transport.pump(3);
    CliExitCode code = CliExitCode::Ok;
    QString err;
    REQUIRE_FALSE(h.step(s, 11, &code, &err));
    REQUIRE(code == CliExitCode::Ok);
    REQUIRE(s.summaryLine() == QStringLiteral("sent 3 bytes x1"));
}

// ---- D′：open 失败（AccessDenied）→ 首拍即终结、退 3 ----
TEST_CASE("[sendsession][D2] open failure terminates on first tick", "[sendsession][D2]")
{
    FakeTransport transport;
    SerialChannel channel(&transport);
    channel.setAutoReconnect(false);
    SerialParams params;
    transport.m_nextOpenError = gayospace::serial::SerialErrorKind::AccessDenied;
    channel.open(params);
    REQUIRE(channel.state() == SerialChannelState::Failed);
    SendSession s(channel, QByteArrayLiteral("X"), 1, 0);
    CliExitCode code = CliExitCode::Ok;
    QString err;
    REQUIRE_FALSE((s.tick(0, code, err)));
    REQUIRE(s.finished());
    REQUIRE(code == CliExitCode::SerialError);
    REQUIRE(err.contains(QStringLiteral("connection lost during send")));
    REQUIRE(err.contains(QStringLiteral("sent 0 of 1 rounds")));
    REQUIRE(transport.m_writeCalls.isEmpty());
}
