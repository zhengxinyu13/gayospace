// 波形画布实现：网格 + 四通道正弦演示曲线，取色全部来自主题令牌。
// This software was written by Grayson Zheng.

#include "ui/WaveCanvas.h"

#include <QPainter>
#include <QPainterPath>
#include <QPaintEvent>

#include <cmath>

namespace gui {

WaveCanvas::WaveCanvas(const ThemeTokens *tokens, QWidget *parent)
    : QWidget(parent)
    , m_tokens(tokens)
{
    setMinimumHeight(160);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void WaveCanvas::setTokens(const ThemeTokens *tokens)
{
    m_tokens = tokens;
    update();
}

void WaveCanvas::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    if (m_tokens == nullptr) {
        return;
    }
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const QRectF area = QRectF(rect()).adjusted(6, 6, -6, -6);

    QPen gridPen(m_tokens->grid);
    gridPen.setWidthF(1.0);
    painter.setPen(gridPen);
    for (int i = 1; i < 4; ++i) {
        const double y = area.top() + area.height() * i / 4.0;
        painter.drawLine(QPointF(area.left(), y), QPointF(area.right(), y));
    }
    for (int i = 1; i < 8; ++i) {
        const double x = area.left() + area.width() * i / 8.0;
        painter.drawLine(QPointF(x, area.top()), QPointF(x, area.bottom()));
    }

    const QColor channels[4] = {m_tokens->channel0, m_tokens->channel1, m_tokens->channel2,
                                m_tokens->channel3};
    const int samples = 220;
    for (int ch = 0; ch < 4; ++ch) {
        QPen curvePen(channels[ch]);
        curvePen.setWidthF(1.8);
        painter.setPen(curvePen);
        QPainterPath path;
        const double amp = area.height() * 0.11;
        const double base = area.top() + area.height() * (0.28 + ch * 0.15);
        for (int i = 0; i < samples; ++i) {
            const double x = area.left() + area.width() * i / (samples - 1);
            const double phase = i * 0.055 + ch * 1.1;
            const double y = base - std::sin(phase) * amp - std::sin(phase * 3.1) * amp * 0.22;
            if (i == 0) {
                path.moveTo(x, y);
            } else {
                path.lineTo(x, y);
            }
        }
        painter.drawPath(path);
    }
}

} // namespace gui
