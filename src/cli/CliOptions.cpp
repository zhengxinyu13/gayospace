// CLI 参数模型实现（语义见头文件与 tests/cli/test_cli_options.cpp 用例注释）。
#include "cli/CliOptions.h"

#include <charconv>
#include <utility>

namespace gayospace::cli {

namespace {

// 数值解析（qint32 / int / qint64 / double 统一入口）：非数字 / 越界 → false
template <typename T>
bool toNumber(const QString& text, T& out)
{
    const auto u8 = text.toUtf8();
    const char* first = reinterpret_cast<const char*>(u8.constData());
    const char* last = first + u8.size();
    const auto [ptr, ec] = std::from_chars(first, last, out);
    return ec == std::errc{} && ptr == last; // 全串消费才合法（"12x" 拒绝）
}

void addError(QStringList& errors, const QString& message)
{
    errors.append(message);
}

// 消费 "--flag value"。value 缺失或以 "--" 开头时记错误并返回 false（R-141：
// 吞掉下一个 flag 会导致静默错发——如 --data --hex 把 flag 当数据；负数值如 -1
// 不受影响，仅拦双横线）。调用方不再重复报错。
bool takeValue(const QStringList& args, int& i, const QString& flag, QString& out, QStringList& errors)
{
    if (i + 1 >= args.size()) {
        addError(errors, QStringLiteral("option %1 requires a value").arg(flag));
        return false;
    }
    const QString value = args.at(++i);
    if (value.startsWith(QStringLiteral("--"))) {
        addError(errors, QStringLiteral("option %1 value must not start with --: %2").arg(flag, value));
        return false;
    }
    out = value;
    return true;
}

// "解析数值 + 约束校验" 组合：失败路径（缺值/非法值）已记错误，返回 false。
template <typename T, typename Pred>
bool parseNumber(const QStringList& args, int& i, const QString& flag, T& out,
    const Pred& valid, const QString& invalidMessage, QStringList& errors)
{
    QString value;
    if (!takeValue(args, i, flag, value, errors)) {
        return false;
    }
    if (!toNumber(value, out) || !valid(out)) {
        addError(errors, invalidMessage.arg(value));
        return false;
    }
    return true;
}

// 必选选项兜底检查
void requireNonEmpty(QStringList& errors, const QString& flag, const QString& value)
{
    if (value.isEmpty()) {
        addError(errors, QStringLiteral("missing required option %1").arg(flag));
    }
}

} // namespace

serial::SerialParams CliOptions::toSerialParams() const
{
    serial::SerialParams p;
    p.portName = port;
    p.baudRate = baud;
    return p;
}

CliOptions CliOptions::parse(const QStringList& args, QStringList& errors, CliExitCode& exitCode)
{
    exitCode = CliExitCode::Ok;
    CliOptions o;

    if (args.isEmpty()) {
        addError(errors, QStringLiteral("missing subcommand: capture | send | list-ports"));
        exitCode = CliExitCode::ArgError;
        return o;
    }

    const QString sub = args.first();
    if (sub == QStringLiteral("list-ports")) {
        if (args.size() > 1) {
            addError(errors, QStringLiteral("list-ports accepts no options"));
            exitCode = CliExitCode::ArgError;
        }
        o.command = CliCommand::ListPorts;
        return o;
    }
    if (sub != QStringLiteral("capture") && sub != QStringLiteral("send")) {
        addError(errors, QStringLiteral("unknown subcommand %1 (available: capture | send | list-ports)").arg(sub));
        exitCode = CliExitCode::ArgError;
        return o;
    }
    const bool isCapture = sub == QStringLiteral("capture");
    o.command = isCapture ? CliCommand::Capture : CliCommand::Send;

    for (int i = 1; i < args.size(); ++i) {
        const QString flag = args.at(i);
        QString value;

        if (flag == QStringLiteral("--port")) {
            if (takeValue(args, i, flag, value, errors)) {
                o.port = value;
            }
        } else if (flag == QStringLiteral("--baud")) {
            qint32 baud = 0;
            if (parseNumber(args, i, flag, baud, [](qint32 v) { return v > 0; },
                    QStringLiteral("--baud must be a positive integer: %1"), errors)) {
                o.baud = baud;
            }
        } else if (isCapture && flag == QStringLiteral("--protocol")) {
            if (takeValue(args, i, flag, value, errors)) {
                o.protocol = value;
            }
        } else if (isCapture && flag == QStringLiteral("--script")) {
            if (takeValue(args, i, flag, value, errors)) {
                o.scriptFile = value; // 文件存在性属 capture 运行期（批次②）
            }
        } else if (isCapture && flag == QStringLiteral("--channels")) {
            int ch = 0;
            if (parseNumber(args, i, flag, ch, [](int v) { return v >= 1 && v <= 32; }, // kMaxChannels
                    QStringLiteral("--channels must be 1~32: %1"), errors)) {
                o.channels = ch;
            }
        } else if (isCapture && flag == QStringLiteral("--rate")) {
            double fs = 0;
            if (parseNumber(args, i, flag, fs, [](double v) { return v > 0; },
                    QStringLiteral("--rate must be positive: %1"), errors)) {
                o.hasRate = true;
                o.rateFs = fs;
            }
        } else if (isCapture && flag == QStringLiteral("--duration")) {
            double sec = 0;
            if (parseNumber(args, i, flag, sec, [](double v) { return v > 0; },
                    QStringLiteral("--duration must be positive: %1"), errors)) {
                o.hasDuration = true;
                o.durationSec = sec;
            }
        } else if (isCapture && flag == QStringLiteral("--samples")) {
            qint64 n = 0;
            if (parseNumber(args, i, flag, n, [](qint64 v) { return v > 0; },
                    QStringLiteral("--samples must be a positive integer: %1"), errors)) {
                o.hasSamples = true;
                o.samples = n;
            }
        } else if (isCapture && flag == QStringLiteral("--out")) {
            if (takeValue(args, i, flag, value, errors)) {
                o.outPath = value;
            }
        } else if (isCapture && flag == QStringLiteral("--hex-echo")) {
            o.hexEcho = true;
        } else if (!isCapture && flag == QStringLiteral("--data")) {
            if (takeValue(args, i, flag, value, errors)) {
                o.data = value;
            }
        } else if (!isCapture && flag == QStringLiteral("--hex")) {
            o.hex = true;
        } else if (!isCapture && flag == QStringLiteral("--repeat")) {
            int n = 0;
            // R-129：上界 100000（TS §6.1 第 3 条，批次③收紧——批次① 谓词仅有下限）
            if (parseNumber(args, i, flag, n, [](int v) { return v >= 1 && v <= 100000; },
                    QStringLiteral("--repeat must be 1~100000: %1"), errors)) {
                o.repeat = n;
            }
        } else if (!isCapture && flag == QStringLiteral("--interval")) {
            qint64 ms = 0;
            // R-157：上界 86400000（24h 防呆——qint64 收、QTimer::setInterval(int) 用，
            // 无上界则窄化为负、定时器静默不启动；对照 --duration 3600s 先例）
            if (parseNumber(args, i, flag, ms, [](qint64 v) { return v >= 0 && v <= 86400000; },
                    QStringLiteral("--interval must be an integer in 0~86400000 (ms): %1"), errors)) {
                o.intervalMs = ms;
            }
        } else {
            addError(errors, QStringLiteral("unknown option %1").arg(flag));
        }
    }

    // ---- 共用校验（R-104：--port/--baud 属 SerialParams 校验面）----
    // R-109（第 30 轮评审）：--port 缺失只走 serial 校验面报错一次，
    // 不再 requireNonEmpty 重复报"缺少必选选项 --port"。
    const auto sp = o.toSerialParams();
    for (const QString& e : sp.validationErrors()) {
        addError(errors, e);
    }

    // ---- 子命令专属校验 ----
    if (isCapture) {
        requireNonEmpty(errors, QStringLiteral("--protocol"), o.protocol);
        if (!o.protocol.isEmpty() && o.protocol != QStringLiteral("justfloat")
            && o.protocol != QStringLiteral("firewater") && o.protocol != QStringLiteral("script")) {
            addError(errors, QStringLiteral("--protocol must be justfloat | firewater | script"));
        }
        requireNonEmpty(errors, QStringLiteral("--out"), o.outPath);
        if (o.channels < 1) {
            addError(errors, QStringLiteral("missing required option --channels (1~32)"));
        }
        if (!o.hasDuration && !o.hasSamples) {
            addError(errors, QStringLiteral("--duration and --samples: exactly one is required"));
        } else if (o.hasDuration && o.hasSamples) {
            addError(errors, QStringLiteral("--duration and --samples are mutually exclusive"));
        } else if (o.hasDuration) {
            if (o.durationSec <= 0) {
                addError(errors, QStringLiteral("--duration must be positive"));
            } else if (o.durationSec > 3600) {
                addError(errors, QStringLiteral("--duration is capped at 3600 seconds (TS 6)"));
            }
        } else if (o.samples <= 0) {
            addError(errors, QStringLiteral("--samples must be a positive integer"));
        }
    } else { // Send
        requireNonEmpty(errors, QStringLiteral("--data"), o.data);
    }

    if (!errors.isEmpty()) {
        exitCode = CliExitCode::ArgError;
    }
    return o;
}

} // namespace gayospace::cli
