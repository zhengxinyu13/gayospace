// 主题管理实现：令牌取色对齐 docs/gui-prototype/GayoSpace-GUI-prototype.html（VS Code 口径）。
// This software was written by Grayson Zheng.

#include "ui/ThemeManager.h"

#include <QGuiApplication>
#include <QStyleHints>

namespace {

// 令牌里的 alpha 是"设计权重"，QSS 里必须原样带出去，
// 不能像早期写法那样 .arg(color, alpha) 把令牌自带 alpha 直接覆盖成 1.0（曾导致胶囊变纯白、按钮文字消失）。
QString css(const QColor &color, double mult = 1.0)
{
    const double alpha = qBound(0.0, color.alphaF() * mult, 1.0);
    return QStringLiteral("rgba(%1,%2,%3,%4)")
        .arg(color.red())
        .arg(color.green())
        .arg(color.blue())
        .arg(alpha, 0, 'f', 3);
}

// 把半透明色压到不透明底色上：QPushButton / QToolButton 的 QSS 背景若半透明，
// 原生样式底色会透上来（截图中出现过"亮蓝胶囊 + 蓝字不可见"）。
QColor over(const QColor &base, const QColor &top, double mult = 1.0)
{
    const double a = qBound(0.0, top.alphaF() * mult, 1.0);
    return QColor(qRound(top.red() * a + base.red() * (1.0 - a)),
                  qRound(top.green() * a + base.green() * (1.0 - a)),
                  qRound(top.blue() * a + base.blue() * (1.0 - a)));
}

QString hex(const QColor &color)
{
    return color.name(QColor::HexRgb);
}

} // namespace

namespace gui {

ThemeManager::ThemeManager(QObject *parent)
    : QObject(parent)
{
    m_mode = ThemeMode::Dark;
    resolve();
    if (QGuiApplication::styleHints() != nullptr) {
        connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, [this]() {
            if (m_mode == ThemeMode::Auto) {
                resolve();
                emit changed();
            }
        });
    }
}

QString ThemeManager::toString(ThemeMode mode)
{
    switch (mode) {
    case ThemeMode::Light:
        return QStringLiteral("light");
    case ThemeMode::Auto:
        return QStringLiteral("auto");
    case ThemeMode::Dark:
    default:
        return QStringLiteral("dark");
    }
}

ThemeMode ThemeManager::fromString(const QString &text, ThemeMode fallback)
{
    const QString value = text.trimmed().toLower();
    if (value == QLatin1String("dark")) {
        return ThemeMode::Dark;
    }
    if (value == QLatin1String("light")) {
        return ThemeMode::Light;
    }
    if (value == QLatin1String("auto")) {
        return ThemeMode::Auto;
    }
    return fallback;
}

QString ThemeManager::displayName(ThemeMode mode)
{
    switch (mode) {
    case ThemeMode::Light:
        return QStringLiteral("Light Modern");
    case ThemeMode::Auto:
        return QStringLiteral("跟随系统");
    case ThemeMode::Dark:
    default:
        return QStringLiteral("Dark Modern");
    }
}

void ThemeManager::setMode(ThemeMode mode)
{
    if (mode == m_mode) {
        return;
    }
    m_mode = mode;
    resolve();
    emit changed();
}

void ThemeManager::resolve()
{
    ThemeMode resolved = m_mode;
    if (m_mode == ThemeMode::Auto) {
        const QStyleHints *hints = QGuiApplication::styleHints();
        const bool systemLight = hints != nullptr && hints->colorScheme() == Qt::ColorScheme::Light;
        resolved = systemLight ? ThemeMode::Light : ThemeMode::Dark;
    }
    m_resolved = resolved;
    loadTokens(resolved);
}

void ThemeManager::loadTokens(ThemeMode resolved)
{
    if (resolved == ThemeMode::Light) {
        m_tokens.windowTop = QColor(QStringLiteral("#ececec"));
        m_tokens.windowBottom = QColor(QStringLiteral("#f7f7f7"));
        m_tokens.panel = QColor(255, 255, 255, 184);
        m_tokens.panelAlt = QColor(0, 0, 0, 10);
        m_tokens.inset = QColor(0, 0, 0, 13);
        m_tokens.line = QColor(0, 0, 0, 31);
        m_tokens.lineStrong = QColor(0, 0, 0, 51);
        m_tokens.textPrimary = QColor(QStringLiteral("#333333"));
        m_tokens.textSecondary = QColor(QStringLiteral("#616161"));
        m_tokens.textMuted = QColor(QStringLiteral("#8c8c8c"));
        m_tokens.accent = QColor(QStringLiteral("#007acc"));
        m_tokens.accentSoft = QColor(0, 122, 204, 31);
        m_tokens.accentLine = QColor(0, 122, 204, 102);
        m_tokens.ok = QColor(QStringLiteral("#1a9e6f"));
        m_tokens.warn = QColor(QStringLiteral("#c87f0a"));
        m_tokens.err = QColor(QStringLiteral("#d23f57"));
        m_tokens.statusBackground = QColor(QStringLiteral("#007acc"));
        m_tokens.statusText = QColor(QStringLiteral("#ffffff"));
        m_tokens.grid = QColor(0, 0, 0, 20);
        m_tokens.channel0 = QColor(QStringLiteral("#1f7fd6"));
        m_tokens.channel1 = QColor(QStringLiteral("#1a9e6f"));
        m_tokens.channel2 = QColor(QStringLiteral("#d98a00"));
        m_tokens.channel3 = QColor(QStringLiteral("#d23f57"));
        return;
    }

    m_tokens.windowTop = QColor(QStringLiteral("#202020"));
    m_tokens.windowBottom = QColor(QStringLiteral("#141414"));
    m_tokens.panel = QColor(43, 43, 45, 148);
    m_tokens.panelAlt = QColor(255, 255, 255, 15);
    m_tokens.inset = QColor(0, 0, 0, 64);
    m_tokens.line = QColor(255, 255, 255, 26);
    m_tokens.lineStrong = QColor(255, 255, 255, 46);
    m_tokens.textPrimary = QColor(QStringLiteral("#cccccc"));
    m_tokens.textSecondary = QColor(QStringLiteral("#9d9d9d"));
    m_tokens.textMuted = QColor(QStringLiteral("#7a7a7a"));
    m_tokens.accent = QColor(QStringLiteral("#1f8ad2"));
    m_tokens.accentSoft = QColor(31, 138, 210, 46);
    m_tokens.accentLine = QColor(31, 138, 210, 115);
    m_tokens.ok = QColor(QStringLiteral("#3ddc97"));
    m_tokens.warn = QColor(QStringLiteral("#ffb84c"));
    m_tokens.err = QColor(QStringLiteral("#ff6b81"));
    m_tokens.statusBackground = QColor(QStringLiteral("#007acc"));
    m_tokens.statusText = QColor(QStringLiteral("#ffffff"));
    m_tokens.grid = QColor(255, 255, 255, 18);
    m_tokens.channel0 = QColor(QStringLiteral("#4cc2ff"));
    m_tokens.channel1 = QColor(QStringLiteral("#3ddc97"));
    m_tokens.channel2 = QColor(QStringLiteral("#ffb84c"));
    m_tokens.channel3 = QColor(QStringLiteral("#ff6b81"));
}

QString ThemeManager::styleSheet() const
{
    // 对象名约定（与 ui/ 下各控件一致）：
    //   Panel / PanelHeader / PanelBody / TitleBar / StatusBar / LogView / SendInput
    //   AccentButton / GhostButton / DangerButton / IconButton / SegButton / FieldLabel / Capsule
    const ThemeTokens &t = m_tokens;
    const bool light = m_resolved == ThemeMode::Light;

    // 面板压在玻璃上的实际观感底色：按钮/输入框的实心渐变都以此合成，避免原生底色透出。
    const QColor surface = over(t.windowBottom, t.panel);
    const QColor accentText = light ? t.accent : QColor(t.accent).lighter(165);
    const QColor subtleFill = over(surface, t.panelAlt);
    const QColor subtleBorder = over(surface, t.lineStrong);
    const QColor insetFill = over(surface, t.inset);

    QString qss;
    qss += QStringLiteral(
               "QWidget { color: %1; font-family: \"Microsoft YaHei UI\", \"Microsoft YaHei\", sans-serif; }\n")
               .arg(hex(t.textPrimary));
    qss += QStringLiteral("QToolTip { color: %1; background: %2; border: 1px solid %3; padding: 4px 6px; }\n")
               .arg(hex(t.textPrimary), hex(over(t.windowBottom, t.panel, 1.0)), hex(subtleBorder));

    qss += QStringLiteral("#Panel { background: %1; border: 1px solid %2; border-radius: 14px; }\n")
               .arg(css(t.panel), css(t.line));
    qss += QStringLiteral("#PanelHeader { border-bottom: 1px solid %1; }\n").arg(css(t.line));
    qss += QStringLiteral("#PanelBody { background: transparent; }\n");

    // 标题栏透明：底下就是抓屏玻璃，tint 由 GlassBackground 统一控制。
    qss += QStringLiteral(
               "#TitleBar { background: transparent; border-top-left-radius: 18px;"
               " border-top-right-radius: 18px; }\n");
    qss += QStringLiteral("#TitleBar QLabel { background: transparent; }\n");
    qss += QStringLiteral("#StatusBar { background: %1; border-bottom-left-radius: 18px;"
                          " border-bottom-right-radius: 18px; }\n")
               .arg(hex(t.statusBackground));
    qss += QStringLiteral("#StatusBar QLabel { color: %1; background: transparent; }\n")
               .arg(hex(t.statusText));
    // 连接态走令牌，不在控件里写死颜色（R-356）：Off 弱白 / Warn 亮黄 / Connected 亮绿。
    // 都从状态栏底色合成，保证蓝底上的可读性（纯 textMuted 在 #007acc 上对比不够）。
    qss += QStringLiteral(
               "#ConnectionLabel[state=\"off\"] { color: %1; }\n"
               "#ConnectionLabel[state=\"warn\"] { color: %2; }\n"
               "#ConnectionLabel[state=\"connected\"] { color: %3; }\n")
               .arg(hex(over(t.statusBackground, QColor(255, 255, 255), 0.62)),
                    hex(over(t.statusBackground, t.warn, 0.78)),
                    hex(over(t.statusBackground, t.ok, 0.55)));
    // 定时发送的红点：骨架期 TitleBar 里 setVisible(false) 且恒不显示，
    // 接 core 的"定时发送 Running"落地后才会亮——别当成"红点该亮却不亮"的 bug 报（R-373）。
    qss += QStringLiteral("#LiveDot { color: %1; font-size: 10px; }\n").arg(hex(t.err));
    // 底部署名：小字、低调，不抢内容（R-362）。颜色由状态栏底色合成 55% 白，蓝底上仍可读。
    qss += QStringLiteral("#CreditLabel { color: %1; font-size: 10px; background: transparent; }\n")
               .arg(hex(over(t.statusBackground, t.statusText, 0.55)));
    qss += QStringLiteral("#ConfirmBar { color: %1; background: %2; border: 1px solid %3;"
                          " border-radius: 9px; padding: 7px 10px; font-size: 11.5px; }\n")
               .arg(hex(t.warn), hex(over(surface, t.warn, 0.12)), hex(over(surface, t.warn, 0.32)));
    // 通道色点：属性选择器让切主题时随全局 QSS 重刷（R-356）。
    qss += QStringLiteral(
               "QLabel[channel=\"0\"] { background: %1; border-radius: 3px; }\n"
               "QLabel[channel=\"1\"] { background: %2; border-radius: 3px; }\n"
               "QLabel[channel=\"2\"] { background: %3; border-radius: 3px; }\n"
               "QLabel[channel=\"3\"] { background: %4; border-radius: 3px; }\n"
               "QLabel[channel=\"4\"] { background: %5; border-radius: 3px; }\n")
               .arg(hex(t.channel0), hex(t.channel1), hex(t.channel2), hex(t.channel3), hex(t.textMuted));

    qss += QStringLiteral(
               "#LogView { background: %1; border: 1px solid %2; border-radius: 10px; padding: 8px;"
               " font-family: \"JetBrains Mono\", \"Cascadia Mono\", Consolas, monospace; font-size: 12px; }\n")
               .arg(hex(insetFill), css(t.line));
    qss += QStringLiteral(
               "#SendInput { background: %1; border: 1px solid %2; border-radius: 10px; padding: 8px;"
               " font-family: \"JetBrains Mono\", \"Cascadia Mono\", Consolas, monospace; font-size: 13px; }\n")
               .arg(hex(insetFill), css(t.line));

    qss += QStringLiteral(
               "#AccentButton { background: %1; border: 1px solid %2; border-radius: 9px;"
               " color: %3; font-weight: 600; padding: 5px 14px; }\n"
               "#AccentButton:hover { background: %4; }\n"
               "#AccentButton:pressed { background: %5; }\n"
               "#AccentButton:disabled { color: %6; border-color: %7; background: transparent; }\n")
               .arg(hex(over(surface, t.accentSoft, 1.6)), hex(over(surface, t.accentLine, 1.3)),
                    hex(accentText), hex(over(surface, t.accentSoft, 3.0)),
                    hex(over(surface, t.accent, 0.35)), hex(t.textMuted), hex(subtleBorder));
    qss += QStringLiteral(
               "#GhostButton { background: %1; border: 1px solid %2; border-radius: 9px;"
               " color: %3; padding: 5px 12px; }\n"
               "#GhostButton:hover { border-color: %4; color: %5; background: %6; }\n"
               "#GhostButton:disabled { color: %7; background: transparent; border-color: %2; }\n")
               .arg(hex(subtleFill), hex(subtleBorder), hex(t.textSecondary),
                    hex(over(surface, t.lineStrong, 1.6)), hex(t.textPrimary), hex(over(surface, t.panelAlt, 2.0)),
                    hex(t.textMuted));
    qss += QStringLiteral(
               "#DangerButton { background: %1; border: 1px solid %2; border-radius: 9px;"
               " color: %3; padding: 5px 12px; }\n"
               "#DangerButton:disabled { color: %4; background: transparent; border-color: %2; }\n")
               .arg(hex(over(surface, t.err, 0.16)), hex(over(surface, t.err, 0.42)), hex(t.err), hex(t.textMuted));
    qss += QStringLiteral(
               "#IconButton { background: transparent; border: none; border-radius: 7px;"
               " color: %1; padding: 3px 6px; }\n"
               "#IconButton:hover { background: %2; color: %3; }\n"
               "#IconButton:checked { background: %4; color: %5; }\n"
               "#IconButton:pressed { background: %6; }\n")
               .arg(hex(t.textSecondary), hex(over(surface, t.panelAlt, 1.4)), hex(t.textPrimary),
                    hex(over(surface, t.accentSoft, 1.6)), hex(accentText), hex(over(surface, t.panelAlt, 2.2)));

    qss += QStringLiteral(
               "#CloseButton { background: transparent; border: none; border-top-right-radius: 12px;"
               " color: %1; padding: 3px 6px; }\n"
               "#CloseButton:hover { background: #c42b1c; color: #ffffff; }\n"
               "#CloseButton:pressed { background: #a91f12; }\n")
               .arg(hex(t.textSecondary));

    // 分段控件：选中/未选都必须给不透明底色，否则 Fusion 的原生 checked 蓝会透上来把文字吃掉。
    qss += QStringLiteral(
               "#SegButton { background: %1; border: 1px solid %2; border-radius: 9px;"
               " color: %3; padding: 3px 12px; }\n"
               "#SegButton:hover { border-color: %4; color: %5; }\n"
               "#SegButton:checked { background: %6; border-color: %7; color: %8; font-weight: 600; }\n")
               .arg(hex(over(surface, t.panelAlt, 1.2)), hex(over(surface, t.line)), hex(t.textSecondary),
                    hex(over(surface, t.lineStrong, 1.6)), hex(t.textPrimary),
                    hex(over(surface, t.accentSoft, 1.9)), hex(over(surface, t.accentLine, 1.4)),
                    hex(accentText));

    qss += QStringLiteral("#FieldLabel { color: %1; font-size: 11px; background: transparent; }\n")
               .arg(hex(t.textSecondary));
    qss += QStringLiteral("#MutedLabel { color: %1; font-size: 11px; background: transparent; }\n")
               .arg(hex(t.textMuted));
    qss += QStringLiteral("#Capsule { background: %1; border: 1px solid %2; border-radius: 9px; }\n")
               .arg(hex(over(surface, t.panelAlt, 1.25)), hex(subtleBorder));
    qss += QStringLiteral("#CapsuleSep { background: transparent; border: none;"
                          " border-left: 1px solid %1; }\n")
               .arg(css(t.lineStrong));

    qss += QStringLiteral(
               "QComboBox, QLineEdit, QSpinBox { background: %1; border: 1px solid %2; border-radius: 9px;"
               " padding: 4px 8px; color: %3; selection-background-color: %4; }\n"
               "QComboBox::drop-down { border: none; width: 18px; }\n"
               "QComboBox QAbstractItemView { background: %5; border: 1px solid %6;"
               " selection-background-color: %4; }\n")
               .arg(hex(subtleFill), hex(subtleBorder), hex(t.textPrimary),
                    hex(over(surface, t.accentSoft, 1.6)), hex(insetFill), hex(subtleBorder));
    qss += QStringLiteral(
               "QPlainTextEdit, QTextEdit { background: %1; border: 1px solid %2; border-radius: 10px;"
               " color: %3; selection-background-color: %4; }\n")
               .arg(hex(insetFill), hex(subtleBorder), hex(t.textPrimary),
                    hex(over(surface, t.accentSoft, 1.6)));
    qss += QStringLiteral("QCheckBox { color: %1; spacing: 6px; background: transparent; }\n")
               .arg(hex(t.textSecondary));
    qss += QStringLiteral("QSlider::groove:horizontal { height: 4px; background: %1; border-radius: 2px; }\n")
               .arg(hex(over(t.statusBackground, QColor(255, 255, 255), 0.35)));
    qss += QStringLiteral("QSlider::handle:horizontal { width: 14px; margin: -6px 0; border-radius: 7px;"
                          " background: #ffffff; }\n");
    qss += QStringLiteral("QSlider::sub-page:horizontal { background: #ffffff; border-radius: 2px; }\n");
    qss += QStringLiteral(
               "#AccentButton[connected=\"true\"] { border-color: %1; }\n")
               .arg(hex(over(surface, t.accentLine, 2.0)));

    qss += QStringLiteral(
               "#SettingsDialog { background: %1; border: 1px solid %2; border-radius: 16px; }\n"
               "#SettingsGroup { border-bottom: 1px solid %3; }\n")
               .arg(hex(over(t.windowBottom, t.panel, 2.0)), hex(subtleBorder), css(t.line));
    qss += QStringLiteral("#GroupTitle { color: %1; font-size: 11px; letter-spacing: 1px; }\n")
               .arg(hex(t.textMuted));
    qss += QStringLiteral("QMenu { background: %1; border: 1px solid %2; border-radius: 10px; padding: 6px; }\n")
               .arg(hex(over(t.windowBottom, t.panel, 2.2)), hex(subtleBorder));
    qss += QStringLiteral("QMenu::item { padding: 6px 18px; border-radius: 6px; color: %1; background: transparent; }\n")
               .arg(hex(t.textSecondary));
    qss += QStringLiteral("QMenu::item:selected { background: %1; color: %2; }\n")
               .arg(hex(over(surface, t.accentSoft, 1.8)), hex(accentText));
    qss += QStringLiteral("QSplitter::handle { background: transparent; }\n");
    return qss;
}

} // namespace gui
