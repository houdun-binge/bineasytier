/**
 * @file InstanceInfoDecoder.cpp
 * @brief daemon 运行信息的纯解码层实现
 */
#include "core/runtime/InstanceInfoDecoder.h"

#include <QByteArray>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QStringList>
#include <QVariantMap>

#include <algorithm>

namespace bineasytier::runtime {
namespace {

// 实例 JSON 的字段名集中在此。daemon 侧为 protobuf JSON，命名保持 snake_case。
constexpr char kFieldRoutes[] = "routes";
constexpr char kFieldPeers[] = "peers";
constexpr char kFieldMyNodeInfo[] = "my_node_info";
constexpr char kFieldEvents[] = "events";
constexpr char kFieldPeerId[] = "peer_id";
constexpr char kFieldConns[] = "conns";
constexpr char kFieldTunnel[] = "tunnel";
constexpr char kFieldTunnelType[] = "tunnel_type";
constexpr char kFieldStats[] = "stats";
constexpr char kFieldLatencyUs[] = "latency_us";
constexpr char kFieldRxBytes[] = "rx_bytes";
constexpr char kFieldTxBytes[] = "tx_bytes";
constexpr char kFieldVirtualIpv4[] = "virtual_ipv4";
constexpr char kFieldIpv4Addr[] = "ipv4_addr";
constexpr char kFieldAddress[] = "address";
constexpr char kFieldAddr[] = "addr";
constexpr char kFieldHostname[] = "hostname";
constexpr char kFieldListeners[] = "listeners";
constexpr char kFieldUrl[] = "url";
constexpr char kFieldPathLatency[] = "path_latency";
constexpr char kFieldFeatureFlag[] = "feature_flag";
constexpr char kFieldIsPublicServer[] = "is_public_server";
constexpr char kFieldStunInfo[] = "stun_info";
constexpr char kFieldUdpNatType[] = "udp_nat_type";
constexpr char kFieldTcpNatType[] = "tcp_nat_type";
constexpr char kFieldTime[] = "time";
constexpr char kFieldEvent[] = "event";

// 展示层字段名（与 NodeInfoModel / DaemonLogModel 的反序列化约定一致）
constexpr char kOutIsLocalNode[] = "isLocalNode";
constexpr char kOutVirtualIp[] = "virtualIp";
constexpr char kOutHostname[] = "hostname";
constexpr char kOutLatencyMs[] = "latencyMs";
constexpr char kOutConnType[] = "connType";
constexpr char kOutConnMethod[] = "connMethod";
constexpr char kOutProtocol[] = "protocol";
constexpr char kOutRxBytes[] = "rxBytes";
constexpr char kOutTxBytes[] = "txBytes";
constexpr char kOutNatType[] = "natType";
constexpr char kOutRawTimestamp[] = "rawTimestamp";
constexpr char kOutTimestamp[] = "timestamp";
constexpr char kOutMessage[] = "message";

// 连接类型取值，同时作为 NodeInfoModel 的过滤依据
constexpr char kConnLocal[] = "Local";
constexpr char kConnP2P[] = "P2P";
constexpr char kConnRelay[] = "Relay";
constexpr char kConnServer[] = "Server";

/// 单个 peer 连接的直接统计
struct PeerFacts {
    QStringList protocols; ///< 隧道协议（去重，保持出现顺序）
    int latencyMs = -1;    ///< 最小延迟；无法确定时为 -1
    qint64 rxBytes = 0;    ///< 该 peer 所有连接的累计接收
    qint64 txBytes = 0;    ///< 该 peer 所有连接的累计发送
};

/// peers 数组只提供直连节点的统计，中继节点不会出现在这里
QHash<qint64, PeerFacts> collectPeerFacts(const QJsonArray &peers, qint64 *totalRx, qint64 *totalTx)
{
    QHash<qint64, PeerFacts> facts;
    facts.reserve(peers.size());

    for (const QJsonValue &value : peers) {
        const QJsonObject peer = value.toObject();
        const qint64 peerId = peer.value(QLatin1String(kFieldPeerId)).toVariant().toLongLong();

        PeerFacts entry;
        int minLatencyUs = 0;

        for (const QJsonValue &connValue : peer.value(QLatin1String(kFieldConns)).toArray()) {
            const QJsonObject conn = connValue.toObject();

            const QString tunnel = conn.value(QLatin1String(kFieldTunnel))
                                       .toObject()
                                       .value(QLatin1String(kFieldTunnelType))
                                       .toString();
            if (!tunnel.isEmpty()) {
                const QString protocol = tunnel.toUpper();
                if (!entry.protocols.contains(protocol))
                    entry.protocols.append(protocol);
            }

            const QJsonObject stats = conn.value(QLatin1String(kFieldStats)).toObject();
            const int latencyUs = stats.value(QLatin1String(kFieldLatencyUs)).toInt();
            if (latencyUs > 0 && (minLatencyUs == 0 || latencyUs < minLatencyUs))
                minLatencyUs = latencyUs;

            entry.rxBytes += stats.value(QLatin1String(kFieldRxBytes)).toVariant().toLongLong();
            entry.txBytes += stats.value(QLatin1String(kFieldTxBytes)).toVariant().toLongLong();
        }

        entry.latencyMs = minLatencyUs > 0 ? minLatencyUs / 1000 : -1;
        *totalRx += entry.rxBytes;
        *totalTx += entry.txBytes;
        facts.insert(peerId, entry);
    }

    return facts;
}

/// 从 listeners 的 URL 前缀推出本机支持的隧道协议
QStringList localProtocols(const QJsonObject &myNodeInfo)
{
    QStringList protocols;
    const QJsonArray listeners = myNodeInfo.value(QLatin1String(kFieldListeners)).toArray();
    for (const QJsonValue &value : listeners) {
        const QString url = value.toObject().value(QLatin1String(kFieldUrl)).toString();
        if (!url.startsWith(QStringLiteral("tcp://")) && !url.startsWith(QStringLiteral("udp://")))
            continue;
        const QString protocol = url.section(QStringLiteral("://"), 0, 0).toUpper();
        if (!protocols.contains(protocol))
            protocols.append(protocol);
    }
    return protocols;
}

/// 地址对象形如 { "address": { "addr": <int> } }
quint32 readAddress(const QJsonValue &container)
{
    return container.toObject()
        .value(QLatin1String(kFieldAddress))
        .toObject()
        .value(QLatin1String(kFieldAddr))
        .toVariant()
        .toUInt();
}

/**
 * @brief NAT 类型枚举 → 行内短标签
 *
 * stun_info 同时给出 UDP / TCP 两套探测结果，P2P 打洞走 UDP，优先取 UDP；
 * UDP 尚未探测出来时退回 TCP。枚举值来自 EasyTier common.NatType，
 * 未知或空值返回空串，行内直接不渲染（比显示「未知」更安静）。
 */
QString natTypeText(const QJsonObject &stunInfo)
{
    QString raw = stunInfo.value(QLatin1String(kFieldUdpNatType)).toString();
    if (raw.isEmpty())
        raw = stunInfo.value(QLatin1String(kFieldTcpNatType)).toString();

    if (raw == QLatin1String("OpenInternet"))
        return QStringLiteral("公网");
    if (raw == QLatin1String("NoPAT"))
        return QStringLiteral("无端口转换");
    if (raw == QLatin1String("FullCone"))
        return QStringLiteral("全锥形");
    if (raw == QLatin1String("Restricted"))
        return QStringLiteral("地址受限");
    if (raw == QLatin1String("PortRestricted"))
        return QStringLiteral("端口受限");
    if (raw == QLatin1String("Symmetric"))
        return QStringLiteral("对称型");
    if (raw == QLatin1String("SymUdpFirewall"))
        return QStringLiteral("UDP 防火墙");
    if (raw == QLatin1String("SymmetricEasyInc"))
        return QStringLiteral("对称型+");
    if (raw == QLatin1String("SymmetricEasyDec"))
        return QStringLiteral("对称型-");
    return QString();
}

QVariantMap buildLocalNode(const QJsonObject &myNodeInfo, qint64 totalRx, qint64 totalTx)
{
    QVariantMap node;
    node[QLatin1String(kOutIsLocalNode)] = true;
    node[QLatin1String(kOutVirtualIp)] = ipv4Text(readAddress(myNodeInfo.value(QLatin1String(kFieldVirtualIpv4))));
    node[QLatin1String(kOutHostname)] = myNodeInfo.value(QLatin1String(kFieldHostname)).toString();
    node[QLatin1String(kOutLatencyMs)] = 0; // 本机没有往返延迟
    node[QLatin1String(kOutConnType)] = QLatin1String(kConnLocal);
    node[QLatin1String(kOutConnMethod)] = QLatin1String(kConnLocal);
    node[QLatin1String(kOutProtocol)] = localProtocols(myNodeInfo).join(QStringLiteral(","));
    const QString localNat = natTypeText(myNodeInfo.value(QLatin1String(kFieldStunInfo)).toObject());
    if (!localNat.isEmpty())
        node[QLatin1String(kOutNatType)] = localNat;
    // 本机流量即所有直连 peer 的合计
    node[QLatin1String(kOutRxBytes)] = totalRx;
    node[QLatin1String(kOutTxBytes)] = totalTx;
    return node;
}

QVariantMap buildRemoteNode(const QJsonObject &route, const QHash<qint64, PeerFacts> &peerFacts)
{
    const qint64 peerId = route.value(QLatin1String(kFieldPeerId)).toVariant().toLongLong();
    const auto facts = peerFacts.constFind(peerId);
    const bool direct = facts != peerFacts.constEnd();

    QVariantMap node;
    node[QLatin1String(kOutIsLocalNode)] = false;
    node[QLatin1String(kOutVirtualIp)] = ipv4Text(readAddress(route.value(QLatin1String(kFieldIpv4Addr))));
    node[QLatin1String(kOutHostname)] = route.value(QLatin1String(kFieldHostname)).toString();
    const QString remoteNat = natTypeText(route.value(QLatin1String(kFieldStunInfo)).toObject());
    if (!remoteNat.isEmpty())
        node[QLatin1String(kOutNatType)] = remoteNat;
    // 中继节点没有直连统计，按 0 处理
    node[QLatin1String(kOutRxBytes)] = direct ? facts->rxBytes : 0;
    node[QLatin1String(kOutTxBytes)] = direct ? facts->txBytes : 0;

    // 直连延迟以连接实测为准，缺失时退回路由路径延迟
    const int pathLatencyMs = route.value(QLatin1String(kFieldPathLatency)).toInt();
    node[QLatin1String(kOutLatencyMs)] = (direct && facts->latencyMs > 0) ? facts->latencyMs
                                                                         : pathLatencyMs;

    const bool isPublicServer = route.value(QLatin1String(kFieldFeatureFlag))
                                    .toObject()
                                    .value(QLatin1String(kFieldIsPublicServer))
                                    .toBool();

    // 三类节点的区别只在「是否公共服务器」和「是否有直连」，协议仅直连时有值
    if (isPublicServer) {
        node[QLatin1String(kOutConnType)] = QLatin1String(kConnServer);
        node[QLatin1String(kOutConnMethod)] = QLatin1String(kConnServer);
        if (direct)
            node[QLatin1String(kOutProtocol)] = facts->protocols.join(QStringLiteral(","));
    } else if (direct) {
        node[QLatin1String(kOutConnType)] = QLatin1String(kConnP2P);
        node[QLatin1String(kOutConnMethod)] = QLatin1String(kConnP2P);
        node[QLatin1String(kOutProtocol)] = facts->protocols.join(QStringLiteral(","));
    } else {
        node[QLatin1String(kOutConnType)] = QLatin1String(kConnRelay);
        node[QLatin1String(kOutConnMethod)] = QLatin1String(kConnRelay);
    }

    return node;
}

// ==================== 事件格式化 ====================
// 每个处理器返回空字符串表示「不认识这个形状」，由 describeEvent 回落到通用格式。

using EventFormatter = QString (*)(const QJsonValue &);

QString eventArg(const QJsonArray &args, int index)
{
    return index < args.size() ? args.at(index).toString() : QString();
}

QString formatTunDevice(const QJsonValue &data)
{
    return QStringLiteral("TUN 设备就绪: %1").arg(data.toString());
}

QString formatDhcpChange(const QJsonValue &data)
{
    if (!data.isArray())
        return QString();
    const QJsonArray args = data.toArray();
    const QString oldIp = args.isEmpty() ? QStringLiteral("无") : eventArg(args, 0);
    return QStringLiteral("DHCP IP 变更: %1 -> %2").arg(oldIp, eventArg(args, 1));
}

QString formatPeerAdded(const QJsonValue &data)
{
    return QStringLiteral("节点加入: ID=%1").arg(data.toVariant().toLongLong());
}

QString formatPeerRemoved(const QJsonValue &data)
{
    return QStringLiteral("节点离开: ID=%1").arg(data.toVariant().toLongLong());
}

QString formatPeerConnAdded(const QJsonValue &data)
{
    const QJsonObject conn = data.toObject();
    const QJsonObject tunnel = conn.value(QLatin1String(kFieldTunnel)).toObject();
    return QStringLiteral("连接建立: [%1] ID=%2 %3")
        .arg(tunnel.value(QLatin1String(kFieldTunnelType)).toString().toUpper(),
             QString::number(conn.value(QLatin1String(kFieldPeerId)).toVariant().toLongLong()),
             tunnel.value(QStringLiteral("remote_addr")).toObject().value(QLatin1String(kFieldUrl)).toString());
}

QString formatPeerConnRemoved(const QJsonValue &data)
{
    const QJsonObject conn = data.toObject();
    return QStringLiteral("连接断开: [%1] ID=%2")
        .arg(conn.value(QLatin1String(kFieldTunnel)).toObject().value(QLatin1String(kFieldTunnelType)).toString().toUpper(),
             QString::number(conn.value(QLatin1String(kFieldPeerId)).toVariant().toLongLong()));
}

QString formatConnecting(const QJsonValue &data)
{
    return QStringLiteral("正在连接: %1").arg(data.toString());
}

QString formatConnectError(const QJsonValue &data)
{
    if (!data.isArray())
        return QStringLiteral("连接错误: %1").arg(data.toString());
    const QJsonArray args = data.toArray();
    return QStringLiteral("连接错误: %1 - %2").arg(eventArg(args, 0), eventArg(args, 1));
}

QString formatConnectionAccepted(const QJsonValue &data)
{
    if (!data.isArray())
        return QString();
    const QJsonArray args = data.toArray();
    return QStringLiteral("连接接受: %1 <- %2").arg(eventArg(args, 0), eventArg(args, 1));
}

QString formatListenerAdded(const QJsonValue &data)
{
    return QStringLiteral("监听器添加: %1").arg(data.toString());
}

QString formatListenerRemoved(const QJsonValue &data)
{
    return QStringLiteral("监听器移除: %1").arg(data.toString());
}

QString formatProxyCidrs(const QJsonValue &data)
{
    // 事件参数为 [新增列表, 移除列表]；两者都为空时只报「更新」
    if (data.isArray()) {
        const QJsonArray args = data.toArray();
        auto joinAll = [](const QJsonValue &value) {
            QStringList items;
            for (const QJsonValue &item : value.toArray())
                items.append(item.toString());
            return items.join(QStringLiteral(", "));
        };
        const QString added = args.isEmpty() ? QString() : joinAll(args.at(0));
        const QString removed = args.size() > 1 ? joinAll(args.at(1)) : QString();
        if (!added.isEmpty())
            return QStringLiteral("子网代理添加: %1").arg(added);
        if (!removed.isEmpty())
            return QStringLiteral("子网代理移除: %1").arg(removed);
    }
    return QStringLiteral("子网代理更新");
}

/// 事件类型 → 处理器；新增事件只需在此加一行
struct EventRule {
    const char *type;
    EventFormatter format;
};

constexpr EventRule kEventRules[] = {
    {"TunDeviceReady", &formatTunDevice},
    {"DhcpIpv4Changed", &formatDhcpChange},
    {"PeerAdded", &formatPeerAdded},
    {"PeerRemoved", &formatPeerRemoved},
    {"PeerConnAdded", &formatPeerConnAdded},
    {"PeerConnRemoved", &formatPeerConnRemoved},
    {"Connecting", &formatConnecting},
    {"ConnectError", &formatConnectError},
    {"ConnectionAccepted", &formatConnectionAccepted},
    {"ListenerAdded", &formatListenerAdded},
    {"ListenerRemoved", &formatListenerRemoved},
    {"ProxyCidrsUpdated", &formatProxyCidrs},
};

/// 未识别事件：把原始数据压成单行 JSON 附在类型名后，便于排障
QString describeUnknownEvent(const QString &type, const QJsonValue &data)
{
    QString raw;
    if (data.isObject()) {
        raw = QString::fromUtf8(QJsonDocument(data.toObject()).toJson(QJsonDocument::Compact));
    } else if (data.isArray()) {
        raw = QString::fromUtf8(QJsonDocument(data.toArray()).toJson(QJsonDocument::Compact));
    } else {
        raw = data.toVariant().toString();
    }
    return QStringLiteral("%1: %2").arg(type, raw);
}

} // namespace

QString ipv4Text(quint32 address)
{
    return QStringLiteral("%1.%2.%3.%4")
        .arg((address >> 24) & 0xFF)
        .arg((address >> 16) & 0xFF)
        .arg((address >> 8) & 0xFF)
        .arg(address & 0xFF);
}

DecodedInstance decodeInstancePayload(const QString &base64Payload)
{
    DecodedInstance decoded;

    const QByteArray raw = QByteArray::fromBase64(base64Payload.toUtf8());
    QJsonParseError parseError{};
    const QJsonDocument document = QJsonDocument::fromJson(raw, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject())
        return decoded;

    const QJsonObject json = document.object();
    decoded.valid = true;
    decoded.nodes = decodeNodes(json);
    decoded.logs = decodeEvents(json);
    return decoded;
}

QVariantList decodeNodes(const QJsonObject &json)
{
    const QJsonArray routes = json.value(QLatin1String(kFieldRoutes)).toArray();
    if (routes.isEmpty())
        return {};

    const QJsonObject myNodeInfo = json.value(QLatin1String(kFieldMyNodeInfo)).toObject();
    const qint64 myPeerId = myNodeInfo.value(QLatin1String(kFieldPeerId)).toVariant().toLongLong();

    qint64 totalRx = 0;
    qint64 totalTx = 0;
    const QHash<qint64, PeerFacts> peerFacts =
        collectPeerFacts(json.value(QLatin1String(kFieldPeers)).toArray(), &totalRx, &totalTx);

    QVariantList nodes;
    nodes.reserve(routes.size() + 1);

    if (!myNodeInfo.isEmpty())
        nodes.append(buildLocalNode(myNodeInfo, totalRx, totalTx));

    for (const QJsonValue &value : routes) {
        const QJsonObject route = value.toObject();
        // 路由表包含自身，跳过以免本机节点重复出现
        if (route.value(QLatin1String(kFieldPeerId)).toVariant().toLongLong() == myPeerId)
            continue;
        nodes.append(buildRemoteNode(route, peerFacts));
    }

    return nodes;
}

QVariantList decodeEvents(const QJsonObject &json)
{
    QVariantList entries;

    for (const QJsonValue &value : json.value(QLatin1String(kFieldEvents)).toArray()) {
        QJsonParseError parseError{};
        const QJsonDocument document = QJsonDocument::fromJson(value.toString().toUtf8(), &parseError);
        if (parseError.error != QJsonParseError::NoError || !document.isObject())
            continue;

        const QJsonObject wrapper = document.object();
        const QJsonObject event = wrapper.value(QLatin1String(kFieldEvent)).toObject();
        const QStringList types = event.keys();
        if (types.isEmpty())
            continue;

        const QString type = types.first();
        const QString message = describeEvent(type, event.value(type));
        if (message.isEmpty())
            continue;

        const QString rawTime = wrapper.value(QLatin1String(kFieldTime)).toString();
        QVariantMap entry;
        entry[QLatin1String(kOutRawTimestamp)] = rawTime;
        entry[QLatin1String(kOutTimestamp)] = formatEventTime(rawTime);
        entry[QLatin1String(kOutMessage)] = message;
        entries.append(entry);
    }

    // daemon 按最新在前推送，UI 需要时间升序
    std::reverse(entries.begin(), entries.end());
    return entries;
}

QString describeEvent(const QString &type, const QJsonValue &data)
{
    for (const auto &rule : kEventRules) {
        if (type != QLatin1String(rule.type))
            continue;
        const QString description = rule.format(data);
        return description.isEmpty() ? describeUnknownEvent(type, data) : description;
    }
    return describeUnknownEvent(type, data);
}

QString formatEventTime(const QString &isoTimestamp)
{
    const int tIndex = isoTimestamp.indexOf(QLatin1Char('T'));
    if (tIndex < 0)
        return isoTimestamp;

    const QStringList dateParts = isoTimestamp.left(tIndex).split(QLatin1Char('-'));
    const QString datePart = dateParts.size() >= 3
                                 ? dateParts.at(1) + QLatin1Char('-') + dateParts.at(2)
                                 : isoTimestamp.left(tIndex);

    // 秒之后可能还有小数或时区，只取到秒
    const QString timePart = isoTimestamp.mid(tIndex + 1, 8);
    return datePart + QLatin1Char(' ') + timePart;
}

} // namespace bineasytier::runtime
