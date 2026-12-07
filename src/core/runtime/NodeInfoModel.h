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
    QString connectionType;          ///< 原始连接类型（Local / P2P / Relay / Server）
    QString connectionTypeText;      ///< 连接类型文本（直连 / 中转 / 服务器）
    QString connectionTypeLevel;     ///< 连接类型颜色等级
    QString connectionTypeTextColor; ///< 连接类型文本颜色方案
    QString latencyText;             ///< 延迟文本（如 "35 ms"）
    QString latencyLevel;            ///< 延迟颜色等级
    int latencyMsValue = -1;         ///< 延迟毫秒（-1 未知，0 本机），用于排序
    bool showLatency = true;         ///< 是否展示延迟（本机无延迟时不展示）
    QString protocol;                ///< 传输协议
    qint64 rxBytes = 0;              ///< 累计接收字节
    qint64 txBytes = 0;              ///< 累计发送字节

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
        RxBytesRole,
        TxBytesRole,
    };
    Q_ENUM(Roles)

    explicit NodeInfoModel(QObject *parent = nullptr);

    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    bool hideServerNodes() const;
    void setHideServerNodes(bool value);
    bool sortByLatency() const;
    void setSortByLatency(bool value);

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

protected:
    void itemsReplaced(int previousCount) override;

private:
    /// 按过滤与排序规则从原始缓存重建可见行
    void rebuildVisibleItems();

    QList<NodeInfoItem> m_sourceItems; ///< daemon 给的完整节点集
    bool m_hideServerNodes = false;
    bool m_sortByLatency = true;
};
