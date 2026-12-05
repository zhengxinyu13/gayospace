// 三版布局视图实现。
// This software was written by Grayson Zheng.

#include "ui/Views.h"

#include "ui/WaveCanvas.h"
#include "ui/Widgets.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QSpinBox>
#include <QVBoxLayout>

namespace {

using gui::Panel;
using gui::makeButton;
using gui::makeField;
using gui::makeSegmented;

QString sampleLogText()
{
    return QStringLiteral(
        "[12:00:01.204] ch0=1.023  ch1=2.110  ch2=0.987  ch3=1.442\n"
        "[12:00:01.205] ch0=1.051  ch1=2.098  ch2=1.022  ch3=1.438\n"
        "[12:00:01.206] ch0=1.077  ch1=2.074  ch2=1.051  ch3=1.430\n"
        "[12:00:01.207] ch0=1.098  ch1=2.051  ch2=1.088  ch3=1.419\n"
        "[12:00:01.208] ch0=1.120  ch1=2.033  ch2=1.114  ch3=1.412\n"
        "[12:00:01.209] ch0=1.136  ch1=2.019  ch2=1.137  ch3=1.405\n");
}

QPlainTextEdit *makeLogView(QWidget *parent)
{
    auto *log = new QPlainTextEdit(parent);
    log->setObjectName(QStringLiteral("LogView"));
    log->setReadOnly(true);
    log->setLineWrapMode(QPlainTextEdit::NoWrap);
    log->setPlainText(sampleLogText());
    return log;
}

// 定时周期胶囊：标签 | 数值 + 单位，同一枚胶囊内竖线分隔（Grayson 2026-12-05 定）。
QWidget *makePeriodCapsule(const QString &label, const QString &value, const QString &unit, QWidget *parent)
{
    auto *capsule = new QFrame(parent);
    capsule->setObjectName(QStringLiteral("Capsule"));
    capsule->setFixedHeight(28);
    auto *layout = new QHBoxLayout(capsule);
    layout->setContentsMargins(10, 0, 10, 0);
    layout->setSpacing(6);

    auto *name = new QLabel(label, capsule);
    name->setObjectName(QStringLiteral("MutedLabel"));
    layout->addWidget(name);

    auto *separator = new QFrame(capsule);
    separator->setObjectName(QStringLiteral("CapsuleSep"));
    separator->setFixedWidth(1);
    separator->setFixedHeight(14);
    layout->addWidget(separator);

    auto *valueLabel = new QLabel(value, capsule);
    valueLabel->setStyleSheet(QStringLiteral("font-family: \"JetBrains Mono\", Consolas, monospace;"));
    layout->addWidget(valueLabel);

    auto *unitLabel = new QLabel(unit, capsule);
    unitLabel->setObjectName(QStringLiteral("MutedLabel"));
    layout->addWidget(unitLabel);
    return capsule;
}

QWidget *makeChannelList(const gui::ThemeTokens *tokens, QWidget *parent, int rows)
{
    Q_UNUSED(tokens); // 取色全部走 QSS 的 channel 属性选择器
    auto *wrap = new QWidget(parent);
    auto *layout = new QVBoxLayout(wrap);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(6);

    for (int i = 0; i < rows; ++i) {
        auto *row = new QWidget(wrap);
        auto *rowLayout = new QHBoxLayout(row);
        rowLayout->setContentsMargins(0, 0, 0, 0);
        rowLayout->setSpacing(8);

        auto *dot = new QLabel(row);
        dot->setFixedSize(10, 10);
        // 颜色改由 QSS 按 channel 属性取令牌（R-356）：切主题时随全局样式重刷，
        // 不再在构造期把亮色固化成 inline styleSheet。
        dot->setProperty("channel", i);
        rowLayout->addWidget(dot);

        auto *name = new QLabel(QStringLiteral("CH%1").arg(i), row);
        name->setObjectName(QStringLiteral("MutedLabel"));
        name->setFixedWidth(40);
        rowLayout->addWidget(name);
        rowLayout->addStretch(1);

        auto *value = new QLabel(i < 4 ? QStringLiteral("1.1%1").arg(i) : QStringLiteral("—"), row);
        value->setStyleSheet(QStringLiteral("font-family: \"JetBrains Mono\", Consolas, monospace; font-size: 11px;"));
        rowLayout->addWidget(value);
        layout->addWidget(row);
    }
    return wrap;
}

QPushButton *makeConnectButton(QWidget *parent)
{
    auto *button = makeButton(QStringLiteral("● 未连接"), QStringLiteral("accent"), parent);
    button->setFixedHeight(32);
    button->setToolTip(QStringLiteral("骨架期占位：尚未接 core 的 SerialChannel（R-350）"));
    return button;
}

// 发送前预览条：内容跟输入框实时联动，并明确标注"未接 core、不会真发"（R-350/R-357）。
QLabel *makeConfirmBar(QWidget *parent)
{
    auto *bar = new QLabel(parent);
    bar->setObjectName(QStringLiteral("ConfirmBar"));
    bar->setWordWrap(true);
    return bar;
}

void bindSendPreview(QLineEdit *input, QLabel *bar)
{
    if (input == nullptr || bar == nullptr) {
        return;
    }
    auto update = [input, bar]() {
        const QString payload = input->text().trimmed();
        int bytes = 0;
        if (!payload.isEmpty()) {
            bytes = payload.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts).size();
        }
        bar->setText(QStringLiteral("⚠ 预览（按空白分词估算）：%1 → %2 字节 · 未接 core，点发送不会真正下发")
                         .arg(payload.isEmpty() ? QStringLiteral("（空）") : payload)
                         .arg(bytes));
    };
    QObject::connect(input, &QLineEdit::textChanged, bar, update);
    update();
}

Panel *makeSerialPanel(QWidget *parent, QComboBox **portOut, QPushButton **connectOut)
{
    auto *panel = new Panel(QStringLiteral("串口连接"), QStringLiteral("F-01"), parent);
    auto *body = panel->body();

    auto *port = new QComboBox(panel);
    // "刷新端口…"曾是下拉里的一个假动作项（选它只是把当前端口变成一句标语，R-357），
    // 骨架期直接去掉，等接 core 的 list-ports 再以按钮形式回归。
    port->addItems({QStringLiteral("COM3 · USB-SERIAL CH340"), QStringLiteral("COM4 · CH340")});
    body->addWidget(makeField(QStringLiteral("端口"), port, panel));

    auto *baud = new QComboBox(panel);
    baud->addItems({QStringLiteral("9600"), QStringLiteral("115200"), QStringLiteral("460800"),
                    QStringLiteral("921600")});
    baud->setCurrentIndex(1);

    auto *dataBits = new QComboBox(panel);
    dataBits->addItems({QStringLiteral("8"), QStringLiteral("7"), QStringLiteral("6")});

    auto *row1 = new QHBoxLayout();
    row1->setSpacing(10);
    row1->addWidget(makeField(QStringLiteral("波特率"), baud, panel));
    row1->addWidget(makeField(QStringLiteral("数据位"), dataBits, panel));
    body->addLayout(row1);

    auto *stopBits = new QComboBox(panel);
    stopBits->addItems({QStringLiteral("1"), QStringLiteral("2")});
    auto *parity = new QComboBox(panel);
    parity->addItems({QStringLiteral("None"), QStringLiteral("Even"), QStringLiteral("Odd")});

    auto *row2 = new QHBoxLayout();
    row2->setSpacing(10);
    row2->addWidget(makeField(QStringLiteral("停止位"), stopBits, panel));
    row2->addWidget(makeField(QStringLiteral("校验"), parity, panel));
    body->addLayout(row2);

    auto *flow = new QComboBox(panel);
    flow->addItems({QStringLiteral("None"), QStringLiteral("RTS/CTS"), QStringLiteral("XON/XOFF")});
    body->addWidget(makeField(QStringLiteral("流控"), flow, panel));

    auto *autoReconnect = new QCheckBox(QStringLiteral("自动重连（指数退避 ×10）"), panel);
    autoReconnect->setChecked(true);
    body->addWidget(autoReconnect);

    auto *connect = makeConnectButton(panel);
    body->addWidget(connect);
    body->addStretch(1);

    if (portOut != nullptr) {
        *portOut = port;
    }
    if (connectOut != nullptr) {
        *connectOut = connect;
    }
    return panel;
}

Panel *makeProtocolPanel(QWidget *parent)
{
    auto *panel = new Panel(QStringLiteral("数据协议"), QStringLiteral("F-03 / F-04"), parent);
    auto *body = panel->body();

    auto *protocol = new QComboBox(panel);
    protocol->addItems({QStringLiteral("JustFloat"), QStringLiteral("FireWater"), QStringLiteral("Script"),
                        QStringLiteral("RawData")});
    body->addWidget(makeField(QStringLiteral("解析协议"), protocol, panel));

    auto *channels = new QSpinBox(panel);
    channels->setRange(1, 32);
    channels->setValue(8);
    auto *rate = new QSpinBox(panel);
    rate->setRange(1, 100000);
    rate->setValue(1000);
    rate->setSuffix(QStringLiteral(" Hz"));

    auto *row = new QHBoxLayout();
    row->setSpacing(10);
    row->addWidget(makeField(QStringLiteral("通道数 N"), channels, panel));
    row->addWidget(makeField(QStringLiteral("采样率 fs"), rate, panel));
    body->addLayout(row);

    auto *script = new QLineEdit(QStringLiteral("custom_parser.js"), panel);
    body->addWidget(makeField(QStringLiteral("脚本（Script 协议时）"), script, panel));

    auto *edit = makeButton(QStringLiteral("编辑脚本"), QStringLiteral("ghost"), panel);
    body->addWidget(edit, 0, Qt::AlignLeft);
    body->addStretch(1);
    return panel;
}

Panel *makeReceivePanel(QWidget *parent, QPlainTextEdit **logOut)
{
    auto *panel = new Panel(QStringLiteral("接收区"), QString(), parent);
    panel->addHeaderWidget(makeSegmented({QStringLiteral("Text"), QStringLiteral("Hex")}, 0, panel));
    auto *timestamp = new QCheckBox(QStringLiteral("时间戳"), panel);
    timestamp->setChecked(true);
    panel->addHeaderWidget(timestamp);
    panel->addHeaderWidget(makeButton(QStringLiteral("暂停"), QStringLiteral("ghost"), panel));
    panel->addHeaderWidget(makeButton(QStringLiteral("清空"), QStringLiteral("ghost"), panel));
    panel->addHeaderWidget(makeButton(QStringLiteral("保存日志"), QStringLiteral("ghost"), panel));

    auto *log = makeLogView(panel);
    panel->body()->addWidget(log, 1);
    if (logOut != nullptr) {
        *logOut = log;
    }
    return panel;
}

Panel *makeSendPanel(QWidget *parent, QLineEdit **sendOut)
{
    auto *panel = new Panel(QStringLiteral("发送区"), QStringLiteral("F-01 / §8.1"), parent);
    auto *body = panel->body();

    auto *toolbar = new QHBoxLayout();
    toolbar->setSpacing(8);
    toolbar->addWidget(makeSegmented({QStringLiteral("UTF-8"), QStringLiteral("GBK")}, 0, panel));
    toolbar->addWidget(makeSegmented({QStringLiteral("Text"), QStringLiteral("Hex")}, 0, panel));
    toolbar->addWidget(makePeriodCapsule(QStringLiteral("定时周期"), QStringLiteral("1000"), QStringLiteral("ms"), panel));
    toolbar->addWidget(makeButton(QStringLiteral("■ 停止定时"), QStringLiteral("danger"), panel));
    toolbar->addStretch(1);
    toolbar->addWidget(makeButton(QStringLiteral("发送"), QStringLiteral("accent"), panel));
    body->addLayout(toolbar);

    auto *input = new QLineEdit(QStringLiteral("01 02 03 AA"), panel);
    input->setObjectName(QStringLiteral("SendInput"));
    input->setMinimumHeight(38);
    body->addWidget(input);

    auto *confirm = makeConfirmBar(panel);
    bindSendPreview(input, confirm);
    body->addWidget(confirm);

    auto *quick = new QHBoxLayout();
    quick->setSpacing(6);
    const QStringList quickItems = {QStringLiteral("读取温度"), QStringLiteral("启动 PID"),
                                    QStringLiteral("停止电机"), QStringLiteral("置零"),
                                    QStringLiteral("+ 固定到快捷按钮")};
    for (const QString &item : quickItems) {
        auto *button = makeButton(item, QStringLiteral("ghost"), panel);
        button->setFixedHeight(26);
        quick->addWidget(button);
    }
    quick->addStretch(1);
    body->addLayout(quick);

    if (sendOut != nullptr) {
        *sendOut = input;
    }
    return panel;
}

Panel *makeWavePanel(const gui::ThemeTokens *tokens, QWidget *parent, gui::WaveCanvas **waveOut)
{
    auto *panel = new Panel(QStringLiteral("实时波形"), QStringLiteral("F-05 · 自绘"), parent);
    panel->setToolTip(QStringLiteral("骨架期 QPainter 占位；Qwt 待接（TS-SW 5.2 spike 未做）"));
    panel->addHeaderWidget(makeButton(QStringLiteral("暂停"), QStringLiteral("ghost"), panel));
    panel->addHeaderWidget(makeButton(QStringLiteral("自适应"), QStringLiteral("ghost"), panel));

    auto *wave = new gui::WaveCanvas(tokens, panel);
    // 提示放 tooltip：A 版右栏只有 296px，塞进标题行会把标题挤断（首轮运行时截图确认）。
    wave->setToolTip(QStringLiteral("滚轮缩放 · 拖拽平移 · 双击回跟随"));
    panel->body()->addWidget(wave, 1);
    auto *channels = makeChannelList(tokens, panel, 5);
    panel->body()->addWidget(channels);

    if (waveOut != nullptr) {
        *waveOut = wave;
    }
    return panel;
}

} // namespace

namespace gui {

ViewClassic::ViewClassic(const ThemeTokens *tokens, QWidget *parent)
    : QWidget(parent)
{
    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(12);

    auto *left = new QWidget(this);
    left->setFixedWidth(262);
    auto *leftLayout = new QVBoxLayout(left);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    leftLayout->setSpacing(12);
    leftLayout->addWidget(makeSerialPanel(left, &m_port, &m_connect));
    leftLayout->addWidget(makeProtocolPanel(left));
    layout->addWidget(left);

    auto *center = new QWidget(this);
    auto *centerLayout = new QVBoxLayout(center);
    centerLayout->setContentsMargins(0, 0, 0, 0);
    centerLayout->setSpacing(12);
    centerLayout->addWidget(makeReceivePanel(center, &m_log), 3);
    centerLayout->addWidget(makeSendPanel(center, &m_send), 2);
    layout->addWidget(center, 1);

    auto *right = new QWidget(this);
    right->setFixedWidth(296);
    auto *rightLayout = new QVBoxLayout(right);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->addWidget(makeWavePanel(tokens, right, &m_wave));
    layout->addWidget(right);

    connect(m_connect, &QPushButton::clicked, this, &ViewClassic::connectToggleRequested);
    connect(m_port, &QComboBox::currentTextChanged, this, &ViewClassic::portSelectionChanged);
}

void ViewClassic::setTokens(const ThemeTokens *tokens)
{
    m_wave->setTokens(tokens);
}

void ViewClassic::setConnectionState(const QString &text, bool connected)
{
    m_connect->setText(text);
    m_connect->setProperty("connected", connected);
}

ViewWorkbench::ViewWorkbench(const ThemeTokens *tokens, QWidget *parent)
    : QWidget(parent)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(12);

    auto *top = new Panel(QStringLiteral("连接与协议"), QString(), this);
    auto *topRow = new QHBoxLayout();
    topRow->setSpacing(10);
    auto *port = new QComboBox(top);
    port->addItems({QStringLiteral("COM3 · CH340"), QStringLiteral("COM4 · CH340")});
    m_port = port;
    auto *baud = new QComboBox(top);
    baud->addItems({QStringLiteral("9600"), QStringLiteral("115200"), QStringLiteral("921600")});
    baud->setCurrentIndex(1);
    auto *frame = new QComboBox(top);
    frame->addItems({QStringLiteral("8 · 1 · None"), QStringLiteral("8 · 1 · Even")});
    auto *protocol = new QComboBox(top);
    protocol->addItems({QStringLiteral("JustFloat"), QStringLiteral("FireWater"), QStringLiteral("Script")});
    auto *channels = new QComboBox(top);
    channels->addItems({QStringLiteral("8ch · 1000Hz"), QStringLiteral("4ch · 1000Hz")});
    auto *autoReconnect = new QCheckBox(QStringLiteral("自动重连"), top);
    autoReconnect->setChecked(true);

    topRow->addWidget(makeField(QStringLiteral("端口"), port, top));
    topRow->addWidget(makeField(QStringLiteral("波特率"), baud, top));
    topRow->addWidget(makeField(QStringLiteral("数据/停止/校验"), frame, top));
    topRow->addWidget(makeField(QStringLiteral("协议"), protocol, top));
    topRow->addWidget(makeField(QStringLiteral("通道 / fs"), channels, top));
    topRow->addWidget(autoReconnect);
    topRow->addStretch(1);
    m_connect = makeConnectButton(top);
    topRow->addWidget(m_connect);
    top->body()->addLayout(topRow);
    layout->addWidget(top);

    auto *mid = new QWidget(this);
    auto *midLayout = new QHBoxLayout(mid);
    midLayout->setContentsMargins(0, 0, 0, 0);
    midLayout->setSpacing(12);

    auto *logPanel = makeReceivePanel(mid, &m_log);
    midLayout->addWidget(logPanel, 35);
    midLayout->addWidget(makeWavePanel(tokens, mid, &m_wave), 65);
    layout->addWidget(mid, 1);

    auto *bottom = new Panel(QStringLiteral("发送"), QStringLiteral("§8.1"), this);
    auto *bottomRow = new QHBoxLayout();
    bottomRow->setSpacing(8);
    bottomRow->addWidget(makeSegmented({QStringLiteral("UTF-8"), QStringLiteral("GBK")}, 0, bottom));
    bottomRow->addWidget(makeSegmented({QStringLiteral("Text"), QStringLiteral("Hex")}, 0, bottom));
    auto *input = new QLineEdit(QStringLiteral("AT+READ_TEMP"), bottom);
    input->setObjectName(QStringLiteral("SendInput"));
    input->setMinimumHeight(32);
    bottomRow->addWidget(input, 1);
    bottomRow->addWidget(makePeriodCapsule(QStringLiteral("周期"), QStringLiteral("1000"), QStringLiteral("ms"), bottom));
    bottomRow->addWidget(makeButton(QStringLiteral("■ 停止"), QStringLiteral("danger"), bottom));
    bottomRow->addWidget(makeButton(QStringLiteral("发送"), QStringLiteral("accent"), bottom));
    bottom->body()->addLayout(bottomRow);
    layout->addWidget(bottom);

    connect(m_connect, &QPushButton::clicked, this, &ViewWorkbench::connectToggleRequested);
    connect(m_port, &QComboBox::currentTextChanged, this, &ViewWorkbench::portSelectionChanged);
}

void ViewWorkbench::setTokens(const ThemeTokens *tokens)
{
    m_wave->setTokens(tokens);
}

void ViewWorkbench::setConnectionState(const QString &text, bool connected)
{
    m_connect->setText(text);
    m_connect->setProperty("connected", connected);
}

ViewWaveFirst::ViewWaveFirst(const ThemeTokens *tokens, QWidget *parent)
    : QWidget(parent)
{
    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(12);

    auto *nav = new Panel(QString(), QString(), this);
    nav->setFixedWidth(64);
    auto *navLayout = nav->body();
    navLayout->setContentsMargins(8, 10, 8, 10);
    navLayout->setSpacing(8);
    // 左侧导航用文字符号而不是 emoji：Win10/11 的 emoji 字形在 9pt 控件里会渲染成极小的方块（截图确认）。
    const QStringList glyphs = {QStringLiteral("∿"), QStringLiteral("▤"), QStringLiteral("{}")};
    for (const QString &glyph : glyphs) {
        auto *button = makeButton(glyph, QStringLiteral("icon"), nav);
        button->setFixedSize(44, 44);
        button->setStyleSheet(QStringLiteral("font-size: 17px;"));
        navLayout->addWidget(button, 0, Qt::AlignHCenter);
    }
    auto *settingsNav = makeButton(QStringLiteral("⚙\uFE0E"), QStringLiteral("icon"), nav);
    settingsNav->setFixedSize(44, 44);
    settingsNav->setStyleSheet(QStringLiteral("font-size: 17px;"));
    connect(settingsNav, &QPushButton::clicked, this, &ViewWaveFirst::settingsRequested);
    navLayout->addWidget(settingsNav, 0, Qt::AlignHCenter);
    navLayout->addStretch(1);
    layout->addWidget(nav);

    auto *main = new QWidget(this);
    auto *mainLayout = new QVBoxLayout(main);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(12);

    auto *strip = new Panel(QString(), QString(), main);
    auto *stripRow = new QHBoxLayout();
    stripRow->setSpacing(10);
    auto *port = new QComboBox(strip);
    port->addItems({QStringLiteral("COM3 · 115200"), QStringLiteral("COM4 · 115200")});
    m_port = port;
    auto *protocol = new QComboBox(strip);
    protocol->addItems({QStringLiteral("JustFloat · 8ch · 1000Hz")});
    auto *autoReconnect = new QCheckBox(QStringLiteral("自动重连"), strip);
    autoReconnect->setChecked(true);
    stripRow->addWidget(port);
    stripRow->addWidget(protocol);
    stripRow->addWidget(autoReconnect);
    stripRow->addStretch(1);
    m_connect = makeConnectButton(strip);
    stripRow->addWidget(m_connect);
    strip->body()->addLayout(stripRow);
    mainLayout->addWidget(strip);

    auto *wavePanel = new Panel(QString(), QString(), main);
    auto *waveRow = new QHBoxLayout();
    waveRow->setSpacing(10);
    m_wave = new WaveCanvas(tokens, wavePanel);
    waveRow->addWidget(m_wave, 1);
    waveRow->addWidget(makeChannelList(tokens, wavePanel, 5));
    wavePanel->body()->addLayout(waveRow, 1);
    mainLayout->addWidget(wavePanel, 1);

    auto *drawer = makeReceivePanel(main, &m_log);
    drawer->setFixedHeight(170);
    mainLayout->addWidget(drawer);

    layout->addWidget(main, 1);

    connect(m_connect, &QPushButton::clicked, this, &ViewWaveFirst::connectToggleRequested);
    connect(m_port, &QComboBox::currentTextChanged, this, &ViewWaveFirst::portSelectionChanged);
}

void ViewWaveFirst::setTokens(const ThemeTokens *tokens)
{
    m_wave->setTokens(tokens);
}

void ViewWaveFirst::setConnectionState(const QString &text, bool connected)
{
    m_connect->setText(text);
    m_connect->setProperty("connected", connected);
}

} // namespace gui
