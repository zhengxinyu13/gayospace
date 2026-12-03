// formatOpenError：open 失败的用户可读一行（R-132；TS:289"端口占用提示"契约）。
// 纯函数、cli/ 内、可单测——capture 与 send 共用同一实现，禁止各写一份（R-86 同则）。
//
// 形状（**全 ASCII**，R-331）："cannot open port <port> (<kind 的 ASCII 描述>)"
// + 占用类错误追加 " (may be held by another program or the GUI)"。
// 占用提示只在 AccessDenied 附带：其他错误类型（未插/拔线/参数不支持）下提示
// 会把排查方向歪到"被占用"上（R-132 评审口径）。
// R-331：形参 detail **不再回显**——它是 core 的 userMessage(kind) 中文原文（GUI 用），
// 在 Windows 936 代码页下乱码（R-135 只覆盖了 stdout）。保留形参只为不动三参调用约定。
// R-302：返回值**不含命令前缀**（"capture: "/"send: "）——前缀由调用点拼，
// 共用函数不随子命令增改签名。
#pragma once

#include <QString>

#include "serial/SerialError.h"

namespace gayospace::cli {

// kind = openFailed 信号携带的领域错误，决定括号内描述与是否附占用提示；
// detail = 信号携带的底层消息（可为空）——R-331 起刻意忽略，仅为兼容既有调用点。
[[nodiscard]] QString formatOpenError(const QString& port,
                                      gayospace::serial::SerialErrorKind kind,
                                      const QString& detail);

} // namespace gayospace::cli
