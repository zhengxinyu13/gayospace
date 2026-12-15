// 三版布局视图实现。
// This software was written by Grayson Zheng.

#include "ui/Views.h"

#include "ui/PortSelection.h"
#include "ui/WaveCanvas.h"
#include "ui/Widgets.h"

#include <QButtonGroup>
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
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStyle>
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

// 骨架期未接线的动作一律禁用：能点但没反应，比禁用更糟（R-363c）。
// 接 core 的对应步骤落地时，把这一行删掉就是"启用"。
void markUnwired(QWidget *widget, const QString &what)
{
    if (widget == nullptr) {
        return;
    }
    widget->setEnabled(false);
    widget->setToolTip(QStringLiteral("骨架期未接线：%1（接 core 后启用）").arg(what));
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

// 通道读数：骨架期没有任何真实采样，全部写 "—"（R-366）。
// 早期 CH0~CH3 写 1.10/1.11/1.12/1.13 —— 那是带两位小数的精确假数据，比状态栏占位符更像"正在采集"。
QWidget *makeChannelList(QWidget *parent, int rows)
{
    auto *wrap = new QWidget(parent);
    auto *layout = new QVBoxLayout(wrap);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(6);

    for (int i = 0; i < rows; ++i) {
        auto *row = new QWidget(wrap);
        // 行高钉死 + 末尾留白：C 版的通道列表在横向布局里会被拉伸，否则五行会被平均铺满整个高度。
        row->setFixedHeight(18);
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

        auto *value = new QLabel(QStringLiteral("—"), row);
        value->setObjectName(QStringLiteral("ChannelValue"));
        value->setStyleSheet(QStringLiteral("font-family: \"JetBrains Mono\", Consolas, monospace; font-size: 11px;"));
        rowLayout->addWidget(value);
        layout->addWidget(row);
    }
    layout->addStretch(1);
    return wrap;
}

QPushButton *makeConnectButton(QWidget *parent)
{
    auto *button = makeButton(QStringLiteral("● 未连接"), QStringLiteral("accent"), parent);
    button->setFixedHeight(32);
    button->setToolTip(QStringLiteral("骨架期占位：尚未接 core 的 SerialChannel（R-350）"));
    return button;
}

// 发送前预览条：内容跟输入框、Text/Hex 模式实时联动，明确标注"未接 core、不会真发"（R-350/R-357）。
QLabel *makeConfirmBar(QWidget *parent)
{
    auto *bar = new QLabel(parent);
    bar->setObjectName(QStringLiteral("ConfirmBar"));
    bar->setWordWrap(true);
    return bar;
}

QString payloadPreview(const QString &payload, bool hexMode)
{
    if (payload.trimmed().isEmpty()) {
        return QStringLiteral("⚠ 预览：（空）→ 0 字节 · 发送已禁用（未接 core）");
    }
    int bytes = 0;
    QString mode;
    if (hexMode) {
        // Hex：按空白分组的十六进制对，每对 = 1 字节（非法输入接 core 后由实时校验拦，R-363a）。
        bytes = payload.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts).size();
        mode = QStringLiteral("Hex");
    } else {
        // Text：按 UTF-8 编码后的真实字节数 —— 早期用"分词数"当字节数，默认 01 02 03 AA 报成 4 字节（实为 11）。
        bytes = payload.toUtf8().size();
        mode = QStringLiteral("Text · UTF-8");
    }
    // 发送按钮此刻是禁用态（markUnwired），文案不能再写"点发送"——点了没反应（R-383）。
    return QStringLiteral("⚠ 预览：%1 → %2 字节（%3）· 发送已禁用（未接 core）")
        .arg(payload, QString::number(bytes), mode);
}

// 把模型里的端口回填到下拉：信号屏蔽避免"回填"被当成用户操作再写回模型（R-365）。
void applyPortToCombo(QComboBox *combo, const QString &port)
{
    if (combo == nullptr) {
        return;
    }
    const QSignalBlocker blocker(combo);
    if (!port.isEmpty() && combo->findText(port) < 0) {
        combo->addItem(port);
    }
    combo->setCurrentText(port);
}

void bindSendPreview(QLineEdit *input, QWidget *modeSegmented, QLabel *bar)
{
    if (input == nullptr || bar == nullptr) {
        return;
    }
    auto update = [input, modeSegmented, bar]() {
        const QButtonGroup *group = gui::segmentGroup(modeSegmented);
        const bool hexMode = group != nullptr && group->checkedId() == 1;
        bar->setText(payloadPreview(input->text(), hexMode));
    };
    QObject::connect(input, &QLineEdit::textChanged, bar, update);
    if (QButtonGroup *group = gui::segmentGroup(modeSegmented); group != nullptr) {
        QObject::connect(group, &QButtonGroup::idClicked, bar, [update](int) { update(); });
    }
    update();
}

Panel *makeSerialPanel(QWidget *parent, QComboBox **portOut, QPushButton **connectOut)
{
    auto *panel = new Panel(QStringLiteral("串口连接"), QStringLiteral("F-01"), parent);
    auto *body = panel->body();

    auto *port = new QComboBox(panel);
    // 候选文案三版共用一份（R-364/R-365）：早期 A 写 "COM3 · USB-SERIAL CH340"、B 写 "COM3 · CH340"、
    // C 写 "COM3 · 115200"，切布局时状态栏文字会跟着跳。接 core 后换成 list-ports 结果，接口不动。
    port->addItems(gui::availablePortItems());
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
    markUnwired(edit, QStringLiteral("脚本编辑器"));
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
    for (const QString &label : {QStringLiteral("暂停"), QStringLiteral("清空"), QStringLiteral("保存日志")}) {
        auto *button = makeButton(label, QStringLiteral("ghost"), panel);
        markUnwired(button, QStringLiteral("接收区 %1").arg(label));
        panel->addHeaderWidget(button);
    }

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
    auto *modeSegmented = makeSegmented({QStringLiteral("Text"), QStringLiteral("Hex")}, 0, panel);
    toolbar->addWidget(modeSegmented);
    toolbar->addWidget(makePeriodCapsule(QStringLiteral("定时周期"), QStringLiteral("1000"), QStringLiteral("ms"), panel));
    auto *stopTimer = makeButton(QStringLiteral("■ 停止定时"), QStringLiteral("danger"), panel);
    markUnwired(stopTimer, QStringLiteral("定时发送"));
    toolbar->addWidget(stopTimer);
    toolbar->addStretch(1);
    auto *send = makeButton(QStringLiteral("发送"), QStringLiteral("accent"), panel);
    markUnwired(send, QStringLiteral("发送下发"));
    toolbar->addWidget(send);
    body->addLayout(toolbar);

    auto *input = new QLineEdit(QStringLiteral("01 02 03 AA"), panel);
    input->setObjectName(QStringLiteral("SendInput"));
    input->setMinimumHeight(38);
    body->addWidget(input);

    auto *confirm = makeConfirmBar(panel);
    bindSendPreview(input, modeSegmented, confirm);
    body->addWidget(confirm);

    auto *quick = new QHBoxLayout();
    quick->setSpacing(6);
    const QStringList quickItems = {QStringLiteral("读取温度"), QStringLiteral("启动 PID"),
                                    QStringLiteral("停止电机"), QStringLiteral("置零"),
                                    QStringLiteral("+ 固定到快捷按钮")};
    for (const QString &item : quickItems) {
        auto *button = makeButton(item, QStringLiteral("ghost"), panel);
        button->setFixedHeight(26);
        markUnwired(button, QStringLiteral("快捷发送"));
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
    // spike 条目在 TS-SW §5.1（§5.2 是选型对比），别指错章（R-371）。
    panel->setToolTip(QStringLiteral("骨架期 QPainter 占位；Qwt 待接（TS-SW §5.1 spike 未做）"));
    for (const QString &label : {QStringLiteral("暂停"), QStringLiteral("自适应")}) {
        auto *button = makeButton(label, QStringLiteral("ghost"), panel);
        markUnwired(button, QStringLiteral("波形 %1").arg(label));
        panel->addHeaderWidget(button);
    }

    auto *wave = new gui::WaveCanvas(tokens, panel);
    // 提示放 tooltip：A 版右栏只有 296px，塞进标题行会把标题挤断（首轮运行时截图确认）。
    wave->setToolTip(QStringLiteral("滚轮缩放 · 拖拽平移 · 双击回跟随"));
    panel->body()->addWidget(wave, 1);
    auto *channels = makeChannelList(panel, 5);
    panel->body()->addWidget(channels);

    if (waveOut != nullptr) {
        *waveOut = wave;
    }
    return panel;
}

} // namespace

namespace gui {

ViewClassic::ViewClassic(const ThemeTokens *tokens, PortSelection *ports, QWidget *parent)
    : QWidget(parent)
    , m_ports(ports)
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
    bindPortCombo(m_port);
}

void ViewClassic::bindPortCombo(QComboBox *combo)
{
    if (combo == nullptr) {
        return;
    }
    // 三份下拉只做渲染：值先按模型回填一次（R-364 的初始同步），以后双向同步、互相不打架。
    m_port = combo;
    applyPortToCombo(combo, m_ports != nullptr ? m_ports->port() : QString());
    connect(combo, &QComboBox::currentTextChanged, this, [this](const QString &text) {
        if (m_ports != nullptr) {
            m_ports->setPort(text);
        }
    });
    if (m_ports != nullptr) {
        connect(m_ports, &PortSelection::changed, this, [this, combo](const QString &port) {
            applyPortToCombo(combo, port);
        });
    }
}

void ViewClassic::setTokens(const ThemeTokens *tokens)
{
    m_wave->setTokens(tokens);
}

void ViewClassic::setConnectionState(const QString &text, bool connected)
{
    m_connect->setText(text);
    m_connect->setProperty("connected", connected);
    // 动态属性不会自动触发 QSS 重算：不 polish，`#AccentButton[connected="true"]` 永不命中（R-367）。
    m_connect->style()->unpolish(m_connect);
    m_connect->style()->polish(m_connect);
}

ViewWorkbench::ViewWorkbench(const ThemeTokens *tokens, PortSelection *ports, QWidget *parent)
    : QWidget(parent)
    , m_ports(ports)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(12);

    auto *top = new Panel(QStringLiteral("连接与协议"), QString(), this);
    auto *topRow = new QHBoxLayout();
    topRow->setSpacing(10);
    auto *port = new QComboBox(top);
    port->addItems(gui::availablePortItems());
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
    auto *stop = makeButton(QStringLiteral("■ 停止"), QStringLiteral("danger"), bottom);
    markUnwired(stop, QStringLiteral("定时发送"));
    bottomRow->addWidget(stop);
    auto *send = makeButton(QStringLiteral("发送"), QStringLiteral("accent"), bottom);
    markUnwired(send, QStringLiteral("发送下发"));
    bottomRow->addWidget(send);
    bottom->body()->addLayout(bottomRow);
    layout->addWidget(bottom);

    connect(m_connect, &QPushButton::clicked, this, &ViewWorkbench::connectToggleRequested);
    bindPortCombo(port);
}

void ViewWorkbench::bindPortCombo(QComboBox *combo)
{
    if (combo == nullptr) {
        return;
    }
    m_port = combo;
    applyPortToCombo(combo, m_ports != nullptr ? m_ports->port() : QString());
    connect(combo, &QComboBox::currentTextChanged, this, [this](const QString &text) {
        if (m_ports != nullptr) {
            m_ports->setPort(text);
        }
    });
    if (m_ports != nullptr) {
        connect(m_ports, &PortSelection::changed, this, [this, combo](const QString &port) {
            applyPortToCombo(combo, port);
        });
    }
}

void ViewWorkbench::setTokens(const ThemeTokens *tokens)
{
    m_wave->setTokens(tokens);
}

void ViewWorkbench::setConnectionState(const QString &text, bool connected)
{
    m_connect->setText(text);
    m_connect->setProperty("connected", connected);
    m_connect->style()->unpolish(m_connect);
    m_connect->style()->polish(m_connect);
}

ViewWaveFirst::ViewWaveFirst(const ThemeTokens *tokens, PortSelection *ports, QWidget *parent)
    : QWidget(parent)
    , m_ports(ports)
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
    port->addItems(gui::availablePortItems());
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
    waveRow->addWidget(makeChannelList(wavePanel, 5));
    wavePanel->body()->addLayout(waveRow, 1);
    mainLayout->addWidget(wavePanel, 1);

    auto *drawer = makeReceivePanel(main, &m_log);
    drawer->setFixedHeight(170);
    mainLayout->addWidget(drawer);

    layout->addWidget(main, 1);

    connect(m_connect, &QPushButton::clicked, this, &ViewWaveFirst::connectToggleRequested);
    bindPortCombo(port);
}

void ViewWaveFirst::bindPortCombo(QComboBox *combo)
{
    if (combo == nullptr) {
        return;
    }
    m_port = combo;
    applyPortToCombo(combo, m_ports != nullptr ? m_ports->port() : QString());
    connect(combo, &QComboBox::currentTextChanged, this, [this](const QString &text) {
        if (m_ports != nullptr) {
            m_ports->setPort(text);
        }
    });
    if (m_ports != nullptr) {
        connect(m_ports, &PortSelection::changed, this, [this, combo](const QString &port) {
            applyPortToCombo(combo, port);
        });
    }
}

void ViewWaveFirst::setTokens(const ThemeTokens *tokens)
{
    m_wave->setTokens(tokens);
}

void ViewWaveFirst::setConnectionState(const QString &text, bool connected)
{
    m_connect->setText(text);
    m_connect->setProperty("connected", connected);
    m_connect->style()->unpolish(m_connect);
    m_connect->style()->polish(m_connect);
}

} // namespace gui
