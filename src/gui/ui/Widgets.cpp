// 通用控件构件实现。
// This software was written by Grayson Zheng.

#include "ui/Widgets.h"

#include <QButtonGroup>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QStyle>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWidget>

namespace gui {

Panel::Panel(const QString &title, const QString &tag, QWidget *parent)
    : QFrame(parent)
{
    setObjectName(QStringLiteral("Panel"));
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    auto *headerWrap = new QWidget(this);
    headerWrap->setObjectName(QStringLiteral("PanelHeader"));
    m_header = new QHBoxLayout(headerWrap);
    m_header->setContentsMargins(12, 9, 12, 9);
    m_header->setSpacing(8);

    auto *titleLabel = new QLabel(title, headerWrap);
    titleLabel->setStyleSheet(QStringLiteral("font-weight: 600; font-size: 12.5px;"));
    m_header->addWidget(titleLabel);
    m_header->addStretch(1);
    if (!tag.isEmpty()) {
        auto *tagLabel = new QLabel(tag, headerWrap);
        tagLabel->setObjectName(QStringLiteral("MutedLabel"));
        m_header->addWidget(tagLabel);
    }
    outer->addWidget(headerWrap);

    auto *bodyWrap = new QWidget(this);
    bodyWrap->setObjectName(QStringLiteral("PanelBody"));
    m_body = new QVBoxLayout(bodyWrap);
    m_body->setContentsMargins(12, 10, 12, 12);
    m_body->setSpacing(10);
    outer->addWidget(bodyWrap, 1);
}

void Panel::addHeaderWidget(QWidget *widget)
{
    if (widget != nullptr) {
        m_header->addWidget(widget);
    }
}

QWidget *makeField(const QString &label, QWidget *control, QWidget *parent)
{
    auto *wrap = new QWidget(parent);
    auto *layout = new QVBoxLayout(wrap);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);

    auto *labelWidget = new QLabel(label, wrap);
    labelWidget->setObjectName(QStringLiteral("FieldLabel"));
    layout->addWidget(labelWidget);
    if (control != nullptr) {
        layout->addWidget(control);
    }
    return wrap;
}

QPushButton *makeButton(const QString &text, const QString &kind, QWidget *parent)
{
    auto *button = new QPushButton(text, parent);
    if (kind == QLatin1String("accent")) {
        button->setObjectName(QStringLiteral("AccentButton"));
        button->setCursor(Qt::PointingHandCursor);
    } else if (kind == QLatin1String("danger")) {
        button->setObjectName(QStringLiteral("DangerButton"));
        button->setCursor(Qt::PointingHandCursor);
    } else if (kind == QLatin1String("icon")) {
        button->setObjectName(QStringLiteral("IconButton"));
        button->setCursor(Qt::PointingHandCursor);
        button->setFlat(true);
    } else {
        button->setObjectName(QStringLiteral("GhostButton"));
        button->setCursor(Qt::PointingHandCursor);
    }
    return button;
}

QWidget *makeSegmented(const QStringList &items, int checkedIndex, QWidget *parent)
{
    auto *wrap = new QWidget(parent);
    auto *layout = new QHBoxLayout(wrap);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);

    auto *group = new QButtonGroup(wrap);
    // 组必须能被调用方取到：早期局部变量直接丢，三段控件选了无人可读（R-357）。
    group->setObjectName(QStringLiteral("SegGroup"));
    group->setExclusive(true);
    for (int i = 0; i < items.size(); ++i) {
        auto *button = new QToolButton(wrap);
        button->setObjectName(QStringLiteral("SegButton"));
        button->setText(items.at(i));
        button->setCheckable(true);
        button->setCursor(Qt::PointingHandCursor);
        button->setChecked(i == checkedIndex);
        group->addButton(button, i);
        layout->addWidget(button);
    }
    layout->addStretch(1);
    return wrap;
}

QButtonGroup *segmentGroup(QWidget *segmented)
{
    if (segmented == nullptr) {
        return nullptr;
    }
    return segmented->findChild<QButtonGroup *>(QStringLiteral("SegGroup"));
}

StatusBarWidget::StatusBarWidget(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("StatusBar"));
    setFixedHeight(30);

    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(14, 0, 14, 0);
    layout->setSpacing(14);

    m_connection = new QLabel(QStringLiteral("● 未连接"), this);
    m_connection->setObjectName(QStringLiteral("ConnectionLabel"));
    // 骨架期不陈述任何不存在的连接状态（R-350）：端口/计数一律占位符。
    m_ports = new QLabel(QStringLiteral("未选择端口"), this);
    m_rx = new QLabel(QStringLiteral("RX —"), this);
    m_tx = new QLabel(QStringLiteral("TX —"), this);
    m_dropped = new QLabel(QStringLiteral("dropped —"), this);
    m_parse = new QLabel(QStringLiteral("bad — · err —"), this);

    layout->addWidget(m_connection);
    layout->addWidget(m_ports);
    layout->addWidget(m_rx);
    layout->addWidget(m_tx);
    layout->addWidget(m_dropped);
    layout->addWidget(m_parse);
    layout->addStretch(1);

    m_layout = new QLabel(QStringLiteral("A · 经典三栏"), this);
    layout->addWidget(m_layout);
    layout->addWidget(new QLabel(QStringLiteral("玻璃"), this));
    auto *slider = new QSlider(Qt::Horizontal, this);
    slider->setRange(0, 100);
    slider->setValue(60);
    slider->setFixedWidth(90);
    m_glassSlider = slider;
    layout->addWidget(slider);

    // 界面底部署名（AGENTS.md 第三节硬性约定，R-362）：放在骨架层状态栏，
    // 三版布局共用同一条状态栏，新增布局不会漏；tests/gui/tst_credit.cpp 逐字比对防误删。
    auto *credit = new QLabel(QStringLiteral("This software was written by Grayson Zheng."), this);
    credit->setObjectName(QStringLiteral("CreditLabel"));
    layout->addWidget(credit);
}

void StatusBarWidget::setConnection(const QString &text, ConnectionState state)
{
    m_connection->setText(text);
    const char *value = "off";
    if (state == ConnectionState::Connected) {
        value = "connected";
    } else if (state == ConnectionState::Warn) {
        value = "warn";
    }
    m_connection->setProperty("state", QString::fromLatin1(value));
    // 动态属性必须在重设后重新 polish，否则 QSS 选择器不生效。
    m_connection->style()->unpolish(m_connection);
    m_connection->style()->polish(m_connection);
}

void StatusBarWidget::setCounters(const QString &rx, const QString &tx, const QString &dropped,
                                  const QString &parse)
{
    m_rx->setText(rx);
    m_tx->setText(tx);
    m_dropped->setText(dropped);
    m_parse->setText(parse);
}

void StatusBarWidget::setLayoutName(const QString &name)
{
    m_layout->setText(name);
}

void StatusBarWidget::setPortSummary(const QString &text)
{
    m_ports->setText(text);
}

} // namespace gui
