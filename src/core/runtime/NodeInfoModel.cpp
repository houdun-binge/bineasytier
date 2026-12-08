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
constexpr char kFieldNatType[] = "natType";
constexpr char kFieldRxBytes[] = "rxBytes";
constexpr char kFieldTxBytes[] = "txBytes";

constexpr char kTypeLocal[] = "Local";
constexpr char kTypeP2P[] = "P2P";
constexpr char kTypeRelay[] = "Relay";
constexpr char kTypeServer[] = "Server";

// 节点类别键：QML 侧按此分段（ListView section.property），与单例 BinEasytierNodeKind 的取值一致
constexpr char kKindLocal[] = "local";
constexpr char kKindUser[] = "user";
constexpr char kKindServer[] = "server";

/**
 * 节点类别判定：本机 > 服务器 > 用户
 *
 * 只看「这台节点是什么角色」，不看链路怎么走：直连/中转都是用户自己的设备，
 * 只有 daemon 标记为 Server 的才是公共服务器节点（含中继服务的入口）。
 * 顺序不能反：服务器节点自身的 isLocalNode 恒为 false，但若 daemon 未来把
 * 本机也标成 Server，本机语义必须优先，否则「复制虚拟 IP」会指向错的段。
 */
QString nodeKindOf(bool isLocalNode, const QString &type)
{
    if (isLocalNode)
        return QString::fromLatin1(kKindLocal);
    if (type == QLatin1String(kTypeServer))
        return QString::fromLatin1(kKindServer);
    return QString::fromLatin1(kKindUser);
}

/// 节点类别文本：分段标题与行内标签共用同一套措辞
QString nodeKindText(const QString &kind)
{
    if (kind == QLatin1String(kKindLocal))
        return QStringLiteral("本机");
    if (kind == QLatin1String(kKindServer))
        return QStringLiteral("服务器");
    return QStringLiteral("用户");
}

/// 分段顺序：本机 → 用户节点 → 服务器节点。服务器是基础设施，排在真实设备之后
int nodeKindRank(const QString &kind)
{
    if (kind == QLatin1String(kKindLocal))
        return 0;
    if (kind == QLatin1String(kKindServer))
        return 2;
    return 1;
}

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
    case NatTypeTextRole: return item.natTypeText;
    case RxBytesRole: return item.rxBytes;
    case TxBytesRole: return item.txBytes;
    case NodeKindRole: return item.nodeKind;
    case NodeKindTextRole: return item.nodeKindText;
    case SectionCountRole: return item.sectionCount;
    case StartsSectionRole: return item.startsSection;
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
        {NatTypeTextRole, "natTypeText"},
        {RxBytesRole, "rxBytes"},
        {TxBytesRole, "txBytes"},
        {NodeKindRole, "nodeKind"},
        {NodeKindTextRole, "nodeKindText"},
        {SectionCountRole, "sectionCount"},
        {StartsSectionRole, "startsSection"},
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

int NodeInfoModel::localNodesCount() const
{
    return m_localNodesCount;
}

int NodeInfoModel::userNodesCount() const
{
    return m_userNodesCount;
}

int NodeInfoModel::serverNodesCount() const
{
    return m_serverNodesCount;
}

void NodeInfoModel::setItems(const QList<NodeInfoItem> &items)
{
    m_sourceItems = items;
    // 类别在此统一推导：调用方只需给出 isLocalNode / connectionType，
    // 分段所需字段就不会出现装配遗漏（setFromVariantList 与直接注入结构体两条入口共用）
    for (NodeInfoItem &item : m_sourceItems) {
        item.nodeKind = nodeKindOf(item.isLocalNode, item.connectionType);
        item.nodeKindText = nodeKindText(item.nodeKind);
    }
    rebuildVisibleItems();
}

void NodeInfoModel::rebuildVisibleItems()
{
    QList<NodeInfoItem> visible;
    visible.reserve(m_sourceItems.size());
    for (const NodeInfoItem &item : m_sourceItems) {
        // 只在展示层过滤，原始缓存保留，关掉开关即可恢复
        if (m_hideServerNodes && item.nodeKind == QLatin1String(kKindServer))
            continue;
        visible.append(item);
    }

    // 分段先于延迟排序：ListView 的 section 只合并「相邻且同值」的行，
    // 若仍按全局延迟排序，同一类别会被其他类别切碎成多个段头。
    // 因此类别序是主键（本机 → 用户 → 服务器），延迟只在段内生效。
    // stable_sort 保证同段同延迟的节点维持 daemon 给出的相对顺序。
    const bool sortWithinSection = m_sortByLatency;
    std::stable_sort(visible.begin(), visible.end(),
                     [sortWithinSection](const NodeInfoItem &lhs, const NodeInfoItem &rhs) {
                         const int lhsRank = nodeKindRank(lhs.nodeKind);
                         const int rhsRank = nodeKindRank(rhs.nodeKind);
                         if (lhsRank != rhsRank)
                             return lhsRank < rhsRank;
                         // 关掉排序开关时只分段不动段内顺序
                         return sortWithinSection && sortKey(lhs) < sortKey(rhs);
                     });

    int localCount = 0;
    int userCount = 0;
    int serverCount = 0;
    for (const NodeInfoItem &item : visible) {
        if (item.nodeKind == QLatin1String(kKindLocal))
            ++localCount;
        else if (item.nodeKind == QLatin1String(kKindServer))
            ++serverCount;
        else
            ++userCount;
    }

    // 段内行数写进每一行：段头由首行渲染，它只需要知道自己所在段有多长
    for (int i = 0; i < visible.size(); ++i) {
        NodeInfoItem &item = visible[i];
        if (item.nodeKind == QLatin1String(kKindLocal))
            item.sectionCount = localCount;
        else if (item.nodeKind == QLatin1String(kKindServer))
            item.sectionCount = serverCount;
        else
            item.sectionCount = userCount;
        // 首行 = 排序后的第一个，或与上一行类别不同
        item.startsSection = i == 0 || visible.at(i - 1).nodeKind != item.nodeKind;
    }

    replaceAll(std::move(visible));

    if (m_localNodesCount != localCount || m_userNodesCount != userCount
        || m_serverNodesCount != serverCount) {
        m_localNodesCount = localCount;
        m_userNodesCount = userCount;
        m_serverNodesCount = serverCount;
        emit countsChanged();
    }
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
        item.natTypeText = map.value(QLatin1String(kFieldNatType)).toString();
        item.rxBytes = map.value(QLatin1String(kFieldRxBytes)).toLongLong();
        item.txBytes = map.value(QLatin1String(kFieldTxBytes)).toLongLong();
        converted.append(item);
    }

    setItems(converted);
}
