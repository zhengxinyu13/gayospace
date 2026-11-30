// SendQueue 单测（批次③ §6.1 第 4 条 / §8.1 发送队列；R-181 结构约束）。
// 五断言组中队列层的部分：续写不重发三断言、断线即清、重连不补发；
// 看门狗/双截止是时间行为，归 SendSession（假时钟）用例，不在此处。
#include <catch2/catch_test_macros.hpp>

#include <QByteArray>

#include "FakeTransport.h"
#include "serial/SendQueue.h"

using gayospace::serial::SendQueue;
using namespace gayospace::serial::test;

TEST_CASE("SendQueue enqueue/unwrittenBytes/drain basic flow", "[sendqueue]")
{
    FakeTransport transport;
    SendQueue queue(&transport);
    // R-177：未打开的 writeBytes 一律 -1——除失败路径外，所有用例先开端口
    REQUIRE(transport.open(gayospace::serial::SerialParams{}));

    SECTION("空 payload 拒绝（encodeSendPayload 失败时 bytes 为空，R-144 上游已挡，此处兜底）")
    {
        REQUIRE_FALSE(queue.enqueue(QByteArray()));
        REQUIRE(queue.unwrittenBytes() == 0);
        REQUIRE(queue.depth() == 0);
    }

    SECTION("全收：一次 drain 写完，队列清空，入参逐字相等")
    {
        REQUIRE(queue.enqueue("0123456789"));
        REQUIRE(queue.unwrittenBytes() == 10);
        REQUIRE(queue.depth() == 1);
        REQUIRE(queue.drain() == 10);
        REQUIRE(queue.unwrittenBytes() == 0);
        REQUIRE(queue.empty());
        REQUIRE(transport.m_writeCalls.size() == 1);
        REQUIRE(transport.m_writeCalls.front() == "0123456789");
    }

    SECTION("多条目：drain 按入队序逐条写出")
    {
        REQUIRE(queue.enqueue("AAA"));
        REQUIRE(queue.enqueue("BB"));
        REQUIRE(queue.depth() == 2);
        REQUIRE(queue.drain() == 5);
        REQUIRE(queue.empty());
        REQUIRE(transport.m_writeCalls.size() == 2);
        REQUIRE(transport.m_writeCalls.front() == "AAA");
        REQUIRE(transport.m_writeCalls.back() == "BB");
    }
}

TEST_CASE("SendQueue partial-write resume: no resend, no cross-entry interleave (R-181, five assertions)", "[sendqueue]")
{
    FakeTransport transport;
    SendQueue queue(&transport);
    REQUIRE(transport.open(gayospace::serial::SerialParams{}));

    SECTION("单条目部分写：第二次入参 = payload.mid(accept)")
    {
        transport.m_writeAcceptLimit = 4;
        REQUIRE(queue.enqueue("0123456789"));
        REQUIRE(queue.drain() == 10);
        // 续写三断言（TS §6.1 第 4 条）——acceptLimit 对每次调用都生效：
        // 10 字节 / 每次 4 → 4+4+2，三次调用，第二三片只含剩余字节
        REQUIRE(transport.m_writeCalls.size() == 3);
        REQUIRE(transport.m_writeCalls.front() == "0123456789");
        REQUIRE(transport.m_writeCalls.at(1) == "456789"); // 只续剩余，不重发前 4 字节
        REQUIRE(transport.m_writeCalls.back() == "89");
        REQUIRE(transport.m_bytesAcceptedTotal == 10);      // 不丢不重
        // "首尾相接拼回"口径说明：writeBytes 入参含未确认前缀，逐片入参相加必
        // 重复计数——拼回不变量由 acceptedTotal == payload.size() + 逐片精确
        // 入参断言共同覆盖（TS §6.1 第 4 条三断言的落法）
        REQUIRE(queue.unwrittenBytes() == 0);
    }

    SECTION("多条目部分写：前条写满前，后条字节绝不出现（拍平 ring = 帧交织）")
    {
        transport.m_writeAcceptLimit = 3;
        REQUIRE(queue.enqueue("AAAA"));
        REQUIRE(queue.enqueue("BB"));
        REQUIRE(queue.drain() == 6);
        REQUIRE(transport.m_writeCalls.size() == 3);
        REQUIRE(transport.m_writeCalls.front() == "AAAA"); // 第一片 = 条目1前 3 字节
        REQUIRE(transport.m_writeCalls.at(1) == "A");      // 条目1尾巴，无条目2字节混入
        REQUIRE(transport.m_writeCalls.back() == "BB");
        // 不跨条目交错：三片入参 = "AAAA"(整条未确认前缀) + "A"(条目1尾巴) + "BB"
        // ——条目1 写满前 call2 只含条目1 字节，无任何条目2 字节混入
        // （R-202：逐片入参断言已钉死该不变量，不再重复拼接比较）
    }
}

TEST_CASE("SendQueue zero accept: no progress, no busy loop", "[sendqueue]")
{
    FakeTransport transport;
    SendQueue queue(&transport);
    REQUIRE(transport.open(gayospace::serial::SerialParams{}));

    transport.m_writeAcceptLimit = 0; // 每次接受 0 字节（R-191：记一条 accept=0 的调用）
    REQUIRE(queue.enqueue("DATA"));
    REQUIRE(queue.drain() == 0);
    REQUIRE(queue.unwrittenBytes() == 4); // 游标不动
    REQUIRE_FALSE(queue.empty());
    REQUIRE(transport.m_writeCalls.size() == 1);

    transport.m_writeAcceptLimit = FakeTransport::kAcceptAll; // 先恢复全收：此时"返 0"只能来自下面那个注入面（R-210——两面对同一载荷同返 0 时第二段无独立信息量）
    transport.m_writeReturnsZero = true; // 恒返 0（看门狗用例注入面，R-142）
    REQUIRE(queue.drain() == 0);
    REQUIRE(queue.unwrittenBytes() == 4);
}

TEST_CASE("SendQueue depth/empty with in-flight entry (R-223)", "[sendqueue]")
{
    FakeTransport transport;
    SendQueue queue(&transport);
    REQUIRE(transport.open(gayospace::serial::SerialParams{}));

    // depth() 的在飞分支（m_current 非空 +1）此前零用例覆盖：
    // 条目已被取出待写（pending → current），尚未写出任何字节
    transport.m_writeReturnsZero = true;
    REQUIRE(queue.enqueue("DATA"));
    REQUIRE(queue.drain() == 0);
    REQUIRE(transport.m_writeCalls.size() == 1); // 条目已取出交到写路径
    REQUIRE(queue.depth() == 1);                 // 在飞条目仍占深度名额
    REQUIRE_FALSE(queue.empty());                // empty 看两个容器，不单独判游标
    REQUIRE(queue.unwrittenBytes() == 4);        // 游标 0，字节全在
}

TEST_CASE("SendQueue write failure: clear queue and set failed flag", "[sendqueue]")
{
    FakeTransport transport;
    SendQueue queue(&transport);

    SECTION("writeBytes 恒返 -1")
    {
        REQUIRE(transport.open(gayospace::serial::SerialParams{}));
        transport.m_writeFails = true;
        REQUIRE(queue.enqueue("X"));
        REQUIRE(queue.drain() == -1);
        REQUIRE(queue.empty());
        REQUIRE(queue.unwrittenBytes() == 0);
        REQUIRE(queue.writeFailed());
        // R-197：失败态 enqueue 必须返 false——返 true = "收下了，永不发"，
        // 调用方会误信"已入队、会发"；GUI 定时发送的错误也会被错报成"队列满"
        REQUIRE_FALSE(queue.enqueue("after-fail"));
        REQUIRE(queue.empty());
    }

    SECTION("写满后断线 → 再写即 -1（R-177 暴露；中途断线归 SendSession/R-186）")
    {
        REQUIRE(transport.open(gayospace::serial::SerialParams{}));
        transport.m_writeAcceptLimit = 2;
        REQUIRE(queue.enqueue("ABCDEF"));
        // drain 循环推进到条目写满（每次 accept 2，共 3 次调用）——非"单次只写 2"
        REQUIRE(queue.drain() == 6);
        REQUIRE(queue.unwrittenBytes() == 0);
        REQUIRE(transport.m_writeCalls.size() == 3);
        transport.simulateDisconnect();
        REQUIRE(queue.enqueue("NEW"));
        REQUIRE(queue.drain() == -1); // 未打开 → -1 → 失败路径（R-177 暴露）
        REQUIRE(queue.empty());
        REQUIRE(queue.writeFailed());
        REQUIRE(queue.unwrittenBytes() == 0);
    }
}

TEST_CASE("SendQueue failure flag sticks across clear, reset only via resetFailure (R-198)", "[sendqueue]")
{
    FakeTransport transport;
    SendQueue queue(&transport);
    REQUIRE(transport.open(gayospace::serial::SerialParams{}));

    transport.m_writeFails = true;
    REQUIRE(queue.enqueue("X"));
    REQUIRE(queue.drain() == -1);
    REQUIRE(queue.writeFailed());

    // R-198①：clear() 只清数据、不动失败标志——标志粘滞到显式 resetFailure()。
    // 若 clear() 兼作重置，R-143 断线清场会顺手抹掉 R-139 的写失败上报
    // （"清场后 writeFailed() 恒假" = 判据失效），且旧写法从未被真用例覆盖
    queue.clear();
    REQUIRE(queue.empty());
    REQUIRE(queue.writeFailed()); // 粘滞：clear 后仍为真

    queue.resetFailure();
    REQUIRE_FALSE(queue.writeFailed()); // 仅显式 reset（重开路径）解除
    REQUIRE(queue.enqueue("fresh"));    // 解除后可正常入队
    REQUIRE(queue.unwrittenBytes() == 5);
    // R-209：reset 后必须证到"能写"而非仅"能入队"——若只测 enqueue，
    // GUI 漏调 resetFailure 的表现（拔一次线后所有发送都失败、报错指向写失败的假象）抓不住
    transport.m_writeFails = false;
    REQUIRE(queue.drain() == 5);
    REQUIRE(transport.m_writeCalls.back() == "fresh");
}

TEST_CASE("SendQueue clear: drop on disconnect, no resend after reconnect (R-143/R-181)", "[sendqueue]")
{
    FakeTransport transport;
    SendQueue queue(&transport);

    REQUIRE(queue.enqueue("old-1"));
    REQUIRE(queue.enqueue("old-2"));
    // 断线：SerialChannel 收 closed() 后调 clear()（ wiring 在 SerialChannel，
    // 此处按契约模拟该调用时序）；pendingWriteBytes 归零的权威在 SerialChannel
    queue.clear();
    REQUIRE(queue.empty());
    REQUIRE(queue.unwrittenBytes() == 0);
    REQUIRE(queue.depth() == 0);
    // R-198①：clear 不再重置失败标志（本用例从未置位，此处只断言数据侧清空；
    // 标志粘滞语义由上一个 TEST_CASE 真覆盖）

    // 重连后 drain：旧条目不补发（m_writeCalls 全程无写入）
    REQUIRE(transport.open(gayospace::serial::SerialParams{}));
    REQUIRE(queue.drain() == 0);
    REQUIRE(transport.m_writeCalls.isEmpty());
}

TEST_CASE("SendQueue depth cap 64 (GUI semantics; unreachable for CLI schedule A)", "[sendqueue]")
{
    FakeTransport transport;
    SendQueue queue(&transport);

    for (int i = 0; i < SendQueue::kMaxDepth; ++i) {
        REQUIRE(queue.enqueue(QByteArray(1, static_cast<char>(i))));
    }
    REQUIRE(queue.depth() == SendQueue::kMaxDepth);
    INFO("第 65 条入队必须被拒绝：超出上限拒绝并提示，不许静默丢弃队头");
    REQUIRE_FALSE(queue.enqueue("overflow"));
    REQUIRE(queue.depth() == SendQueue::kMaxDepth);
}
