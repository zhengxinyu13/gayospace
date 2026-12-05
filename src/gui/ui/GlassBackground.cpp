// 玻璃背景层实现：移动/缩放结束后抓取窗口所在屏、降采样模糊、圆角绘制；失败回落主题渐变。
// This software was written by Grayson Zheng.

#include "ui/GlassBackground.h"

#include <QGuiApplication>
#include <QImage>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPaintEvent>
#include <QScreen>
#include <QWindow>

namespace gui {

GlassBackground::GlassBackground(QWidget *parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_TransparentForMouseEvents, true);
    setAttribute(Qt::WA_NoSystemBackground, true);
}

void GlassBackground::setTokens(const ThemeTokens *tokens)
{
    m_tokens = tokens;
    update();
}

void GlassBackground::setStrength(int strength)
{
    m_strength = qBound(0, strength, 100);
    update();
}

void GlassBackground::setPerformanceMode(bool on)
{
    m_performanceMode = on;
    if (!on) {
        refreshCapture();
    }
}

void GlassBackground::refreshCapture()
{
    if (m_performanceMode || m_capturing) {
        return;
    }
    QWidget *top = window();
    if (top == nullptr) {
        return;
    }
    QScreen *screen = top->screen();
    if (screen == nullptr) {
        return;
    }

    // 抓屏必须把"自己"挡掉：直接 grabWindow 会把本窗口的上一帧抓进来，
    // 主题切换时出现"深色 tint 叠在浅色自身上 → 整体发灰"的自反馈（真机截图确认）。
    // 用透明度归零代替 hide()，避免夺焦与任务栏闪烁。
    m_capturing = true;
    const bool wasVisible = top->isVisible();
    const double previousOpacity = top->windowOpacity();
    if (wasVisible) {
        top->setWindowOpacity(0.0);
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
    }

    const QRect frame = top->frameGeometry();
    const QRect screenGeometry = screen->geometry();
    const int relX = frame.x() - screenGeometry.x();
    const int relY = frame.y() - screenGeometry.y();
    QPixmap grabbed = screen->grabWindow(0, relX, relY, frame.width(), frame.height());

    if (wasVisible) {
        top->setWindowOpacity(previousOpacity);
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
    }
    m_capturing = false;

    if (grabbed.isNull()) {
        m_blurred = QPixmap();
        update();
        return;
    }
    QImage image = grabbed.toImage().convertToFormat(QImage::Format_ARGB32_Premultiplied);
    const int smallWidth = qMax(1, image.width() / 12);
    const int smallHeight = qMax(1, image.height() / 12);
    QImage small = image.scaled(smallWidth, smallHeight, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    QImage blurred = small.scaled(image.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    m_blurred = QPixmap::fromImage(blurred);
    update();
}

void GlassBackground::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    if (m_tokens == nullptr) {
        return;
    }
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);

    const QRectF bounds = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    QPainterPath rounded;
    rounded.addRoundedRect(bounds, 18.0, 18.0);
    painter.setClipPath(rounded);

    if (!m_blurred.isNull()) {
        painter.drawPixmap(rect(), m_blurred);
    } else {
        QLinearGradient gradient(bounds.topLeft(), bounds.bottomRight());
        gradient.setColorAt(0.0, m_tokens->windowTop);
        gradient.setColorAt(1.0, m_tokens->windowBottom);
        painter.fillRect(rect(), gradient);
    }

    QColor tint = m_tokens->windowTop;
    // 系数按"默认 60 ≈ 94% 主题底色 + 6% 桌面模糊"调：
    // 早期 215 在亮色桌面下会把深色主题稀释成中灰（真机截图），面板跟着发灰、与原型差距很大。
    tint.setAlpha(qBound(150, 300 - m_strength, 250));
    painter.fillRect(rect(), tint);

    painter.setClipping(false);
    QPen borderPen(m_tokens->lineStrong);
    borderPen.setWidthF(1.0);
    painter.setPen(borderPen);
    painter.drawRoundedRect(bounds, 18.0, 18.0);
}

} // namespace gui
