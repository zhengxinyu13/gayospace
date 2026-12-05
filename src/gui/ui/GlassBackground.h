// 玻璃背景层：抓取窗口背后桌面 → 降采样模糊 → 圆角裁切绘制（TS-SW 5.1）。
// This software was written by Grayson Zheng.

#pragma once

#include <QPixmap>
#include <QWidget>

#include "ui/ThemeManager.h"

namespace gui {

class GlassBackground : public QWidget
{
public:
    explicit GlassBackground(QWidget *parent = nullptr);

    void setTokens(const ThemeTokens *tokens);
    void setStrength(int strength);   // 0..100，玻璃浓度
    void setPerformanceMode(bool on); // 开启后不再实时重抓桌面
    void refreshCapture();            // 移动/缩放结束后重抓

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    const ThemeTokens *m_tokens = nullptr;
    QPixmap m_blurred;
    int m_strength = 60;
    bool m_performanceMode = false;
    bool m_capturing = false; // 防重入：抓屏期间会 processEvents
};

} // namespace gui
