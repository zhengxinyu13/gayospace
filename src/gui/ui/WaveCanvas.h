// 波形画布：当前为演示曲线占位实现；Qwt 接入后由 QwtPlot 替换（TS-SW 5.2 / spike #5）。
// This software was written by Grayson Zheng.

#pragma once

#include <QWidget>

#include "ui/ThemeManager.h"

namespace gui {

class WaveCanvas : public QWidget
{
public:
    explicit WaveCanvas(const ThemeTokens *tokens, QWidget *parent = nullptr);

    void setTokens(const ThemeTokens *tokens);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    const ThemeTokens *m_tokens = nullptr;
};

} // namespace gui
