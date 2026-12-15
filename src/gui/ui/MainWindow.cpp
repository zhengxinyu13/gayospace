// 主窗口实现。
// This software was written by Grayson Zheng.

#include "ui/MainWindow.h"

#include "ui/AppSettings.h"
#include "ui/GlassBackground.h"
#include "ui/LayoutIds.h"
#include "ui/PortSelection.h"
#include "ui/SettingsDialog.h"
#include "ui/TitleBar.h"
#include "ui/Views.h"
#include "ui/Widgets.h"

#include <QApplication>
#include <QCoreApplication>
#include <QEvent>
#include <QMoveEvent>
#include <QMouseEvent>
#include <QResizeEvent>
#include <QScreen>
#include <QShortcut>
#include <QShowEvent>
#include <QSlider>
#include <QStackedWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <QWindow>

namespace {

constexpr int kResizeMargin = 6;
constexpr int kMaximizedMargin = 8;
constexpr int kNormalMargin = 12;

} // namespace

namespace gui {

MainWindow::MainWindow(ThemeManager *theme, AppSettings *settings, QWidget *parent)
    : QMainWindow(parent)
    , m_theme(theme)
    , m_settings(settings)
{
    setWindowFlags(Qt::Window | Qt::FramelessWindowHint);
    setAttribute(Qt::WA_TranslucentBackground, true);
    resize(1280, 800);

    buildUi();

    m_glassTimer = new QTimer(this);
    m_glassTimer->setSingleShot(true);
    m_glassTimer->setInterval(180);
    connect(m_glassTimer, &QTimer::timeout, this, [this]() { m_glass->refreshCapture(); });

    applyTheme();
    applyLayout(m_settings != nullptr ? m_settings->layoutId() : QStringLiteral("a"), false);
    if (m_settings != nullptr) {
        m_glass->setStrength(m_settings->glassStrength());
        m_glass->setPerformanceMode(m_settings->performanceMode());
        m_status->glassSlider()->setValue(m_settings->glassStrength());
    }

    applyConnectionVisual();
    refreshStatus();

    // 首帧抓屏只能在窗口还没显示时做（R-375）：显示后再抓，抓到的整帧都是本窗口自己。
    m_glass->refreshCapture();
}

MainWindow::~MainWindow() = default;

void MainWindow::buildUi()
{
    m_root = new QWidget(this);
    setCentralWidget(m_root);

    m_glass = new GlassBackground(this);
    m_glass->setGeometry(rect());
    m_glass->lower();

    auto *rootLayout = new QVBoxLayout(m_root);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    m_titleBar = new TitleBar(m_root);
    rootLayout->addWidget(m_titleBar);

    auto *body = new QWidget(m_root);
    m_body = body;
    auto *bodyLayout = new QVBoxLayout(body);
    bodyLayout->setContentsMargins(kNormalMargin, 8, kNormalMargin, 10);
    bodyLayout->setSpacing(0);

    m_stack = new QStackedWidget(body);
    // 端口只有一个来源（R-365）：三版下拉都是它的渲染，状态栏也从它读。
    m_ports = new PortSelection(this);
    m_viewA = new ViewClassic(m_theme->tokensPtr(), m_ports, m_stack);
    m_viewB = new ViewWorkbench(m_theme->tokensPtr(), m_ports, m_stack);
    m_viewC = new ViewWaveFirst(m_theme->tokensPtr(), m_ports, m_stack);
    m_stack->addWidget(m_viewA);
    m_stack->addWidget(m_viewB);
    m_stack->addWidget(m_viewC);
    bodyLayout->addWidget(m_stack, 1);
    rootLayout->addWidget(body, 1);

    m_status = new StatusBarWidget(m_root);
    rootLayout->addWidget(m_status);

    connect(m_titleBar, &TitleBar::themeToggleRequested, this, &MainWindow::toggleTheme);
    // 主题任何来源（标题栏 ☀、设置弹层、跟随系统自动切换）都以 changed 信号为准统一重刷，
    // 早期只在构造时 applyTheme()，点按钮后只写了配置文件、界面不换肤（首轮真机点按验证抓到）。
    connect(m_theme, &ThemeManager::changed, this, &MainWindow::applyTheme);
    connect(m_titleBar, &TitleBar::settingsRequested, this, &MainWindow::openSettings);
    connect(m_titleBar, &TitleBar::layoutRequested, this,
            [this](const QString &id) { applyLayout(id, true); });
    connect(m_titleBar, &TitleBar::minimizeRequested, this, &MainWindow::showMinimized);
    connect(m_titleBar, &TitleBar::maximizeToggleRequested, this, [this]() {
        if (isMaximized()) {
            showNormal();
        } else {
            showMaximized();
        }
        m_titleBar->setMaximized(isMaximized());
    });
    connect(m_titleBar, &TitleBar::closeRequested, this, &MainWindow::close);

    connect(m_viewC, &ViewWaveFirst::settingsRequested, this, &MainWindow::openSettings);

    // 骨架期点击连接只切换"未接线"文案，不伪造已连接/已收数（R-350）。
    auto connectButtonClicked = [this]() {
        m_skeletonConnected = !m_skeletonConnected;
        applyConnectionVisual();
    };
    connect(m_viewA, &ViewClassic::connectToggleRequested, this, connectButtonClicked);
    connect(m_viewB, &ViewWorkbench::connectToggleRequested, this, connectButtonClicked);
    connect(m_viewC, &ViewWaveFirst::connectToggleRequested, this, connectButtonClicked);

    connect(m_ports, &PortSelection::changed, this, [this](const QString &) { updatePortSummary(); });

    connect(m_status->glassSlider(), &QSlider::valueChanged, this, [this](int value) {
        m_glass->setStrength(value);
        if (m_settings != nullptr) {
            m_settings->setGlassStrength(value);
            m_settings->sync();
        }
    });

    // 只在 m_root 上装过滤器：边缘缩放命中的是中央控件的留白，给 this 装一条永不命中的过滤器是死代码（R-360）。
    m_root->installEventFilter(this);

    // 版本号只有一个来源（R-354）：applicationVersion() 由 main() 从 PROJECT_VERSION 注入。
    const QString version = QCoreApplication::applicationVersion();
    m_titleBar->setVersionText(version.isEmpty() ? QString() : QStringLiteral("v%1").arg(version));
    setWindowTitle(version.isEmpty() ? QStringLiteral("GayoSpace")
                                     : QStringLiteral("GayoSpace v%1").arg(version));

    // 键盘落点（对齐 VS Code 习惯）：Ctrl+, 打开设置，Ctrl+1/2/3 直切三版布局。
    auto *settingsShortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+,")), this);
    connect(settingsShortcut, &QShortcut::activated, this, &MainWindow::openSettings);
    const QStringList layoutShortcutIds = {QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c")};
    for (int i = 0; i < layoutShortcutIds.size(); ++i) {
        auto *shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+%1").arg(i + 1)), this);
        const QString id = layoutShortcutIds.at(i);
        connect(shortcut, &QShortcut::activated, this, [this, id]() { applyLayout(id, true); });
    }
}

void MainWindow::toggleTheme()
{
    const ThemeMode next = m_theme->resolvedMode() == ThemeMode::Dark ? ThemeMode::Light : ThemeMode::Dark;
    m_theme->setMode(next);
    if (m_settings != nullptr) {
        m_settings->setThemeMode(next);
        m_settings->sync();
    }
}

void MainWindow::applyTheme()
{
    if (m_theme == nullptr) {
        return;
    }
    if (qApp != nullptr) {
        qApp->setStyleSheet(m_theme->styleSheet());
    }
    const ThemeTokens &tokens = m_theme->tokens();
    if (m_glass != nullptr) {
        m_glass->setTokens(&tokens);
    }
    if (m_viewA != nullptr) {
        m_viewA->setTokens(&tokens);
    }
    if (m_viewB != nullptr) {
        m_viewB->setTokens(&tokens);
    }
    if (m_viewC != nullptr) {
        m_viewC->setTokens(&tokens);
    }
    if (m_titleBar != nullptr) {
        m_titleBar->setThemeGlyph(m_theme->resolvedMode() == ThemeMode::Dark
                                      ? QStringLiteral("☀\uFE0E")
                                      : QStringLiteral("☾\uFE0E"));
    }
    update();
}

void MainWindow::applyLayout(const QString &layoutId, bool persist)
{
    // 白名单归一（R-355）：非法值一律回到 a，且不再把脏值写回配置。
    m_layoutId = normalizeLayoutId(layoutId);
    const int index = layoutIndexForId(m_layoutId);
    if (m_stack != nullptr) {
        m_stack->setCurrentIndex(index);
    }
    if (m_titleBar != nullptr) {
        m_titleBar->setLayoutChecked(m_layoutId);
    }
    if (m_status != nullptr) {
        m_status->setLayoutName(layoutDisplayName(m_layoutId));
    }
    if (m_dialog != nullptr) {
        m_dialog->syncFromSettings(m_theme->mode(), m_layoutId,
                                   m_settings != nullptr ? m_settings->glassStrength() : 60,
                                   m_settings != nullptr && m_settings->performanceMode());
    }
    if (persist && m_settings != nullptr) {
        m_settings->setLayoutId(m_layoutId);
        m_settings->sync();
    }
}

void MainWindow::openSettings()
{
    if (m_dialog == nullptr) {
        m_dialog = new SettingsDialog(this);
        connect(m_dialog, &SettingsDialog::themeModeSelected, this, [this](ThemeMode mode) {
            m_theme->setMode(mode);
            if (m_settings != nullptr) {
                m_settings->setThemeMode(mode);
                m_settings->sync();
            }
        });
        connect(m_dialog, &SettingsDialog::layoutSelected, this,
                [this](const QString &id) { applyLayout(id, true); });
        connect(m_dialog, &SettingsDialog::glassStrengthChanged, this, [this](int value) {
            m_glass->setStrength(value);
            m_status->glassSlider()->setValue(value);
            if (m_settings != nullptr) {
                m_settings->setGlassStrength(value);
                m_settings->sync();
            }
        });
        connect(m_dialog, &SettingsDialog::performanceModeChanged, this, [this](bool on) {
            m_glass->setPerformanceMode(on);
            if (m_settings != nullptr) {
                m_settings->setPerformanceMode(on);
                m_settings->sync();
            }
        });
        connect(m_dialog, &SettingsDialog::resetLayoutRequested, this,
                [this]() { applyLayout(QStringLiteral("a"), true); });
    }
    m_dialog->syncFromSettings(m_theme->mode(), m_layoutId,
                               m_settings != nullptr ? m_settings->glassStrength() : 60,
                               m_settings != nullptr && m_settings->performanceMode());
    m_dialog->show();
    m_dialog->raise();
    m_dialog->activateWindow();
}

void MainWindow::applyConnectionVisual()
{
    // 骨架期只有两种诚实的说法：没点过 / 点过但没接线。
    // 绝不显示"● 已连接"和任何计数——那是伪装成真实状态的假数据（R-350）。
    // 文案压到 4 字以内：A 版左栏只有 262px，长句子会被裁（R-370），解释放 tooltip。
    const QString text = m_skeletonConnected ? QStringLiteral("● 未接线") : QStringLiteral("● 未连接");
    const ConnectionState state = m_skeletonConnected ? ConnectionState::Warn : ConnectionState::Off;

    m_viewA->setConnectionState(text, false);
    m_viewB->setConnectionState(text, false);
    m_viewC->setConnectionState(text, false);
    if (m_status != nullptr) {
        m_status->setConnection(text, state);
    }
    if (m_titleBar != nullptr) {
        m_titleBar->setLiveIndicator(false);
    }
}

void MainWindow::updatePortSummary()
{
    if (m_status != nullptr) {
        m_status->setPortSummary(portSummaryText());
    }
}

QString MainWindow::portSummaryText() const
{
    const QString port = m_ports != nullptr ? m_ports->port().trimmed() : QString();
    return port.isEmpty() ? QStringLiteral("未选择端口") : QStringLiteral("%1 · 未打开").arg(port);
}

void MainWindow::refreshStatus()
{
    if (m_status == nullptr) {
        return;
    }
    // 初值也从模型读（R-364）：早期只在"下拉变更"时同步，第一帧就会自相矛盾——
    // 下拉选着 COM3，状态栏却写"未选择端口"。
    m_status->setPortSummary(portSummaryText());
    // 没有接线就没有计数：占位符，不是 0。
    m_status->setCounters(QStringLiteral("RX —"), QStringLiteral("TX —"), QStringLiteral("dropped —"),
                          QStringLiteral("bad — · err —"));
}

void MainWindow::scheduleGlassRefresh()
{
    if (m_glassTimer != nullptr) {
        m_glassTimer->start();
    }
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    if (m_glass != nullptr) {
        m_glass->setGeometry(rect());
    }
    const int margin = isMaximized() ? kMaximizedMargin : kNormalMargin;
    if (m_body != nullptr && m_body->layout() != nullptr) {
        m_body->layout()->setContentsMargins(margin, 8, margin, 10);
    }
    m_titleBar->setMaximized(isMaximized());
    // 可见期刷新只是重绘（玻璃层会自己早退不抓屏，R-375）；真正重抓要等窗口隐藏后再显示。
    scheduleGlassRefresh();
}

void MainWindow::moveEvent(QMoveEvent *event)
{
    QMainWindow::moveEvent(event);
    // 拖动时玻璃层按位移平移模糊图（paintEvent 里读 frameGeometry 差值），这里只需要重绘。
    scheduleGlassRefresh();
}

void MainWindow::showEvent(QShowEvent *event)
{
    QMainWindow::showEvent(event);
    // 这里不重抓（R-375）：显示事件到达时窗口已经可见，抓屏只会抓到窗口自己。
    // 构造期那次抓屏就是首帧背景，移动靠位移平移；隐藏期间（hideEvent）才补抓。
    scheduleGlassRefresh();
}

void MainWindow::hideEvent(QHideEvent *event)
{
    QMainWindow::hideEvent(event);
    // 隐藏（最小化也算）时窗口已不可见，此刻抓屏拿到的是干净桌面（R-375）。
    scheduleGlassRefresh();
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_root && event->type() == QEvent::MouseButtonPress) {
        auto *mouse = static_cast<QMouseEvent *>(event);
        if (mouse->button() == Qt::LeftButton && !isMaximized() && windowHandle() != nullptr) {
            const QPoint pos = mouse->position().toPoint();
            const int w = width();
            const int h = height();
            Qt::Edges edges = Qt::Edges();
            if (pos.x() <= kResizeMargin) {
                edges |= Qt::LeftEdge;
            }
            if (pos.x() >= w - kResizeMargin) {
                edges |= Qt::RightEdge;
            }
            if (pos.y() <= kResizeMargin) {
                edges |= Qt::TopEdge;
            }
            if (pos.y() >= h - kResizeMargin) {
                edges |= Qt::BottomEdge;
            }
            if (edges != Qt::Edges()) {
                windowHandle()->startSystemResize(edges);
                return true;
            }
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

} // namespace gui
