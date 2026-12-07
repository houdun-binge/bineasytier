/**
 * @file DangerousOperationService.cpp
 *
 * 与 allStopped 的连接放在构造函数里而不是每次 clearAllData：
 * 原来用 UniqueConnection 反复连接，虽然不会重复回调，但意图含糊；
 * 更关键的是清空失败后再次点击，连接语义会让人误以为"这次才算数"。
 *
 * 清库清单在 DataWiper、后端切换在 DaemonRegisterHelper::toggleService，
 * 本体只做 busy 状态、停机时序与结果广播。
 */
#include "core/settings/DangerousOperationService.h"

#include "core/runtime/VpnRuntimeService.h"
#include "core/settings/DataWiper.h"
#include "log/LogBus.h"
#include "platform/DaemonRegisterHelper.h"

namespace {

constexpr char kLogTag[] = "DangerousOperation";

void logInfo(const QString &message)
{
    bineasytier::log::info(bineasytier::log::Channel::Settings, message, kLogTag);
}

void logWarning(const QString &message)
{
    bineasytier::log::warning(bineasytier::log::Channel::Settings, message, kLogTag);
}

void logError(const QString &message)
{
    bineasytier::log::error(bineasytier::log::Channel::Settings, message, kLogTag);
}

} // namespace

DangerousOperationService::DangerousOperationService(VpnRuntimeService *vpnRuntimeService,
                                                     NetworkConfigRepository *configRepository,
                                                     FavoriteNodeRepository *favoriteRepository,
                                                     LogRepository *logRepository,
                                                     const QString &settingsFilePath,
                                                     QObject *parent)
    : QObject(parent)
    , m_vpnRuntimeService(vpnRuntimeService)
    , m_configRepository(configRepository)
    , m_favoriteRepository(favoriteRepository)
    , m_logRepository(logRepository)
    , m_store(settingsFilePath.isEmpty() ? SettingsStore::defaultFilePath() : settingsFilePath)
{
    if (m_vpnRuntimeService) {
        connect(m_vpnRuntimeService, &VpnRuntimeService::allStopped,
                this, &DangerousOperationService::onAllStopped);
    }
}

bool DangerousOperationService::busy() const
{
    return m_busy;
}

bool DangerousOperationService::daemonInstalled() const
{
    return m_daemonInstalled;
}

bool DangerousOperationService::daemonOperationEnabled() const
{
    return m_daemonOperationEnabled;
}

void DangerousOperationService::refreshDaemonStatus()
{
    // 平台检测要读文件、查服务，不能放在 QML 绑定里反复跑，故缓存结果
    const auto action = DaemonRegisterHelper::requiredAction();
    m_daemonInstalled = (action == DaemonRegisterHelper::RequiredAction::None);
    m_daemonOperationEnabled = (action != DaemonRegisterHelper::RequiredAction::DaemonBinaryMissing
                                && action != DaemonRegisterHelper::RequiredAction::UnsupportedPlatform);
    emit daemonStatusChanged();
}

void DangerousOperationService::performDaemonOperation()
{
    if (m_busy) {
        return;
    }
    setBusy(true);

    // 用操作前的状态决定文案：刷新状态后 daemonInstalled 可能已经翻转，
    // 那时再拼提示就会说出与用户预期相反的话
    const auto result = DaemonRegisterHelper::toggleService(daemonInstalled());

    refreshDaemonStatus();
    setBusy(false);
    emit operationFinished(result.success, result.failMessage);
}

void DangerousOperationService::clearAllData()
{
    if (m_busy) {
        return;
    }
    if (!m_vpnRuntimeService) {
        emit operationFinished(false, QStringLiteral("运行服务不可用，无法清空数据"));
        return;
    }

    logInfo(QStringLiteral("危险操作：请求清空全部数据"));
    setBusy(true);

    // 必须先让所有实例停下，否则文件被占用、库被写，清完也会被重新写回
    m_vpnRuntimeService->stopAll();
}

void DangerousOperationService::onAllStopped(bool success)
{
    if (!success) {
        logWarning(QStringLiteral("危险操作：停止网络服务失败，取消清空"));
        setBusy(false);
        emit operationFinished(false, QStringLiteral("停止网络服务失败，已取消清空，请稍后重试"));
        return;
    }
    performClear();
}

void DangerousOperationService::performClear()
{
    DataWiper wiper(m_configRepository, m_favoriteRepository, m_logRepository, &m_store);
    const QStringList failures = wiper.wipeAll();

    if (!failures.isEmpty()) {
        logError(QStringLiteral("危险操作：清空失败，未完成的项：%1")
                     .arg(failures.join(QStringLiteral("、"))));
        setBusy(false);
        emit operationFinished(false, QStringLiteral("清空数据失败，请检查存储权限后重试"));
        return;
    }

    logInfo(QStringLiteral("危险操作：全部数据已清空，请求退出应用"));
    setBusy(false);
    emit operationFinished(true, QString());
    emit quitRequested();
}

void DangerousOperationService::setBusy(bool busy)
{
    if (m_busy == busy) {
        return;
    }
    m_busy = busy;
    emit busyChanged();
}
