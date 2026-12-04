/**
 * @file NodeInfoModel.cpp
 * @brief 在线节点列表模型实现
 */
#include "core/runtime/NodeInfoModel.h"

#include <QVariantMap>

#include <algorithm>

namespace {

// 解码层输出的字段名，与 InstanceInfoDecoder 的 QVariantMap 约定一致
constexpr char kFieldVirtualIp[] = "virtualIp";
constexpr char kFieldHostname[] = "hostname";
constexpr char kFieldIsLocalNode[] = "isLocalNode";
constexpr char kFieldConnType[] = "connType";
constexpr char kFieldConnMethod[] = "connMethod";
constexpr char kFieldLatencyMs[] = "latencyMs";
constexpr char kFieldProtocol[] = "protocol";
constexpr char kFieldRxBytes[] = "rxBytes";
constexpr char kFieldTxBytes[] = "txBytes";

constexpr char kTypeLocal[] = "Local";
constexpr char kTypeP2P[] = "P2P";
constexpr char kTypeRelay[] = "Relay";
constexpr char kTypeServer[] = "Server";

/// 连接类型 → 中文文本
QString connectionTypeText(const QString &type, const QString &method)
{
    if (type == QLatin1String(kTypeP2P))
        return QStringLiteral("直连");
    if (type == QLatin1String(kTypeRelay))
        return QStringLiteral("中转");
    if (type == QLatin1String(kTypeServer))
        return QStringLiteral("服务器");
    // 未知类型回退到 daemon 给的原始描述，避免显示空白
    return method;
}

/// 连接类型 → 颜色等级（对应 Theme 里的语义色）
QString connectionTypeLevel(const QString &type)
{
    if (type == QLatin1String(kTypeP2P))
        return QStringLiteral("green");
    if (type == QLatin1String(kTypeRelay))
        return QStringLiteral("orange");
    if (type == QLatin1String(kTypeServer))
        return QStringLiteral("blue");
    return QStringLiteral("neutral");
}

/// 延迟 → 颜色等级；<=0 视为未知
QString latencyLevel(int latencyMs)
{
    if (latencyMs <= 0)
        return QStringLiteral("unknown");
    if (latencyMs < 60)
        return QStringLiteral("green");
    if (latencyMs < 200)
        return QStringLiteral("orange");
    return QStringLiteral("red");
}

/// 未知延迟统一排到末尾，本机（0ms）自然排首位
int sortKey(const NodeInfoItem &item)
{
    return item.latencyMsValue < 0 ? INT_MAX : item.latencyMsValue;
}

} // namespace

NodeInfoModel::NodeInfoModel(QObject *parent)
    : ItemListModel(parent)
{
}

QVariant NodeInfoModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= items().size())
        return {};

    const auto &item = items().at(index.row());
    switch (role) {
    case VirtualIpRole: return item.virtualIp;
    case HostnameRole: return item.hostname;
    case IsLocalNodeRole: return item.isLocalNode;
    case ConnectionTypeTextRole: return item.connectionTypeText;
    case ConnectionTypeLevelRole: return item.connectionTypeLevel;
    case ConnectionTypeTextColorRole: return item.connectionTypeTextColor;
    case LatencyTextRole: return item.latencyText;
    case LatencyLevelRole: return item.latencyLevel;
    case ShowLatencyRole: return item.showLatency;
    case ProtocolRole: return item.protocol;
    case RxBytesRole: return item.rxBytes;
    case TxBytesRole: return item.txBytes;
    default: return {};
    }
}

QHash<int, QByteArray> NodeInfoModel::roleNames() const
{
    return {
        {VirtualIpRole, "virtualIp"},
        {HostnameRole, "hostname"},
        {IsLocalNodeRole, "isLocalNode"},
        {ConnectionTypeTextRole, "connectionTypeText"},
        {ConnectionTypeLevelRole, "connectionTypeLevel"},
        {ConnectionTypeTextColorRole, "connectionTypeTextColor"},
        {LatencyTextRole, "latencyText"},
        {LatencyLevelRole, "latencyLevel"},
        {ShowLatencyRole, "showLatency"},
        {ProtocolRole, "protocol"},
        {RxBytesRole, "rxBytes"},
        {TxBytesRole, "txBytes"},
    };
}

bool NodeInfoModel::hideServerNodes() const
{
    return m_hideServerNodes;
}

void NodeInfoModel::setHideServerNodes(bool value)
{
    if (m_hideServerNodes == value)
        return;
    m_hideServerNodes = value;
    emit hideServerNodesChanged();
    rebuildVisibleItems();
}

bool NodeInfoModel::sortByLatency() const
{
    return m_sortByLatency;
}

void NodeInfoModel::setSortByLatency(bool value)
{
    if (m_sortByLatency == value)
        return;
    m_sortByLatency = value;
    emit sortByLatencyChanged();
    rebuildVisibleItems();
}

QString NodeInfoModel::localVirtualIp() const
{
    for (const NodeInfoItem &item : items()) {
        if (item.isLocalNode)
            return item.virtualIp;
    }
    return QString();
}

void NodeInfoModel::setItems(const QList<NodeInfoItem> &items)
{
    m_sourceItems = items;
    rebuildVisibleItems();
}

void NodeInfoModel::rebuildVisibleItems()
{
    QList<NodeInfoItem> visible;
    visible.reserve(m_sourceItems.size());
    for (const NodeInfoItem &item : m_sourceItems) {
        // 只在展示层过滤，原始缓存保留，关掉开关即可恢复
        if (m_hideServerNodes && item.connectionType == QLatin1String(kTypeServer))
            continue;
        visible.append(item);
    }

    if (m_sortByLatency) {
        // stable_sort 保证同延迟节点维持 daemon 给出的相对顺序
        std::stable_sort(visible.begin(), visible.end(),
                         [](const NodeInfoItem &lhs, const NodeInfoItem &rhs) {
                             return sortKey(lhs) < sortKey(rhs);
                         });
    }

    replaceAll(std::move(visible));
}

void NodeInfoModel::itemsReplaced(int previousCount)
{
    if (previousCount != count())
        emit countChanged();
}

void NodeInfoModel::setFromVariantList(const QVariantList &items)
{
    QList<NodeInfoItem> converted;
    converted.reserve(items.size());
    for (const QVariant &value : items) {
        const QVariantMap map = value.toMap();

        const QString type = map.value(QLatin1String(kFieldConnType)).toString();
        const int latencyMs = map.value(QLatin1String(kFieldLatencyMs), -1).toInt();
        const bool isLocalNode = map.value(QLatin1String(kFieldIsLocalNode)).toBool();
        const QString level = connectionTypeLevel(type);

        NodeInfoItem item;
        item.virtualIp = map.value(QLatin1String(kFieldVirtualIp)).toString();
        item.hostname = map.value(QLatin1String(kFieldHostname)).toString();
        item.isLocalNode = isLocalNode;
        item.connectionType = type;
        item.connectionTypeText =
            connectionTypeText(type, map.value(QLatin1String(kFieldConnMethod)).toString());
        item.connectionTypeLevel = level;
        item.connectionTypeTextColor = level == QStringLiteral("neutral")
                                           ? QStringLiteral("normal")
                                           : QStringLiteral("onColor");
        item.latencyText = latencyMs >= 0 ? QStringLiteral("%1 ms").arg(latencyMs)
                                          : QStringLiteral("未知延迟");
        item.latencyLevel = latencyLevel(latencyMs);
        item.latencyMsValue = latencyMs;
        // 本机没有往返延迟，0 时不展示，避免显示 "0 ms"
        item.showLatency = !isLocalNode || latencyMs > 0;
        item.protocol = map.value(QLatin1String(kFieldProtocol)).toString();
        item.rxBytes = map.value(QLatin1String(kFieldRxBytes)).toLongLong();
        item.txBytes = map.value(QLatin1String(kFieldTxBytes)).toLongLong();
        converted.append(item);
    }

    setItems(converted);
}
