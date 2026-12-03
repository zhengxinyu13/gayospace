#include "SerialError.h"

namespace gayospace::serial {

SerialErrorKind mapQtError(QSerialPort::SerialPortError error)
{
    using E = QSerialPort::SerialPortError;
    switch (error) {
    case E::NoError:                return SerialErrorKind::None;
    case E::DeviceNotFoundError:    return SerialErrorKind::DeviceNotFound;
    // R-344（2026-12-03）：Windows 上不存在的 COM 名亦返 PermissionError → 映射
    // AccessDenied（R-335），本分支在 Windows 下几乎不可达，主要经 Unix 到达。
    case E::PermissionError:        return SerialErrorKind::AccessDenied;
    case E::OpenError:              return SerialErrorKind::OpenFailed;
    case E::WriteError:             return SerialErrorKind::Write;
    case E::ReadError:              return SerialErrorKind::Read;
    case E::ResourceError:          return SerialErrorKind::ResourceLost;
    case E::UnsupportedOperationError: return SerialErrorKind::Unsupported;
    case E::TimeoutError:           return SerialErrorKind::Timeout;
    case E::NotOpenError:           return SerialErrorKind::NotOpen;
    }
    return SerialErrorKind::Unknown;
}

bool isRetryable(SerialErrorKind kind)
{
    switch (kind) {
    case SerialErrorKind::None:
    case SerialErrorKind::AccessDenied:   // 占用/权限——重试无意义（TS §8.3 硬要求）
    case SerialErrorKind::Unsupported:    // 配置问题——重试无意义
    case SerialErrorKind::NotOpen:        // 内部状态错误
        return false;
    default:
        return true;
    }
}

QString userMessage(SerialErrorKind kind)
{
    switch (kind) {
    case SerialErrorKind::None:           return QStringLiteral("无错误");
    case SerialErrorKind::DeviceNotFound: return QStringLiteral("设备不存在，可能已拔出");
    case SerialErrorKind::AccessDenied:   return QStringLiteral("端口被占用或权限不足");
    // R-301（第 60 轮评审拍板 a）：占用提示的唯一产出点收敛到 cli/formatOpenError——
    // 此处曾带占用提示括注，经 openFailed → formatOpenError（R-331：CLI 侧全 ASCII）
    // 后真机上提示打两遍、括号三层嵌套；GUI 消费本句时占用提示由上层按 kind 自加。
    case SerialErrorKind::OpenFailed:     return QStringLiteral("串口打开失败");
    case SerialErrorKind::Read:           return QStringLiteral("读取错误");
    case SerialErrorKind::Write:          return QStringLiteral("发送错误");
    case SerialErrorKind::ResourceLost:   return QStringLiteral("连接中断，设备已消失");
    case SerialErrorKind::Unsupported:    return QStringLiteral("串口参数或操作不受支持，请检查配置");
    case SerialErrorKind::Timeout:        return QStringLiteral("操作超时");
    case SerialErrorKind::NotOpen:        return QStringLiteral("串口未打开");
    case SerialErrorKind::Unknown:        return QStringLiteral("未知串口错误");
    }
    return QStringLiteral("未知串口错误");
}

} // namespace gayospace::serial
