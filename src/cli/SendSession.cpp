// SendSession 实现（绿笔占位：本笔为红笔测试的可编译占位，全部零行为——
// 下一笔按 TS-SW §6.1 第 5 条契约落正文）。
#include "cli/SendSession.h"

namespace gayospace::cli {

SendSession::SendSession(serial::SerialChannel& channel, QByteArray payload, int repeat,
                         qint64 intervalMs, PumpFn pump)
    : channel_(channel), pump_(std::move(pump)), payload_(std::move(payload)),
      repeat_(repeat), intervalMs_(intervalMs)
{
}

void SendSession::requestStop() noexcept
{
    stopRequested_ = true;
}

bool SendSession::tick(qint64 nowMs, CliExitCode& exitCode, QString& error)
{
    Q_UNUSED(nowMs);
    exitCode = CliExitCode::Ok;
    error.clear();
    return true; // 占位：永不终结，红笔测试全部落红
}

bool SendSession::finished() const noexcept
{
    return finished_;
}

int SendSession::roundsSettled() const noexcept
{
    return roundsSettled_;
}

QString SendSession::summaryLine() const
{
    return summary_;
}

QString SendSession::errorText() const
{
    return error_;
}

void SendSession::finishFail(qint64 nowMs, const QString& keyword, CliExitCode code)
{
    Q_UNUSED(nowMs);
    Q_UNUSED(keyword);
    Q_UNUSED(code);
}

void SendSession::finishInterrupted() {}

void SendSession::finishOk() {}

qint64 SendSession::roundDeadlineMs(int payloadBytes) const
{
    Q_UNUSED(payloadBytes);
    return 0;
}

} // namespace gayospace::cli
