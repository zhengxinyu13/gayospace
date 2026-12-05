// 设置弹层实现。
// This software was written by Grayson Zheng.

#include "ui/SettingsDialog.h"

#include "ui/Widgets.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPoint>
#include <QPushButton>
#include <QRect>
#include <QSlider>
#include <QToolButton>
#include <QVBoxLayout>

namespace {

QFrame *makeGroup(const QString &title, QWidget *parent, QVBoxLayout **rowsOut)
{
    auto *group = new QFrame(parent);
    group->setObjectName(QStringLiteral("SettingsGroup"));
    auto *layout = new QVBoxLayout(group);
    layout->setContentsMargins(14, 12, 14, 12);
    layout->setSpacing(10);

    auto *titleLabel = new QLabel(title, group);
    titleLabel->setObjectName(QStringLiteral("GroupTitle"));
    layout->addWidget(titleLabel);

    if (rowsOut != nullptr) {
        *rowsOut = layout;
    }
    return group;
}

QWidget *makeRow(const QString &label, QWidget *trailing, QWidget *parent)
{
    auto *row = new QWidget(parent);
    auto *layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(10);

    auto *labelWidget = new QLabel(label, row);
    layout->addWidget(labelWidget);
    layout->addStretch(1);
    if (trailing != nullptr) {
        layout->addWidget(trailing);
    }
    return row;
}

QWidget *makeSegmentedGroup(const QStringList &items, QButtonGroup **groupOut, QWidget *parent)
{
    auto *wrap = new QWidget(parent);
    auto *layout = new QHBoxLayout(wrap);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);

    auto *group = new QButtonGroup(wrap);
    group->setExclusive(true);
    for (int i = 0; i < items.size(); ++i) {
        auto *button = new QToolButton(wrap);
        button->setObjectName(QStringLiteral("SegButton"));
        button->setText(items.at(i));
        button->setCheckable(true);
        button->setCursor(Qt::PointingHandCursor);
        group->addButton(button, i);
        layout->addWidget(button);
    }
    if (groupOut != nullptr) {
        *groupOut = group;
    }
    return wrap;
}

} // namespace

namespace gui {

SettingsDialog::SettingsDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    setAttribute(Qt::WA_TranslucentBackground, true);
    setModal(true);
    setFixedWidth(440);

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);

    auto *sheet = new QFrame(this);
    sheet->setObjectName(QStringLiteral("SettingsDialog"));
    outer->addWidget(sheet);

    auto *layout = new QVBoxLayout(sheet);
    layout->setContentsMargins(0, 0, 0, 6);
    layout->setSpacing(0);

    // 标题行
    auto *headerWrap = new QWidget(sheet);
    auto *header = new QHBoxLayout(headerWrap);
    header->setContentsMargins(14, 12, 10, 10);
    auto *title = new QLabel(QStringLiteral("设置"), headerWrap);
    title->setStyleSheet(QStringLiteral("font-weight: 600; font-size: 13px;"));
    header->addWidget(title);
    header->addStretch(1);
    auto *tag = new QLabel(QStringLiteral("F-06 会话配置"), headerWrap);
    tag->setObjectName(QStringLiteral("MutedLabel"));
    header->addWidget(tag);
    auto *close = new QPushButton(QStringLiteral("✕"), headerWrap);
    close->setObjectName(QStringLiteral("IconButton"));
    close->setFixedSize(28, 24);
    connect(close, &QPushButton::clicked, this, &QDialog::reject);
    header->addWidget(close);
    layout->addWidget(headerWrap);

    // 外观
    QVBoxLayout *appearanceRows = nullptr;
    auto *appearance = makeGroup(QStringLiteral("外观"), sheet, &appearanceRows);
    appearanceRows->addWidget(makeRow(
        QStringLiteral("主题"),
        makeSegmentedGroup({QStringLiteral("Dark Modern"), QStringLiteral("Light Modern"),
                            QStringLiteral("跟随系统")},
                           &m_themeGroup, appearance),
        appearance));
    appearanceRows->addWidget(makeRow(
        QStringLiteral("界面布局"),
        makeSegmentedGroup({QStringLiteral("经典三栏"), QStringLiteral("左右工作台"), QStringLiteral("波形优先")},
                           &m_layoutGroup, appearance),
        appearance));
    auto *glassRow = new QWidget(appearance);
    auto *glassLayout = new QHBoxLayout(glassRow);
    glassLayout->setContentsMargins(0, 0, 0, 0);
    auto *glassLabel = new QLabel(QStringLiteral("玻璃浓度"), glassRow);
    glassLayout->addWidget(glassLabel);
    m_glass = new QSlider(Qt::Horizontal, glassRow);
    m_glass->setRange(0, 100);
    m_glass->setValue(60);
    glassLayout->addWidget(m_glass, 1);
    appearanceRows->addWidget(glassRow);
    m_performance = new QCheckBox(QStringLiteral("性能模式（停用实时重抓背景）"), appearance);
    appearanceRows->addWidget(m_performance);
    layout->addWidget(appearance);

    // 波形
    QVBoxLayout *waveRows = nullptr;
    auto *waveGroup = makeGroup(QStringLiteral("波形"), sheet, &waveRows);
    auto *manage = new QPushButton(QStringLiteral("管理通道"), waveGroup);
    manage->setObjectName(QStringLiteral("GhostButton"));
    manage->setEnabled(false);
    manage->setToolTip(QStringLiteral("待接入 core 的 ChannelStore"));
    waveRows->addWidget(makeRow(QStringLiteral("通道颜色与显隐"), manage, waveGroup));
    layout->addWidget(waveGroup);

    // 会话
    QVBoxLayout *sessionRows = nullptr;
    auto *sessionGroup = makeGroup(QStringLiteral("会话"), sheet, &sessionRows);
    auto *clearHistory = new QPushButton(QStringLiteral("清空"), sessionGroup);
    clearHistory->setObjectName(QStringLiteral("GhostButton"));
    clearHistory->setEnabled(false);
    clearHistory->setToolTip(QStringLiteral("待接入发送历史（上限 20 条）"));
    sessionRows->addWidget(makeRow(QStringLiteral("发送历史（上限 20 条）"), clearHistory, sessionGroup));

    auto *reset = new QPushButton(QStringLiteral("重置"), sessionGroup);
    reset->setObjectName(QStringLiteral("GhostButton"));
    connect(reset, &QPushButton::clicked, this, &SettingsDialog::resetLayoutRequested);
    sessionRows->addWidget(makeRow(QStringLiteral("恢复默认窗口布局"), reset, sessionGroup));
    layout->addWidget(sessionGroup);
    layout->addStretch(1);

    connect(m_themeGroup, &QButtonGroup::idClicked, this, [this](int id) {
        ThemeMode mode = ThemeMode::Dark;
        if (id == 1) {
            mode = ThemeMode::Light;
        } else if (id == 2) {
            mode = ThemeMode::Auto;
        }
        emit themeModeSelected(mode);
    });
    connect(m_layoutGroup, &QButtonGroup::idClicked, this, [this](int id) {
        const QString ids[] = {QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c")};
        if (id >= 0 && id < 3) {
            emit layoutSelected(ids[id]);
        }
    });
    connect(m_glass, &QSlider::valueChanged, this, &SettingsDialog::glassStrengthChanged);
    connect(m_performance, &QCheckBox::toggled, this, &SettingsDialog::performanceModeChanged);
}

void SettingsDialog::syncFromSettings(ThemeMode theme, const QString &layoutId, int glassStrength,
                                      bool performanceMode)
{
    const int themeIndex = theme == ThemeMode::Light ? 1 : (theme == ThemeMode::Auto ? 2 : 0);
    if (m_themeGroup != nullptr) {
        if (auto *button = m_themeGroup->button(themeIndex); button != nullptr) {
            button->setChecked(true);
        }
    }
    const int layoutIndex = layoutId == QLatin1String("b") ? 1 : (layoutId == QLatin1String("c") ? 2 : 0);
    if (m_layoutGroup != nullptr) {
        if (auto *button = m_layoutGroup->button(layoutIndex); button != nullptr) {
            button->setChecked(true);
        }
    }
    if (m_glass != nullptr) {
        m_glass->setValue(glassStrength);
    }
    if (m_performance != nullptr) {
        m_performance->setChecked(performanceMode);
    }
}

void SettingsDialog::showEvent(QShowEvent *event)
{
    QDialog::showEvent(event);
    centerOnParent();
}

void SettingsDialog::centerOnParent()
{
    QWidget *owner = parentWidget();
    if (owner == nullptr) {
        return;
    }
    // 统一用 mapToGlobal 换算，与 move() 的坐标系一致（R-360）。
    // 注：本对话框带 Qt::Dialog，本身就是顶层窗口，owner->geometry() 恰恰也是屏幕坐标；
    // 走 mapToGlobal 只是为了"万一哪天变成子控件也正确"，不是修好了一个坏掉的换算（R-372）。
    const QRect ownerRect(owner->mapToGlobal(QPoint(0, 0)), owner->size());
    move(ownerRect.center() - QPoint(width() / 2, height() / 2));
}

} // namespace gui
