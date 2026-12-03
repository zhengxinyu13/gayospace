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
    case K::AccessDenied:
        // R-335（2026-12-03）：Windows 对不存在的 COM 名也报 PermissionError → AccessDenied，
        // "可能被占用"对"根本没插"也照打——描述改三因并列，不误导排查方向。
        // R-337：提示并入同一括号（单括号，见 formatOpenError，不再追加第二组）。
        return QStringLiteral("access denied: the port may be in use, the device may not be "
                              "present, or it may be held by another program or the GUI");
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
    // 占用提示（AccessDenied 三因之一）已并入 asciiDescription 的同一括号（R-337）；
    // 唯一产出点仍在本函数——R-301/R-311 口径不变。test_format_open_error 的
    // count==1 锁继续生效：若有人再在别处追加同一提示，count 变 2 即红。
    return line;
}

} // namespace gayospace::cli
