// 端口选择模型实现。
// This software was written by Grayson Zheng.

#include "ui/PortSelection.h"

namespace gui {

QStringList availablePortItems()
{
    return {QStringLiteral("COM3 · USB-SERIAL CH340"), QStringLiteral("COM4 · CH340")};
}

QString defaultPortName()
{
    return availablePortItems().value(0);
}

PortSelection::PortSelection(QObject *parent)
    : QObject(parent)
    , m_port(defaultPortName())
{
}

void PortSelection::setPort(const QString &port)
{
    const QString value = port.trimmed();
    if (value == m_port) {
        return;
    }
    m_port = value;
    emit changed(m_port);
}

} // namespace gui
