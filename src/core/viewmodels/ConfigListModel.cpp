/**
 * @file ConfigListModel.cpp
 * @brief ConfigListModel 实现
 *
 * 与 VpnRuntimeService 平权解耦，通过信号/槽通信：
 * - deleteConfig → emit requestStopConfig → 外部决定是否停止
 * - deleteConfig → emit configDeleted → 外部清理资源
 * - 外部 → onRunningStateChanged → 更新运行状态缓存
 *
 * 列表由两段拼成：本地配置在前，daemon 发现的外部实例在后。两段的字段来源不同，
 * 但角色语义一致，因此先归一到 RowView，data() 只做一次角色分发。
 */
#include "ConfigListModel.h"

#include "core/config/ConfigCommandService.h"
#include "core/config/ConfigImportExportService.h"

#include <QFutureWatcher>
#include <QUrl>

#include <utility>

namespace {

/// 配置特征标签：返回稳定的键名，由 QML 侧做本地化文案映射
QStringList tagsForConfig(const NetworkConf &config)
{
    QStringList tags;
    tags << (config.privateMode ? QStringLiteral("private") : QStringLiteral("public"));
    if (config.latencyFirst)
        tags << QStringLiteral("latencyFirst");
    if (!config.dhcp)
        tags << QStringLiteral("staticIp");
    if (config.enableKcpProxy)
        tags << QStringLiteral("kcp");
    if (config.enableQuicProxy)
        tags << QStringLiteral("quic");
    if (config.enableExitNode)
        tags << QStringLiteral("exitNode");
    if (config.noTun)
        tags << QStringLiteral("noTun");
    if (config.disableP2p)
        tags << QStringLiteral("p2pOff");
    else if (config.p2pOnly)
        tags << QStringLiteral("p2pOnly");
    if (!config.enableEncryption)
        tags << QStringLiteral("unencrypted");
    return tags;
}

}  // namespace

ConfigListModel::ConfigListModel(ConfigCommandService *commandService,
                                 ConfigImportExportService *importExportService,
                                 QObject *parent)
    : QAbstractListModel(parent)
    , m_commandService(commandService)
    , m_importExportService(importExportService)
{
    refresh();
}

// ==================== 行视图 ====================

ConfigListModel::RowView ConfigListModel::rowViewAt(int row) const
{
    RowView view;
    if (row < 0 || row >= rowCount())
        return view;

    if (row < m_configs.size()) {
        const NetworkConf &config = m_configs.at(row);
        view.instanceName = config.instanceName();
        view.displayName = config.displayName;
        view.hostname = config.hostname;
        view.state = m_instanceStates.value(view.instanceName, ConfigRunState::Stopped);
        view.tags = tagsForConfig(config);
    } else {
        // 外部实例：daemon 里存在但本地没有配置，没有显示名与标签，且必然在运行
        view.external = true;
        view.instanceName = m_externalInstanceList.at(row - m_configs.size());
        view.displayName = view.instanceName;
        view.state = ConfigRunState::Running;
    }

    view.stats = m_instanceStats.value(view.instanceName);
    return view;
}

int ConfigListModel::localRowOf(const QString &instanceName) const
{
    for (int row = 0; row < m_configs.size(); ++row) {
        if (m_configs.at(row).instanceName() == instanceName)
            return row;
    }
    return -1;
}

int ConfigListModel::rowOf(const QString &instanceName) const
{
    const int local = localRowOf(instanceName);
    if (local >= 0)
        return local;
    const int external = m_externalInstanceList.indexOf(instanceName);
    return external < 0 ? -1 : m_configs.size() + external;
}

int ConfigListModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    // 本地配置 + 外部实例条目
    return m_configs.size() + m_externalInstanceList.size();
}

int ConfigListModel::count() const
{
    return rowCount();
}

int ConfigListModel::runningCount() const
{
    int running = 0;
    for (int row = 0; row < rowCount(); ++row) {
        if (configRunStateIsRunning(rowViewAt(row).state))
            ++running;
    }
    return running;
}

QVariant ConfigListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid())
        return {};

    const RowView view = rowViewAt(index.row());
    switch (role) {
    case InstanceNameRole:
        return view.instanceName;
    case DisplayNameRole:
    case Qt::DisplayRole:
        return view.displayName;
    case HostnameRole:
        return view.hostname;
    case RunningRole:
        return configRunStateIsRunning(view.state);
    case RunStateRole:
        return static_cast<int>(view.state);
    case UpdatedAtRole:
        return {};  // 预留角色：当前界面不展示最后更新时间
    case IsExternalRole:
        return view.external;
    case VirtualIpRole:
        return view.stats.ip;
    case NodeCountRole:
        return view.stats.nodeCount;
    case LatencyMsRole:
        return view.stats.latencyMs;
    case RxRateRole:
        return view.stats.rxRate;
    case TxRateRole:
        return view.stats.txRate;
    case TagsRole:
        return view.tags;
    default:
        return {};
    }
}

QHash<int, QByteArray> ConfigListModel::roleNames() const
{
    return {
        {InstanceNameRole, "instanceName"},
        {DisplayNameRole, "displayName"},
        {HostnameRole, "hostname"},
        {RunningRole, "running"},
        {RunStateRole, "runState"},
        {UpdatedAtRole, "updatedAt"},
        {IsExternalRole, "isExternal"},
        {VirtualIpRole, "virtualIp"},
        {NodeCountRole, "nodeCount"},
        {LatencyMsRole, "latencyMs"},
        {TagsRole, "tags"},
        {RxRateRole, "rxRate"},
        {TxRateRole, "txRate"},
    };
}

// ==================== 配置增删改 ====================

void ConfigListModel::refresh()
{
    beginResetModel();
    m_configs = m_commandService ? m_commandService->loadAll() : QList<NetworkConf>{};
    endResetModel();
    emit countChanged();
    emit runningCountChanged();
}

bool ConfigListModel::reportResult(const ConfigOperationResult &result)
{
    if (result.success)
        return true;
    emit errorOccurred(result.message);
    return false;
}

QString ConfigListModel::createNewConfig()
{
    const ConfigOperationResult result = m_commandService->createNewConfig();
    if (!reportResult(result))
        return {};

    refresh();
    // 通知外部同步本地 controller（新建配置后运行时即应存在对应状态机）
    emit configCreated(result.instanceName);
    return result.instanceName;
}

bool ConfigListModel::performDelete(const QString &instanceName)
{
    if (!reportResult(m_commandService->deleteConfig(instanceName)))
        return false;

    // 先通知外部清理相关资源（此时配置已不在仓库里），再刷新模型
    emit configDeleted(instanceName);
    refresh();
    return true;
}

bool ConfigListModel::renameConfig(const QString &instanceName, const QString &newDisplayName)
{
    if (!reportResult(m_commandService->renameConfig(instanceName, newDisplayName)))
        return false;

    refresh();
    // 通知协调方同步编辑器等共享快照的显示名称，避免后续完整保存覆盖重命名
    emit configRenamed(instanceName, newDisplayName.trimmed());
    return true;
}

bool ConfigListModel::deleteConfig(const QString &instanceName)
{
    // 只看本地状态缓存：外部实例不在本地配置里，删除请求（若有）最终会落到仓库边界上被拒
    const ConfigRunState state = m_instanceStates.value(instanceName, ConfigRunState::Stopped);

    // 正在运行：先请求停止，待状态变为 Stopped 后在 onRunningStateChanged 里完成删除
    if (state == ConfigRunState::Running) {
        m_pendingDeletion.insert(instanceName);
        emit requestStopConfig(instanceName);
        return true;
    }

    // 启动/停止过渡中禁止删除，避免 daemon 侧残留幽灵实例
    if (!configRunStateCanDelete(state)) {
        emit errorOccurred(QStringLiteral("配置正在启动或停止，请稍后再删除"));
        return false;
    }

    return performDelete(instanceName);
}

// ==================== 导入导出 ====================

void ConfigListModel::runImport(const QFuture<ConfigOperationResult> &future)
{
    emit importStarted();

    auto *watcher = new QFutureWatcher<ConfigOperationResult>(this);
    connect(watcher, &QFutureWatcher<ConfigOperationResult>::finished, this, [this, watcher]() {
        const ConfigOperationResult result = watcher->result();
        watcher->deleteLater();

        if (!result.success) {
            emit importFailed(result.message);
            return;
        }
        refresh();
        // 导入成功后运行时即应存在对应状态机，通知外部同步本地 controller
        emit configCreated(result.instanceName);
        emit importSucceeded();
    });

    watcher->setFuture(future);
}

void ConfigListModel::importConfigFile(const QString &filePath)
{
    if (!m_importExportService) {
        emit importFailed(QStringLiteral("导入导出服务不可用"));
        return;
    }
    runImport(m_importExportService->importFromFile(QUrl(filePath)));
}

void ConfigListModel::importConfigUrl(const QString &url)
{
    if (!m_importExportService) {
        emit importFailed(QStringLiteral("导入导出服务不可用"));
        return;
    }
    runImport(m_importExportService->importFromUrl(url));
}

bool ConfigListModel::exportConfigFile(const QString &instanceName, const QString &filePath)
{
    if (!m_importExportService) {
        emit errorOccurred(QStringLiteral("导入导出服务不可用"));
        return false;
    }
    const ConfigOperationResult result = m_importExportService->exportToFile(instanceName, QUrl(filePath));
    return reportResult(result);
}

QString ConfigListModel::exportConfigUrl(const QString &instanceName)
{
    if (!m_importExportService) {
        emit errorOccurred(QStringLiteral("导入导出服务不可用"));
        return {};
    }
    const ConfigTextResult result = m_importExportService->exportToUrl(instanceName);
    if (!result.success) {
        emit errorOccurred(result.error);
        return {};
    }
    return result.value;
}

// ==================== 运行状态与统计 ====================

void ConfigListModel::onStopFailed(const QString &instanceName)
{
    // 只有「为删除而停止」的实例才需要提示；普通停止失败由运行服务另行提示
    if (m_pendingDeletion.remove(instanceName) > 0)
        emit errorOccurred(QStringLiteral("配置停止失败，已取消删除"));
}

void ConfigListModel::onRunningStateChanged(const QString &instanceName, ConfigRunState state)
{
    m_instanceStates[instanceName] = state;

    // 实例停止时同步清掉运行统计，避免卡片残留上一轮的 IP 与节点数
    const bool hadStats = m_instanceStats.contains(instanceName);
    if (state == ConfigRunState::Stopped && hadStats)
        m_instanceStats.remove(instanceName);

    // 等待删除的实例已停止：删除流程走到终点
    if (state == ConfigRunState::Stopped && m_pendingDeletion.remove(instanceName) > 0) {
        m_instanceStates.remove(instanceName);
        performDelete(instanceName);
        emit runningCountChanged();
        return;
    }

    // 删除意图遇到目标实例进入错误态：停止没成功，删除不再等下去
    if (state == ConfigRunState::Error && m_pendingDeletion.remove(instanceName) > 0) {
        emit errorOccurred(QStringLiteral("配置停止失败，已取消删除"));
    }

    // 只刷新对应行：本地配置与外部实例都要覆盖
    const int row = rowOf(instanceName);
    if (row >= 0) {
        const QModelIndex changed = index(row);
        emit dataChanged(changed, changed,
                         hadStats ? QList<int>{RunningRole, RunStateRole, VirtualIpRole,
                                               NodeCountRole, LatencyMsRole}
                                  : QList<int>{RunningRole, RunStateRole});
    }
    // 统计数可能变化，无论能否定位到行都通知一次
    emit runningCountChanged();
}

void ConfigListModel::onExternalInstancesChanged(const QStringList &instanceNames)
{
    if (m_externalInstanceList == instanceNames)
        return;

    // 外部实例条目整体追加在本地配置之后，集合变化时整体重置最省事
    beginResetModel();
    m_externalInstanceList = instanceNames;
    // 清理已从 daemon 消失的实例的运行统计缓存
    for (auto it = m_instanceStats.begin(); it != m_instanceStats.end();) {
        if (!m_externalInstanceList.contains(it.key()) && !isLocalInstance(it.key()))
            it = m_instanceStats.erase(it);
        else
            ++it;
    }
    endResetModel();
    emit countChanged();
    emit runningCountChanged();
}

void ConfigListModel::onInstanceStatsChanged(const QString &instanceName, const QString &ip,
                                             int nodeCount, int latencyMs)
{
    InstanceStats next;
    next.ip = ip.trimmed();
    next.nodeCount = nodeCount;
    next.latencyMs = latencyMs;

    if (m_instanceStats.value(instanceName) == next)
        return;

    // ip 为空表示本轮心跳没取到（已停止）：清缓存而不是记一条空统计
    if (next.ip.isEmpty())
        m_instanceStats.remove(instanceName);
    else
        m_instanceStats.insert(instanceName, next);

    const int row = rowOf(instanceName);
    if (row < 0)
        return;

    const QModelIndex changed = index(row);
    emit dataChanged(changed, changed, {VirtualIpRole, NodeCountRole, LatencyMsRole});
}

void ConfigListModel::onInstanceTrafficChanged(const QString &instanceName, double rxRate,
                                               double txRate, qint64 rxTotal, qint64 txTotal)
{
    Q_UNUSED(rxTotal);
    Q_UNUSED(txTotal);

    // 速率随每次心跳波动，跳过等值去重、直接覆盖；
    // 实例尚无统计缓存时（理论上 stats 先于 traffic 到达）建一条默认统计兜底
    InstanceStats next = m_instanceStats.value(instanceName);
    next.rxRate = rxRate;
    next.txRate = txRate;
    m_instanceStats.insert(instanceName, next);

    const int row = rowOf(instanceName);
    if (row < 0)
        return;

    const QModelIndex changed = index(row);
    emit dataChanged(changed, changed, {RxRateRole, TxRateRole});
}

// ==================== 查询 ====================

bool ConfigListModel::isExternal(const QString &instanceName) const
{
    return m_externalInstanceList.contains(instanceName);
}

bool ConfigListModel::isLocalInstance(const QString &instanceName) const
{
    return localRowOf(instanceName) >= 0;
}

ConfigRunState ConfigListModel::instanceState(const QString &instanceName) const
{
    // 外部实例必然处于运行中（由 daemon 心跳发现）
    if (m_externalInstanceList.contains(instanceName))
        return ConfigRunState::Running;
    return m_instanceStates.value(instanceName, ConfigRunState::Stopped);
}
