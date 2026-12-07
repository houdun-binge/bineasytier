/**
 * @file DaemonServiceBootstrapper.cpp
 * @brief daemon 系统服务的一次性引导器实现
 */
#include "DaemonServiceBootstrapper.h"

#include "platform/DaemonRegisterHelper.h"
#include "platform/DaemonServicePrompt.h"
#include "platform/MessagePrompt.h"

namespace bineasytier::platform {

BootstrapOutcome DaemonServiceBootstrapper::ensureOnce(bool &attempted)
{
    if (attempted)
        return BootstrapOutcome::Ready;
    attempted = true;

    const auto action = DaemonRegisterHelper::requiredAction();
    if (action == DaemonRegisterHelper::RequiredAction::None
        || action == DaemonRegisterHelper::RequiredAction::UnsupportedPlatform)
        return BootstrapOutcome::Ready;

    // 后端程序不在位：说什么都无法继续，直接要求退出
    if (action == DaemonRegisterHelper::RequiredAction::DaemonBinaryMissing) {
        showCritical(QStringLiteral("后端程序缺失"),
                     describeMissingDaemonBinary(DaemonRegisterHelper::daemonBinaryPath()));
        return BootstrapOutcome::QuitRequired;
    }

    // 提示文案按平台区分（Windows 服务 / systemd unit），由平台层提供
    if (!askConfirm(QStringLiteral("需要后端服务"), describeServiceRequirement(action), true))
        return BootstrapOutcome::QuitRequired;

    const auto result = DaemonRegisterHelper::ensureDaemonService();
    const bool failed = result == DaemonRegisterHelper::EnsureResult::RegisterFailed
                        || result == DaemonRegisterHelper::EnsureResult::StartFailed;
    if (failed) {
        showCritical(QStringLiteral("后端服务启动失败"), describeServiceEnsureFailure());
        return BootstrapOutcome::QuitRequired;
    }
    return BootstrapOutcome::Ready;
}

} // namespace bineasytier::platform
