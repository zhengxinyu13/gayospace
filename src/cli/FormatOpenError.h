// formatOpenError：open 失败的用户可读一行（R-132；TS:289"端口占用提示"契约）。
// 纯函数、cli/ 内、可单测——capture 与 send 共用同一实现，禁止各写一份（R-86 同则）。
//
// 形状："cannot open port <port> (<detail>)" + 占用类错误追加"（可能被 GUI 或其他程序占用）"。
// 占用提示只在 AccessDenied 附带：其他错误类型（未插/拔线/参数不支持）下提示
// 会把排查方向歪到"被占用"上（R-132 评审口径）。
// R-302：返回值**不含命令前缀**（"capture: "/"send: "）——前缀由调用点拼，
// 共用函数不随子命令增改签名。
#pragma once

#include <QString>

#include "serial/SerialError.h"

namespace gayospace::cli {

// kind = openFailed 信号携带的领域错误；detail = 信号携带的底层消息（可为空）。
[[nodiscard]] QString formatOpenError(const QString& port,
                                      gayospace::serial::SerialErrorKind kind,
                                      const QString& detail);

} // namespace gayospace::cli
