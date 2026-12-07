/**
 * @file NetworkConfToml.cpp
 * @brief NetworkConf ↔ EasyTier TOML 的双向转换。
 *
 * 结构决策：
 * - `[flags]` 节有三十余个开关，且键名与成员名并非一一对应
 *   （如 proxy_forward_by_system → systemForwarding）。这里用一张
 *   有序的字段表同时驱动读写两侧，键名、成员指针、默认值都只声明一次。
 * - 默认值不另写一份常量，直接取默认构造对象上的同名字段。
 *   这样一旦有人改了 NetworkConf 的成员初始值，TOML 的"是否输出"判断
 *   会自动跟着变，不会出现两处默认值打架。
 * - 输出顺序按原样保留：TOML 的节顺序会影响人读与 diff，
 *   字段表严格按既有顺序排列。
 */
#include "NetworkConfToml.h"

#include "config/X25519KeyHelper.h"
#include "log/LogBus.h"

#include <QSet>
#include <toml.hpp>

namespace {

// ============================================================
//  字符串与列表
// ============================================================

/** @brief 转义并加双引号，得到合法的 TOML 字符串字面量。 */
QString quoted(const QString &value)
{
    QString escaped = value;
    escaped.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
    escaped.replace(QLatin1Char('"'), QStringLiteral("\\\""));
    escaped.replace(QLatin1Char('\n'), QStringLiteral("\\n"));
    return QLatin1Char('"') + escaped + QLatin1Char('"');
}

/** @brief 内联数组；全为空项时返回空串，调用方据此跳过该行。 */
QString inlineArray(const QStringList &values)
{
    QStringList items;
    for (const QString &value : values) {
        const QString trimmed = value.trimmed();
        if (!trimmed.isEmpty()) {
            items << quoted(trimmed);
        }
    }
    if (items.isEmpty()) {
        return {};
    }
    return QStringLiteral("[%1]").arg(items.join(QStringLiteral(", ")));
}

QStringList defaultProxyAllow()
{
    return {QStringLiteral("tcp"), QStringLiteral("udp"), QStringLiteral("icmp")};
}

/** @brief 判断 allow 是否等于默认三协议（是则不必写进 TOML）。 */
bool isDefaultProxyAllow(const QStringList &allow)
{
    const QSet<QString> values(allow.cbegin(), allow.cend());
    return values.size() == 3 && values.contains(QStringLiteral("tcp"))
        && values.contains(QStringLiteral("udp")) && values.contains(QStringLiteral("icmp"));
}

// ============================================================
//  [flags] 字段表
// ============================================================

/**
 * @brief 一个 flags 条目。
 *
 * 三种类型共用一个结构体，是为了让字段表保持文件中的原始顺序 ——
 * 拆成 bool/text/int 三张表虽然类型更干净，但输出顺序会被打乱，
 * 导出的 TOML 会和用户手上的旧文件对不上。
 */
struct FlagEntry {
    enum class Kind { Bool, Text, Integer };

    const char *key;
    Kind kind;
    bool NetworkConf::*boolField = nullptr;
    QString NetworkConf::*textField = nullptr;
    int NetworkConf::*intField = nullptr;
    bool alwaysWrite = false; ///< true 表示即使等于默认值也输出
};

/** @brief 顺序即输出顺序，勿随意调整。 */
const FlagEntry kFlagSection[] = {
    {"enable_encryption", FlagEntry::Kind::Bool, &NetworkConf::enableEncryption},
    {"encryption_algorithm", FlagEntry::Kind::Text, nullptr, &NetworkConf::encryptionAlgorithm},
    {"latency_first", FlagEntry::Kind::Bool, &NetworkConf::latencyFirst},
    {"private_mode", FlagEntry::Kind::Bool, &NetworkConf::privateMode},
    {"no_tun", FlagEntry::Kind::Bool, &NetworkConf::noTun},
    {"mtu", FlagEntry::Kind::Integer, nullptr, nullptr, &NetworkConf::mtu, true},
    {"enable_kcp_proxy", FlagEntry::Kind::Bool, &NetworkConf::enableKcpProxy},
    {"disable_kcp_input", FlagEntry::Kind::Bool, &NetworkConf::disableKcpInput},
    {"enable_quic_proxy", FlagEntry::Kind::Bool, &NetworkConf::enableQuicProxy},
    {"disable_quic_input", FlagEntry::Kind::Bool, &NetworkConf::disableQuicInput},
    {"disable_relay_kcp", FlagEntry::Kind::Bool, &NetworkConf::disableRelayKcp},
    {"disable_relay_quic", FlagEntry::Kind::Bool, &NetworkConf::disableRelayQuic},
    {"enable_relay_foreign_network_kcp", FlagEntry::Kind::Bool,
     &NetworkConf::enableRelayForeignNetworkKcp},
    {"enable_relay_foreign_network_quic", FlagEntry::Kind::Bool,
     &NetworkConf::enableRelayForeignNetworkQuic},
    {"disable_udp_hole_punching", FlagEntry::Kind::Bool, &NetworkConf::disableUdpHolePunching},
    {"disable_tcp_hole_punching", FlagEntry::Kind::Bool, &NetworkConf::disableTcpHolePunching},
    {"disable_upnp", FlagEntry::Kind::Bool, &NetworkConf::disableUpnp},
    {"need_p2p", FlagEntry::Kind::Bool, &NetworkConf::needP2p},
    {"lazy_p2p", FlagEntry::Kind::Bool, &NetworkConf::lazyP2p},
    {"p2p_only", FlagEntry::Kind::Bool, &NetworkConf::p2pOnly},
    {"disable_p2p", FlagEntry::Kind::Bool, &NetworkConf::disableP2p},
    {"disable_sym_hole_punching", FlagEntry::Kind::Bool, &NetworkConf::disableSymHolePunching},
    {"relay_all_peer_rpc", FlagEntry::Kind::Bool, &NetworkConf::relayAllPeerRpc},
    {"bind_device", FlagEntry::Kind::Bool, &NetworkConf::bindDevice},
    {"multi_thread", FlagEntry::Kind::Bool, &NetworkConf::multiThread},
    {"use_smoltcp", FlagEntry::Kind::Bool, &NetworkConf::useSmoltcp},
    {"enable_ipv6", FlagEntry::Kind::Bool, &NetworkConf::enableIpv6},
    {"dev_name", FlagEntry::Kind::Text, nullptr, &NetworkConf::devName},
    {"enable_exit_node", FlagEntry::Kind::Bool, &NetworkConf::enableExitNode},
    {"proxy_forward_by_system", FlagEntry::Kind::Bool, &NetworkConf::systemForwarding},
    {"accept_dns", FlagEntry::Kind::Bool, &NetworkConf::acceptDns},
    {"default_protocol", FlagEntry::Kind::Text, nullptr, &NetworkConf::defaultProtocol},
};

/** @brief 默认配置，所有"是否等于默认值"的比较都以它为准。 */
const NetworkConf &defaults()
{
    static const NetworkConf instance;
    return instance;
}

// ============================================================
//  toml11 读取辅助
// ============================================================

QString readString(const toml::table &table, const char *key)
{
    if (const auto value = table[key].value<std::string>()) {
        return QString::fromStdString(*value);
    }
    return {};
}

bool readBool(const toml::table &table, const char *key, bool fallback = false)
{
    if (const auto value = table[key].value<bool>()) {
        return *value;
    }
    return fallback;
}

int readInt(const toml::table &table, const char *key, int fallback = 0)
{
    if (const auto value = table[key].value<int64_t>()) {
        return static_cast<int>(*value);
    }
    return fallback;
}

/** @brief 读取字符串数组；非数组时返回空列表。 */
QStringList readStringArray(const toml::table &table, const char *key)
{
    QStringList out;
    if (const auto array = table[key].as_array()) {
        for (const auto &element : *array) {
            if (const auto text = element.value<std::string>()) {
                out.append(QString::fromStdString(*text));
            }
        }
    }
    return out;
}

/** @brief 把解析异常收敛成日志，避免上层到处写 try/catch。 */
bool parseToml(const QString &text, toml::table *out)
{
    try {
        *out = toml::parse(text.toStdString());
        return true;
    } catch (const toml::parse_error &error) {
        bineasytier::log::warning(bineasytier::log::Channel::Config,
                            QStringLiteral("TOML 语法错误：%1").arg(QString::fromUtf8(error.what())),
                            QStringLiteral("NetworkConfToml"));
    } catch (const std::exception &error) {
        bineasytier::log::warning(bineasytier::log::Channel::Config,
                            QStringLiteral("TOML 解析异常：%1").arg(QString::fromUtf8(error.what())),
                            QStringLiteral("NetworkConfToml"));
    }
    return false;
}

// ============================================================
//  节
// ============================================================

void writeRoot(QStringList &lines, const NetworkConf &conf, bool includeInstanceName)
{
    if (includeInstanceName) {
        lines << QStringLiteral("instance_name = %1").arg(quoted(conf.instanceName()));
    }
    if (!conf.hostname.isEmpty()) {
        lines << QStringLiteral("hostname = %1").arg(quoted(conf.hostname));
    }

    // dhcp 必须显式写出：daemon 需要它来决定是否使用 ipv4
    lines << QStringLiteral("dhcp = %1").arg(conf.dhcp ? QStringLiteral("true") : QStringLiteral("false"));
    if (!conf.dhcp && !conf.ipv4.isEmpty()) {
        lines << QStringLiteral("ipv4 = %1").arg(quoted(conf.ipv4));
    }

    // 数组字段必须位于任何 [table] / [[array]] 之前，否则会被归到上一个节里
    const struct
    {
        const char *key;
        const QStringList &values;
    } arrays[] = {
        {"listeners", conf.listenAddresses},
        {"exit_nodes", conf.exitNodes},
        {"routes", conf.customRoutes},
    };
    for (const auto &entry : arrays) {
        const QString value = inlineArray(entry.values);
        if (!value.isEmpty()) {
            lines << QStringLiteral("%1 = %2").arg(QLatin1String(entry.key), value);
        }
    }

    if (!conf.credentialFile.isEmpty()) {
        lines << QStringLiteral("credential_file = %1").arg(quoted(conf.credentialFile));
    }
}

void writeSecureMode(QStringList &lines, const NetworkConf &conf)
{
    if (!conf.secureModeEnabled) {
        return;
    }

    lines << QString();
    lines << QStringLiteral("[secure_mode]");
    lines << QStringLiteral("enabled = true");

    // 私钥缺失时临时生成一对：daemon 侧要求 secure_mode 必须带密钥。
    // 生成的私钥只进本次输出，不回写配置对象，避免悄悄改掉用户的数据。
    QString privateKey = conf.localPrivateKey;
    if (privateKey.isEmpty()) {
        privateKey = X25519KeyHelper::generatePrivateKeyBase64();
    }
    if (privateKey.isEmpty()) {
        return;
    }

    lines << QStringLiteral("local_private_key = %1").arg(quoted(privateKey));
    QString publicKey;
    if (X25519KeyHelper::derivePublicKeyBase64(privateKey, &publicKey)) {
        lines << QStringLiteral("local_public_key = %1").arg(quoted(publicKey));
    } else {
        bineasytier::log::warning(bineasytier::log::Channel::Config,
                            QStringLiteral("安全模式私钥无效，已跳过 local_public_key"),
                            QStringLiteral("NetworkConfToml"));
    }
}

void writeNetworkIdentity(QStringList &lines, const NetworkConf &conf)
{
    lines << QString();
    lines << QStringLiteral("[network_identity]");
    // network_name 在 daemon 侧是必填项，缺省回落为 default
    const QString name = conf.networkName.isEmpty() ? QStringLiteral("default") : conf.networkName;
    lines << QStringLiteral("network_name = %1").arg(quoted(name));
    if (!conf.networkSecret.isEmpty()) {
        lines << QStringLiteral("network_secret = %1").arg(quoted(conf.networkSecret));
    }
}

void writePeers(QStringList &lines, const NetworkConf &conf)
{
    for (const ServerPeer &peer : conf.servers) {
        const QString uri = peer.uri.trimmed();
        if (uri.isEmpty()) {
            continue;
        }
        lines << QString();
        lines << QStringLiteral("[[peer]]");
        lines << QStringLiteral("uri = %1").arg(quoted(uri));
        if (!peer.publicKey.isEmpty()) {
            lines << QStringLiteral("peer_public_key = %1").arg(quoted(peer.publicKey));
        }
    }
}

void writeProxyNetworks(QStringList &lines, const NetworkConf &conf)
{
    for (const ProxyNetwork &network : conf.proxyNetworks) {
        const QString cidr = network.cidr.trimmed();
        if (cidr.isEmpty()) {
            continue;
        }
        lines << QString();
        lines << QStringLiteral("[[proxy_network]]");
        lines << QStringLiteral("cidr = %1").arg(quoted(cidr));

        const QString mapped = network.mappedCidr.trimmed();
        if (!mapped.isEmpty()) {
            lines << QStringLiteral("mapped_cidr = %1").arg(quoted(mapped));
        }
        // 默认三协议是 daemon 的隐含行为，写出来只是噪音
        if (!isDefaultProxyAllow(network.allow)) {
            const QString allow = inlineArray(network.allow);
            if (!allow.isEmpty()) {
                lines << QStringLiteral("allow = %1").arg(allow);
            }
        }
    }
}

void writeFlags(QStringList &lines, const NetworkConf &conf)
{
    lines << QString();
    lines << QStringLiteral("[flags]");

    const NetworkConf &base = defaults();
    for (const FlagEntry &entry : kFlagSection) {
        switch (entry.kind) {
        case FlagEntry::Kind::Bool: {
            const bool value = conf.*(entry.boolField);
            if (entry.alwaysWrite || value != base.*(entry.boolField)) {
                lines << QStringLiteral("%1 = %2")
                             .arg(QLatin1String(entry.key),
                                  value ? QStringLiteral("true") : QStringLiteral("false"));
            }
            break;
        }
        case FlagEntry::Kind::Text: {
            const QString value = conf.*(entry.textField);
            if (!value.isEmpty()) {
                lines << QStringLiteral("%1 = %2").arg(QLatin1String(entry.key), quoted(value));
            }
            break;
        }
        case FlagEntry::Kind::Integer:
            lines << QStringLiteral("%1 = %2")
                         .arg(QLatin1String(entry.key))
                         .arg(conf.*(entry.intField));
            break;
        }
    }

    // 白名单是"开关 + 内容"两个字段，无法用单条表项表达，单独处理
    if (conf.enableForeignNetworkWhitelist && !conf.foreignNetworkWhitelist.isEmpty()) {
        lines << QStringLiteral("relay_network_whitelist = %1").arg(quoted(conf.foreignNetworkWhitelist));
    }
}

void readRoot(const toml::table &table, NetworkConf &conf)
{
    // instance_name 刻意不从文件读：导入时由调用方分配，避免两处同名实例
    conf.hostname = readString(table, "hostname");
    conf.dhcp = readBool(table, "dhcp", true);
    conf.ipv4 = readString(table, "ipv4");
    conf.credentialFile = readString(table, "credential_file");

    conf.listenAddresses = readStringArray(table, "listeners");
    conf.exitNodes = readStringArray(table, "exit_nodes");
    conf.customRoutes = readStringArray(table, "routes");
}

void readNetworkIdentity(const toml::table &table, NetworkConf &conf)
{
    const auto identity = table["network_identity"].as_table();
    if (!identity) {
        return;
    }
    conf.networkName = readString(*identity, "network_name");
    conf.networkSecret = readString(*identity, "network_secret");
}

void readPeers(const toml::table &table, NetworkConf &conf)
{
    const auto peers = table["peer"].as_array();
    if (!peers) {
        return;
    }
    for (const auto &node : *peers) {
        const auto peerTable = node.as_table();
        if (!peerTable) {
            continue;
        }
        // uri 是必填项：缺 uri 的块直接丢弃，避免产生连不上的空节点
        const QString uri = readString(*peerTable, "uri");
        if (uri.isEmpty()) {
            continue;
        }
        ServerPeer peer;
        peer.uri = uri;
        peer.publicKey = readString(*peerTable, "peer_public_key");
        conf.servers.append(peer);
    }
}

void readProxyNetworks(const toml::table &table, NetworkConf &conf)
{
    const auto networks = table["proxy_network"].as_array();
    if (!networks) {
        return;
    }
    for (const auto &node : *networks) {
        const auto networkTable = node.as_table();
        if (!networkTable) {
            continue;
        }
        const QString cidr = readString(*networkTable, "cidr");
        if (cidr.isEmpty()) {
            continue;
        }
        ProxyNetwork network;
        network.cidr = cidr;
        network.mappedCidr = readString(*networkTable, "mapped_cidr");
        network.allow = readStringArray(*networkTable, "allow");
        if (network.allow.isEmpty()) {
            // 未写 allow 等价于放行全部三种协议
            network.allow = defaultProxyAllow();
        }
        conf.proxyNetworks.append(network);
    }
}

void readFlags(const toml::table &table, NetworkConf &conf)
{
    const auto flags = table["flags"].as_table();
    if (!flags) {
        return;
    }

    const NetworkConf &base = defaults();
    for (const FlagEntry &entry : kFlagSection) {
        switch (entry.kind) {
        case FlagEntry::Kind::Bool:
            conf.*(entry.boolField) = readBool(*flags, entry.key, base.*(entry.boolField));
            break;
        case FlagEntry::Kind::Text:
            conf.*(entry.textField) = readString(*flags, entry.key);
            break;
        case FlagEntry::Kind::Integer:
            conf.*(entry.intField) = readInt(*flags, entry.key, base.*(entry.intField));
            break;
        }
    }

    // 旧文件里只要有白名单内容就视为已启用
    const QString whitelist = readString(*flags, "relay_network_whitelist");
    if (!whitelist.isEmpty()) {
        conf.enableForeignNetworkWhitelist = true;
        conf.foreignNetworkWhitelist = whitelist;
    }
}

void readSecureMode(const toml::table &table, NetworkConf &conf)
{
    const auto section = table["secure_mode"].as_table();
    if (!section) {
        return;
    }
    conf.secureModeEnabled = readBool(*section, "enabled");
    conf.localPrivateKey = readString(*section, "local_private_key");
}

} // namespace

namespace NetworkConfToml {

QString toToml(const NetworkConf &conf, bool includeInstanceName)
{
    QStringList lines;
    writeRoot(lines, conf, includeInstanceName);
    writeSecureMode(lines, conf);
    writeNetworkIdentity(lines, conf);
    writePeers(lines, conf);
    writeProxyNetworks(lines, conf);
    writeFlags(lines, conf);

    return lines.join(QLatin1Char('\n')) + QLatin1Char('\n');
}

NetworkConf fromToml(const QString &toml, const QString &instanceName)
{
    NetworkConf conf(instanceName);

    toml::table table;
    if (!parseToml(toml, &table)) {
        // 解析失败的返回值与"空文件"一致，由调用方通过校验器兜底提示
        return conf;
    }

    readRoot(table, conf);
    readNetworkIdentity(table, conf);
    readPeers(table, conf);
    readProxyNetworks(table, conf);
    readFlags(table, conf);
    readSecureMode(table, conf);

    NetworkConf::applyDefaults(conf);
    conf.markClean();
    return conf;
}

bool checkSyntax(const QString &toml, QString *error)
{
    if (error) {
        error->clear();
    }
    try {
        // 只解析不构造：这一步的产物会被丢弃，目的是把语法错误提前暴露
        toml::parse(toml.toStdString());
        return true;
    } catch (const std::exception &exception) {
        if (error) {
            *error = QString::fromUtf8(exception.what());
        }
        return false;
    }
}

} // namespace NetworkConfToml
