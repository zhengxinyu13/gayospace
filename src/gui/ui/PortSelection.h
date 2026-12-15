// 端口选择模型：唯一的"用户意图"事实来源（R-365）。
// 三版布局各自只有一份下拉作为渲染，值统一由本模型持有；状态栏也从这里读，不从信号参数读。
// This software was written by Grayson Zheng.

#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

namespace gui {

// 骨架期的端口候选目录：三版必须用同一份文案，切布局时状态栏文字才不会跳（R-364/R-365）。
// 接 core 后由 list-ports 枚举结果替换本函数，接口不变。
QStringList availablePortItems();
QString defaultPortName();

class PortSelection : public QObject
{
    Q_OBJECT

public:
    explicit PortSelection(QObject *parent = nullptr);

    QString port() const { return m_port; }
    void setPort(const QString &port);

signals:
    void changed(const QString &port);

private:
    QString m_port;
};

} // namespace gui
