// formatOpenError 实现（R-132 绿笔；TS:289"端口占用提示"契约正文）。
#include "cli/FormatOpenError.h"

#include <QLatin1Char>

namespace gayospace::cli {
namespace {

// R-331（2026-12-02）：CLI 诊断全 ASCII。detail 实参是 core 的 userMessage(kind) 原文
// （中文，供 GUI 展示）；在 Windows 936 代码页下回显它必然乱码——而 R-135 当时只约束了
// stdout，stderr 漏了，占用提示恰好是用户最需要读懂的一句。故这里按 kind 自产 ASCII
// 描述、**不回显 detail**：CLI stderr 在任何 chcp / 重定向 / CI 管道下字节一致。
QString asciiDescription(gayospace::serial::SerialErrorKind kind)
{
    using K = gayospace::serial::SerialErrorKind;
    switch (kind) {
    case K::None:           return QStringLiteral("no error");
    case K::DeviceNotFound: return QStringLiteral("device not found, possibly unplugged");
    case K::AccessDenied:   return QStringLiteral("access denied");
    case K::OpenFailed:     return QStringLiteral("failed to open port");
    case K::Read:           return QStringLiteral("read error");
    case K::Write:          return QStringLiteral("write error");
    case K::ResourceLost:   return QStringLiteral("device removed or resource unavailable");
    case K::Unsupported:    return QStringLiteral("unsupported parameters or operation");
    case K::Timeout:        return QStringLiteral("timeout");
    case K::NotOpen:        return QStringLiteral("port not open");
    case K::Unknown:        return QStringLiteral("unknown error");
    }
    return QStringLiteral("unknown error");
}

} // namespace

QString formatOpenError(const QString& port,
                        gayospace::serial::SerialErrorKind kind,
                        const QString& detail)
{
    // detail 刻意不使用（见 asciiDescription 注释）；保留形参只为不破坏 capture/send
    // 共用的三参调用约定（R-302：共用函数签名不随子命令增改）。
    Q_UNUSED(detail)

    QString line = QStringLiteral("cannot open port %1 (%2)").arg(port, asciiDescription(kind));
    // 占用提示只在 AccessDenied 附带——其他错误类型下提示会把排查方向歪到"被占用"上。
    if (kind == gayospace::serial::SerialErrorKind::AccessDenied) {
        line += QStringLiteral(" (may be held by another program or the GUI)");
    }
    return line;
}

} // namespace gayospace::cli
