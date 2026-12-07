/**
 * @file ConfigFormSchema.cpp
 * @brief 表单结构元数据的构造。字段顺序与显示名沿用原 NetworkOptions.qml 的静态布局。
 */
#include "core/viewmodels/ConfigFormSchema.h"

#include <QCoreApplication>
#include <QString>
#include <QVariantMap>

namespace bineasytier::config_form {
namespace {

/// 翻译上下文沿用 ConfigEditorViewModel：既有多语条目不需要迁移
QString translate(const char *source)
{
    return QCoreApplication::translate("ConfigEditorViewModel", source);
}

// ---- 字段描述构造器：只填真正需要的附加键，QML 侧不会拿到空串占位 ----

QVariantMap switchField(const QString &key, const QString &title)
{
    return {{"key", key}, {"title", title}, {"type", QStringLiteral("switch")}};
}

QVariantMap textField(const QString &key, const QString &title, const QString &placeholder = {})
{
    QVariantMap field{{"key", key}, {"title", title}, {"type", QStringLiteral("textField")}};
    if (!placeholder.isEmpty())
        field.insert("placeholder", placeholder);
    return field;
}

QVariantMap passwordField(const QString &key, const QString &title, const QString &placeholder = {})
{
    QVariantMap field{{"key", key}, {"title", title}, {"type", QStringLiteral("password")}};
    if (!placeholder.isEmpty())
        field.insert("placeholder", placeholder);
    return field;
}

QVariantMap comboField(const QString &key, const QString &title, const QVariantList &options)
{
    return {{"key", key}, {"title", title},
            {"type", QStringLiteral("comboBox")}, {"options", options}};
}

QVariantMap spinField(const QString &key, const QString &title, int from, int to)
{
    return {{"key", key}, {"title", title},
            {"type", QStringLiteral("spinBox")}, {"from", from}, {"to", to}};
}

QVariantMap listField(const QString &key, const QString &title, const QString &type,
                      const QString &addTitle = {}, const QString &addDefault = {},
                      bool dedupe = false)
{
    QVariantMap field{{"key", key}, {"title", title}, {"type", type}};
    if (!addTitle.isEmpty())
        field.insert("addTitle", addTitle);
    if (!addDefault.isEmpty())
        field.insert("addDefault", addDefault);
    if (dedupe)
        field.insert("dedupe", true);
    return field;
}

/// 只有按钮、没有数据绑定的动作行（如「生成随机私钥 / 计算公钥」）
QVariantMap actionField(const QString &type)
{
    return {{"key", QString()}, {"title", QString()}, {"type", type}};
}

QVariantMap card(const QString &tab, const QString &cardKey, const QString &cardTitle,
                 const QVariantList &fields)
{
    return {{"tab", tab}, {"cardKey", cardKey}, {"cardTitle", cardTitle}, {"fields", fields}};
}

QVariantMap option(const QString &text, const QString &value)
{
    return {{"text", text}, {"value", value}};
}

/// 下拉选项表（从原 QML 硬编码下沉）
QVariantList encryptionAlgorithms()
{
    return {option("aes-gcm", "aes-gcm"), option("xor", "xor"),
            option("chacha20", "chacha20"), option("aes-gcm256", "aes-gcm256")};
}

/// 默认连接协议：不提供「不指定」选项。未显式设置（空值）时 EasyTier 默认即 tcp，
/// tcp 放在首位使存量空值配置在下拉框中默认显示为 tcp。
QVariantList defaultProtocols()
{
    return {option("tcp", "tcp"), option("udp", "udp"), option("wg", "wg"),
            option("ws", "ws"), option("wss", "wss")};
}

/// 基础设置页：身份与网络基本信息 + 初始节点
QVariantList basicCards()
{
    return {
        card(QStringLiteral("basic"), QStringLiteral("basicIdentity"), QString(), {
            textField(QStringLiteral("hostname"), translate("主机名"), translate("留空使用系统设备名称")),
            textField(QStringLiteral("networkName"), translate("网络名称"), translate("留空时默认为 default")),
            passwordField(QStringLiteral("networkSecret"), translate("网络密钥")),
            switchField(QStringLiteral("dhcp"), translate("DHCP")),
            textField(QStringLiteral("ipv4"), translate("虚拟 IPv4")),
            switchField(QStringLiteral("latencyFirst"), translate("低延迟优先")),
            switchField(QStringLiteral("privateMode"), translate("私有模式")),
        }),
        card(QStringLiteral("basic"), QStringLiteral("basicServers"), translate("初始节点（服务器）"), {
            listField(QStringLiteral("servers"), QString(), QStringLiteral("serverList")),
        }),
    };
}

/// 高级设置页：传输协议 / P2P / 性能与系统 / 网络服务 / 安全模式
QVariantList advancedCards()
{
    return {
        card(QStringLiteral("advanced"), QStringLiteral("advTransport"), translate("传输协议"), {
            switchField(QStringLiteral("enableKcpProxy"), translate("启用 KCP 代理")),
            switchField(QStringLiteral("disableKcpInput"), translate("禁用 KCP 输入")),
            switchField(QStringLiteral("enableQuicProxy"), translate("启用 QUIC 代理")),
            switchField(QStringLiteral("disableQuicInput"), translate("禁用 QUIC 输入")),
            switchField(QStringLiteral("disableRelayKcp"), translate("禁止转发 KCP")),
            switchField(QStringLiteral("disableRelayQuic"), translate("禁止转发 QUIC")),
            switchField(QStringLiteral("enableRelayForeignNetworkKcp"), translate("允许转发其他网络 KCP")),
            switchField(QStringLiteral("enableRelayForeignNetworkQuic"), translate("允许转发其他网络 QUIC")),
            switchField(QStringLiteral("enableEncryption"), translate("启用加密")),
            comboField(QStringLiteral("encryptionAlgorithm"), translate("加密算法"), encryptionAlgorithms()),
            comboField(QStringLiteral("defaultProtocol"), translate("默认连接协议"), defaultProtocols()),
        }),
        card(QStringLiteral("advanced"), QStringLiteral("advP2p"), translate("P2P 连接"), {
            switchField(QStringLiteral("p2pOnly"), translate("仅 P2P")),
            switchField(QStringLiteral("disableP2p"), translate("禁用 P2P")),
            switchField(QStringLiteral("needP2p"), translate("需要 P2P")),
            switchField(QStringLiteral("lazyP2p"), translate("按需 P2P")),
            switchField(QStringLiteral("disableUdpHolePunching"), translate("禁用 UDP 打洞")),
            switchField(QStringLiteral("disableTcpHolePunching"), translate("禁用 TCP 打洞")),
            switchField(QStringLiteral("disableUpnp"), translate("禁用 UPnP")),
            switchField(QStringLiteral("disableSymHolePunching"), translate("禁用对称 NAT 打洞")),
            switchField(QStringLiteral("relayAllPeerRpc"), translate("转发 RPC 包")),
            switchField(QStringLiteral("bindDevice"), translate("仅使用物理网卡")),
        }),
        card(QStringLiteral("advanced"), QStringLiteral("advPerformance"), translate("性能与系统"), {
            switchField(QStringLiteral("multiThread"), translate("启用多线程")),
            switchField(QStringLiteral("useSmoltcp"), translate("使用用户态协议栈")),
            switchField(QStringLiteral("noTun"), translate("不创建 TUN")),
            switchField(QStringLiteral("enableIpv6"), translate("启用 IPv6")),
            spinField(QStringLiteral("mtu"), translate("MTU"), 576, 1500),
            textField(QStringLiteral("devName"), translate("TUN 设备名"), translate("留空随机生成")),
        }),
        card(QStringLiteral("advanced"), QStringLiteral("advServices"), translate("网络服务"), {
            switchField(QStringLiteral("enableExitNode"), translate("启用出口节点")),
            switchField(QStringLiteral("systemForwarding"), translate("系统转发（子网代理禁用内置 NAT）")),
            switchField(QStringLiteral("acceptDns"), translate("启用魔法 DNS")),
            switchField(QStringLiteral("enableForeignNetworkWhitelist"), translate("启用网络白名单")),
            textField(QStringLiteral("foreignNetworkWhitelist"), QString(), translate("多个网络用空格分开")),
            listField(QStringLiteral("listenAddresses"), translate("监听地址"), QStringLiteral("stringList"),
                      translate("添加监听地址"), QStringLiteral("tcp://0.0.0.0:11010"), true),
            listField(QStringLiteral("proxyNetworks"), translate("代理子网"), QStringLiteral("proxyNetworkList")),
            listField(QStringLiteral("customRoutes"), translate("自定义路由"), QStringLiteral("stringList"),
                      translate("添加自定义路由规则"), QStringLiteral("0.0.0.0/24"), true),
            listField(QStringLiteral("exitNodes"), translate("出口节点列表"), QStringLiteral("stringList"),
                      translate("添加出口节点地址"), QStringLiteral("10.126.126.1"), true),
        }),
        card(QStringLiteral("advanced"), QStringLiteral("advSecurity"), translate("安全模式"), {
            switchField(QStringLiteral("secureModeEnabled"), translate("启用安全模式")),
            passwordField(QStringLiteral("localPrivateKey"), translate("节点私钥Base64"),
                          translate("可选，留空使用随机密钥")),
            actionField(QStringLiteral("keyActions")),
            listField(QStringLiteral("credentialFile"), translate("临时密钥文件(.json)"),
                      QStringLiteral("filePath")),
        }),
    };
}

}  // namespace

QVariantList buildSections()
{
    QVariantList sections = basicCards();
    sections.append(advancedCards());
    return sections;
}

}  // namespace bineasytier::config_form
