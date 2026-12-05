// 通用控件构件：面板、字段、按钮、分段控件（对齐原型的面板信息架构）。
// This software was written by Grayson Zheng.

#pragma once

#include <QFrame>
#include <QString>
#include <QStringList>

class QButtonGroup;
class QHBoxLayout;
class QVBoxLayout;
class QWidget;
class QLabel;
class QPushButton;
class QSlider;

namespace gui {

// 状态栏连接态：Off 灰、Warn 黄（未接线/重连中）、Connected 绿。
enum class ConnectionState { Off, Warn, Connected };

// 统一面板：标题行（标题 + 右侧标签/工具位）+ 内容区。
class Panel : public QFrame
{
public:
    explicit Panel(const QString &title, const QString &tag = QString(), QWidget *parent = nullptr);

    QVBoxLayout *body() const { return m_body; }
    void addHeaderWidget(QWidget *widget);

private:
    QVBoxLayout *m_body = nullptr;
    QHBoxLayout *m_header = nullptr;
};

// 竖排字段：小号标签 + 控件。
QWidget *makeField(const QString &label, QWidget *control, QWidget *parent = nullptr);

// 按钮：kind 取 accent / ghost / danger / icon。
QPushButton *makeButton(const QString &text, const QString &kind, QWidget *parent = nullptr);

// 分段选择控件（Text/Hex、主题档位、布局档位共用）。返回容器，组用 segmentGroup() 取。
QWidget *makeSegmented(const QStringList &items, int checkedIndex, QWidget *parent = nullptr);

// 取分段控件的 QButtonGroup（objectName = SegGroup），读当前值用 checkedId()。
QButtonGroup *segmentGroup(QWidget *segmented);

// 状态栏（VS Code 蓝底白字口径）。
class StatusBarWidget : public QWidget
{
public:
    explicit StatusBarWidget(QWidget *parent = nullptr);

    void setConnection(const QString &text, ConnectionState state);
    void setCounters(const QString &rx, const QString &tx, const QString &dropped, const QString &parse);
    void setLayoutName(const QString &name);
    void setPortSummary(const QString &text);

    QSlider *glassSlider() const { return m_glassSlider; }

private:
    QSlider *m_glassSlider = nullptr;
    QLabel *m_connection = nullptr;
    QLabel *m_rx = nullptr;
    QLabel *m_tx = nullptr;
    QLabel *m_dropped = nullptr;
    QLabel *m_parse = nullptr;
    QLabel *m_ports = nullptr;
    QLabel *m_layout = nullptr;
};

} // namespace gui
