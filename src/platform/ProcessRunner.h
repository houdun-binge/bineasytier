/**
 * @file ProcessRunner.h
 * @brief 子进程执行的统一封装
 *
 * 平台层需要调用外部命令（systemctl / pkexec / sc / pidof 等），此前每个
 * 调用点各自写一份 QProcess 等待与超时处理逻辑。本文件把这套共性收敛成
 * 一次调用即可拿到的结果快照，调用方只关心「是否成功」与「输出是什么」。
 */
#pragma once

#include <QString>
#include <QStringList>

namespace bineasytier::platform {

/// 一次子进程执行的完整结果，字段均为只读事实，不作为异常路径使用
struct ProcessOutcome {
    bool started = false;  ///< 进程是否成功创建（失败通常意味着命令不存在）
    bool finished = false; ///< 是否在超时前结束；忙等超时后进程会被强制结束
    int exitCode = -1;     ///< 退出码，仅在 finished 为真时有意义
    bool timedOut = false; ///< 是否因超时被强杀，用于区分「命令失败」与「命令卡住」
    QString output;        ///< stdout 与 stderr 合并后的文本，便于直接写日志

    /// 是否属于「正常起、正常结束、退出码为 0」的成功路径
    bool ok() const { return started && finished && exitCode == 0; }
};

/**
 * @brief 执行子进程并等待其结束
 * @param program 可执行文件路径或命令名，交由平台自行解析
 * @param arguments 参数列表，不做任何 shell 转义
 * @param timeoutMs 等待上限，超时后强制结束进程
 * @return 执行结果快照；任何失败情形都通过字段表达，不抛异常
 */
ProcessOutcome runProcess(const QString &program,
                          const QStringList &arguments,
                          int timeoutMs);

} // namespace bineasytier::platform
