// R-170 回环手测探针（独立工具，不入库）
// 用法: loopback_probe <COM口> <波特率>
// 目标: 256B 回环、Σ bytesWritten == payload、bytesWritten 回调次数、write→排空耗时
#include <QCoreApplication>
#include <QSerialPort>
#include <QElapsedTimer>
#include <QTimer>
#include <cstdio>

int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);
    const QString portName = app.arguments().value(1, QStringLiteral("COM3"));
    const qint64 baud = app.arguments().value(2, QStringLiteral("115200")).toLongLong();
    const int payloadSize = app.arguments().value(3, QStringLiteral("256")).toInt();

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

    const qint64 tWriteUs0 = total.nsecsElapsed() / 1000; // us
    const qint64 accepted = port.write(payload);
    const qint64 tWriteUs1 = total.nsecsElapsed() / 1000;

    qint64 sumWritten = 0;
    int cbCount = 0;
    qint64 drainUs = -1;
    qint64 firstCbUs = -1;

    QByteArray rx;
    bool verified = false;

    QObject::connect(&port, &QSerialPort::bytesWritten, [&](qint64 n) {
        sumWritten += n;
        ++cbCount;
        if (firstCbUs < 0) firstCbUs = total.nsecsElapsed() / 1000 - tWriteUs0;
        if (sumWritten >= payload.size() && drainUs < 0)
            drainUs = total.nsecsElapsed() / 1000 - tWriteUs0;
    });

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

    QTimer::singleShot(20000, [&]() {
        std::printf("TIMEOUT port=%s baud=%lld accepted=%lld sumWritten=%lld cbCount=%d "
                    "drainUs=%lld rxBytes=%lld\n",
                    portName.toUtf8().constData(), baud, accepted, sumWritten, cbCount,
                    drainUs, static_cast<long long>(rx.size()));
        app.exit(3);
    });

    return app.exec();
}
