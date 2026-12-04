/**
 * @file DangerousOperationService.cpp
 *
 * 与 allStopped 的连接放在构造函数里而不是每次 clearAllData：
 * 原来用 UniqueConnection 反复连接，虽然不会重复回调，但意图含糊；
 * 更关键的是清空失败后再次点击，连接语义会让人误以为"这次才算数"。
 */
#include "DangerousOperationService.h"

#include "core/runtime/VpnRuntimeService.h"
#include "log/LogBus.h"
#include "platform/AutoStartHelper.h"
#include "platform/DaemonRegisterHelper.h"
#include "sqlite_repository/FavoriteNodeRepository.h"
#include "sqlite_repository/LogRepository.h"
#include "sqlite_repository/NetworkConfigRepository.h"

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
    const bool wasInstalled = daemonInstalled();

    bool success = false;
    if (wasInstalled) {
        success = DaemonRegisterHelper::uninstallDaemonService();
    } else {
        const auto result = DaemonRegisterHelper::ensureDaemonService();
        success = (result == DaemonRegisterHelper::EnsureResult::AlreadyRunning
                   || result == DaemonRegisterHelper::EnsureResult::RegisteredAndStartRequested
                   || result == DaemonRegisterHelper::EnsureResult::StartRequested);
    }

    const QString failMessage =
        success ? QString()
                : (wasInstalled ? QStringLiteral("停止并卸载后端服务失败，请检查管理员权限后重试")
                                : QStringLiteral("安装或启动后端服务失败，请检查管理员权限后重试"));

    refreshDaemonStatus();
    setBusy(false);
    emit operationFinished(success, failMessage);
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

    binet::log::info(binet::log::Channel::Settings,
                     QStringLiteral("危险操作：请求清空全部数据"),
                     QStringLiteral("DangerousOperation"));
    setBusy(true);

    // 必须先让所有实例停下，否则文件被占用、库被写，清完也会被重新写回
    m_vpnRuntimeService->stopAll();
}

void DangerousOperationService::onAllStopped(bool success)
{
    if (!success) {
        binet::log::warning(binet::log::Channel::Settings,
                            QStringLiteral("危险操作：停止网络服务失败，取消清空"),
                            QStringLiteral("DangerousOperation"));
        setBusy(false);
        emit operationFinished(false, QStringLiteral("停止网络服务失败，已取消清空，请稍后重试"));
        return;
    }
    performClear();
}

void DangerousOperationService::performClear()
{
    // 逐个记录失败项，让日志能直接指出是库写不了还是文件权限不够
    QStringList failures;
    const auto check = [&failures](bool ok, const QString &what) {
        if (!ok) {
            failures << what;
        }
    };

    check(m_configRepository && m_configRepository->clearAll(), QStringLiteral("配置表"));
    check(m_favoriteRepository && m_favoriteRepository->clear(), QStringLiteral("收藏表"));
    check(m_logRepository && m_logRepository->clearAll(), QStringLiteral("日志表"));
    check(m_store.save(SettingsStore::Settings{}), QStringLiteral("设置文件"));
    // 数据清空后不该留下自启动项，否则下次开机还会拉起一个空配置的应用
    check(AutoStartHelper::setAutoStart(false), QStringLiteral("开机自启动"));

    if (!failures.isEmpty()) {
        binet::log::error(binet::log::Channel::Settings,
                          QStringLiteral("危险操作：清空失败，未完成的项：%1").arg(failures.join(QStringLiteral("、"))),
                          QStringLiteral("DangerousOperation"));
        setBusy(false);
        emit operationFinished(false, QStringLiteral("清空数据失败，请检查存储权限后重试"));
        return;
    }

    binet::log::info(binet::log::Channel::Settings,
                     QStringLiteral("危险操作：全部数据已清空，请求退出应用"),
                     QStringLiteral("DangerousOperation"));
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
