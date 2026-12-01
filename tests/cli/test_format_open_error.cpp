// formatOpenError 单测（R-132；测试向量先行，红笔）。
// 契约（TS:289"端口占用提示"）：打不开端口时错误信息注明"可能被 GUI 或其他程序占用"；
// 占用提示只在 AccessDenied 附带，其他错误类型不提示（避免误导排查方向，R-132）。
// detail 为空时不得产生空括号残迹；行内必须含端口名。
#include <catch2/catch_test_macros.hpp>

#include <QString>

#include "cli/FormatOpenError.h"
#include "serial/SerialError.h"

using gayospace::cli::formatOpenError;
using gayospace::serial::SerialErrorKind;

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
