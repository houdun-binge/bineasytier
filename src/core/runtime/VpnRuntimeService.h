/**
 * @file VpnRuntimeService.h
 * @brief VPN 运行协调器
 *
 * 跨实例的协调都汇聚在这里：
 * - 配置启停入口与 controller 生命周期（本地表 / 外部临时表）
 * - 心跳轮询 daemon，把状态机纠偏到 daemon 的事实
 * - stopAll 的收敛等待与安全超时
 * - 当前查看实例的展示模型填充
 *
 * 单实例状态机属于 VpnController，载荷解码属于 StatusMonitor，
 * 本类不重复这些逻辑，只做编排。
 */
#pragma once

#include "config/ConfigRunState.h"
#include "core/runtime/DaemonLogModel.h"
#include "core/runtime/NodeInfoModel.h"
#include "core/runtime/StopAllSession.h"
#include "core/runtime/TrafficRateTracker.h"
#include "daemon_service/DaemonClient.h"
#include "core/runtime/VpnController.h"

#include <QHash>
#include <QObject>
#include <QSet>
#include <QStringList>
#include <QTimer>
#include <QVariantList>

class DaemonApi;
class NetworkConfigRepository;
class StatusMonitor;
class QJsonArray;

/** @brief VPN 运行协调器 */
class VpnRuntimeService : public QObject {
    Q_OBJECT

    /// 运行状态页当前查看的实例
    Q_PROPERTY(QString activeInstanceName READ activeInstanceName
                   WRITE setActiveInstanceName NOTIFY activeInstanceNameChanged FINAL)
    Q_PROPERTY(NodeInfoModel *nodeInfoModel READ nodeInfoModel CONSTANT)
    Q_PROPERTY(DaemonLogModel *daemonLogModel READ daemonLogModel CONSTANT)

public:
    explicit VpnRuntimeService(DaemonClient *client,
                               DaemonApi *daemonApi,
                               NetworkConfigRepository *repo,
                               StatusMonitor *statusMonitor,
                               QObject *parent = nullptr);

    void startConfig(const QString &instanceName);
    void stopConfig(const QString &instanceName);
    /// 停止所有非 Unstarted 实例，收敛后发 allStopped
    void stopAll();

    /// 配置当前运行状态（ConfigRunState 整数值）
    int configState(const QString &instanceName) const;
    bool isRunning(const QString &instanceName) const;

    /// 导出当前查看实例的 daemon 事件日志
    Q_INVOKABLE bool exportLog(const QString &filePath);
    /// 运行状态页是否隐藏公共服务器节点
    void setHideServerNodes(bool value);

    QString activeInstanceName() const;
    void setActiveInstanceName(const QString &name);
    NodeInfoModel *nodeInfoModel() const;
    DaemonLogModel *daemonLogModel() const;

    QVariantList nodeInfosFor(const QString &instanceName) const;
    QVariantList logEntriesFor(const QString &instanceName) const;
    /// daemon 中存在但本地无配置的实例名
    QStringList externalInstances() const;

public slots:
    /// 配置被删除后清理对应 controller
    void cleanupController(const QString &instanceName);
    /// 配置创建/导入后同步本地 controller
    void ensureLocalController(const QString &instanceName);
    /// StatusMonitor 解析完成回调
    void onInstanceInfoParsed(const QString &instName,
                              const QVariantList &nodeInfos,
                              const QVariantList &logEntries);

signals:
    void configStateChanged(const QString &instanceName, ConfigRunState state);
    void stopFailed(const QString &instanceName, const QString &error);
    void allStopped(bool success);
    void activeInstanceNameChanged();
    void externalInstancesChanged(const QStringList &instanceNames);
    /// 本机虚拟 IP / 节点数 / 最快节点延迟（-1 表示无有效数据）
    void instanceStatsChanged(const QString &instanceName, const QString &ip,
                              int nodeCount, int latencyMs);
    /// 实时流量：速率为字节/秒，首次采样为 0
    void instanceTrafficChanged(const QString &instanceName, double rxRate, double txRate,
                                qint64 rxTotal, qint64 txTotal);

private slots:
    void onHeartbeat();
    void onDaemonConnectionChanged(DaemonClient::ConnectionState state);
    void onGotInstList(const QJsonObject &result);
    void onGotNetworkInfos(const QJsonObject &result);

    /// stopAll 追踪：某实例状态变化
    void onStopAllStateChanged(const QString &instanceName, VpnController::State state);
    /// stopAll 追踪：某实例停止失败
    void onStopAllStopFailed(const QString &instanceName);
    /// stopAll 安全超时
    void onStopAllTimeout();

private:
    /// controller 表：本地配置与 daemon 外部实例各一张，操作方式完全相同
    using ControllerTable = QHash<QString, VpnController *>;

    /// 用当前查看实例的缓存刷新两个展示模型
    void refreshModels();
    /// 填充展示模型并通知查看实例已变化
    void resetActiveInstance();

    /// 本地表优先、外部表兜底
    VpnController *findController(const QString &instanceName) const;
    /// 取表中已有 controller，没有则新建并接线（kind 只用于日志，如「本地」「外部」）
    VpnController *ensureController(const QString &instanceName, ControllerTable &table,
                                    const QString &kind);
    /// 从表中摘除并销毁 controller；外部表移除后通知列表
    void dropController(const QString &instanceName, ControllerTable &table);
    /// 连接 controller 的状态与失败信号到本服务
    void wireController(VpnController *ctrl);

    /// 检查 stopAll 是否收敛，是则停表并发 allStopped
    void tryFinishStopAll();

    /// 心跳响应中的实例名集合
    static QSet<QString> instanceNamesOf(const QJsonArray &instances);
    /// 把内部状态机对齐到 daemon 返回的实例列表
    void syncStatesFromDaemon(const QJsonArray &instances);
    /// 本地 controller 与 daemon 事实对齐
    void syncLocalStates(const QSet<QString> &daemonInstances);
    /// 移除已消失或已被本地接管的外部 controller
    void pruneExternalControllers(const QSet<QString> &daemonInstances);
    /// 为 daemon 中新出现的外部实例建立 controller
    void adoptNewExternalControllers(const QSet<QString> &daemonInstances);

    /// 从节点列表提取本机虚拟 IP 与最快延迟并发 instanceStatsChanged
    void publishInstanceStats(const QString &instanceName, const QVariantList &nodeInfos);
    /// 汇总节点流量做差分并发 instanceTrafficChanged
    void publishInstanceTraffic(const QString &instanceName, const QVariantList &nodeInfos);

    ControllerTable m_localControllers;
    ControllerTable m_externalControllers;

    DaemonClient *m_client;
    DaemonApi *m_daemonApi;
    NetworkConfigRepository *m_repo;
    StatusMonitor *m_statusMonitor;

    QTimer *m_heartbeatTimer;
    QTimer *m_stopAllTimer;

    NodeInfoModel *m_nodeInfoModel = nullptr;
    DaemonLogModel *m_daemonLogModel = nullptr;

    QString m_activeInstanceName;

    /// 上一轮心跳未结束时跳过本轮，避免请求堆积
    bool m_heartbeatInFlight = false;

    binet::runtime::StopAllSession m_stopAll;

    binet::runtime::TrafficRateTracker m_traffic;

    static constexpr int kHeartbeatIntervalMs = 3000;
    static constexpr int kStopAllTimeoutMs = 30000;
};
