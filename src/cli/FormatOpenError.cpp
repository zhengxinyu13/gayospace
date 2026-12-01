// formatOpenError 实现（R-132 绿笔；TS:289"端口占用提示"契约正文）。
#include "cli/FormatOpenError.h"

#include <QLatin1Char>

namespace gayospace::cli {

QString formatOpenError(const QString& port,
                        gayospace::serial::SerialErrorKind kind,
                        const QString& detail)
{
    QString line = QStringLiteral("cannot open port %1").arg(port);
    const QString trimmed = detail.trimmed();
    if (!trimmed.isEmpty()) {
        line += QStringLiteral(" (") + trimmed + QLatin1Char(')');
    }
    // 占用提示只在 AccessDenied 附带——其他错误类型下提示会把排查方向歪到"被占用"上。
    if (kind == gayospace::serial::SerialErrorKind::AccessDenied) {
        line += QStringLiteral("（可能被 GUI 或其他程序占用）");
    }
    return line;
}

} // namespace gayospace::cli
