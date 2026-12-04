/**
 * @file VpnRuntimeService.cpp
 * @brief VPN 运行协调器实现
 */
#include "core/runtime/VpnRuntimeService.h"

#include "core/runtime/StatusMonitor.h"
#include "daemon_service/DaemonApi.h"
#include "log/LogBus.h"
#include "sqlite_repository/NetworkConfigRepository.h"

#include <QDateTime>
#include <QFile>
#include <QFutureWatcher>
#include <QJsonArray>
#include <QJsonObject>
#include <QUrl>

#include <utility>

namespace {

constexpr char kLogTag[] = "VpnRuntimeService";
constexpr char kFieldInstances[] = "instances";
constexpr char kFieldKey[] = "key";

// 节点条目字段名，与 InstanceInfoDecoder 的输出约定一致
constexpr char kFieldIsLocalNode[] = "isLocalNode";
constexpr char kFieldVirtualIp[] = "virtualIp";
constexpr char kFieldLatencyMs[] = "latencyMs";
constexpr char kFieldRxBytes[] = "rxBytes";
constexpr char kFieldTxBytes[] = "txBytes";

constexpr char kFieldTimestamp[] = "timestamp";
constexpr char kFieldMessage[] = "message";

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
    , m_heartbeatTimer(new QTimer(this))
    , m_stopAllTimer(new QTimer(this))
{
    m_nodeInfoModel = new NodeInfoModel(this);
    m_daemonLogModel = new DaemonLogModel(this);

    m_heartbeatTimer->setInterval(kHeartbeatIntervalMs);
    connect(m_heartbeatTimer, &QTimer::timeout, this, &VpnRuntimeService::onHeartbeat);

    m_stopAllTimer->setSingleShot(true);
    m_stopAllTimer->setInterval(kStopAllTimeoutMs);
    connect(m_stopAllTimer, &QTimer::timeout, this, &VpnRuntimeService::onStopAllTimeout);

    connect(m_client, &DaemonClient::connectionStateChanged,
            this, &VpnRuntimeService::onDaemonConnectionChanged);
    connect(m_statusMonitor, &StatusMonitor::instanceInfoParsed,
            this, &VpnRuntimeService::onInstanceInfoParsed);

    // 预建本地 controller：心跳纠偏时需要状态机已存在，否则会误判为「外部实例」
    const auto savedConfigs = m_repo->loadAll();
    for (const auto &config : savedConfigs)
        getOrCreateLocal(config.instanceName());

    const bool connected = m_client->connectionState() == DaemonClient::ConnectionState::Connected;
    if (connected)
        m_heartbeatTimer->start();

    binet::log::info(binet::log::Channel::Runtime,
                     QStringLiteral("VpnRuntimeService 初始化完成：心跳间隔=%1ms，预创建 controller=%2，daemon=%3")
                         .arg(kHeartbeatIntervalMs)
                         .arg(savedConfigs.size())
                         .arg(connected ? QStringLiteral("已连接") : QStringLiteral("未连接")),
                     kLogTag);

    refreshModels();
}

// ==================== 配置启停 ====================

void VpnRuntimeService::startConfig(const QString &instanceName)
{
    binet::log::info(binet::log::Channel::Runtime,
                     QStringLiteral("收到启动请求：%1").arg(instanceName),
                     kLogTag);

    auto *ctrl = getOrCreateLocal(instanceName);
    // 已在运行/启动中就直接忽略，避免重复下发 run_network_instance
    if (ctrl->state() == VpnController::State::Running
        || ctrl->state() == VpnController::State::Starting) {
        binet::log::warning(binet::log::Channel::Runtime,
                            QStringLiteral("启动忽略：%1 已在运行或启动中").arg(instanceName),
                            kLogTag);
        return;
    }

    ctrl->start();
}

void VpnRuntimeService::stopConfig(const QString &instanceName)
{
    binet::log::info(binet::log::Channel::Runtime,
                     QStringLiteral("收到停止请求：%1").arg(instanceName),
                     kLogTag);

    auto *ctrl = findController(instanceName);
    if (!ctrl) {
        binet::log::info(binet::log::Channel::Runtime,
                         QStringLiteral("停止忽略：%1 无对应的 controller").arg(instanceName),
                         kLogTag);
        return;
    }

    if (ctrl->state() != VpnController::State::Running) {
        binet::log::warning(binet::log::Channel::Runtime,
                            QStringLiteral("停止忽略：%1 当前未在运行中").arg(instanceName),
                            kLogTag);
        return;
    }

    ctrl->stop();
}

void VpnRuntimeService::stopAll()
{
    binet::log::info(binet::log::Channel::Runtime,
                     QStringLiteral("收到停止所有实例请求"),
                     kLogTag);

    // 收集所有非 Unstarted 的实例：Starting 也要等，否则会漏停
    QStringList pending;
    const auto collect = [&pending](const QHash<QString, VpnController *> &controllers) {
        for (auto it = controllers.cbegin(); it != controllers.cend(); ++it) {
            if (it.value()->state() != VpnController::State::Unstarted)
                pending.append(it.key());
        }
    };
    collect(m_localControllers);
    collect(m_externalControllers);

    m_stopAll.begin(pending);

    if (m_stopAll.isEmpty()) {
        binet::log::info(binet::log::Channel::Runtime,
                         QStringLiteral("停止所有实例：无运行中的实例"),
                         kLogTag);
        emit allStopped(true);
        return;
    }

    // 安全超时：daemon 无响应时不能让流程一直挂着
    m_stopAllTimer->start();

    // Running 的立即发停止；Starting 的等它收敛到 Running 后再补发
    for (const QString &name : pending) {
        auto *ctrl = findController(name);
        if (ctrl && ctrl->state() == VpnController::State::Running) {
            m_stopAll.markStopIssued(name);
            ctrl->stop();
        }
    }
}

void VpnRuntimeService::onStopAllStateChanged(const QString &instanceName, VpnController::State state)
{
    if (!m_stopAll.contains(instanceName))
        return;

    if (state == VpnController::State::Unstarted) {
        m_stopAll.markSettled(instanceName);
        tryFinishStopAll();
        return;
    }

    // Starting 收敛到 Running：现在才轮到发停止请求
    if (state == VpnController::State::Running && !m_stopAll.stopIssued(instanceName)) {
        m_stopAll.markStopIssued(instanceName);
        if (auto *ctrl = findController(instanceName))
            ctrl->stop();
    }
}

void VpnRuntimeService::onStopAllStopFailed(const QString &instanceName)
{
    if (!m_stopAll.contains(instanceName))
        return;

    binet::log::warning(binet::log::Channel::Runtime,
                        QStringLiteral("停止所有实例：%1 停止失败").arg(instanceName),
                        kLogTag);
    m_stopAll.markFailed(instanceName);
    tryFinishStopAll();
}

void VpnRuntimeService::onStopAllTimeout()
{
    binet::log::warning(binet::log::Channel::Runtime,
                        QStringLiteral("停止所有实例超时，按失败结束"),
                        kLogTag);
    m_stopAll.abort();
    tryFinishStopAll();
}

void VpnRuntimeService::tryFinishStopAll()
{
    if (!m_stopAll.isEmpty())
        return;

    m_stopAllTimer->stop();
    const bool success = m_stopAll.finish();
    binet::log::info(binet::log::Channel::Runtime,
                     QStringLiteral("停止所有实例完成：success=%1").arg(success),
                     kLogTag);
    emit allStopped(success);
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

    QString text;
    for (const QVariant &entry : ctrl->logEntries()) {
        const QVariantMap map = entry.toMap();
        text += QStringLiteral("[%1] %2\n")
                    .arg(map.value(QLatin1String(kFieldTimestamp)).toString(),
                         map.value(QLatin1String(kFieldMessage)).toString());
    }

    // QML 传进来的是 file:// URL，需要先转成本地路径
    QFile file(QUrl(filePath).toLocalFile());
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
        return false;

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
    QString localIp;
    int fastestLatencyMs = -1;

    for (const QVariant &entry : nodeInfos) {
        const QVariantMap info = entry.toMap();
        if (info.value(QLatin1String(kFieldIsLocalNode)).toBool()) {
            localIp = info.value(QLatin1String(kFieldVirtualIp)).toString();
            continue;
        }
        const int latencyMs = info.value(QLatin1String(kFieldLatencyMs)).toInt();
        if (latencyMs > 0 && (fastestLatencyMs < 0 || latencyMs < fastestLatencyMs))
            fastestLatencyMs = latencyMs;
    }

    emit instanceStatsChanged(instanceName, localIp, nodeInfos.size(), fastestLatencyMs);
}

void VpnRuntimeService::publishInstanceTraffic(const QString &instanceName,
                                               const QVariantList &nodeInfos)
{
    // 本机节点的收发已是所有 peer 的合计；没有本机节点时退化为远端求和
    qint64 rxTotal = 0;
    qint64 txTotal = 0;
    bool hasLocal = false;
    for (const QVariant &entry : nodeInfos) {
        const QVariantMap info = entry.toMap();
        if (info.value(QLatin1String(kFieldIsLocalNode)).toBool()) {
            rxTotal = info.value(QLatin1String(kFieldRxBytes)).toLongLong();
            txTotal = info.value(QLatin1String(kFieldTxBytes)).toLongLong();
            hasLocal = true;
        } else if (!hasLocal) {
            rxTotal += info.value(QLatin1String(kFieldRxBytes)).toLongLong();
            txTotal += info.value(QLatin1String(kFieldTxBytes)).toLongLong();
        }
    }

    const auto reading = m_traffic.sample(instanceName, rxTotal, txTotal,
                                          QDateTime::currentMSecsSinceEpoch());
    emit instanceTrafficChanged(instanceName, reading.rxRate, reading.txRate,
                                reading.rxTotal, reading.txTotal);
}

// ==================== 心跳 ====================

void VpnRuntimeService::onHeartbeat()
{
    if (m_heartbeatInFlight)
        return;
    m_heartbeatInFlight = true;

    auto *watcher = new QFutureWatcher<QJsonObject>(this);
    connect(watcher, &QFutureWatcher<QJsonObject>::finished, this, [this, watcher]() {
        watcher->deleteLater();
        try {
            onGotInstList(watcher->result());
        } catch (...) {
            // 失败多半是 daemon 刚断开，下一轮心跳会自然重试
            m_heartbeatInFlight = false;
            binet::log::info(binet::log::Channel::Runtime,
                             QStringLiteral("心跳请求失败（daemon 可能未连接）"),
                             kLogTag);
        }
    });

    watcher->setFuture(m_daemonApi->listInstances());
}

void VpnRuntimeService::onGotInstList(const QJsonObject &result)
{
    const QJsonArray instances = result.value(QLatin1String(kFieldInstances)).toArray();
    syncStatesFromDaemon(instances);

    if (instances.isEmpty()) {
        // 没有运行中的实例，不必再拉网络详情
        m_heartbeatInFlight = false;
        return;
    }

    auto *watcher = new QFutureWatcher<QJsonObject>(this);
    connect(watcher, &QFutureWatcher<QJsonObject>::finished, this, [this, watcher]() {
        watcher->deleteLater();
        try {
            onGotNetworkInfos(watcher->result());
        } catch (...) {
            binet::log::info(binet::log::Channel::Runtime,
                             QStringLiteral("collect_network_infos 请求失败"),
                             kLogTag);
        }
        m_heartbeatInFlight = false;
    });

    watcher->setFuture(m_daemonApi->collectNetworkInfos(instances.size()));
}

void VpnRuntimeService::onGotNetworkInfos(const QJsonObject &result)
{
    // 解码与结构化交给 StatusMonitor，本类只等 instanceInfoParsed 回来
    m_statusMonitor->processNetworkInfos(result);
}

// ==================== daemon 连接管理 ====================

void VpnRuntimeService::onDaemonConnectionChanged(DaemonClient::ConnectionState state)
{
    if (state == DaemonClient::ConnectionState::Connected) {
        binet::log::info(binet::log::Channel::Runtime,
                         QStringLiteral("daemon 已连接，启动心跳"),
                         kLogTag);
        m_heartbeatTimer->start();
        return;
    }

    // Connecting 是重连途中的瞬态，不触发断连处理
    if (state == DaemonClient::ConnectionState::Connecting)
        return;

    binet::log::warning(binet::log::Channel::Runtime,
                        QStringLiteral("daemon 已断开，即将尝试重连"),
                        kLogTag);

    m_heartbeatTimer->stop();
    m_heartbeatInFlight = false;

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
    // 同步丢弃流量基线，避免同名配置重建后算出跨生命周期的速率
    m_traffic.forget(instanceName);
    removeLocalController(instanceName);
}

void VpnRuntimeService::removeLocalController(const QString &instanceName)
{
    const auto it = m_localControllers.find(instanceName);
    if (it == m_localControllers.end())
        return;

    if (it.value()->instanceName() == m_activeInstanceName)
        resetActiveInstance();

    delete it.value();
    m_localControllers.erase(it);
}

void VpnRuntimeService::ensureLocalController(const QString &instanceName)
{
    // 本地配置接管同名外部实例：先摘掉外部身份
    if (m_externalControllers.contains(instanceName))
        removeExternal(instanceName);
    getOrCreateLocal(instanceName);
}

void VpnRuntimeService::removeExternal(const QString &instanceName)
{
    const auto it = m_externalControllers.find(instanceName);
    if (it == m_externalControllers.end())
        return;

    if (it.value()->instanceName() == m_activeInstanceName)
        resetActiveInstance();

    delete it.value();
    m_externalControllers.erase(it);
    m_traffic.forget(instanceName);

    emit externalInstancesChanged(m_externalControllers.keys());
}

VpnController *VpnRuntimeService::findController(const QString &instanceName) const
{
    const auto local = m_localControllers.constFind(instanceName);
    if (local != m_localControllers.constEnd())
        return local.value();

    const auto external = m_externalControllers.constFind(instanceName);
    return external != m_externalControllers.constEnd() ? external.value() : nullptr;
}

VpnController *VpnRuntimeService::getOrCreateLocal(const QString &instanceName)
{
    const auto it = m_localControllers.find(instanceName);
    if (it != m_localControllers.end())
        return it.value();

    binet::log::info(binet::log::Channel::Runtime,
                     QStringLiteral("新建本地 VpnController：%1").arg(instanceName),
                     kLogTag);

    auto *ctrl = new VpnController(instanceName, m_daemonApi, m_repo, this);
    wireController(ctrl);
    m_localControllers.insert(instanceName, ctrl);
    return ctrl;
}

VpnController *VpnRuntimeService::createExternal(const QString &instanceName)
{
    const auto it = m_externalControllers.find(instanceName);
    if (it != m_externalControllers.end())
        return it.value();

    binet::log::info(binet::log::Channel::Runtime,
                     QStringLiteral("新建外部 VpnController：%1").arg(instanceName),
                     kLogTag);

    auto *ctrl = new VpnController(instanceName, m_daemonApi, m_repo, this);
    wireController(ctrl);
    m_externalControllers.insert(instanceName, ctrl);
    return ctrl;
}

void VpnRuntimeService::wireController(VpnController *ctrl)
{
    connect(ctrl, &VpnController::stateChanged, this,
            [this](const QString &name, VpnController::State state) {
                if (auto *controller = findController(name))
                    emit configStateChanged(name, controller->runState());
                onStopAllStateChanged(name, state);
            });

    connect(ctrl, &VpnController::stopFailed, this,
            [this](const QString &name, const QString &error) {
                emit stopFailed(name, error);
                onStopAllStopFailed(name);
            });
}

// ==================== 心跳纠偏 ====================

QSet<QString> VpnRuntimeService::instanceNamesOf(const QJsonArray &instances)
{
    QSet<QString> names;
    names.reserve(instances.size());
    for (const QJsonValue &value : instances) {
        const QString key = value.toObject().value(QLatin1String(kFieldKey)).toString();
        if (!key.isEmpty())
            names.insert(key);
    }
    return names;
}

void VpnRuntimeService::syncStatesFromDaemon(const QJsonArray &instances)
{
    const QSet<QString> daemonInstances = instanceNamesOf(instances);
    syncLocalStates(daemonInstances);
    pruneExternalControllers(daemonInstances);
    adoptNewExternalControllers(daemonInstances);
}

void VpnRuntimeService::syncLocalStates(const QSet<QString> &daemonInstances)
{
    for (auto it = m_localControllers.begin(); it != m_localControllers.end(); ++it) {
        VpnController *ctrl = it.value();
        const bool inDaemon = daemonInstances.contains(it.key());

        if (inDaemon && ctrl->state() != VpnController::State::Running) {
            // 正在停止时不能覆盖，否则会把停止流程的回调状态冲掉
            if (ctrl->state() == VpnController::State::Stopping)
                continue;
            binet::log::info(binet::log::Channel::Runtime,
                             QStringLiteral("心跳发现 %1 在 daemon 中存在，纠正为 Running").arg(it.key()),
                             kLogTag);
            ctrl->setState(VpnController::State::Running);
        } else if (!inDaemon && ctrl->state() != VpnController::State::Unstarted) {
            // daemon 里没有但本地还认为在跑：多半是 daemon 侧重启或崩溃了
            binet::log::warning(binet::log::Channel::Runtime,
                                QStringLiteral("心跳发现 %1 在 daemon 中已消失，重置为 Unstarted").arg(it.key()),
                                kLogTag);
            ctrl->reset();
        }
    }
}

void VpnRuntimeService::pruneExternalControllers(const QSet<QString> &daemonInstances)
{
    // 两种情况下外部 controller 该移除：daemon 不再返回它，或本地配置接管了同名实例
    QStringList vanished;
    for (const QString &name : m_externalControllers.keys()) {
        if (!daemonInstances.contains(name) || m_localControllers.contains(name))
            vanished.append(name);
    }

    for (const QString &name : std::as_const(vanished)) {
        binet::log::info(binet::log::Channel::Runtime,
                         m_localControllers.contains(name)
                             ? QStringLiteral("外部实例 %1 已成为本地配置，移除临时 controller").arg(name)
                             : QStringLiteral("外部实例 %1 已从 daemon 消失，移除 controller").arg(name),
                         kLogTag);
        removeExternal(name);
    }
}

void VpnRuntimeService::adoptNewExternalControllers(const QSet<QString> &daemonInstances)
{
    // 存量外部实例若在断连期间被重置为 Unstarted，这里按 daemon 事实拉回 Running
    for (auto *ctrl : std::as_const(m_externalControllers)) {
        if (ctrl->state() == VpnController::State::Unstarted)
            ctrl->setState(VpnController::State::Running);
    }

    // 既不在本地表也不在外部表的实例名 = 新出现的外部实例
    bool adopted = false;
    for (const QString &name : daemonInstances) {
        if (m_localControllers.contains(name) || m_externalControllers.contains(name))
            continue;

        binet::log::info(binet::log::Channel::Runtime,
                         QStringLiteral("心跳发现外部实例 %1，创建临时 controller").arg(name),
                         kLogTag);
        createExternal(name)->setState(VpnController::State::Running);
        adopted = true;
    }

    // 移除路径已由 removeExternal 各自通知，这里只补新增
    if (adopted)
        emit externalInstancesChanged(m_externalControllers.keys());
}
