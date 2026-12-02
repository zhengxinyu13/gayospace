// formatOpenError 单测（R-132；测试向量先行，红笔）。
// 契约（TS:289"端口占用提示"）：打不开端口时错误信息注明"可能被 GUI 或其他程序占用"；
// 占用提示只在 AccessDenied 附带，其他错误类型不提示（避免误导排查方向，R-132）。
// detail 为空时不得产生空括号残迹；行内必须含端口名。
// R-306：第 3 条（non-busy kinds）与两条"无空括号"断言在红笔期（stub 恒空串）恒真，
// 定位是绿笔期回归锁——红笔自检按"有分辨力的断言必红"口径执行，不按 4/4 全红。
// R-301 回归锁：detail 传真实链路形状（userMessage(AccessDenied) 中文整句），
// 断言 count == 1——contains 对"出现两次"完全无感，这是夹具形状 ≠ 生产形状的教训。
#include <catch2/catch_test_macros.hpp>

#include <QString>

#include "cli/FormatOpenError.h"
#include "serial/SerialError.h"

using gayospace::cli::formatOpenError;
using gayospace::serial::SerialErrorKind;
using gayospace::serial::userMessage;

TEST_CASE("[formatopenerror] access denied carries occupancy hint", "[formatopenerror]")
{
    const QString line = formatOpenError(QStringLiteral("COM3"),
                                         SerialErrorKind::AccessDenied,
                                         QStringLiteral("Access is denied"));
    REQUIRE(line.contains(QStringLiteral("COM3")));
    REQUIRE(line.contains(QStringLiteral("Access is denied")));
    REQUIRE(line.contains(QStringLiteral("可能被 GUI 或其他程序占用")));
}

TEST_CASE("[formatopenerror] access denied without detail has no empty parens", "[formatopenerror]")
{
    const QString line = formatOpenError(QStringLiteral("COM7"),
                                         SerialErrorKind::AccessDenied,
                                         QString());
    REQUIRE(line.contains(QStringLiteral("COM7")));
    REQUIRE(line.contains(QStringLiteral("可能被 GUI 或其他程序占用")));
    REQUIRE_FALSE(line.contains(QStringLiteral("()")));
}

TEST_CASE("[formatopenerror] non-busy kinds carry no occupancy hint", "[formatopenerror]")
{
    REQUIRE_FALSE(formatOpenError(QStringLiteral("COM3"), SerialErrorKind::DeviceNotFound,
                                  QStringLiteral("device not found"))
                      .contains(QStringLiteral("占用")));
    REQUIRE_FALSE(formatOpenError(QStringLiteral("COM3"), SerialErrorKind::ResourceLost,
                                  QStringLiteral("resource lost"))
                      .contains(QStringLiteral("占用")));
    REQUIRE_FALSE(formatOpenError(QStringLiteral("COM3"), SerialErrorKind::Unsupported,
                                  QString())
                      .contains(QStringLiteral("占用")));
}

TEST_CASE("[formatopenerror] no detail and non-busy kind yields minimal line", "[formatopenerror]")
{
    const QString line = formatOpenError(QStringLiteral("COM9"), SerialErrorKind::OpenFailed,
                                         QString());
    REQUIRE(line.contains(QStringLiteral("COM9")));
    REQUIRE_FALSE(line.contains(QStringLiteral("()")));
}

// ---- R-301：真实 detail 形状下占用提示只出现一次（count 锁，contains 抓不到重复）----
TEST_CASE("[formatopenerror] occupancy hint appears exactly once with real detail", "[formatopenerror]")
{
    const QString line = formatOpenError(QStringLiteral("COM3"),
                                         SerialErrorKind::AccessDenied,
                                         userMessage(SerialErrorKind::AccessDenied));
    REQUIRE(line.count(QStringLiteral("可能被 GUI 或其他程序占用")) == 1);
}
