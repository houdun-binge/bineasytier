/**
 * @file ConfigListModel.h
 * @brief 网络配置列表模型（QAbstractListModel 子类）
 *
 * 作为 QML ListView / GridView 的数据源，提供网络配置的增删改查、
 * 导入导出、运行状态展示等功能。每个配置项通过 role 映射到 QML 属性。
 *
 * 模型不直接访问数据存储——所有数据读写均通过应用核心层
 * （ConfigCommandService / ConfigImportExportService）完成。
 * 与 VpnRuntimeService 平权解耦，通过信号/槽通信，互不持有对方指针。
 */
#pragma once
#include <QAbstractListModel>
#include <QHash>
#include <QList>
#include <QSet>
#include <QStringList>

#include "config/ConfigRunState.h"
#include "config/NetworkConf.h"
#include "core/config/ConfigOperationResult.h"

#include <QFuture>

class ConfigCommandService;
class ConfigImportExportService;

class ConfigListModel : public QAbstractListModel {
    Q_OBJECT
    /// 当前处于运行中（ConfigRunState::Running）的配置数量，供总览统计卡使用
    Q_PROPERTY(int runningCount READ runningCount NOTIFY runningCountChanged FINAL)
    /// 配置总数（QAbstractListModel 不向 QML 暴露 count，这里显式提供）
    Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)

public:
    /// QML 可访问的数据角色枚举，Qt::DisplayRole 自动映射到 displayName
    enum Roles {
        InstanceNameRole = Qt::UserRole + 1, ///< 配置唯一标识名（内部 key）
        DisplayNameRole,                      ///< 用户可见的配置显示名称
        HostnameRole,                         ///< 目标主机名 / IP
        RunningRole,                          ///< 该配置当前是否正在运行
        RunStateRole,                         ///< 完整运行状态（ConfigRunState 枚举整数值）
        UpdatedAtRole,                        ///< 最后更新时间（预留，当前返回空）
        IsExternalRole,                       ///< 是否为外部实例（daemon 中存在但本地配置列表中没有）
        VirtualIpRole,                        ///< 运行中实例的本机虚拟 IP（未运行/未获取到时为空）
        NodeCountRole,                        ///< 运行中实例的节点总数（含本机）
        LatencyMsRole,                        ///< 运行中实例的最快节点延迟（毫秒，无数据为 -1）
        TagsRole,                             ///< 配置特征标签键列表（私有模式/低延迟优先/KCP…），供卡片标签行使用
        RxRateRole,                           ///< 运行中实例的实时接收速率（字节/秒）
        TxRateRole,                           ///< 运行中实例的实时发送速率（字节/秒）
    };

    /**
     * @brief 构造配置列表模型
     * @param commandService 配置命令服务（读写、增删改，非空）
     * @param importExportService 配置导入导出服务（可为空，为空时导入导出功能不可用）
     * @param parent 父对象
     */
    explicit ConfigListModel(ConfigCommandService *commandService,
                             ConfigImportExportService *importExportService = nullptr,
                             QObject *parent = nullptr);

    // ---- QAbstractListModel 核心接口 ----
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    /// 运行中的配置数量（总览统计卡数据源）
    int runningCount() const;

    /// 配置总数（总览统计卡数据源）
    int count() const;

    // ---- QML 可调用方法 ----

    /// 重新从仓库加载全部配置（会触发模型重置）
    Q_INVOKABLE void refresh();

    /// 创建新配置，自动生成唯一实例名和递增的显示名 "新配置 N"
    Q_INVOKABLE QString createNewConfig();

    /// 删除指定配置（未运行则立即删除；正在运行则先请求停止，待状态变为 Unstarted 后再删除）
    Q_INVOKABLE bool deleteConfig(const QString &instanceName);

    /// 重命名指定配置的显示名称
    Q_INVOKABLE bool renameConfig(const QString &instanceName, const QString &newDisplayName);

    /// 从 TOML 文件导入配置（异步：先本地校验，再远程 daemon 校验）
    Q_INVOKABLE void importConfigFile(const QString &filePath);

    /// 从 bin:// URL 导入配置（异步）
    Q_INVOKABLE void importConfigUrl(const QString &url);

    /// 导出指定配置为 TOML 文件
    Q_INVOKABLE bool exportConfigFile(const QString &instanceName, const QString &filePath);

    /// 导出指定配置为 bin:// URL 字符串，失败时返回空字符串并通过 errorOccurred 信号通知
    Q_INVOKABLE QString exportConfigUrl(const QString &instanceName);

signals:
    /// 运行中的配置数量变化时发射（总览统计卡据此刷新）
    void runningCountChanged();
    /// 配置总数变化时发射
    void countChanged();
    /// 操作失败时发射，QML 层展示错误提示
    void errorOccurred(const QString &message);
    /// 导入流程已启动（daemon 远程校验进行中）
    void importStarted();
    /// 导入成功（本地 + 远程校验均通过，已保存到仓库）
    void importSucceeded();
    /// 导入失败（本地校验失败 或 远程校验不通过）
    void importFailed(const QString &message);

    /// 请求停止指定配置（由外部连接方决定如何处理）
    void requestStopConfig(const QString &instanceName);
    /// 配置已删除，通知外部清理相关资源
    void configDeleted(const QString &instanceName);
    /// 本地配置已创建或导入成功，通知外部同步本地 controller（保持与数据库配置集合一致）
    void configCreated(const QString &instanceName);
    /// 配置重命名成功，通知协调方同步共享快照的显示名称（避免后续完整保存覆盖重命名）
    void configRenamed(const QString &instanceName, const QString &displayName);

public slots:
    /**
     * @brief 响应外部运行状态变更通知
     * @param instanceName 状态变化的配置实例名
     * @param state 新状态
     *
     * 更新 m_runningInstances 缓存并发射 dataChanged 信号
     * 更新对应行的 RunningRole，QML 绑定自动刷新
     */
    void onRunningStateChanged(const QString &instanceName, ConfigRunState state);

    /**
     * @brief 响应「停止失败」：清理该实例的待删除标记并通知用户。
     *
     * 删除运行中的配置是「先停止、停止完成后再删」。停止失败时状态会退回
     * Running 而不会经过 Stopped，待删除标记就永远挂着，用户再点删除会重复
     * 下发停止请求。这个槽把它摘掉并给出明确提示。
     */
    void onStopFailed(const QString &instanceName);

    /**
     * @brief 响应外部运行实例统计（VpnRuntimeService 心跳对每个运行实例产出）
     * @param instanceName 实例名（本地与外部实例均有效）
     * @param ip 本机虚拟 IP；空字符串表示已停止或本轮心跳未获取到，将清除缓存
     * @param nodeCount 节点总数（含本机）
     * @param latencyMs 最快节点延迟毫秒数（无有效数据时为 -1）
     */
    void onInstanceStatsChanged(const QString &instanceName, const QString &ip,
                                int nodeCount, int latencyMs);

    /**
     * @brief 响应外部运行实例实时流量（VpnRuntimeService 心跳对每个运行实例产出）
     * @param instanceName 实例名（本地与外部实例均有效）
     * @param rxRate 接收速率（字节/秒）
     * @param txRate 发送速率（字节/秒）
     * @param rxTotal 累计接收字节（预留，当前列表卡片不展示）
     * @param txTotal 累计发送字节（预留）
     */
    void onInstanceTrafficChanged(const QString &instanceName, double rxRate,
                                  double txRate, qint64 rxTotal, qint64 txTotal);

    /**
     * @brief 响应外部实例集合变更（VpnRuntimeService 心跳同步发现）
     * @param instanceNames 当前全部外部实例名列表（按 daemon 返回顺序）
     *
     * 外部实例指 daemon 中存在但本地配置列表中不存在的运行中实例，
     * 在配置列表末尾追加/移除对应条目。
     */
    void onExternalInstancesChanged(const QStringList &instanceNames);

    /// 查询指定实例名是否为外部实例（daemon 中存在但本地配置列表中没有）
    Q_INVOKABLE bool isExternal(const QString &instanceName) const;

    /// 查询指定实例名是否为本地配置（存在于仓库加载的配置列表中）
    Q_INVOKABLE bool isLocalInstance(const QString &instanceName) const;

    /// 查询指定实例的完整运行状态（外部实例固定 Running，未知实例返回 Stopped）
    ConfigRunState instanceState(const QString &instanceName) const;

private:
    /// 从数据库删除指定配置并通知外部
    bool performDelete(const QString &instanceName);

    /// 运行实例的统计快照（心跳产出，供列表卡片展示）
    struct InstanceStats {
        QString ip;        ///< 本机虚拟 IP（空 = 未获取到）
        int nodeCount = 0; ///< 节点总数（含本机）
        int latencyMs = -1; ///< 最快节点延迟毫秒（-1 = 无有效数据）
        double rxRate = 0; ///< 实时接收速率字节/秒（心跳流量产出）
        double txRate = 0; ///< 实时发送速率字节/秒
        bool operator==(const InstanceStats &other) const = default;
    };

    /**
     * @brief 列表一行的统一视图
     *
     * 本地配置与外部实例在 data() 里原本各有一份 11 分支的 switch，
     * 字段来源不同但角色语义相同。先归一到本结构，data() 只剩一次分发。
     */
    struct RowView {
        QString instanceName;
        QString displayName;
        QString hostname;
        bool external = false;                              ///< 是否外部实例（daemon 有、本地无）
        ConfigRunState state = ConfigRunState::Stopped;     ///< 运行状态
        QStringList tags;                                   ///< 特征标签（外部实例无）
        InstanceStats stats;                                ///< 心跳统计（未运行则为默认值）
    };

    /// 取第 row 行的统一视图；越界返回默认值
    RowView rowViewAt(int row) const;

    /// 本地配置中该实例所在的行号；不存在返回 -1
    int localRowOf(const QString &instanceName) const;

    /// 任意行号：先找本地配置，再找外部实例；不存在返回 -1
    int rowOf(const QString &instanceName) const;

    /// 统一处理命令结果：失败时发出 errorOccurred 并返回 false
    bool reportResult(const ConfigOperationResult &result);

    /// 发起一次导入，并把成功/失败统一收敛为导入信号
    void runImport(const QFuture<ConfigOperationResult> &future);

    ConfigCommandService *m_commandService; ///< 配置命令服务（非所有权）
    ConfigImportExportService *m_importExportService; ///< 配置导入导出服务（非所有权）
    QList<NetworkConf> m_configs;                ///< 内存中的完整配置列表缓存
    QHash<QString, ConfigRunState> m_instanceStates; ///< 实例名 → 运行状态缓存
    QHash<QString, InstanceStats> m_instanceStats;   ///< 实例名 → 运行统计缓存（仅运行中实例有值）
    QSet<QString> m_pendingDeletion;              ///< 已请求停止、等待删除的实例名集合
    QStringList m_externalInstanceList;           ///< 外部实例名列表（按 daemon 返回顺序，展示在本地条目之后）
};
