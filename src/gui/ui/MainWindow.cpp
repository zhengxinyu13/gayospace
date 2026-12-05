// 主窗口实现。
// This software was written by Grayson Zheng.

#include "ui/MainWindow.h"

#include "ui/AppSettings.h"
#include "ui/GlassBackground.h"
#include "ui/SettingsDialog.h"
#include "ui/TitleBar.h"
#include "ui/Views.h"
#include "ui/Widgets.h"

#include <QApplication>
#include <QEvent>
#include <QMouseEvent>
#include <QResizeEvent>
#include <QScreen>
#include <QShortcut>
#include <QSlider>
#include <QStackedWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <QWindow>

namespace {

QString layoutDisplayName(const QString &id)
{
    if (id == QLatin1String("b")) {
        return QStringLiteral("B · 左右工作台");
    }
    if (id == QLatin1String("c")) {
        return QStringLiteral("C · 波形优先");
    }
    return QStringLiteral("A · 经典三栏");
}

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
    setWindowTitle(QStringLiteral("GayoSpace"));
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
        if (m_status != nullptr) {
            if (auto *slider = qobject_cast<QSlider *>(m_status->glassSlider()); slider != nullptr) {
                slider->setValue(m_settings->glassStrength());
            }
        }
    }
    refreshStatus();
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
    m_viewA = new ViewClassic(m_theme->tokensPtr(), m_stack);
    m_viewB = new ViewWorkbench(m_theme->tokensPtr(), m_stack);
    m_viewC = new ViewWaveFirst(m_theme->tokensPtr(), m_stack);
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
    });
    connect(m_titleBar, &TitleBar::closeRequested, this, &MainWindow::close);

    connect(m_viewC, &ViewWaveFirst::settingsRequested, this, &MainWindow::openSettings);

    auto connectButtonClicked = [this]() { m_connected = !m_connected; refreshStatus(); };
    connect(m_viewA, &ViewClassic::connectToggleRequested, this, connectButtonClicked);
    connect(m_viewB, &ViewWorkbench::connectToggleRequested, this, connectButtonClicked);
    connect(m_viewC, &ViewWaveFirst::connectToggleRequested, this, connectButtonClicked);

    if (auto *slider = qobject_cast<QSlider *>(m_status->glassSlider()); slider != nullptr) {
        connect(slider, &QSlider::valueChanged, this, [this](int value) {
            m_glass->setStrength(value);
            if (m_settings != nullptr) {
                m_settings->setGlassStrength(value);
                m_settings->sync();
            }
        });
    }

    installEventFilter(this);
    m_root->installEventFilter(this);
    m_titleBar->setVersionText(QStringLiteral("v0.1.0"));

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
    const QString id = layoutId.trimmed().toLower();
    int index = 0;
    if (id == QLatin1String("b")) {
        index = 1;
    } else if (id == QLatin1String("c")) {
        index = 2;
    }
    m_layoutId = id.isEmpty() ? QStringLiteral("a") : id;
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
            if (auto *slider = qobject_cast<QSlider *>(m_status->glassSlider()); slider != nullptr) {
                slider->setValue(value);
            }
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

void MainWindow::refreshStatus()
{
    if (m_status == nullptr) {
        return;
    }
    m_status->setConnection(m_connected ? QStringLiteral("● 已连接") : QStringLiteral("● 未连接"), m_connected);
    m_status->setPortSummary(QStringLiteral("COM3 · 115200 · 8N1"));
    m_status->setCounters(QStringLiteral("RX 36.0 kB"), QStringLiteral("TX 1.2 kB"),
                          QStringLiteral("dropped 0 · rx_dropped 0"), QStringLiteral("bad 0 · err 0"));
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
            Qt::Edges edges;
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

void MainWindow::mousePressEvent(QMouseEvent *event)
{
    QMainWindow::mousePressEvent(event);
}

} // namespace gui
