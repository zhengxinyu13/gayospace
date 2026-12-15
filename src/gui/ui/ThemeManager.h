// 主题管理：Dark Modern / Light Modern / 跟随系统（TS-SW 第 5.1 节视觉规范的取色层）。
// This software was written by Grayson Zheng.

#pragma once

#include <QColor>
#include <QObject>
#include <QString>

namespace gui {

enum class ThemeMode { Dark, Light, Auto };

// 视觉令牌：全部界面取色只从这一份结构读，禁止在控件里硬编码颜色。
struct ThemeTokens {
    QColor windowTop;
    QColor windowBottom;
    QColor panel;
    QColor panelAlt;
    QColor inset;
    QColor line;
    QColor lineStrong;
    QColor textPrimary;
    QColor textSecondary;
    QColor textMuted;
    QColor accent;
    QColor accentSoft;
    QColor accentLine;
    QColor ok;
    QColor warn;
    QColor err;
    QColor statusBackground;
    QColor statusText;
    QColor grid;
    QColor channel0;
    QColor channel1;
    QColor channel2;
    QColor channel3;
};

class ThemeManager : public QObject
{
    Q_OBJECT

public:
    explicit ThemeManager(QObject *parent = nullptr);

    ThemeMode mode() const { return m_mode; }
    ThemeMode resolvedMode() const { return m_resolved; }
    const ThemeTokens &tokens() const { return m_tokens; }
    const ThemeTokens *tokensPtr() const { return &m_tokens; }

    // 生成全局 QSS（对象名约定见 buildStyleSheet 注释）。
    QString styleSheet() const;

    void setMode(ThemeMode mode);

    static QString toString(ThemeMode mode);
    static ThemeMode fromString(const QString &text, ThemeMode fallback = ThemeMode::Dark);
    static QString displayName(ThemeMode mode);

signals:
    void changed();

private:
    void resolve();
    void loadTokens(ThemeMode resolved);

    ThemeMode m_mode = ThemeMode::Dark;
    ThemeMode m_resolved = ThemeMode::Dark;
    ThemeTokens m_tokens;
};

} // namespace gui
