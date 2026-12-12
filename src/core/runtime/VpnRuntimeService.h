/**
 * @file VpnRuntimeService.h
 * @brief VPN 运行协调器
 *
 * 职责边界（单实例状态机在 VpnController，载荷解码在 StatusMonitor，
 * 心跳对账在 DaemonInstanceReconciler，心跳轮询在 HeartbeatPoller，
 * stopAll 收敛在 StopAllCoordinator，统计聚合在 InstanceStatsAggregator）：
 * - 配置启停入口与 controller 生命周期（本地表 / 外部临时表）
 * - 把心跳轮询结果接给对账器纠偏、把网络详情交给 StatusMonitor
 * - 当前查看实例的展示模型填充与统计/流量信号发布
 */
#pragma once

#include "config/ConfigRunState.h"
#include "core/runtime/DaemonInstanceReconciler.h"
#include "core/runtime/DaemonLogModel.h"
#include "core/runtime/HeartbeatPoller.h"
#include "core/runtime/NodeInfoModel.h"
#include "core/runtime/StopAllCoordinator.h"
#include "core/runtime/TrafficRateTracker.h"
#include "daemon_service/DaemonClient.h"
#include "core/runtime/VpnController.h"

#include <QObject>
#include <QVariantList>

class NetworkConfigRepository;
class StatusMonitor;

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
    /// 启动失败，error 为可直接展示给用户的原因
    void startFailed(const QString &instanceName, const QString &error);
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
    void onDaemonConnectionChanged(DaemonClient::ConnectionState state);

private:
    /// 用当前查看实例的缓存刷新两个展示模型
    void refreshModels();
    /// 填充展示模型并通知查看实例已变化
    void resetActiveInstance();

    /// 本地表优先、外部表兜底
    VpnController *findController(const QString &instanceName) const;
    /// 取表中已有 controller，没有则新建并接线（kind 只用于日志，如「本地」「外部」）
    VpnController *ensureController(const QString &instanceName,
                                    bineasytier::runtime::ControllerTable &table,
                                    const QString &kind);
    /// 从表中摘除并销毁 controller；外部表移除后通知列表
    void dropController(const QString &instanceName, bineasytier::runtime::ControllerTable &table);
    /// 连接 controller 的状态与失败信号到本服务
    void wireController(VpnController *ctrl);

    /// 把实例清单交给对账器，完成本地纠偏与外部表增删
    void syncStatesFromDaemon(const QJsonArray &instances);
    /// 统计与流量信号发布
    void publishInstanceStats(const QString &instanceName, const QVariantList &nodeInfos);
    void publishInstanceTraffic(const QString &instanceName, const QVariantList &nodeInfos);

    /// 表声明在前，对账器/停止协调器持其引用，必须后初始化
    bineasytier::runtime::ControllerTable m_localControllers;
    bineasytier::runtime::ControllerTable m_externalControllers;

    DaemonClient *m_client;
    DaemonApi *m_daemonApi;
    NetworkConfigRepository *m_repo;
    StatusMonitor *m_statusMonitor;

    NodeInfoModel *m_nodeInfoModel = nullptr;
    DaemonLogModel *m_daemonLogModel = nullptr;

    QString m_activeInstanceName;

    bineasytier::runtime::TrafficRateTracker m_traffic;

    /// 心跳轮询（定时器 + 两段异步链）
    bineasytier::runtime::HeartbeatPoller *m_heartbeatPoller = nullptr;
    /// stopAll 收敛编排（含安全超时定时器）
    bineasytier::runtime::StopAllCoordinator *m_stopAllCoordinator = nullptr;

    /// 心跳纠偏：两张表的引用在此声明位置之后绑定
    bineasytier::runtime::DaemonInstanceReconciler m_reconciler;
};
