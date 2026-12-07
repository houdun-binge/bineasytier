/**
 * @file AutoStartHelper.cpp
 * @brief 开机自启动门面实现
 */
#include "platform/AutoStartHelper.h"

#include "log/LogBus.h"
#include "platform/AutoStartBackend.h"

namespace {

constexpr char kLogTag[] = "AutoStart";

/// 取后端；返回空表示当前平台不支持
std::unique_ptr<bineasytier::platform::AutoStartBackend> backend()
{
    return bineasytier::platform::createAutoStartBackend();
}

void logUnsupported()
{
    bineasytier::log::warning(bineasytier::log::Channel::Platform,
                        QStringLiteral("当前平台不支持开机自启动"),
                        kLogTag);
}

} // namespace

bool AutoStartHelper::setAutoStart(bool enabled)
{
    const auto target = backend();
    if (!target) {
        logUnsupported();
        return false;
    }

    const auto outcome = target->apply(enabled);
    const QString action = enabled ? QStringLiteral("设置") : QStringLiteral("取消");

    if (!outcome.ok) {
        bineasytier::log::warning(bineasytier::log::Channel::Platform,
                            QStringLiteral("开机自启动%1失败（%2：%3）：%4")
                                .arg(action, target->artifactKind(), target->artifactLocation(), outcome.detail),
                            kLogTag);
        return false;
    }

    bineasytier::log::info(bineasytier::log::Channel::Platform,
                     QStringLiteral("开机自启动%1成功（%2：%3）")
                         .arg(action, target->artifactKind(), target->artifactLocation()),
                     kLogTag);
    return true;
}

bool AutoStartHelper::isAutoStartEnabled()
{
    const auto target = backend();
    return target && target->isEnabled();
}

#if defined(Q_OS_LINUX)
void AutoStartHelper::setDesktopFilePathOverrideForTesting(const QString &path)
{
    bineasytier::platform::setAutostartEntryPathForTesting(path);
}
#endif
