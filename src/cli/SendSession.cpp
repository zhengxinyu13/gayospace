// SendSession 实现（批次③第二步；TS-SW §6.1 第 5 条 + :301 排程器结构）。
// 拍结构（R-237 骨架，顺序不可换）：判据 → 轮间入队 → drain → pump。
// 幂等（R-105 同义）：终结后重复 tick 原样返回终结结果，不篡改。
#include "cli/SendSession.h"

#include <utility>

#include <QtGlobal>

namespace gayospace::cli {

namespace {

// "sent N of M rounds"（R-221：退 3/130 时 stderr 必含；N = Settled 轮数）
QString sentLine(int settled, int repeat)
{
    return QStringLiteral("sent %1 of %2 rounds").arg(settled).arg(repeat);
}

} // namespace

SendSession::SendSession(serial::SerialChannel& channel, QByteArray payload, int repeat,
                         qint64 intervalMs, PumpFn pump)
    : channel_(channel), pump_(std::move(pump)), payload_(std::move(payload)),
      repeat_(qMax(1, repeat)), intervalMs_(qMax<qint64>(0, intervalMs))
{
}

void SendSession::requestStop() noexcept
{
    stopRequested_ = true;
}

qint64 SendSession::roundDeadlineMs(int payloadBytes) const
{
    // 每轮总量截止（R-215：唯一上限）：max(1000, 字节×10×1000×2/baud + 500) ms。
    // 8N1：每字节 10 bit；×2 = 必需 2 倍非裕度（第 52 轮定模型实验回填）。
    // 整数序：先乘后除防中间截断（1200 baud + 800 B → 13833 ms，F 组契约）。
    const qint64 baud = qMax<qint64>(1, channel_.params().baudRate);
    return qMax<qint64>(1000, static_cast<qint64>(payloadBytes) * 10 * 1000 * 2 / baud + 500);
}

void SendSession::finishFail(const QString& keyword, CliExitCode code)
{
    finished_ = true;
    exitCode_ = code;
    error_ = keyword + QLatin1Char('\n') + sentLine(roundsSettled_, repeat_);
}

void SendSession::finishInterrupted()
{
    finished_ = true;
    exitCode_ = CliExitCode::Interrupted;
    error_ = sentLine(roundsSettled_, repeat_);
}

void SendSession::finishOk()
{
    finished_ = true;
    exitCode_ = CliExitCode::Ok;
    summary_ = QStringLiteral("sent %1 bytes x%2").arg(payload_.size()).arg(repeat_);
}

bool SendSession::tick(qint64 nowMs, CliExitCode& exitCode, QString& error)
{
    if (!finished_) {
        // Ctrl+C：下一拍收尾（R-286：不 close()，进程即退由析构兜底）
        if (stopRequested_) {
            finishInterrupted();
        }

        // ① 判据在先（R-237 骨架；Settled 非终态 R-253 由 roundSettled 门内处理）
        if (!finished_ && roundActive_) {
            const auto rs = channel_.roundSettled();
            if (rs == serial::RoundState::Settled) {
                roundActive_ = false;
                ++roundsSettled_;
                if (roundsSettled_ >= repeat_) {
                    finishOk();
                } else {
                    // 间隔零点 = 观测拍（R-287）：本轮判 Settled 的这一拍
                    inInterval_ = true;
                    intervalStartMs_ = nowMs;
                }
            } else if (rs == serial::RoundState::WriteFailed) {
                finishFail(QStringLiteral("write failed"), CliExitCode::SerialError);
            } else if (rs == serial::RoundState::Disconnected) {
                finishFail(QStringLiteral("connection lost during send"),
                           CliExitCode::SerialError);
            } else if (nowMs - roundStartMs_ >= roundDeadline_) {
                // NotYet 且过截止：超时清场 = close()（R-261 选 a，m_closeCount == 1）
                channel_.close();
                roundActive_ = false;
                finishFail(QStringLiteral("drain timed out after %1 ms").arg(nowMs - roundStartMs_),
                           CliExitCode::SerialError);
            }
        }

        // ② 轮间入队：无活动轮且还有轮未发，间隔已满（或首轮/零间隔）即入队
        if (!finished_ && !roundActive_ && roundsWritten_ < repeat_
            && (!inInterval_ || nowMs - intervalStartMs_ >= intervalMs_)) {
            inInterval_ = false;
            switch (channel_.write(payload_)) {
            case serial::WriteResult::Accepted:
                ++roundsWritten_;
                roundActive_ = true;
                roundStartMs_ = nowMs;
                roundDeadline_ = roundDeadlineMs(payload_.size());
                break;
            case serial::WriteResult::RejectedEmpty:
                // 防御分支（不可达：SendCodec 校验期已拒空，R-128）。退 2 不走
                // finishFail——参数错误不属三关键词、不带发送计数（R-295；
                // ④ 接线注意：退 2 路径不要调 errorText()，参数文案归 CliOptions）
                finished_ = true;
                exitCode_ = CliExitCode::ArgError;
                error_ = QStringLiteral("empty payload");
                break;
            case serial::WriteResult::QueueFull:
                finishFail(QStringLiteral("send queue full"), CliExitCode::SerialError);
                break;
            case serial::WriteResult::WriteFailed:
                finishFail(QStringLiteral("write failed"), CliExitCode::SerialError);
                break;
            case serial::WriteResult::NotConnected:
                finishFail(QStringLiteral("connection lost during send"),
                           CliExitCode::SerialError);
                break;
            }
        }

        // ③④ 每拍收尾：活动轮未终结则排空；泵每拍一次（含终结拍——J 组泵计数 = 拍数）
        if (roundActive_ && !finished_) {
            static_cast<void>(channel_.drainOutbound()); // 返回值由 roundSettled() 判据消费
        }
        if (pump_) {
            pump_();
        }
        exitCode = exitCode_;
        error = error_;
    } else {
        // 幂等：终结后原样返回
        exitCode = exitCode_;
        error = error_;
    }
    return !finished_;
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

} // namespace gayospace::cli
