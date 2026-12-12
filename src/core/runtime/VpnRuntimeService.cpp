/**
 * @file VpnRuntimeService.cpp
 * @brief VPN 运行协调器实现
 */
#include "core/runtime/VpnRuntimeService.h"

#include "core/runtime/InstanceStatsAggregator.h"
#include "core/runtime/StatusMonitor.h"
#include "daemon_service/DaemonApi.h"
#include "log/LogBus.h"
#include "sqlite_repository/NetworkConfigRepository.h"

#include <QDateTime>
#include <QFile>
#include <QJsonObject>
#include <QTimer>
#include <QUrl>

namespace {

constexpr char kLogTag[] = "VpnRuntimeService";

/// 本类的日志通道与标签固定，调用点只关心消息本身
void logInfo(const QString &message)
{
    bineasytier::log::info(bineasytier::log::Channel::Runtime, message, kLogTag);
}

void logWarning(const QString &message)
{
    bineasytier::log::warning(bineasytier::log::Channel::Runtime, message, kLogTag);
}

} // namespace

VpnRuntimeService::VpnRuntimeService(DaemonClient *client,
                                     DaemonApi *daemonApi,
                                     NetworkConfigRepository *repo,
                                     StatusMonitor *statusMonitor,
                                     QObject *parent)
    : QObject(parent)
    , m_client(client)
    , m_daemonApi(daemonApi)
    , m_repo(repo)
    , m_statusMonitor(statusMonitor)
    , m_heartbeatPoller(new bineasytier::runtime::HeartbeatPoller(daemonApi, this))
    , m_stopAllCoordinator(new bineasytier::runtime::StopAllCoordinator(m_localControllers,
                                                                  m_externalControllers,
                                                                  this))
    , m_reconciler(m_localControllers,
                   m_externalControllers,
                   bineasytier::runtime::ReconcileHooks{
                       [this](const QString &name) {
                           return ensureController(name, m_externalControllers,
                                                   QStringLiteral("外部"));
                       },
                       [this](const QString &name) {
                           dropController(name, m_externalControllers);
                       },
                       [this](const QStringList &names) {
                           emit externalInstancesChanged(names);
                       }})
{
    m_nodeInfoModel = new NodeInfoModel(this);
    m_daemonLogModel = new DaemonLogModel(this);

    connect(m_heartbeatPoller, &bineasytier::runtime::HeartbeatPoller::instancesArrived,
            this, &VpnRuntimeService::syncStatesFromDaemon);
    connect(m_heartbeatPoller, &bineasytier::runtime::HeartbeatPoller::networkInfosArrived, this,
            [this](const QJsonObject &result) {
                // 解码与结构化交给 StatusMonitor，本类只等 instanceInfoParsed 回来
                m_statusMonitor->processNetworkInfos(result);
            });
    connect(m_heartbeatPoller, &bineasytier::runtime::HeartbeatPoller::pollFailed, this,
            [](const QString &stage) {
                logWarning(QStringLiteral("心跳轮询 %1 阶段失败").arg(stage));
            });
    connect(m_stopAllCoordinator, &bineasytier::runtime::StopAllCoordinator::finished,
            this, &VpnRuntimeService::allStopped);

    connect(m_client, &DaemonClient::connectionStateChanged,
            this, &VpnRuntimeService::onDaemonConnectionChanged);
    connect(m_statusMonitor, &StatusMonitor::instanceInfoParsed,
            this, &VpnRuntimeService::onInstanceInfoParsed);

    // 预建本地 controller：心跳纠偏时需要状态机已存在，否则会误判为「外部实例」
    const auto savedConfigs = m_repo->loadAll();
    for (const auto &config : savedConfigs)
        ensureController(config.instanceName(), m_localControllers, QStringLiteral("本地"));

    const bool connected = m_client->connectionState() == DaemonClient::ConnectionState::Connected;
    if (connected)
        m_heartbeatPoller->start();

    logInfo(QStringLiteral("VpnRuntimeService 初始化完成：预创建 controller=%1，daemon=%2")
                .arg(savedConfigs.size())
                .arg(connected ? QStringLiteral("已连接") : QStringLiteral("未连接")));

    refreshModels();
}

// ==================== 配置启停 ====================

void VpnRuntimeService::startConfig(const QString &instanceName)
{
    logInfo(QStringLiteral("收到启动请求：%1").arg(instanceName));

    auto *ctrl = ensureController(instanceName, m_localControllers, QStringLiteral("本地"));
    // 已在运行/启动中就直接忽略，避免重复下发 run_network_instance
    if (ctrl->state() == VpnController::State::Running
        || ctrl->state() == VpnController::State::Starting) {
        logWarning(QStringLiteral("启动忽略：%1 已在运行或启动中").arg(instanceName));
        return;
    }

    ctrl->start();
}

void VpnRuntimeService::stopConfig(const QString &instanceName)
{
    logInfo(QStringLiteral("收到停止请求：%1").arg(instanceName));

    auto *ctrl = findController(instanceName);
    if (!ctrl) {
        logInfo(QStringLiteral("停止忽略：%1 无对应的 controller").arg(instanceName));
        return;
    }

    if (ctrl->state() != VpnController::State::Running) {
        logWarning(QStringLiteral("停止忽略：%1 当前未在运行中").arg(instanceName));
        return;
    }

    ctrl->stop();
}

void VpnRuntimeService::stopAll()
{
    m_stopAllCoordinator->begin();
}

// ==================== 状态查询 ====================

int VpnRuntimeService::configState(const QString &instanceName) const
{
    auto *ctrl = findController(instanceName);
    if (!ctrl)
        return static_cast<int>(ConfigRunState::Stopped);
    return static_cast<int>(ctrl->runState());
}

bool VpnRuntimeService::isRunning(const QString &instanceName) const
{
    auto *ctrl = findController(instanceName);
    return ctrl && ctrl->state() == VpnController::State::Running;
}

// ==================== 日志导出 ====================

bool VpnRuntimeService::exportLog(const QString &filePath)
{
    auto *ctrl = findController(m_activeInstanceName);
    if (!ctrl || !ctrl->hasRunningStatus())
        return false;

    // QML 传进来的是 file:// URL，需要先转成本地路径
    QFile file(QUrl(filePath).toLocalFile());
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
        return false;

    const QString text = DaemonLogModel::formatEntries(ctrl->logEntries());
    file.write(text.toUtf8());
    return true;
}

// ==================== 展示模型 ====================

void VpnRuntimeService::setHideServerNodes(bool value)
{
    m_nodeInfoModel->setHideServerNodes(value);
}

QString VpnRuntimeService::activeInstanceName() const
{
    return m_activeInstanceName;
}

void VpnRuntimeService::setActiveInstanceName(const QString &name)
{
    if (m_activeInstanceName == name)
        return;
    m_activeInstanceName = name;
    refreshModels();
    emit activeInstanceNameChanged();
}

NodeInfoModel *VpnRuntimeService::nodeInfoModel() const
{
    return m_nodeInfoModel;
}

DaemonLogModel *VpnRuntimeService::daemonLogModel() const
{
    return m_daemonLogModel;
}

QVariantList VpnRuntimeService::nodeInfosFor(const QString &instanceName) const
{
    auto *ctrl = findController(instanceName);
    return ctrl ? ctrl->nodeInfos() : QVariantList();
}

QVariantList VpnRuntimeService::logEntriesFor(const QString &instanceName) const
{
    auto *ctrl = findController(instanceName);
    return ctrl ? ctrl->logEntries() : QVariantList();
}

QStringList VpnRuntimeService::externalInstances() const
{
    return m_externalControllers.keys();
}

void VpnRuntimeService::refreshModels()
{
    m_nodeInfoModel->setFromVariantList(nodeInfosFor(m_activeInstanceName));
    m_daemonLogModel->setFromVariantList(logEntriesFor(m_activeInstanceName));
}

void VpnRuntimeService::resetActiveInstance()
{
    m_activeInstanceName.clear();
    refreshModels();
    emit activeInstanceNameChanged();
}

// ==================== 解析结果回调 ====================

void VpnRuntimeService::onInstanceInfoParsed(const QString &instName,
                                            const QVariantList &nodeInfos,
                                            const QVariantList &logEntries)
{
    // 统计与流量先发：外部实例（没有本地 controller）也要能在列表上显示数据
    publishInstanceStats(instName, nodeInfos);
    publishInstanceTraffic(instName, nodeInfos);

    auto *ctrl = findController(instName);
    if (!ctrl)
        return;

    ctrl->setRunningStatus(nodeInfos, logEntries);

    // 只有当前查看的实例才需要刷新展示模型
    if (instName == m_activeInstanceName) {
        m_nodeInfoModel->setFromVariantList(ctrl->nodeInfos());
        m_daemonLogModel->setFromVariantList(ctrl->logEntries());
    }
}

void VpnRuntimeService::publishInstanceStats(const QString &instanceName,
                                             const QVariantList &nodeInfos)
{
    const bineasytier::runtime::InstanceStats stats =
        bineasytier::runtime::aggregateInstanceStats(nodeInfos);
    emit instanceStatsChanged(instanceName, stats.localIp, stats.nodeCount,
                              stats.fastestLatencyMs);
}

void VpnRuntimeService::publishInstanceTraffic(const QString &instanceName,
                                               const QVariantList &nodeInfos)
{
    const bineasytier::runtime::TrafficTotals totals =
        bineasytier::runtime::aggregateTrafficTotals(nodeInfos);
    const auto reading = m_traffic.sample(instanceName, totals.rxTotal, totals.txTotal,
                                          QDateTime::currentMSecsSinceEpoch());
    emit instanceTrafficChanged(instanceName, reading.rxRate, reading.txRate,
                                reading.rxTotal, reading.txTotal);
}

// ==================== daemon 连接管理 ====================

void VpnRuntimeService::onDaemonConnectionChanged(DaemonClient::ConnectionState state)
{
    if (state == DaemonClient::ConnectionState::Connected) {
        logInfo(QStringLiteral("daemon 已连接，启动心跳"));
        m_heartbeatPoller->start();
        return;
    }

    // Connecting 是重连途中的瞬态，不触发断连处理
    if (state == DaemonClient::ConnectionState::Connecting)
        return;

    logWarning(QStringLiteral("daemon 已断开，即将尝试重连"));

    m_heartbeatPoller->stop();

    // 延后一轮再判定：daemon 可能在同一个事件循环内重连，那样就不必重置状态
    QTimer::singleShot(0, this, [this]() {
        if (m_client->connectionState() == DaemonClient::ConnectionState::Connected)
            return;

        for (auto *ctrl : std::as_const(m_localControllers))
            ctrl->reset();

        // 外部实例的唯一信息来源是 daemon，断开后只能整体移除
        if (m_externalControllers.isEmpty())
            return;
        qDeleteAll(m_externalControllers);
        m_externalControllers.clear();
        emit externalInstancesChanged(QStringList{});
    });
}

// ==================== controller 生命周期 ====================

void VpnRuntimeService::cleanupController(const QString &instanceName)
{
    dropController(instanceName, m_localControllers);
}

void VpnRuntimeService::ensureLocalController(const QString &instanceName)
{
    // 本地配置接管同名外部实例：先摘掉外部身份
    if (m_externalControllers.contains(instanceName))
        dropController(instanceName, m_externalControllers);
    ensureController(instanceName, m_localControllers, QStringLiteral("本地"));
}

VpnController *VpnRuntimeService::findController(const QString &instanceName) const
{
    // value() 对缺失键返回 nullptr，正好就是「找不到」的语义
    if (auto *local = m_localControllers.value(instanceName))
        return local;
    return m_externalControllers.value(instanceName);
}

VpnController *VpnRuntimeService::ensureController(const QString &instanceName,
                                                   bineasytier::runtime::ControllerTable &table,
                                                   const QString &kind)
{
    const auto it = table.find(instanceName);
    if (it != table.end())
        return it.value();

    logInfo(QStringLiteral("新建%1 VpnController：%2").arg(kind, instanceName));

    auto *ctrl = new VpnController(instanceName, m_daemonApi, m_repo, this);
    wireController(ctrl);
    table.insert(instanceName, ctrl);
    return ctrl;
}

void VpnRuntimeService::dropController(const QString &instanceName,
                                       bineasytier::runtime::ControllerTable &table)
{
    const auto it = table.find(instanceName);
    if (it == table.end())
        return;

    if (it.value()->instanceName() == m_activeInstanceName)
        resetActiveInstance();

    delete it.value();
    table.erase(it);

    // 同步丢弃流量基线，避免同名配置重建后算出跨生命周期的速率
    m_traffic.forget(instanceName);

    // 外部实例列表是 QML 的直接数据源，只有它需要额外通知
    if (&table == &m_externalControllers)
        emit externalInstancesChanged(m_externalControllers.keys());
}

void VpnRuntimeService::wireController(VpnController *ctrl)
{
    connect(ctrl, &VpnController::stateChanged, this,
            [this](const QString &name, VpnController::State state) {
                if (auto *controller = findController(name))
                    emit configStateChanged(name, controller->runState());
                m_stopAllCoordinator->onStateChanged(name, state);
            });

    connect(ctrl, &VpnController::stopFailed, this,
            [this](const QString &name, const QString &error) {
                emit stopFailed(name, error);
                m_stopAllCoordinator->onStopFailed(name);
            });

    // 启动失败同样要冒泡到应用层，否则界面只会看到状态弹回「已停止」而不知原因
    connect(ctrl, &VpnController::startFailed, this, &VpnRuntimeService::startFailed);
}

// ==================== 心跳纠偏 ====================

void VpnRuntimeService::syncStatesFromDaemon(const QJsonArray &instances)
{
    m_reconciler.reconcile(bineasytier::runtime::DaemonInstanceReconciler::instanceNamesOf(instances));
}
