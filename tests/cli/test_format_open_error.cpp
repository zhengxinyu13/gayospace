// formatOpenError 单测（R-132；测试向量先行，红笔）。
// 契约（TS:289"端口占用提示"）：打不开端口时错误信息注明"可能被另一个程序或 GUI 占用"；
// 占用提示只在 AccessDenied 附带，其他错误类型不提示（避免误导排查方向，R-132）。
// R-331（2026-12-02）：整行必须纯 ASCII——detail（core 的 userMessage，中文）不得回显，
// 否则 Windows 936 控制台下乱码。本文件的 ascii-only 用例是该条的回归锁。
// R-306：第 3 条（non-busy kinds）与两条"无空括号"断言在红笔期（stub 恒空串）恒真，
// 定位是绿笔期回归锁——红笔自检按"有分辨力的断言必红"口径执行，不按 4/4 全红。
// R-301 回归锁：detail 传真实链路形状（userMessage(AccessDenied) 中文整句），
// 断言 count == 1——contains 对"出现两次"完全无感，这是夹具形状 ≠ 生产形状的教训。
#include <catch2/catch_test_macros.hpp>

#include <algorithm>

#include <QString>

#include "cli/FormatOpenError.h"
#include "serial/SerialError.h"

using gayospace::cli::formatOpenError;
using gayospace::serial::SerialErrorKind;
using gayospace::serial::userMessage;

namespace {

bool isAsciiOnly(const QString& text)
{
    return std::all_of(text.cbegin(), text.cend(),
                       [](QChar ch) { return ch.unicode() < 0x80; });
}

} // namespace

TEST_CASE("[formatopenerror] access denied carries occupancy hint", "[formatopenerror]")
{
    const QString line = formatOpenError(QStringLiteral("COM3"),
                                         SerialErrorKind::AccessDenied,
                                         QStringLiteral("Access is denied"));
    REQUIRE(line.contains(QStringLiteral("COM3")));
    REQUIRE(line.contains(QStringLiteral("access denied")));
    // R-342（2026-12-03）：三因并列的"设备可能不存在"是 R-335 的核心修复点
    // （Windows 对不存在的 COM 名也报 PermissionError）——删掉这一因，7 条用例
    // 全绿、R-335 静默复发，故单独锁。
    REQUIRE(line.contains(QStringLiteral("may not be present")));
    REQUIRE(line.contains(QStringLiteral("may be held by another program or the GUI")));
}

TEST_CASE("[formatopenerror] access denied without detail still names the kind", "[formatopenerror]")
{
    const QString line = formatOpenError(QStringLiteral("COM7"),
                                         SerialErrorKind::AccessDenied,
                                         QString());
    REQUIRE(line.contains(QStringLiteral("COM7")));
    REQUIRE(line.contains(QStringLiteral("access denied")));
    REQUIRE(line.contains(QStringLiteral("may be held by another program or the GUI")));
    REQUIRE_FALSE(line.contains(QStringLiteral("()")));
}

TEST_CASE("[formatopenerror] non-busy kinds carry no occupancy hint", "[formatopenerror]")
{
    REQUIRE_FALSE(formatOpenError(QStringLiteral("COM3"), SerialErrorKind::DeviceNotFound,
                                  QStringLiteral("device not found"))
                      .contains(QStringLiteral("may be held by another program")));
    REQUIRE_FALSE(formatOpenError(QStringLiteral("COM3"), SerialErrorKind::ResourceLost,
                                  QStringLiteral("resource lost"))
                      .contains(QStringLiteral("may be held by another program")));
    REQUIRE_FALSE(formatOpenError(QStringLiteral("COM3"), SerialErrorKind::Unsupported,
                                  QString())
                      .contains(QStringLiteral("may be held by another program")));
}

TEST_CASE("[formatopenerror] no detail and non-busy kind yields minimal line", "[formatopenerror]")
{
    const QString line = formatOpenError(QStringLiteral("COM9"), SerialErrorKind::OpenFailed,
                                         QString());
    REQUIRE(line.contains(QStringLiteral("COM9")));
    REQUIRE(line.contains(QStringLiteral("failed to open port")));
    REQUIRE_FALSE(line.contains(QStringLiteral("()")));
}

// ---- R-301：真实 detail 形状下占用提示只出现一次（count 锁，contains 抓不到重复）----
TEST_CASE("[formatopenerror] occupancy hint appears exactly once with real detail", "[formatopenerror]")
{
    const QString line = formatOpenError(QStringLiteral("COM3"),
                                         SerialErrorKind::AccessDenied,
                                         userMessage(SerialErrorKind::AccessDenied));
    REQUIRE(line.count(QStringLiteral("may be held by another program or the GUI")) == 1);
}

// ---- R-331：真实链路 detail 是中文（userMessage），输出必须仍为纯 ASCII ----
// 这条在旧实现（回显 detail）下必红：旧输出含"端口被占用或权限不足"。
TEST_CASE("[formatopenerror] chinese detail is not echoed, line stays ascii", "[formatopenerror]")
{
    const QString line = formatOpenError(QStringLiteral("COM3"),
                                         SerialErrorKind::AccessDenied,
                                         userMessage(SerialErrorKind::AccessDenied));
    REQUIRE(isAsciiOnly(line));
    REQUIRE_FALSE(line.contains(QStringLiteral("端口")));
}

TEST_CASE("[formatopenerror] every kind stays ascii even with chinese detail", "[formatopenerror]")
{
    using K = SerialErrorKind;
    const K kinds[] = {K::None,  K::DeviceNotFound, K::AccessDenied, K::OpenFailed,
                       K::Read,  K::Write,          K::ResourceLost, K::Unsupported,
                       K::Timeout, K::NotOpen,      K::Unknown};
    // 不用 INFO（依赖 catch_message.hpp）；失败时按 kind 序号逐条构造 SECTION 成本高，
    // 改为在被测串里带上 "cannot open port" 前缀——出错时 Catch2 打印实际值即可定位。
    for (const K kind : kinds) {
        const QString line = formatOpenError(QStringLiteral("COM1"), kind, userMessage(kind));
        REQUIRE(isAsciiOnly(line));
    }
}
