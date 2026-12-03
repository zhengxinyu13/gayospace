// SendSession 单测（批次③第二步；测试向量先行，红笔）。
// 矩阵字母表 A~K 为唯一契约载体（TS-SW §6.1 第 5 条末尾；禁数字序号，R-281）。
// 覆盖：A 写后未排空不得判成；B 写失败退 3；C 零接受停滞观测拍载具 = m_writeCalls 增量
// （R-288；R-296 勘误：部分接受在 fake 上不可构造停滞，唯一跨拍停滞形状是零接受）；D 半轮断线 sent 1 of 2；E 超时清场 close()（m_closeCount == 1）；E2 第 2 轮
// 截止量纲锁（起点非零，R-291）；E3 超时清残留（pending 非零先行，R-293）；F 低波特率
// 截止 13833 ms；G 轮间 Ctrl+C；H 轮内 Ctrl+C 不 close()（R-286）；I 间隔起算点 = 观测拍
// （R-287）；J stdout 行 + 泵计数；K Ctrl+C 在已排空未观测窗口（N 以观测为准，R-292）；
// A′ 断线重连零补发（会话级）；D′ open 失败首拍终结。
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
    SendSession s(h.channel, QByteArrayLiteral("0123456789"), 1, 0, {});
    REQUIRE(h.step(s, 0));
    REQUIRE(h.step(s, 1));
    REQUIRE_FALSE(s.finished());
    // R-294：未排空的直接证据——已接受 10、确认 0（writeCalls==1 只证"没有续写"）
    REQUIRE(h.channel.pendingWriteBytes() == 10);
    // 纪律①：drainOutbound()==0 必配变化量断言——队列空时 drain 返 0 是恒真陷阱
    REQUIRE(h.channel.drainOutbound() == 0);
    REQUIRE(h.transport.m_writeCalls.size() == 1); // 排空后无续写调用
}

// ---- B：写失败（transport 拒写）→ 首拍终结、退 3 ----
TEST_CASE("[sendsession][B] write failed exits 3", "[sendsession][B]")
{
    Harness h;
    h.transport.m_writeFails = true;
    SendSession s(h.channel, QByteArrayLiteral("X"), 1, 0, {});
    CliExitCode code = CliExitCode::Ok;
    QString err;
    REQUIRE_FALSE(h.step(s, 0, &code, &err));
    REQUIRE(s.finished());
    REQUIRE(code == CliExitCode::SerialError);
    REQUIRE(err.contains(QStringLiteral("write failed")));
    REQUIRE(err.contains(QStringLiteral("sent 0 of 1 rounds")));
    // R-333（2026-12-03）：errorText() 必须恰为两行（关键词行 + sent 行）——main 逐行加
    // "send: " 前缀（R-332）依赖这一形状；行数变了前缀逻辑即错，而 main.cpp 不进测试
    // 二进制，只有这里锁得住根因。
    REQUIRE(err.count(QStringLiteral("\n")) == 1);
}

// ---- C：零接受停滞——观测载具 = m_writeCalls 增量 = 拍数（R-288）----
TEST_CASE("[sendsession][C] stalled zero-accept write tracked via m_writeCalls", "[sendsession][C]")
{
    Harness h;
    // R-191：零接受注入面之二（m_writeAcceptLimit = 0）——limit > 0 的部分接受会被
    // drain() 单拍内追平（accept > 0 不 break），只有零接受才形成跨拍停滞
    h.transport.m_writeAcceptLimit = 0;
    SendSession s(h.channel, QByteArrayLiteral("0123456789"), 1, 0, {});
    REQUIRE(h.step(s, 0)); // 入队：write 内部 drain（call #1，接受 0）+ 拍末 drain（call #2）
    REQUIRE_FALSE(s.finished());

    // 停滞期：每拍零进展；bare drainOutbound()==0 是恒真陷阱（纪律①），
    // 可观测载具 = m_writeCalls 增量 = 拍数（R-288）
    REQUIRE(h.step(s, 1));
    REQUIRE(h.transport.m_writeCalls.size() == 3);
    REQUIRE_FALSE(s.finished());
    REQUIRE(h.step(s, 2));
    REQUIRE(h.transport.m_writeCalls.size() == 4); // 增量 = 拍数
    REQUIRE_FALSE(s.finished());

    // 解除停滞 + 确认追平 → 判成功
    h.transport.m_writeAcceptLimit = FakeTransport::kAcceptAll;
    REQUIRE(h.step(s, 3)); // drain 全收 10（call #5）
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
    SendSession s(h.channel, QByteArrayLiteral("AB"), 2, 0, {});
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
    SendSession s(h.channel, QByteArrayLiteral("ABC"), 1, 0, {});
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
    // 残留清零证据已让位 E3（R-293）：本注入面下 pending 本就恒为 0，原 ==0 断言无分辨力
}

// ---- F：低波特率——1200 baud + 800 B，截止 13833 ms；未到不终结 ----
TEST_CASE("[sendsession][F] 1200baud 800B deadline is 13833ms", "[sendsession][F]")
{
    Harness h(1200);
    h.transport.m_writeReturnsZero = true;
    const QByteArray big(800, 'x');
    SendSession s(h.channel, big, 1, 0, {});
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
    SendSession s(h.channel, QByteArrayLiteral("AB"), 3, 500, {});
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

// ---- G′：第 2 轮排空后的间隔期 Ctrl+C → 130、sent 2 of 3、不写第 3 轮 ----
// R-332（2026-12-02）：DoD ⑧ 正文的验收时机是"第 2 轮排空后"，而 G 组只到"第 1 轮排空后"
// （1 of 3）——两者被同一个组号引用，DoD 写着"矩阵 G/H 组"却不成立。本条补上 DoD ⑧
// 真正指的那个时机，并锁住 N 的**累加**（此前 fake 只测过 N=0 与 N=1）。
TEST_CASE("[sendsession][G-prime] ctrl-c after second round reports 2 of 3", "[sendsession][G-prime]")
{
    Harness h;
    SendSession s(h.channel, QByteArrayLiteral("AB"), 3, 500, {});
    REQUIRE(h.step(s, 0));     // 第 1 轮入队
    h.transport.pump(2);
    REQUIRE(h.step(s, 1));     // 第 1 轮 Settled（观测拍 = 1 → 间隔零点 1，第 2 轮在 501 入队）
    REQUIRE(h.step(s, 2));     // 间隔内
    REQUIRE(h.step(s, 501));   // 1 + 500：第 2 轮入队
    h.transport.pump(2);
    REQUIRE(h.step(s, 502));   // 第 2 轮 Settled → roundsSettled == 2
    REQUIRE(s.roundsSettled() == 2);
    REQUIRE(h.transport.m_writeCalls.size() == 2);
    s.requestStop();
    CliExitCode code = CliExitCode::Ok;
    QString err;
    REQUIRE_FALSE(h.step(s, 503, &code, &err));
    REQUIRE(code == CliExitCode::Interrupted);
    REQUIRE(err.contains(QStringLiteral("sent 2 of 3 rounds")));
    REQUIRE(h.transport.m_writeCalls.size() == 2); // 不写第 3 轮
}

// ---- H：轮内 Ctrl+C → 130、sent 0 of 1、不 close()（R-286）----
TEST_CASE("[sendsession][H] ctrl-c mid round leaves channel open", "[sendsession][H]")
{
    Harness h;
    SendSession s(h.channel, QByteArrayLiteral("ABC"), 1, 0, {});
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
    SendSession s(h.channel, QByteArrayLiteral("AB"), 2, 100, {});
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

// ---- E2：第 2 轮截止量纲锁（R-291）——起点非零时按"已过时长 ≥ 截止时长"判超时 ----
// 若把量纲写成绝对时刻（nowMs >= 截止值），第 2 轮会在 nowMs = 1000 提前挨砍——本条是唯一探测器
TEST_CASE("[sendsession][E2] round-2 deadline measured as elapsed duration", "[sendsession][E2]")
{
    Harness h;
    SendSession s(h.channel, QByteArrayLiteral("ABC"), 2, 0, {});
    REQUIRE(h.step(s, 0)); // 第 1 轮入队（3 B @115200，截止时长 1000 ms）
    h.transport.pump(3);
    h.transport.m_writeReturnsZero = true; // 第 2 轮零接受 → 只能等截止
    REQUIRE(h.step(s, 500)); // 观测拍 = 500：第 1 轮 Settled、间隔 0 → 第 2 轮入队（起点 500）
    REQUIRE(s.roundsSettled() == 1);
    REQUIRE(h.step(s, 1499)); // 已过 999 ms：未到截止
    REQUIRE_FALSE(s.finished());
    CliExitCode code = CliExitCode::Ok;
    QString err;
    REQUIRE_FALSE(h.step(s, 1500, &code, &err)); // 已过 1000 ms：终结
    REQUIRE(code == CliExitCode::SerialError);
    REQUIRE(err.contains(QStringLiteral("drain timed out after 1000 ms")));
    REQUIRE(h.transport.m_closeCount == 1);
}

// ---- E3：超时清残留（R-293）——全收未 pump：pending 先非零、close 后归零才有分辨力 ----
TEST_CASE("[sendsession][E3] deadline close clears unconfirmed residue", "[sendsession][E3]")
{
    Harness h;
    SendSession s(h.channel, QByteArrayLiteral("ABC"), 1, 0, {});
    REQUIRE(h.step(s, 0)); // 全量接受、未确认
    REQUIRE(h.transport.m_pendingWrittenBytes == 3); // 纪律①（R-293 收紧）：非零先行
    CliExitCode code = CliExitCode::Ok;
    QString err;
    REQUIRE_FALSE(h.step(s, 1000, &code, &err)); // 截止：close() 清场（R-261）
    REQUIRE(code == CliExitCode::SerialError);
    REQUIRE(err.contains(QStringLiteral("drain timed out after 1000 ms")));
    REQUIRE(h.transport.m_closeCount == 1);
    REQUIRE(h.transport.m_pendingWrittenBytes == 0); // 同用例内出现过非零，本断言有分辨力
}

// ---- K：Ctrl+C 在已排空未观测窗口（R-292）——N 以会话观测到的 Settled 为准 ----
TEST_CASE("[sendsession][K] ctrl-c before observing settled counts zero", "[sendsession][K]")
{
    Harness h;
    SendSession s(h.channel, QByteArrayLiteral("ABC"), 1, 0, {});
    REQUIRE(h.step(s, 0)); // 入队、全量接受
    h.transport.pump(3);   // 确认已到，但会话尚未观测
    s.requestStop();
    CliExitCode code = CliExitCode::Ok;
    QString err;
    REQUIRE_FALSE(h.step(s, 1, &code, &err));
    REQUIRE(code == CliExitCode::Interrupted);
    REQUIRE(err.contains(QStringLiteral("sent 0 of 1 rounds"))); // 少计不假成功，方向安全
    REQUIRE(h.transport.m_closeCount == 0); // R-286 同口径：Ctrl+C 不 close()
}

// ---- A′：断线 → 重连 → 新会话首拍零补发 ----
TEST_CASE("[sendsession][A2] reconnect then fresh session sends no stale bytes", "[sendsession][A2]")
{
    Harness h;
    {
        SendSession s(h.channel, QByteArrayLiteral("ABC"), 1, 0, {});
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
    SendSession s(h.channel, QByteArrayLiteral("XYZ"), 1, 0, {});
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
// R-299：本组只锁通道侧兜底文案。main 必须先 open() 并走 formatOpenError（R-132）——
// open 失败不得走到会话（DoD ② 要的是 "may be held by another program or the GUI"，不是本组的兜底关键词）。
TEST_CASE("[sendsession][D2] open failure terminates on first tick", "[sendsession][D2]")
{
    FakeTransport transport;
    SerialChannel channel(&transport);
    channel.setAutoReconnect(false);
    SerialParams params;
    transport.m_nextOpenError = gayospace::serial::SerialErrorKind::AccessDenied;
    channel.open(params);
    REQUIRE(channel.state() == SerialChannelState::Failed);
    SendSession s(channel, QByteArrayLiteral("X"), 1, 0, {});
    CliExitCode code = CliExitCode::Ok;
    QString err;
    REQUIRE_FALSE((s.tick(0, code, err)));
    REQUIRE(s.finished());
    REQUIRE(code == CliExitCode::SerialError);
    REQUIRE(err.contains(QStringLiteral("connection lost during send")));
    REQUIRE(err.contains(QStringLiteral("sent 0 of 1 rounds")));
    REQUIRE(transport.m_writeCalls.isEmpty());
}
