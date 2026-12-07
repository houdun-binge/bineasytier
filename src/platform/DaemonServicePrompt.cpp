/**
 * @file DaemonServicePrompt.cpp
 * @brief 平台相关的 daemon 服务提示文案（Windows 服务 / systemd unit 各一套）
 */
#include "platform/DaemonServicePrompt.h"

namespace bineasytier::platform {

QString describeServiceRequirement(DaemonRegisterHelper::RequiredAction action)
{
    if (action == DaemonRegisterHelper::RequiredAction::RegisterService) {
#if defined(Q_OS_WIN)
        return QStringLiteral("后端服务尚未注册。\n\n"
                              "BinEasyTier 需要将当前程序目录下的 bineasytier-daemon.exe 注册为 Windows 服务：\n%1\n\n"
                              "点击“是”后将通过 UAC 请求管理员权限，依次执行 bineasytier-daemon.exe --install 和 "
                              "bineasytier-daemon.exe --start。\n点击“否”将退出程序。")
            .arg(DaemonRegisterHelper::daemonBinaryPath());
#else
        return QStringLiteral("后端服务尚未注册。\n\n"
                              "BinEasyTier 需要将当前程序目录下的 bineasytier-daemon 注册为系统服务：\n%1\n\n"
                              "点击“是”后将通过 pkexec 请求管理员权限并注册、启动 bineasytier-daemon.service。\n"
                              "点击“否”将退出程序。")
            .arg(DaemonRegisterHelper::daemonBinaryPath());
#endif
    }

#if defined(Q_OS_WIN)
    return QStringLiteral("后端服务尚未运行。\n\n"
                          "检测到 bineasytier-daemon Windows 服务已注册，但 bineasytier-daemon 进程未运行。\n\n"
                          "点击“是”后将通过 UAC 请求管理员权限并执行 bineasytier-daemon.exe --start。\n"
                          "点击“否”将退出程序。");
#else
    return QStringLiteral("后端服务尚未运行。\n\n"
                          "检测到 bineasytier-daemon.service 已注册，但 bineasytier-daemon 进程未运行。\n\n"
                          "点击“是”后将通过 pkexec 请求管理员权限并启动 bineasytier-daemon.service。\n"
                          "点击“否”将退出程序。");
#endif
}

QString describeServiceEnsureFailure()
{
#if defined(Q_OS_WIN)
    return QStringLiteral("无法注册或启动 bineasytier-daemon Windows 服务，应用即将退出。");
#else
    return QStringLiteral("无法注册或启动 bineasytier-daemon.service，应用即将退出。");
#endif
}

QString describeMissingDaemonBinary(const QString &binaryPath)
{
    return QStringLiteral("未找到可执行的后端程序 bineasytier-daemon：\n%1\n\n应用无法连接后端，即将退出。")
        .arg(binaryPath);
}

}  // namespace bineasytier::platform
