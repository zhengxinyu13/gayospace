// 自绘标题栏：拖拽、最小化/最大化/关闭、主题快捷按钮、布局菜单、设置入口。
// This software was written by Grayson Zheng.

#pragma once

#include <QWidget>

class QLabel;
class QPushButton;
class QToolButton;

namespace gui {

class TitleBar : public QWidget
{
    Q_OBJECT

public:
    explicit TitleBar(QWidget *parent = nullptr);

    void setVersionText(const QString &text);
    void setThemeGlyph(const QString &glyph);
    void setLayoutChecked(const QString &layoutId);
    void setMaximized(bool maximized);
    void setLiveIndicator(bool on);

signals:
    void themeToggleRequested();
    void settingsRequested();
    void layoutRequested(const QString &layoutId);
    void minimizeRequested();
    void maximizeToggleRequested();
    void closeRequested();

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;

private:
    QToolButton *m_layoutButton = nullptr;
    QPushButton *m_themeButton = nullptr;
    QPushButton *m_settingsButton = nullptr;
    QPushButton *m_maximizeButton = nullptr;
    QLabel *m_version = nullptr;
    QLabel *m_liveDot = nullptr;
};

} // namespace gui
