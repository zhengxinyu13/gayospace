// gayospace-cli 入口（批次②：capture 主链接线；TS-SW §6 契约）。
//
// 退出码映射（R-105）：0 正常完成 / 2 参数错误 / 3 串口打不开或断开重连失败 /
// 4 脚本异常（script 引擎未实现，后续批次）/ 5 落盘失败 / 130 Ctrl+C（数据先落盘）。
//
// 单线程事件循环（第 32 轮评审拍板）：SerialChannel + PipelinePump + CaptureSession
// 全部住主线程，QTimer(10ms) 轮询 tick——不引入 SerialWorker/PipelineThread（它们是
// GUI 多线程模式的封装，CLI 无并发需求，直连反而少一层信号转发）。
// capture 走 QTimer + app.exec()；send 走 while(tick) + msleep 驱动（R-290 拍板 b，
// 见 runSend）——两路对泵注入面的要求正相反。
// parse_errors/frames_bad 不降退出码（R-105：垃圾流是数据质量问题）。

#include <iostream>

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QObject>
#include <QSerialPortInfo>
#include <QStringList>
#include <QThread>
#include <QTimer>

#include <atomic>

#include "applogic/PipelinePump.h"
#include "applogic/Version.h"
#include "cli/CaptureSession.h"
#include "cli/CaptureWriter.h"
#include "cli/CliOptions.h"
#include "cli/FormatOpenError.h"
#include "cli/PortLister.h"
#include "cli/SendCodec.h"
#include "cli/SendSession.h"
#include "gayospace_version.h"
#include "pipeline/SpscRingBuffer.h"
#include "platform/Interrupt.h"
#include "protocol/FireWaterParser.h"
#include "protocol/IProtocolParser.h"
#include "protocol/JustFloatParser.h"
#include "serial/QSerialTransport.h"
#include "serial/SerialChannel.h"

namespace {
// TS-SW §3.2：ring 默认 4 MB；§3.3：store 存储时长默认 600 s @1 kHz
constexpr std::size_t kRingCapacityBytes = 4U * 1024U * 1024U;
constexpr std::uint64_t kStoreCapacityFrames = 600000; // 600 s × 1 kHz

std::atomic<bool> g_interrupted { false };

void onInterruptSignal()
{
    // async-signal-safe：仅原子写（契约见 platform/Interrupt.h）
    g_interrupted.store(true, std::memory_order_relaxed);
}

std::unique_ptr<gayospace::protocol::IProtocolParser> makeParser(const gayospace::cli::CliOptions& opts)
{
    if (opts.protocol == QStringLiteral("firewater")) {
        return std::make_unique<gayospace::protocol::FireWaterParser>();
    }
    return std::make_unique<gayospace::protocol::JustFloatParser>(
        static_cast<std::uint8_t>(opts.channels));
}

int runCapture(QCoreApplication& app, const gayospace::cli::CliOptions& opts)
{
    // --protocol script：脚本引擎属后续批次（PR 说明），到这一步参数面已通过，显式拒绝
    if (opts.protocol == QStringLiteral("script")) {
        std::cerr << "capture --protocol script: engine not implemented yet (planned in a later batch)\n";
        return static_cast<int>(gayospace::cli::CliExitCode::ArgError);
    }

    gayospace::pipeline::SpscRingBuffer ring(kRingCapacityBytes);
    gayospace::applogic::PipelinePump pump(ring, makeParser(opts),
        static_cast<std::uint8_t>(opts.channels), kStoreCapacityFrames);

    gayospace::cli::CaptureMeta meta;
    meta.port = opts.port;
    meta.baud = opts.baud;
    meta.protocol = opts.protocol;
    meta.channels = opts.channels;
    meta.hasRate = opts.hasRate;
    meta.rateFs = opts.rateFs;
    gayospace::cli::CaptureWriter writer(meta, opts.outPath);

    QString err;
    if (!writer.begin(err)) {
        std::cerr << "capture: " << err.toStdString() << "\n";
        return static_cast<int>(gayospace::cli::CliExitCode::IoError);
    }

    // 串口会话（单线程直连；重连决策在 SerialChannel，错误只上报）
    gayospace::serial::QSerialTransport transport;
    gayospace::serial::SerialChannel channel(&transport);
    QObject::connect(&channel, &gayospace::serial::SerialChannel::bytesReceived,
        [&ring, hexEcho = opts.hexEcho](const QByteArray& data) {
            if (hexEcho) {
                std::cout << "rx " << data.toHex(' ').toStdString() << "\n";
            }
            ring.write(reinterpret_cast<const std::byte*>(data.constData()),
                static_cast<std::size_t>(data.size()));
        });

    // 初始打开失败 → 退出码 3（不自动重连，SerialChannel 契约）
    QString openError;
    gayospace::serial::SerialErrorKind openKind = gayospace::serial::SerialErrorKind::None;
    QObject::connect(&channel, &gayospace::serial::SerialChannel::openFailed,
        [&openError, &openKind](gayospace::serial::SerialErrorKind kind, const QString& message) {
            openKind = kind;
            openError = message;
        });

    // 运行期断开：自动重连排程（reconnectScheduled → 延时触发 fireReconnectTimer）
    QObject::connect(&channel, &gayospace::serial::SerialChannel::reconnectScheduled,
        [&channel](int, int delayMs) {
            QTimer::singleShot(delayMs, &channel, &gayospace::serial::SerialChannel::fireReconnectTimer);
        });

    // 重连耗尽（Failed 终态）→ 数据先落盘，退出码 3
    std::atomic<bool> serialFailed { false };
    QObject::connect(&channel, &gayospace::serial::SerialChannel::stateChanged,
        [&serialFailed](gayospace::serial::SerialChannelState state) {
            if (state == gayospace::serial::SerialChannelState::Failed) {
                serialFailed.store(true, std::memory_order_relaxed);
            }
        });

    channel.open(opts.toSerialParams());
    if (channel.state() != gayospace::serial::SerialChannelState::Connected) {
        // R-132：占用提示统一走 formatOpenError（与 send 共用同一实现，不各写一份）；
        // R-302：命令前缀由调用点拼（与同函数其余诊断行一致）
        std::cerr << "capture: "
                  << gayospace::cli::formatOpenError(opts.port, openKind, openError).toStdString()
                  << "\n";
        return static_cast<int>(gayospace::cli::CliExitCode::SerialError);
    }

    // Ctrl+C → 原子标志（async-signal-safe），tick 里转 requestStop；安装失败仅告警降级
    // （会话仍有 duration/samples 兜底退出路径）
    if (!gayospace::platform::installInterruptHandler(&onInterruptSignal)) {
        std::cerr << "capture: warning: Ctrl+C handler unavailable, use --duration to end session\n";
    }

    gayospace::cli::CaptureLimits limits;
    limits.hasDuration = opts.hasDuration;
    limits.durationMs = static_cast<qint64>(opts.durationSec * 1000.0);
    limits.hasSamples = opts.hasSamples;
    limits.samples = opts.samples;
    gayospace::cli::CaptureSession session(pump, writer, limits);

    QElapsedTimer elapsed;
    elapsed.start();

    int exitCode = static_cast<int>(gayospace::cli::CliExitCode::Ok);
    QString exitError;
    QTimer tickTimer;
    QObject::connect(&tickTimer, &QTimer::timeout, [&]() {
        if (g_interrupted.load(std::memory_order_relaxed)) {
            session.requestStop();
        }
        gayospace::cli::CliExitCode code = gayospace::cli::CliExitCode::Ok;
        QString tickErr;
        if (!session.tick(elapsed.elapsed(), code, tickErr)) {
            exitCode = static_cast<int>(code);
            exitError = tickErr;
            tickTimer.stop();
            QCoreApplication::quit(); // 静态槽，无需持有 app 引用
        }
    });
    tickTimer.start(10);

    app.exec();

    if (serialFailed.load(std::memory_order_relaxed) && exitCode == 0) {
        // 会话已把已收数据落盘（requestStop 语义）；退出码按 R-105 降为串口错误
        exitCode = static_cast<int>(gayospace::cli::CliExitCode::SerialError);
    }
    if (!exitError.isEmpty()) {
        std::cerr << "capture: " << exitError.toStdString() << "\n";
    }
    return exitCode;
}

} // namespace

// ---- send 主链接线（批次③④；契约依据：TS-SW §6.1 第 5 条驱动形状 + DoD ②）----
// 驱动形状（R-290 拍板 b）：不用 QTimer + app.exec()（事件循环常驻会令泵注入沦为
// 死代码），改为 while(tick) + msleep(5)，泵由 main 注入（PumpFn 无默认实参，R-290）。
int runSend(const gayospace::cli::CliOptions& opts)
{
    // ① 参数校验（--hex 词法）先于开端口（R-128）：任一错误退 2。行为判据见 DoD ①——
    //    占住端口 + --hex 坏值仍退 2 且无 cannot open port；FakeTransport open()==0 无载具（R-318）。
    const auto payload = gayospace::cli::encodeSendPayload(opts.data, opts.hex);
    if (!payload.ok()) {
        std::cerr << "gayospace-cli: " << payload.error.toStdString() << "\n";
        return static_cast<int>(gayospace::cli::CliExitCode::ArgError);
    }

    gayospace::serial::QSerialTransport transport;
    gayospace::serial::SerialChannel channel(&transport);
    // ② send 禁自动重连（R-143/R-159）：必须在 open() 之前，否则 DoD ③ 文案不可达
    channel.setAutoReconnect(false);

    QString openError;
    gayospace::serial::SerialErrorKind openKind = gayospace::serial::SerialErrorKind::None;
    QObject::connect(&channel, &gayospace::serial::SerialChannel::openFailed,
        [&openError, &openKind](gayospace::serial::SerialErrorKind kind, const QString& message) {
            openKind = kind;
            openError = message;
        });

    // ③ open 失败 → formatOpenError（R-132/R-301）+ "send: " 前缀（R-312：前缀归调用点）
    //    → 退 3；open 失败不得走到会话（R-299/D′ 组）
    channel.open(opts.toSerialParams());
    if (channel.state() != gayospace::serial::SerialChannelState::Connected) {
        std::cerr << "send: "
                  << gayospace::cli::formatOpenError(opts.port, openKind, openError).toStdString()
                  << "\n";
        return static_cast<int>(gayospace::cli::CliExitCode::SerialError);
    }

    // ⑦ Ctrl+C：SendSession 不看全局标志，驱动循环转 requestStop（R-286：不 close()）
    if (!gayospace::platform::installInterruptHandler(&onInterruptSignal)) {
        std::cerr << "send: warning: Ctrl+C handler unavailable, wait for rounds to finish\n";
    }

    // ④⑤ 驱动循环：判据在拍首（tick 内部），泵注入 processEvents(AllEvents, ≤50ms)
    // （R-175/R-297：maxtime 禁传 0）；msleep(5) 防 100% 占核
    gayospace::cli::SendSession session(channel, payload.bytes, opts.repeat, opts.intervalMs,
        [] { QCoreApplication::processEvents(QEventLoop::AllEvents, 50); });

    QElapsedTimer elapsed;
    elapsed.start();

    gayospace::cli::CliExitCode code = gayospace::cli::CliExitCode::Ok;
    QString err;
    while (true) {
        if (g_interrupted.load(std::memory_order_relaxed)) {
            session.requestStop(); // 幂等
        }
        if (!session.tick(elapsed.elapsed(), code, err)) {
            break;
        }
        QThread::msleep(5);
    }

    // ⑥ 退出分流：全轮 Settled → stdout summaryLine 退 0；3/130 → stderr errorText；
    //    退 2 不打 errorText（R-295：防御分支不带发送计数，裸文案归参数面）
    if (code == gayospace::cli::CliExitCode::Ok) {
        std::cout << session.summaryLine().toStdString() << "\n";
    } else if (code != gayospace::cli::CliExitCode::ArgError) {
        // R-332（2026-12-02）：errorText() 是两行（关键词 + "sent N of M rounds"），
        // 前缀必须逐行加——只在整串前拼一次会让第二行失去归属，
        // 与 TS:304"stderr 诊断行统一 `send: ` 前缀"不符（真机退 3 路径曾输出裸计数行）。
        const QString text = session.errorText();
        const QStringList lines = text.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        for (const QString& line : lines) {
            std::cerr << "send: " << line.toStdString() << "\n";
        }
    }
    return static_cast<int>(code);
}

int main(int argc, char* argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName("gayospace-cli");
    QCoreApplication::setApplicationVersion(QString::fromLatin1(gayospace::kVersion));

    const QStringList args = app.arguments().mid(1);
    if (args.contains(QStringLiteral("--version"))) {
        std::cout << "gayospace-cli " << gayospace::versionString().toStdString() << "\n";
        return 0;
    }

    QStringList errors;
    gayospace::cli::CliExitCode exit = gayospace::cli::CliExitCode::Ok;
    const auto opts = gayospace::cli::CliOptions::parse(args, errors, exit);
    if (!errors.isEmpty()) {
        for (const auto& e : errors) {
            std::cerr << "gayospace-cli: " << e.toStdString() << "\n";
        }
        return static_cast<int>(gayospace::cli::CliExitCode::ArgError);
    }

    switch (opts.command) {
    case gayospace::cli::CliCommand::ListPorts:
        // R-114：TS §6:257 契约要求 JSON 输出（供 Agent/脚本探测），TSV 已废
        std::cout << gayospace::cli::portsToJson(QSerialPortInfo::availablePorts()).toStdString()
                  << "\n";
        return 0;
    case gayospace::cli::CliCommand::Send:
        // 批次③④接线（R-102：契约内 --data/--hex/--repeat/--interval）
        return runSend(opts);
    case gayospace::cli::CliCommand::Capture:
        return runCapture(app, opts);
    }
    return static_cast<int>(gayospace::cli::CliExitCode::ArgError);
}
