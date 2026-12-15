// 玻璃背景层：抓取窗口背后桌面 → 降采样模糊 → 圆角裁切绘制（TS-SW 5.1）。
// This software was written by Grayson Zheng.

#pragma once

#include <QPixmap>
#include <QRect>
#include <QWidget>

#include "ui/ThemeManager.h"

namespace gui {

class GlassBackground : public QWidget
{
public:
    explicit GlassBackground(QWidget *parent = nullptr);

    void setTokens(const ThemeTokens *tokens);
    void setStrength(int strength);   // 0..100，玻璃浓度
    void setPerformanceMode(bool on); // 开启后不再抓屏
    // 抓一次桌面。**只在窗口不可见时生效**：可见时抓到的整帧都是窗口自己（R-375），
    // 所以移动/缩放/显示这些可见期事件一律不重抓，只按位移平移已有缓存。
    void refreshCapture();

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    const ThemeTokens *m_tokens = nullptr;
    QPixmap m_blurred;     // 1/12 的模糊小图（R-353）
    QRect m_captureFrame;  // 抓屏那一刻窗口的全局矩形，绘制时据此算位移
    bool m_hasCache = false;
    int m_strength = 60;
    bool m_performanceMode = false;
};

} // namespace gui