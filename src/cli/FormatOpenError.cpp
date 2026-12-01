// formatOpenError 实现（红笔占位：零行为 stub，下一笔落正文——R-266 纪律）。
#include "cli/FormatOpenError.h"

namespace gayospace::cli {

QString formatOpenError(const QString& port,
                        gayospace::serial::SerialErrorKind kind,
                        const QString& detail)
{
    Q_UNUSED(port);
    Q_UNUSED(kind);
    Q_UNUSED(detail);
    return {}; // 占位：恒空串，红笔测试全部落红
}

} // namespace gayospace::cli
