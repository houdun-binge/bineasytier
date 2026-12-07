/**
 * @file ProcessRunner.cpp
 * @brief 子进程执行的统一封装实现
 */
#include "platform/ProcessRunner.h"

#include <QProcess>

namespace bineasytier::platform {

ProcessOutcome runProcess(const QString &program,
                          const QStringList &arguments,
                          int timeoutMs)
{
    ProcessOutcome outcome;

    QProcess process;
    // 子进程的输出统一由本函数读取，禁止继承父进程的输入通道，
    // 避免 systemctl / pkexec 之类命令因为等待终端输入而永久阻塞。
    process.setProcessChannelMode(QProcess::MergedChannels);
    process.start(program, arguments);

    if (!process.waitForStarted(timeoutMs))
        return outcome; // started 保持 false，调用方可据此区分「命令不可用」

    outcome.started = true;

    if (!process.waitForFinished(timeoutMs)) {
        // 超时：强杀后不再等待业务结果，但把已经产生的输出带回去便于排障。
        outcome.timedOut = true;
        process.kill();
        process.waitForFinished();
        outcome.output = QString::fromLocal8Bit(process.readAll());
        return outcome;
    }

    outcome.finished = true;
    outcome.exitCode = (process.exitStatus() == QProcess::NormalExit) ? process.exitCode() : -1;
    outcome.output = QString::fromLocal8Bit(process.readAll());
    return outcome;
}

} // namespace bineasytier::platform
