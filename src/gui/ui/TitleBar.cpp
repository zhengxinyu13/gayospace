// 自绘标题栏实现：窗口拖动走 startSystemMove（Windows 原生拖拽/贴边），布局菜单三档可切。
// This software was written by Grayson Zheng.

#include "ui/TitleBar.h"

#include <QAction>
#include <QActionGroup>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QMouseEvent>
#include <QPushButton>
#include <QToolButton>
#include <QWindow>

namespace gui {

TitleBar::TitleBar(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("TitleBar"));
    setFixedHeight(42);

    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(12, 0, 8, 0);
    layout->setSpacing(8);

    auto *logo = new QLabel(this);
    const QPixmap iconPixmap(QStringLiteral(":/icons/app-icon-32.png"));
    if (!iconPixmap.isNull()) {
        logo->setPixmap(iconPixmap.scaled(22, 22, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    }
    logo->setFixedSize(22, 22);
    layout->addWidget(logo);

    auto *appName = new QLabel(QStringLiteral("GayoSpace"), this);
    appName->setStyleSheet(QStringLiteral("font-weight: 600; font-size: 13px;"));
    layout->addWidget(appName);

    m_version = new QLabel(this);
    m_version->setObjectName(QStringLiteral("MutedLabel"));
    layout->addWidget(m_version);

    auto *liveDot = new QLabel(QStringLiteral("●"), this);
    liveDot->setObjectName(QStringLiteral("LiveDot"));
    liveDot->setToolTip(QStringLiteral("定时发送运行中（骨架期恒隐：未接 core，不显示任何假状态）"));
    liveDot->setVisible(false);
    m_liveDot = liveDot;
    layout->addWidget(liveDot);

    layout->addStretch(1);

    m_layoutButton = new QToolButton(this);
    m_layoutButton->setObjectName(QStringLiteral("IconButton"));
    m_layoutButton->setText(QStringLiteral("▦"));
    m_layoutButton->setToolTip(QStringLiteral("切换界面布局"));
    m_layoutButton->setPopupMode(QToolButton::InstantPopup);
    m_layoutButton->setCursor(Qt::PointingHandCursor);

    auto *menu = new QMenu(m_layoutButton);
    auto *group = new QActionGroup(menu);
    group->setExclusive(true);

    struct Entry {
        const char *id;
        const char *label;
    };
    const Entry entries[] = {{"a", "经典三栏  · 收发为主"},
                             {"b", "左右工作台  · 日志 + 波形"},
                             {"c", "波形优先  · PID 调参"}};
    for (const Entry &entry : entries) {
        auto *action = menu->addAction(QString::fromUtf8(entry.label));
        action->setCheckable(true);
        action->setData(QString::fromUtf8(entry.id));
        group->addAction(action);
    }
    m_layoutButton->setMenu(menu);
    connect(menu, &QMenu::triggered, this, [this](QAction *action) {
        if (action != nullptr) {
            emit layoutRequested(action->data().toString());
        }
    });
    layout->addWidget(m_layoutButton);

    m_themeButton = new QPushButton(QStringLiteral("☀\uFE0E"), this);
    m_themeButton->setObjectName(QStringLiteral("IconButton"));
    m_themeButton->setToolTip(QStringLiteral("切换深色 / 浅色主题"));
    m_themeButton->setCursor(Qt::PointingHandCursor);
    m_themeButton->setFixedSize(30, 26);
    connect(m_themeButton, &QPushButton::clicked, this, &TitleBar::themeToggleRequested);
    layout->addWidget(m_themeButton);

    m_settingsButton = new QPushButton(QStringLiteral("⚙\uFE0E"), this);
    m_settingsButton->setObjectName(QStringLiteral("IconButton"));
    m_settingsButton->setToolTip(QStringLiteral("设置"));
    m_settingsButton->setCursor(Qt::PointingHandCursor);
    m_settingsButton->setFixedSize(30, 26);
    connect(m_settingsButton, &QPushButton::clicked, this, &TitleBar::settingsRequested);
    layout->addWidget(m_settingsButton);

    layout->addSpacing(6);

    auto *minimize = new QPushButton(QStringLiteral("—"), this);
    minimize->setObjectName(QStringLiteral("IconButton"));
    minimize->setToolTip(QStringLiteral("最小化"));
    minimize->setFixedSize(30, 26);
    connect(minimize, &QPushButton::clicked, this, &TitleBar::minimizeRequested);
    layout->addWidget(minimize);

    m_maximizeButton = new QPushButton(QStringLiteral("□"), this);
    m_maximizeButton->setObjectName(QStringLiteral("IconButton"));
    m_maximizeButton->setToolTip(QStringLiteral("最大化"));
    m_maximizeButton->setFixedSize(30, 26);
    connect(m_maximizeButton, &QPushButton::clicked, this, &TitleBar::maximizeToggleRequested);
    layout->addWidget(m_maximizeButton);

    auto *close = new QPushButton(QStringLiteral("✕"), this);
    close->setObjectName(QStringLiteral("CloseButton"));
    close->setToolTip(QStringLiteral("关闭"));
    close->setFixedSize(30, 26);
    connect(close, &QPushButton::clicked, this, &TitleBar::closeRequested);
    layout->addWidget(close);

    setLayoutChecked(QStringLiteral("a"));
}

void TitleBar::setVersionText(const QString &text)
{
    m_version->setText(text);
}

void TitleBar::setThemeGlyph(const QString &glyph)
{
    m_themeButton->setText(glyph);
}

void TitleBar::setLayoutChecked(const QString &layoutId)
{
    if (m_layoutButton->menu() == nullptr) {
        return;
    }
    const QList<QAction *> actions = m_layoutButton->menu()->actions();
    for (QAction *action : actions) {
        if (action->isCheckable()) {
            action->setChecked(action->data().toString() == layoutId);
        }
    }
}

void TitleBar::setMaximized(bool maximized)
{
    if (m_maximizeButton == nullptr) {
        return;
    }
    m_maximizeButton->setText(maximized ? QStringLiteral("❐") : QStringLiteral("□"));
    m_maximizeButton->setToolTip(maximized ? QStringLiteral("还原") : QStringLiteral("最大化"));
}

void TitleBar::setLiveIndicator(bool on)
{
    if (m_liveDot != nullptr) {
        m_liveDot->setVisible(on);
    }
}

void TitleBar::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && window() != nullptr && window()->windowHandle() != nullptr) {
        window()->windowHandle()->startSystemMove();
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void TitleBar::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        emit maximizeToggleRequested();
        event->accept();
        return;
    }
    QWidget::mouseDoubleClickEvent(event);
}

} // namespace gui
