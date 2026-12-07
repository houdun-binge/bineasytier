/**
 * @file NetworkConf.cpp
 * @brief NetworkConf 实现：字段表驱动的双向序列化。
 *
 * 为什么用宏表：配置有 60 余个标量字段，原实现把同一份字段清单抄了两遍
 * （toFieldMap 写一遍、fromFieldMap 再写一遍）。只要有人新增字段时漏掉
 * 一边，就会出现"保存后丢失"的静默缺陷。现在字段只在一处声明，
 * 读写两侧共用，类型与默认值也一并携带。
 */
#include "NetworkConf.h"

namespace {

/**
 * @brief 文本字段：成员名、存储键、缺省值。
 *
 * 注意存储键是 snake_case，与导出的 TOML 键一致，
 * 因此不需要维护"数据库列名 → TOML 键"的第二套映射。
 */
#define BINEASYTIER_TEXT_FIELDS(X)                              \
    X(hostname, "hostname", QString())                     \
    X(networkName, "network_name", QString())              \
    X(networkSecret, "network_secret", QString())          \
    X(ipv4, "ipv4", QString())                             \
    X(encryptionAlgorithm, "encryption_algorithm", QString()) \
    X(defaultProtocol, "default_protocol", QString())      \
    X(devName, "dev_name", QString())                      \
    X(foreignNetworkWhitelist, "foreign_network_whitelist", QString()) \
    X(localPrivateKey, "local_private_key", QString())     \
    X(credentialFile, "credential_file", QString())

/** @brief 开关字段：成员名、存储键、缺省值。 */
#define BINEASYTIER_FLAG_FIELDS(X)                                        \
    X(dhcp, "dhcp", true)                                           \
    X(latencyFirst, "latency_first", false)                         \
    X(privateMode, "private_mode", true)                            \
    X(enableEncryption, "enable_encryption", true)                  \
    X(noTun, "no_tun", false)                                       \
    X(enableKcpProxy, "enable_kcp_proxy", false)                    \
    X(disableKcpInput, "disable_kcp_input", false)                  \
    X(enableQuicProxy, "enable_quic_proxy", false)                  \
    X(disableQuicInput, "disable_quic_input", false)                \
    X(disableRelayKcp, "disable_relay_kcp", false)                  \
    X(disableRelayQuic, "disable_relay_quic", false)                \
    X(enableRelayForeignNetworkKcp, "enable_relay_foreign_network_kcp", false) \
    X(enableRelayForeignNetworkQuic, "enable_relay_foreign_network_quic", false) \
    X(disableUdpHolePunching, "disable_udp_hole_punching", false)   \
    X(disableTcpHolePunching, "disable_tcp_hole_punching", false)   \
    X(disableUpnp, "disable_upnp", false)                           \
    X(needP2p, "need_p2p", false)                                   \
    X(lazyP2p, "lazy_p2p", false)                                   \
    X(p2pOnly, "p2p_only", false)                                   \
    X(disableP2p, "disable_p2p", false)                             \
    X(disableSymHolePunching, "disable_sym_hole_punching", false)   \
    X(relayAllPeerRpc, "relay_all_peer_rpc", false)                 \
    X(bindDevice, "bind_device", true)                              \
    X(multiThread, "multi_thread", true)                            \
    X(useSmoltcp, "use_smoltcp", false)                             \
    X(enableIpv6, "enable_ipv6", true)                              \
    X(enableExitNode, "enable_exit_node", false)                    \
    X(systemForwarding, "system_forwarding", false)                 \
    X(acceptDns, "accept_dns", false)                               \
    X(enableForeignNetworkWhitelist, "enable_foreign_network_whitelist", false) \
    X(secureModeEnabled, "secure_mode_enabled", false)

/** @brief 字符串列表字段：成员名、存储键。 */
#define BINEASYTIER_LIST_FIELDS(X)                \
    X(listenAddresses, "listen_addresses")  \
    X(customRoutes, "custom_routes")        \
    X(exitNodes, "exit_nodes")

/** @brief 整型字段：成员名、存储键、缺省值。 */
#define BINEASYTIER_INT_FIELDS(X) X(mtu, "mtu", 1380)

// ---- 服务器列表 -------------------------------------------------------

QVariantList packServers(const QVector<ServerPeer> &servers)
{
    QVariantList out;
    out.reserve(servers.size());
    for (const ServerPeer &peer : servers) {
        const QString uri = peer.uri.trimmed();
        if (uri.isEmpty()) {
            // 表单里允许留空行，落库前丢弃，避免出现 uri 为空的僵尸节点
            continue;
        }
        QVariantMap item;
        item[QStringLiteral("uri")] = uri;
        if (!peer.publicKey.isEmpty()) {
            item[QStringLiteral("public_key")] = peer.publicKey;
        }
        out.append(item);
    }
    return out;
}

QVector<ServerPeer> unpackServers(const QVariant &raw)
{
    QVector<ServerPeer> out;

    // 旧格式：["tcp://a:11010", ...]，只有地址没有公钥
    if (raw.metaType() == QMetaType(QMetaType::QStringList)) {
        const QStringList uris = raw.toStringList();
        for (const QString &uri : uris) {
            const QString trimmed = uri.trimmed();
            if (!trimmed.isEmpty()) {
                out.append({trimmed, QString()});
            }
        }
        return out;
    }

    const QVariantList items = raw.toList();
    out.reserve(items.size());
    for (const QVariant &item : items) {
        const QVariantMap map = item.toMap();
        ServerPeer peer;
        peer.uri = map.value(QStringLiteral("uri")).toString().trimmed();
        peer.publicKey = map.value(QStringLiteral("public_key")).toString().trimmed();
        if (!peer.uri.isEmpty()) {
            out.append(peer);
        }
    }
    return out;
}

// ---- 代理子网 ---------------------------------------------------------

QVariantList packProxyNetworks(const QVector<ProxyNetwork> &networks)
{
    QVariantList out;
    out.reserve(networks.size());
    for (const ProxyNetwork &network : networks) {
        const QString cidr = network.cidr.trimmed();
        if (cidr.isEmpty()) {
            continue;
        }
        QVariantMap item;
        item[QStringLiteral("cidr")] = cidr;
        const QString mapped = network.mappedCidr.trimmed();
        if (!mapped.isEmpty()) {
            item[QStringLiteral("mapped_cidr")] = mapped;
        }
        item[QStringLiteral("allow")] = network.allow;
        out.append(item);
    }
    return out;
}

QVector<ProxyNetwork> unpackProxyNetworks(const QVariant &raw)
{
    QVector<ProxyNetwork> out;
    const QVariantList items = raw.toList();
    out.reserve(items.size());
    for (const QVariant &item : items) {
        const QVariantMap map = item.toMap();
        ProxyNetwork network;
        network.cidr = map.value(QStringLiteral("cidr")).toString().trimmed();
        network.mappedCidr = map.value(QStringLiteral("mapped_cidr")).toString().trimmed();
        // allow 允许存成 QStringList 或 QVariantList，逐元素取样
        const QVariant allow = map.value(QStringLiteral("allow"));
        if (allow.metaType() == QMetaType(QMetaType::QStringList)) {
            network.allow = allow.toStringList();
        } else if (allow.metaType() == QMetaType(QMetaType::QVariantList)) {
            QStringList list;
            const QVariantList values = allow.toList();
            for (const QVariant &value : values) {
                list.append(value.toString());
            }
            network.allow = list;
        }
        if (!network.cidr.isEmpty()) {
            out.append(network);
        }
    }
    return out;
}

} // namespace

// ============================================================
//  构造与访问器
// ============================================================

NetworkConf::NetworkConf(const QString &instanceName)
    : m_instanceName(instanceName)
    // 与既有约定保持一致：新对象不算脏，由调用方在真正改动后置脏。
    // 这样 repository 的"仅在脏时写库"逻辑不必区分新建与加载。
    , m_dirty(false)
{
    applyDefaults(*this);
}

QString NetworkConf::instanceName() const
{
    return m_instanceName;
}

void NetworkConf::setInstanceName(const QString &name)
{
    if (m_instanceName == name) {
        return;
    }
    m_instanceName = name;
    m_dirty = true;
}

bool NetworkConf::dirty() const
{
    return m_dirty;
}

void NetworkConf::markClean()
{
    m_dirty = false;
}

void NetworkConf::markDirty()
{
    m_dirty = true;
}

// ============================================================
//  默认值
// ============================================================

void NetworkConf::applyDefaults(NetworkConf &conf)
{
    // 只补空值：用户显式选择的算法与协议必须保留
    if (conf.encryptionAlgorithm.isEmpty()) {
        conf.encryptionAlgorithm = QStringLiteral("aes-gcm");
    }
    if (conf.defaultProtocol.isEmpty()) {
        conf.defaultProtocol = QStringLiteral("tcp");
    }
}

// ============================================================
//  序列化
// ============================================================

QVariantMap NetworkConf::toFieldMap() const
{
    QVariantMap map;

    // 标量：键与成员一一对应，写入侧不需要再做类型判断
#define BINEASYTIER_WRITE_TEXT(member, key, def) map[QStringLiteral(key)] = member;
#define BINEASYTIER_WRITE_FLAG(member, key, def) map[QStringLiteral(key)] = member;
#define BINEASYTIER_WRITE_INT(member, key, def) map[QStringLiteral(key)] = member;
#define BINEASYTIER_WRITE_LIST(member, key) map[QStringLiteral(key)] = QVariant::fromValue(member);
    BINEASYTIER_TEXT_FIELDS(BINEASYTIER_WRITE_TEXT)
    BINEASYTIER_FLAG_FIELDS(BINEASYTIER_WRITE_FLAG)
    BINEASYTIER_INT_FIELDS(BINEASYTIER_WRITE_INT)
    BINEASYTIER_LIST_FIELDS(BINEASYTIER_WRITE_LIST)
#undef BINEASYTIER_WRITE_TEXT
#undef BINEASYTIER_WRITE_FLAG
#undef BINEASYTIER_WRITE_INT
#undef BINEASYTIER_WRITE_LIST

    // 嵌套结构：规则集中在 pack 函数里
    map[QStringLiteral("servers")] = packServers(servers);
    map[QStringLiteral("proxy_networks")] = packProxyNetworks(proxyNetworks);

    return map;
}

NetworkConf NetworkConf::fromFieldMap(const QVariantMap &map, const QString &instanceName)
{
    NetworkConf conf(instanceName);

    // 缺失键必须回落到默认值而不是零值：旧版本记录里没有 mtu 时，
    // 按 0 处理会把链路直接打断。
#define BINEASYTIER_READ_TEXT(member, key, def) \
    conf.member = map.contains(QStringLiteral(key)) ? map.value(QStringLiteral(key)).toString() : def;
#define BINEASYTIER_READ_FLAG(member, key, def) \
    conf.member = map.contains(QStringLiteral(key)) ? map.value(QStringLiteral(key)).toBool() : def;
#define BINEASYTIER_READ_INT(member, key, def) \
    conf.member = map.contains(QStringLiteral(key)) ? map.value(QStringLiteral(key)).toInt() : def;
#define BINEASYTIER_READ_LIST(member, key) conf.member = toStringList(map.value(QStringLiteral(key)));
    BINEASYTIER_TEXT_FIELDS(BINEASYTIER_READ_TEXT)
    BINEASYTIER_FLAG_FIELDS(BINEASYTIER_READ_FLAG)
    BINEASYTIER_INT_FIELDS(BINEASYTIER_READ_INT)
    BINEASYTIER_LIST_FIELDS(BINEASYTIER_READ_LIST)
#undef BINEASYTIER_READ_TEXT
#undef BINEASYTIER_READ_FLAG
#undef BINEASYTIER_READ_INT
#undef BINEASYTIER_READ_LIST

    conf.servers = unpackServers(map.value(QStringLiteral("servers")));
    conf.proxyNetworks = unpackProxyNetworks(map.value(QStringLiteral("proxy_networks")));

    applyDefaults(conf);
    conf.markClean();
    return conf;
}

// ============================================================
//  工具
// ============================================================

QStringList NetworkConf::toStringList(const QVariant &v)
{
    if (!v.isValid() || v.isNull()) {
        return {};
    }

    if (v.metaType() == QMetaType(QMetaType::QStringList)) {
        return v.toStringList();
    }

    if (v.metaType() == QMetaType(QMetaType::QVariantList)) {
        QStringList out;
        const QVariantList values = v.toList();
        out.reserve(values.size());
        for (const QVariant &value : values) {
            out.append(value.toString());
        }
        return out;
    }

    // 其它类型不做隐式猜测：宁可丢字段也不要写进脏数据
    return {};
}
