/**
 * @file VpnController.h
 * @brief 单个网络配置的生命周期状态机
 *
 * 一个 VpnController 对应一个 instance_name，负责把它从「未启动」推到「运行中」
 * 再退回「未启动」：
 * @code
 *   Unstarted --start()--> Starting --IPC ok--> Running
 *        ^                    |                    |
 *        |<----- IPC 失败 -----|                    |
 *        |                    stop()                |
 *        |<----- IPC ok ------- Stopping <----------+
 *        |<-- reset()（daemon 断线等异常）   
 * @endcode
 *
 * setState() 是公开的：心跳同步会直接用它把状态纠偏为 daemon 的事实，
 * 这条路径不校验转换合法性，调用方自负其责。
 */
#pragma once

#include "config/ConfigRunState.h"
#include "core/runtime/RunningStatusCache.h"

#include <QFuture>
#include <QJsonObject>
#include <QObject>
#include <QVariantList>

#include <functional>

class DaemonApi;
class NetworkConfigRepository;

/** @brief 单个网络配置的生命周期状态机 */
class VpnController : public QObject {
    Q_OBJECT

    Q_PROPERTY(State state READ state NOTIFY stateChanged FINAL)

public:
    /// 生命周期状态
    enum class State {
        Unstarted, ///< 未启动（初始状态，也是停止完成后的状态）
        Starting,  ///< 启动中，等 daemon 的 run_network_instance
        Running,   ///< 运行中
        Stopping,  ///< 停止中，等 daemon 的 delete_network_instance
    };
    Q_ENUM(State)

    /**
     * @param instanceName 配置实例名（唯一标识）
     * @param daemonApi    daemon 接口
     * @param repo         配置仓库，启动时读取 TOML
     * @param parent       父对象，通常为 VpnRuntimeService
     */
    VpnController(const QString &instanceName,
                  DaemonApi *daemonApi,
                  NetworkConfigRepository *repo,
                  QObject *parent = nullptr);

    /// 请求启动；仅在 Unstarted 状态生效
    void start();
    /// 请求停止；仅在 Running 状态生效
    void stop();
    /// 强制回到 Unstarted 并清空缓存（daemon 断线场景）
    void reset();

    /// 供心跳纠偏直接设置状态，不做转换合法性校验
    void setState(State state);

    State state() const;
    /// 映射为 QML 层使用的运行状态
    ConfigRunState runState() const;
    QString instanceName() const;

    /// 写入异步解析得到的节点与日志（日志按时间戳增量合并）
    void setRunningStatus(const QVariantList &nodeInfos, const QVariantList &logEntries);
    void clearRunningStatus();

    QVariantList nodeInfos() const;
    QVariantList logEntries() const;
    bool hasRunningStatus() const;

signals:
    void stateChanged(const QString &instanceName, VpnController::State state);
    /// 启动失败：daemon 拒绝或配置缺失。error 为可直接展示给用户的原因
    void startFailed(const QString &instanceName, const QString &error);
    void stopFailed(const QString &instanceName, const QString &error);

private:
    /// daemon 调用结果回调：ok 为 false 时 error 为失败原因
    using OutcomeHandler = std::function<void(bool ok, const QString &error)>;

    /// 异步等待一次 daemon 调用；回调只在本对象存活时触发
    void awaitCall(const QFuture<QJsonObject> &future, OutcomeHandler handler);

    /// 把本次启动使用的 TOML 快照插到运行日志顶部
    void recordStartupConfig(const QString &toml);

    QString m_instanceName;
    State m_state = State::Unstarted;
    DaemonApi *m_daemonApi;
    NetworkConfigRepository *m_repo;
    bineasytier::runtime::RunningStatusCache m_status;
};
