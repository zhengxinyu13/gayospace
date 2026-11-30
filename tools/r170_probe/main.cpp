// R-170 回环手测探针（独立工具，不进主构建；R-232：已在库 tools/r170_probe/，勿再标"不入库"）
// 用法: loopback_probe <COM口> <波特率> [载荷字节=256] [report-at 毫秒 ...]
// 目标: 回环校验、Σ bytesWritten == payload、bytesWritten 回调次数、write→排空耗时
// 计时基准（R-227）: firstCb/drain 均相对 port.write() 返回时刻（tWriteUs1）；
//   write 调用本身耗时单列 writeCallUs（首跑可达 ms 级，混入基准会让 tail 反推差一个 USB 包）
#include <QCoreApplication>
#include <QSerialPort>
#include <QElapsedTimer>
#include <QTimer>
#include <QList>
#include <cstdio>

int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);
    const QString portName = app.arguments().value(1, QStringLiteral("COM3"));
    const qint64 baud = app.arguments().value(2, QStringLiteral("115200")).toLongLong();
    const int payloadSize = app.arguments().value(3, QStringLiteral("256")).toInt();
    QList<qint64> reportAt; // R-228：到点打 PROGRESS 行，让"确认块下界"这类数据可复现
    qint64 timeoutMs = 20000; // R-244：默认 20s；大载荷排空（如 1MB@9600 ≈1090s）需显式放宽
    for (int i = 4; i < app.arguments().size(); ++i) {
        const QString a = app.arguments().at(i);
        // R-258：先判 "--" 前缀再分流——裸 "--timeout"（无 =）落进 reportAt 会
        // toLongLong()==0 立刻打 PROGRESS t=0（--report-at 前缀 bug 换参数名复发）
        if (a.startsWith(QStringLiteral("--"))) {
            if (a.startsWith(QStringLiteral("--timeout="))) {
                timeoutMs = a.mid(10).toLongLong();
            } else if (a != QStringLiteral("--report-at")) { // 前缀 token 仅作可读性
                std::fprintf(stderr, "unknown option: %s\n", qUtf8Printable(a));
                return 2;
            }
        } else {
            reportAt.append(a.toLongLong());
        }
    }

    // R-269：timeout 参数闭环防护——空值/负数会被 toLongLong() 折成 0/负，
    // 立即超时出假数据；< 1 一律退 2
    if (timeoutMs < 1) {
        std::fprintf(stderr, "invalid --timeout value (must be >= 1)\n");
        return 2;
    }

    QByteArray payload;
    for (int i = 0; i < payloadSize; ++i)
        payload.append(static_cast<char>(i % 256));

    QSerialPort port;
    port.setPortName(portName);
    port.setBaudRate(static_cast<qint32>(baud));
    port.setDataBits(QSerialPort::Data8);
    port.setParity(QSerialPort::NoParity);
    port.setStopBits(QSerialPort::OneStop);
    port.setFlowControl(QSerialPort::NoFlowControl);

    if (!port.open(QIODevice::ReadWrite)) {
        std::fprintf(stderr, "OPEN_FAIL: %s\n", port.errorString().toUtf8().constData());
        return 2;
    }
    port.clear();

    QElapsedTimer total;
    total.start();

    const qint64 tWriteUs0 = total.nsecsElapsed() / 1000;
    const qint64 accepted = port.write(payload);
    const qint64 tWriteUs1 = total.nsecsElapsed() / 1000; // 计时基准（R-227）
    // R-231：部分接受必须当场暴露——吞成 TIMEOUT 会让"部分写不可达"失去反证能力
    if (accepted < payload.size()) {
        std::printf("PARTIAL accepted=%lld/%d\n", accepted, static_cast<int>(payload.size()));
    }

    qint64 sumWritten = 0;
    int cbCount = 0;
    qint64 drainUs = -1;
    qint64 firstCbUs = -1;

    QByteArray rx;
    bool verified = false;

    QObject::connect(&port, &QSerialPort::bytesWritten, [&](qint64 n) {
        sumWritten += n;
        ++cbCount;
        if (firstCbUs < 0) firstCbUs = total.nsecsElapsed() / 1000 - tWriteUs1;
        if (sumWritten >= payload.size() && drainUs < 0)
            drainUs = total.nsecsElapsed() / 1000 - tWriteUs1;
    });

    for (const qint64 ms : reportAt) {
        QTimer::singleShot(ms, [ms, &cbCount, &sumWritten, &firstCbUs, &drainUs, &rx]() {
            std::printf("PROGRESS t=%lldms cbCount=%d sumWritten=%lld firstCbUs=%lld "
                        "drainUs=%lld rxBytes=%lld\n",
                        ms, cbCount, sumWritten, firstCbUs, drainUs,
                        static_cast<long long>(rx.size()));
        });
    }

    QObject::connect(&port, &QSerialPort::readyRead, [&]() {
        rx.append(port.readAll());
        if (rx.size() >= payload.size() && !verified) {
            verified = true;
            const bool match = rx.left(payload.size()) == payload;
            std::printf("RESULT port=%s baud=%lld accepted=%lld sumWritten=%lld cbCount=%d "
                        "writeCallUs=%lld firstCbUs=%lld drainUs=%lld "
                        "echoMatch=%s totalUs=%lld\n",
                        portName.toUtf8().constData(), baud, accepted, sumWritten, cbCount,
                        tWriteUs1 - tWriteUs0, firstCbUs, drainUs,
                        match ? "YES" : "NO", total.nsecsElapsed() / 1000);
            app.quit();
        }
    });

    QObject::connect(&port, &QSerialPort::errorOccurred, [&](QSerialPort::SerialPortError e) {
        if (e != QSerialPort::NoError && e != QSerialPort::TimeoutError) {
            std::fprintf(stderr, "PORT_ERROR: %d %s\n", static_cast<int>(e),
                         port.errorString().toUtf8().constData());
        }
    });

    QTimer::singleShot(timeoutMs, [&]() {
        std::printf("TIMEOUT port=%s baud=%lld accepted=%lld sumWritten=%lld cbCount=%d "
                    "drainUs=%lld rxBytes=%lld\n",
                    portName.toUtf8().constData(), baud, accepted, sumWritten, cbCount,
                    drainUs, static_cast<long long>(rx.size()));
        app.exit(3);
    });

    return app.exec();
}
