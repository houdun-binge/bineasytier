/**
 * @file NodeInfoModel.h
 * @brief 在线节点列表模型
 *
 * 数据来源是 InstanceInfoDecoder 解出的节点列表，本模型负责三件事：
 * 按设置过滤/排序、把原始枚举翻译成 QML 直接可用的文本与颜色等级、
 * 以及在数据没变时保持模型安静（心跳每 3 秒会重新注入一次）。
 */
#pragma once

#include "core/runtime/ItemListModel.h"

#include <QList>
#include <QVariantList>

/// 一个在线节点的展示数据
struct NodeInfoItem {
    QString virtualIp;               ///< 虚拟 IP
    QString hostname;                ///< 主机名
    bool isLocalNode = false;        ///< 是否本机节点
    QString nodeKind;                ///< 节点类别键：local / user / server
    QString nodeKindText;            ///< 节点类别文本：本机 / 用户节点 / 服务器节点
    QString connectionType;          ///< 原始连接类型（Local / P2P / Relay / Server）
    QString connectionTypeText;      ///< 连接类型文本（直连 / 中转 / 服务器）
    QString connectionTypeLevel;     ///< 连接类型颜色等级
    QString connectionTypeTextColor; ///< 连接类型文本颜色方案
    QString latencyText;             ///< 延迟文本（如 "35 ms"）
    QString latencyLevel;            ///< 延迟颜色等级
    int latencyMsValue = -1;         ///< 延迟毫秒（-1 未知，0 本机），用于排序
    bool showLatency = true;         ///< 是否展示延迟（本机无延迟时不展示）
    QString protocol;                ///< 传输协议
    QString natTypeText;             ///< NAT 类型短标签（未探测到时为空，行内不渲染）
    qint64 rxBytes = 0;              ///< 累计接收字节
    qint64 txBytes = 0;              ///< 累计发送字节
    int sectionCount = 0;            ///< 本行所属类别段内的节点数（重建时写入，供段头显示）
    bool startsSection = false;      ///< 是否为本类别段的首行（由该行渲染段头）

    bool operator==(const NodeInfoItem &other) const = default;
};

/** @brief 在线节点列表模型 */
class NodeInfoModel : public bineasytier::runtime::ItemListModel<NodeInfoItem> {
    Q_OBJECT

    Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)
    /// 隐藏公共服务器节点：只影响可见行，不清空原始缓存
    Q_PROPERTY(bool hideServerNodes READ hideServerNodes WRITE setHideServerNodes NOTIFY hideServerNodesChanged FINAL)
    /// 按延迟升序展示：本机恒在首位，未知延迟排末尾
    Q_PROPERTY(bool sortByLatency READ sortByLatency WRITE setSortByLatency NOTIFY sortByLatencyChanged FINAL)
    /// 分段计数（只统计可见行），供分段标题展示；三段合计等于 count
    Q_PROPERTY(int localNodesCount READ localNodesCount NOTIFY countsChanged FINAL)
    Q_PROPERTY(int userNodesCount READ userNodesCount NOTIFY countsChanged FINAL)
    Q_PROPERTY(int serverNodesCount READ serverNodesCount NOTIFY countsChanged FINAL)

public:
    /// QML 可访问的数据角色
    enum Roles {
        VirtualIpRole = Qt::UserRole + 1,
        HostnameRole,
        IsLocalNodeRole,
        ConnectionTypeTextRole,
        ConnectionTypeLevelRole,
        ConnectionTypeTextColorRole,
        LatencyTextRole,
        LatencyLevelRole,
        ShowLatencyRole,
        ProtocolRole,
        NatTypeTextRole,
        RxBytesRole,
        TxBytesRole,
        /// 节点类别：local / user / server，ListView 按此分段（section.property）
        NodeKindRole,
        NodeKindTextRole,
        /// 本行所属类别段的节点数，供段头显示；段内所有行取值相同
        SectionCountRole,
        /// 是否为本类别段首行：true 时该行上方渲染段头
        StartsSectionRole,
    };
    Q_ENUM(Roles)

    explicit NodeInfoModel(QObject *parent = nullptr);

    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    bool hideServerNodes() const;
    void setHideServerNodes(bool value);
    bool sortByLatency() const;
    void setSortByLatency(bool value);

    int localNodesCount() const;
    int userNodesCount() const;
    int serverNodesCount() const;

    /// 本机虚拟 IP；无本机节点时为空串，QML 用于一键复制
    Q_INVOKABLE QString localVirtualIp() const;

    /// 注入原始节点列表（会按当前设置重建可见行）
    void setItems(const QList<NodeInfoItem> &items);
    /// 从解码层的 QVariantList 注入
    void setFromVariantList(const QVariantList &items);

signals:
    void countChanged();
    void hideServerNodesChanged();
    void sortByLatencyChanged();
    void countsChanged();

protected:
    void itemsReplaced(int previousCount) override;

private:
    /// 按过滤与排序规则从原始缓存重建可见行
    void rebuildVisibleItems();

    QList<NodeInfoItem> m_sourceItems; ///< daemon 给的完整节点集
    bool m_hideServerNodes = false;
    bool m_sortByLatency = true;
    int m_localNodesCount = 0;
    int m_userNodesCount = 0;
    int m_serverNodesCount = 0;
};
