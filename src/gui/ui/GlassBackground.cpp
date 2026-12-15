// 玻璃背景层实现：抓桌面 → 降采样 → 模糊 → 圆角绘制；抓不到时回落主题渐变。
//
// 三条关键取舍：
//
// 1) 不给窗口"临时变全透明"来挡自己。那招会把可见窗口真的抹掉一帧，拖动松手 / 缩放后
//    用户能看到"闪一下"。
// 2) 可见期**一律不抓屏**（R-375）。抓屏抓的是屏幕当前合成结果，窗口自己那块必然是"自拍"；
//    早期版本把相交区用旧图补、非相交区留下新抓的自拍像素，还把它当"干净旧图"缓存，
//    于是越拖越花。现在只有"窗口还没显示"时才抓，首帧在构造期完成。
// 3) 移动时按位移平移模糊图，新露出来的边带没有干净像素可用，用缓存边缘 1px 拉伸兜住
//    （比直接铺主题底色不显眼）。
//
// 代价（诚实登记）：背景是"显示前那一刻"的桌面快照，拖动期间只平移不刷新；窗口隐藏后
// 再显示时才有机会重抓。需求允许这个降级（模糊度很高，肉眼分不出新旧）。
// This software was written by Grayson Zheng.

#include "ui/GlassBackground.h"

#include <QImage>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPaintEvent>
#include <QScreen>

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
        // 可见时这里不会真的抓（见下），关掉性能模式后靠已有缓存 + 下次隐藏再显示刷新。
        refreshCapture();
    }
    update();
}

void GlassBackground::refreshCapture()
{
    if (m_performanceMode) {
        return;
    }
    QWidget *top = window();
    if (top == nullptr) {
        return;
    }
    // 已显示就不抓：抓到的整帧都是本窗口自己（R-375）。
    if (top->isVisible()) {
        return;
    }
    QScreen *screen = top->screen();
    if (screen == nullptr) {
        return;
    }

    const QRect frame = top->frameGeometry();
    if (frame.width() <= 0 || frame.height() <= 0) {
        return;
    }
    const QRect screenGeometry = screen->geometry();
    const int relX = frame.x() - screenGeometry.x();
    const int relY = frame.y() - screenGeometry.y();
    QPixmap grabbed = screen->grabWindow(0, relX, relY, frame.width(), frame.height());
    if (grabbed.isNull()) {
        return;
    }

    // 只保留 1/12 的模糊小图，绘制时放大（R-353）：模糊图放大不失真，
    // 内存从全分辨率 ARGB32（4K/150% 单份 20.7 MB）降到约 1/144。
    QImage image = grabbed.toImage().convertToFormat(QImage::Format_ARGB32_Premultiplied);
    const int smallWidth = qMax(1, image.width() / 12);
    const int smallHeight = qMax(1, image.height() / 12);
    m_blurred = QPixmap::fromImage(
        image.scaled(smallWidth, smallHeight, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
    m_captureFrame = frame;
    m_hasCache = true;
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

    // 底色先铺满：没有缓存、或平移后边带没被兜住时用它，不闪白。
    painter.fillRect(rect(), m_tokens->windowBottom);

    const QWidget *top = window();
    const QPoint offset = (top != nullptr && m_hasCache)
                              ? top->frameGeometry().topLeft() - m_captureFrame.topLeft()
                              : QPoint(0, 0);

    if (!m_blurred.isNull()) {
        // m_blurred 是 1/12 的模糊图；按窗口矩形放大，并按位移平移。
        painter.drawPixmap(QRect(offset, size()), m_blurred);

        // 新露出来的边带没有干净像素（可见期不抓屏），用缓存边缘拉伸兜住（R-375）。
        const int dx = offset.x();
        const int dy = offset.y();
        if (dx > 0) {
            painter.drawPixmap(QRect(0, 0, dx, height()), m_blurred.copy(0, 0, 1, m_blurred.height()));
        } else if (dx < 0) {
            painter.drawPixmap(QRect(width() + dx, 0, -dx, height()),
                               m_blurred.copy(m_blurred.width() - 1, 0, 1, m_blurred.height()));
        }
        if (dy > 0) {
            painter.drawPixmap(QRect(0, 0, width(), dy), m_blurred.copy(0, 0, m_blurred.width(), 1));
        } else if (dy < 0) {
            painter.drawPixmap(QRect(0, height() + dy, width(), -dy),
                               m_blurred.copy(0, m_blurred.height() - 1, m_blurred.width(), 1));
        }
    } else {
        QLinearGradient gradient(bounds.topLeft(), bounds.bottomRight());
        gradient.setColorAt(0.0, m_tokens->windowTop);
        gradient.setColorAt(1.0, m_tokens->windowBottom);
        painter.fillRect(rect(), gradient);
    }

    QColor tint = m_tokens->windowTop;
    // 浓度 60（默认）→ alpha 220；0（最实）→ 250；100（最透）→ 200。
    // 早期写成 qBound(150, 300 - strength, 250)，150 这个下界在 strength∈[0,100] 下永远命中不到（R-360）。
    tint.setAlpha(250 - qBound(0, m_strength, 100) / 2);
    painter.fillRect(rect(), tint);

    painter.setClipping(false);
    QPen borderPen(m_tokens->lineStrong);
    borderPen.setWidthF(1.0);
    painter.setPen(borderPen);
    painter.drawRoundedRect(bounds, 18.0, 18.0);
}

} // namespace gui