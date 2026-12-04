/**
 * @file DangerousOperationService.h
 * @brief 设置页「危险操作」的编排服务。
 *
 * 两件事：
 * 1. 后端的安装/卸载（要提权，同步执行）；
 * 2. 清空全部数据（先停网络服务，再清库与设置，最后请求退出）。
 *
 * 直接注册给 QML 使用，不另设 ViewModel —— 它本身就是"按钮 + 状态"，
 * 再包一层只会多一次信号转发。
 */
#pragma once

#include "core/settings/SettingsStore.h"

#include <QObject>
#include <QString>

class FavoriteNodeRepository;
class LogRepository;
class NetworkConfigRepository;
class VpnRuntimeService;

class DangerousOperationService : public QObject {
    Q_OBJECT

    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged FINAL)
    Q_PROPERTY(bool daemonInstalled READ daemonInstalled NOTIFY daemonStatusChanged FINAL)
    Q_PROPERTY(bool daemonOperationEnabled READ daemonOperationEnabled NOTIFY daemonStatusChanged FINAL)

public:
    /**
     * @param settingsFilePath 为空时用默认路径；测试注入临时路径以免写穿真实配置
     */
    explicit DangerousOperationService(VpnRuntimeService *vpnRuntimeService,
                                       NetworkConfigRepository *configRepository,
                                       FavoriteNodeRepository *favoriteRepository,
                                       LogRepository *logRepository,
                                       const QString &settingsFilePath = QString(),
                                       QObject *parent = nullptr);

    bool busy() const;
    bool daemonInstalled() const;
    bool daemonOperationEnabled() const;

    /** @brief 重新检测后端状态并缓存（QML 绑定据此切换按钮文案）。 */
    Q_INVOKABLE void refreshDaemonStatus();

    /** @brief 按当前状态安装或卸载后端；同步阻塞，期间 busy 为 true。 */
    Q_INVOKABLE void performDaemonOperation();

    /** @brief 清空全部数据；异步，成功的最后一步是请求退出应用。 */
    Q_INVOKABLE void clearAllData();

signals:
    void busyChanged();
    void daemonStatusChanged();
    void operationFinished(bool success, const QString &message);
    void quitRequested();

private:
    void setBusy(bool busy);
    void onAllStopped(bool success);
    void performClear();

    VpnRuntimeService *m_vpnRuntimeService = nullptr;
    NetworkConfigRepository *m_configRepository = nullptr;
    FavoriteNodeRepository *m_favoriteRepository = nullptr;
    LogRepository *m_logRepository = nullptr;
    SettingsStore m_store;
    bool m_busy = false;
    bool m_daemonInstalled = false;
    bool m_daemonOperationEnabled = false;
};
