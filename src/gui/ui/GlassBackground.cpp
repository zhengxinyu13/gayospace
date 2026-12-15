// 玻璃背景层实现：抓取窗口所在屏、降采样模糊、圆角绘制；失败回落主题渐变。
//
// 两条关键取舍（R-368）：
//
// 1) 不给窗口"临时变全透明"来挡自己。那招会把可见窗口真的抹掉一帧——拖动松手 / 缩放后
//    用户能看到"闪一下"。截图里也确实抓到过"深色 tint 叠在浅色自身上"的自反馈。
// 2) 改成"抓新图 + 用旧图补重叠区"：抓到的整帧里，本窗口覆盖的部分（= 旧窗口矩形与新窗口
//    矩形的交集）一律用上一次的模糊图覆盖回去；只有真正新露出来的桌面区域用新抓的像素。
//    旧图来自"窗口还没显示时"的首次抓屏，因此是干净的桌面。
//
// 代价（诚实登记）：拖动期间不重抓（定时器一直被重置），背景按位移平移，重叠区内容是
// "上次抓屏那一刻的桌面"，不是实时的。需求文档允许这个降级（移动过程中复用旧背景、性能优先）。
// This software was written by Grayson Zheng.

#include "ui/GlassBackground.h"

#include <QCoreApplication>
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

    const QRect frame = top->frameGeometry();
    const QRect screenGeometry = screen->geometry();
    const int relX = frame.x() - screenGeometry.x();
    const int relY = frame.y() - screenGeometry.y();
    QPixmap grabbed = screen->grabWindow(0, relX, relY, frame.width(), frame.height());
    if (grabbed.isNull() || frame.width() <= 0 || frame.height() <= 0) {
        return;
    }

    // 只保留 1/12 的模糊小图，绘制时放大（R-353）：模糊图放大不失真，
    // 内存从全分辨率 ARGB32（4K/150% 单份 20.7 MB）降到约 1/144。
    QImage image = grabbed.toImage().convertToFormat(QImage::Format_ARGB32_Premultiplied);
    const int smallWidth = qMax(1, image.width() / 12);
    const int smallHeight = qMax(1, image.height() / 12);
    QPixmap small = QPixmap::fromImage(
        image.scaled(smallWidth, smallHeight, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));

    if (m_hasCache && !m_blurred.isNull() && !m_captureFrame.isEmpty()) {
        // 把旧图盖回"新旧窗口矩形的交集"：那块新抓到的像素是窗口自己，必须作废。
        const QRect overlap = frame.intersected(m_captureFrame);
        if (!overlap.isEmpty()) {
            QPainter patch(&small);
            patch.setRenderHint(QPainter::SmoothPixmapTransform, true);

            const double sxNew = static_cast<double>(small.width()) / frame.width();
            const double syNew = static_cast<double>(small.height()) / frame.height();
            const QRectF dest(overlap.left() - frame.left(), overlap.top() - frame.top(),
                              overlap.width(), overlap.height());
            const QRectF destScaled(dest.left() * sxNew, dest.top() * syNew,
                                    dest.width() * sxNew, dest.height() * syNew);

            const double sxOld = static_cast<double>(m_blurred.width()) / m_captureFrame.width();
            const double syOld = static_cast<double>(m_blurred.height()) / m_captureFrame.height();
            const QRectF src(overlap.left() - m_captureFrame.left(), overlap.top() - m_captureFrame.top(),
                             overlap.width(), overlap.height());
            const QRectF srcScaled(src.left() * sxOld, src.top() * syOld,
                                   src.width() * sxOld, src.height() * syOld);

            patch.drawPixmap(destScaled, m_blurred, srcScaled);
        }
    }

    m_blurred = small;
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

    // 底色先铺满：拖动时背景图按位移平移，边缘会露出空白，用主题底色兜住（不闪白）。
    painter.fillRect(rect(), m_tokens->windowBottom);

    const QWidget *top = window();
    const QPoint offset = (top != nullptr && m_hasCache)
                              ? top->frameGeometry().topLeft() - m_captureFrame.topLeft()
                              : QPoint(0, 0);

    if (!m_blurred.isNull()) {
        // m_blurred 是 1/12 的模糊图；按窗口矩形放大，并按位移平移（R-368：拖动时背景跟着走）。
        painter.drawPixmap(QRect(offset, size()), m_blurred);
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
