/**
 * @file ConfigEditorViewModel.cpp
 * @brief ConfigEditorViewModel 实现
 *
 * 核心数据流：
 *   QML 用户编辑 → 具名 setter → writeField() → m_conf 字段更新 → 置脏（防抖落库）→ NOTIFY
 *   loadConfig()  → commandService.load() → 整体替换草稿 → emitCurrentChanged()
 *   save()        → commandService.save(m_conf) → 清脏
 *   cancel()      → loadConfig(currentInstanceName) → 恢复仓库版本
 *   clear()       → 草稿重置为默认值 → emitCurrentChanged()
 *
 * 本文件只保留三类东西：字段访问器（一行转发）、草稿生命周期操作、以及
 * QML 列表结构与强类型列表之间的编解码。防抖计时在 AutoSaveGate，表单元数据在
 * ConfigFormSchema，两者都不在这里。
 */
#include "ConfigEditorViewModel.h"

#include "core/config/ConfigCommandService.h"
#include "core/viewmodels/ConfigFormSchema.h"
#include "config/X25519KeyHelper.h"

#include <QMetaMethod>
#include <QMetaProperty>
#include <QSet>
#include <QUrl>

#include <optional>
#include <utility>

namespace {

using Conf = NetworkConf;
using Self = ConfigEditorViewModel;

// ---------------- QML 列表 ↔ 强类型列表 ----------------
// QML 侧只认 QVariantList/QVariantMap；越界转换与"空白行过滤"集中在这里，
// 这样 setter 只需一行 writeField()，比较逻辑也不必各写一遍。

/// {uri, publicKey} 数组 → 服务器列表；uri 为空的条目直接丢弃（允许 UI 里留空行）
QVector<ServerPeer> decodeServers(const QVariantList &raw)
{
    QVector<ServerPeer> peers;
    peers.reserve(raw.size());
    for (const QVariant &item : raw) {
        const QVariantMap map = item.toMap();
        ServerPeer peer;
        peer.uri = map.value(QStringLiteral("uri")).toString().trimmed();
        peer.publicKey = map.value(QStringLiteral("publicKey")).toString().trimmed();
        if (!peer.uri.isEmpty())
            peers.append(peer);
    }
    return peers;
}

QVariantList encodeServers(const QVector<ServerPeer> &peers)
{
    QVariantList list;
    list.reserve(peers.size());
    for (const ServerPeer &peer : peers) {
        list.append(QVariantMap{
            {QStringLiteral("uri"), peer.uri},
            {QStringLiteral("publicKey"), peer.publicKey},
        });
    }
    return list;
}

/**
 * @brief 代理子网的放行协议列表。
 *
 * QML 侧可能给字符串列表，也可能给单个字符串（早期版本的表单只支持一个协议），
 * 两种都接受，空项过滤掉。
 */
QStringList decodeProtocols(const QVariant &value)
{
    if (value.metaType() == QMetaType(QMetaType::QStringList))
        return value.toStringList();

    QStringList protocols;
    for (const QVariant &item : value.toList()) {
        const QString protocol = item.toString().trimmed();
        if (!protocol.isEmpty())
            protocols.append(protocol);
    }
    return protocols;
}

/// {cidr, mappedCidr, allow} 数组 → 代理子网列表；cidr 为空的条目丢弃
QVector<ProxyNetwork> decodeProxyNetworks(const QVariantList &raw)
{
    QVector<ProxyNetwork> networks;
    networks.reserve(raw.size());
    for (const QVariant &item : raw) {
        const QVariantMap map = item.toMap();
        ProxyNetwork network;
        network.cidr = map.value(QStringLiteral("cidr")).toString().trimmed();
        network.mappedCidr = map.value(QStringLiteral("mappedCidr")).toString().trimmed();
        network.allow = decodeProtocols(map.value(QStringLiteral("allow")));
        if (!network.cidr.isEmpty())
            networks.append(network);
    }
    return networks;
}

QVariantList encodeProxyNetworks(const QVector<ProxyNetwork> &networks)
{
    QVariantList list;
    list.reserve(networks.size());
    for (const ProxyNetwork &network : networks) {
        list.append(QVariantMap{
            {QStringLiteral("cidr"), network.cidr},
            {QStringLiteral("mappedCidr"), network.mappedCidr},
            {QStringLiteral("allow"), network.allow},
        });
    }
    return list;
}

/// 整体替换草稿后会广播信号的"状态类"属性：它们各有显式信号，不参与字段广播
const QSet<QByteArray> &stateProperties()
{
    static const QSet<QByteArray> names = {
        QByteArrayLiteral("currentInstanceName"),
        QByteArrayLiteral("hasUnsavedChanges"),
        QByteArrayLiteral("errorMessages"),
        QByteArrayLiteral("formSections"),
    };
    return names;
}

}  // namespace

ConfigEditorViewModel::ConfigEditorViewModel(ConfigCommandService *commandService, QObject *parent)
    : QObject(parent)
    , m_commandService(commandService)
    , m_autoSave([this] { return save(); })
{
    // 构造时不从仓库加载任何数据，需由外部调用 loadConfig 或 clear 初始化编辑器状态

    // 脏标记翻转直接映射到 QML 的"未保存"状态，这里不需要再判重
    connect(&m_autoSave, &bineasytier::config_edit::AutoSaveGate::dirtyChanged,
            this, &ConfigEditorViewModel::hasUnsavedChangesChanged);

    // 表单结构元数据构造时构建一次；语言切换后由 refreshFormSections() 重建
    m_formSections = bineasytier::config_form::buildSections();
}

// ==================== 字段写入的唯一实现 ====================

template <typename Cell>
void ConfigEditorViewModel::writeField(Cell NetworkConf::*cell, const Cell &value,
                                       void (ConfigEditorViewModel::*notify)())
{
    if (m_conf.*cell == value)
        return;
    m_conf.*cell = value;
    m_autoSave.touch();
    (this->*notify)();
}

// ==================== 编辑器状态 getter ====================

QString ConfigEditorViewModel::currentInstanceName() const { return m_conf.instanceName(); }
bool ConfigEditorViewModel::hasUnsavedChanges() const { return m_autoSave.isDirty(); }
QStringList ConfigEditorViewModel::errorMessages() const { return m_errorMessages; }

// ==================== 表单元数据与反射读写 ====================

QVariantList ConfigEditorViewModel::formSections() const
{
    return m_formSections;
}

void ConfigEditorViewModel::refreshFormSections()
{
    // 语言切换后按新翻译重建元数据（文案在构建时求值，缓存需整体重算）
    m_formSections = bineasytier::config_form::buildSections();
    emit formSectionsChanged();
}

QVariant ConfigEditorViewModel::fieldValue(const QString &key) const
{
    return property(key.toUtf8().constData());
}

bool ConfigEditorViewModel::setFieldValue(const QString &key, const QVariant &value)
{
    // 反射写入具名属性：不存在或只读的 key 返回 false，其余语义（值比较、
    // 置脏、防抖自动保存、NOTIFY）全部由具名 setter 提供
    return setProperty(key.toUtf8().constData(), value);
}

// ==================== 元数据 ====================

QString ConfigEditorViewModel::displayName() const { return m_conf.displayName; }
void ConfigEditorViewModel::setDisplayName(const QString &v) { writeField(&Conf::displayName, v, &Self::displayNameChanged); }

// ==================== 基础设置 ====================

QString ConfigEditorViewModel::hostname() const { return m_conf.hostname; }
void ConfigEditorViewModel::setHostname(const QString &v) { writeField(&Conf::hostname, v, &Self::hostnameChanged); }

QString ConfigEditorViewModel::networkName() const { return m_conf.networkName; }
void ConfigEditorViewModel::setNetworkName(const QString &v) { writeField(&Conf::networkName, v, &Self::networkNameChanged); }

QString ConfigEditorViewModel::networkSecret() const { return m_conf.networkSecret; }
void ConfigEditorViewModel::setNetworkSecret(const QString &v) { writeField(&Conf::networkSecret, v, &Self::networkSecretChanged); }

bool ConfigEditorViewModel::dhcp() const { return m_conf.dhcp; }
void ConfigEditorViewModel::setDhcp(bool v) { writeField(&Conf::dhcp, v, &Self::dhcpChanged); }

QString ConfigEditorViewModel::ipv4() const { return m_conf.ipv4; }
void ConfigEditorViewModel::setIpv4(const QString &v) { writeField(&Conf::ipv4, v, &Self::ipv4Changed); }

bool ConfigEditorViewModel::latencyFirst() const { return m_conf.latencyFirst; }
void ConfigEditorViewModel::setLatencyFirst(bool v) { writeField(&Conf::latencyFirst, v, &Self::latencyFirstChanged); }

bool ConfigEditorViewModel::privateMode() const { return m_conf.privateMode; }
void ConfigEditorViewModel::setPrivateMode(bool v) { writeField(&Conf::privateMode, v, &Self::privateModeChanged); }

/// 每次调用都新建 QVariantList：QML 用引用比较检测列表变更，复用同一个对象不会触发刷新
QVariantList ConfigEditorViewModel::servers() const { return encodeServers(m_conf.servers); }
void ConfigEditorViewModel::setServers(const QVariantList &v) { writeField(&Conf::servers, decodeServers(v), &Self::serversChanged); }

// ==================== 加密基础 ====================

bool ConfigEditorViewModel::enableEncryption() const { return m_conf.enableEncryption; }
void ConfigEditorViewModel::setEnableEncryption(bool v) { writeField(&Conf::enableEncryption, v, &Self::enableEncryptionChanged); }

QString ConfigEditorViewModel::encryptionAlgorithm() const { return m_conf.encryptionAlgorithm; }
void ConfigEditorViewModel::setEncryptionAlgorithm(const QString &v) { writeField(&Conf::encryptionAlgorithm, v, &Self::encryptionAlgorithmChanged); }

bool ConfigEditorViewModel::noTun() const { return m_conf.noTun; }
void ConfigEditorViewModel::setNoTun(bool v) { writeField(&Conf::noTun, v, &Self::noTunChanged); }

int ConfigEditorViewModel::mtu() const { return m_conf.mtu; }
void ConfigEditorViewModel::setMtu(int v) { writeField(&Conf::mtu, v, &Self::mtuChanged); }

QStringList ConfigEditorViewModel::listenAddresses() const { return m_conf.listenAddresses; }
void ConfigEditorViewModel::setListenAddresses(const QStringList &v) { writeField(&Conf::listenAddresses, v, &Self::listenAddressesChanged); }

QVariantList ConfigEditorViewModel::proxyNetworks() const { return encodeProxyNetworks(m_conf.proxyNetworks); }
void ConfigEditorViewModel::setProxyNetworks(const QVariantList &v) { writeField(&Conf::proxyNetworks, decodeProxyNetworks(v), &Self::proxyNetworksChanged); }

QStringList ConfigEditorViewModel::customRoutes() const { return m_conf.customRoutes; }
void ConfigEditorViewModel::setCustomRoutes(const QStringList &v) { writeField(&Conf::customRoutes, v, &Self::customRoutesChanged); }

// ==================== 传输协议 ====================

bool ConfigEditorViewModel::enableKcpProxy() const { return m_conf.enableKcpProxy; }
void ConfigEditorViewModel::setEnableKcpProxy(bool v) { writeField(&Conf::enableKcpProxy, v, &Self::enableKcpProxyChanged); }

bool ConfigEditorViewModel::disableKcpInput() const { return m_conf.disableKcpInput; }
void ConfigEditorViewModel::setDisableKcpInput(bool v) { writeField(&Conf::disableKcpInput, v, &Self::disableKcpInputChanged); }

bool ConfigEditorViewModel::enableQuicProxy() const { return m_conf.enableQuicProxy; }
void ConfigEditorViewModel::setEnableQuicProxy(bool v) { writeField(&Conf::enableQuicProxy, v, &Self::enableQuicProxyChanged); }

bool ConfigEditorViewModel::disableQuicInput() const { return m_conf.disableQuicInput; }
void ConfigEditorViewModel::setDisableQuicInput(bool v) { writeField(&Conf::disableQuicInput, v, &Self::disableQuicInputChanged); }

bool ConfigEditorViewModel::disableRelayKcp() const { return m_conf.disableRelayKcp; }
void ConfigEditorViewModel::setDisableRelayKcp(bool v) { writeField(&Conf::disableRelayKcp, v, &Self::disableRelayKcpChanged); }

bool ConfigEditorViewModel::disableRelayQuic() const { return m_conf.disableRelayQuic; }
void ConfigEditorViewModel::setDisableRelayQuic(bool v) { writeField(&Conf::disableRelayQuic, v, &Self::disableRelayQuicChanged); }

bool ConfigEditorViewModel::enableRelayForeignNetworkKcp() const { return m_conf.enableRelayForeignNetworkKcp; }
void ConfigEditorViewModel::setEnableRelayForeignNetworkKcp(bool v)
{
    writeField(&Conf::enableRelayForeignNetworkKcp, v, &Self::enableRelayForeignNetworkKcpChanged);
}

bool ConfigEditorViewModel::enableRelayForeignNetworkQuic() const { return m_conf.enableRelayForeignNetworkQuic; }
void ConfigEditorViewModel::setEnableRelayForeignNetworkQuic(bool v)
{
    writeField(&Conf::enableRelayForeignNetworkQuic, v, &Self::enableRelayForeignNetworkQuicChanged);
}

// ==================== P2P 连接 ====================

bool ConfigEditorViewModel::disableUdpHolePunching() const { return m_conf.disableUdpHolePunching; }
void ConfigEditorViewModel::setDisableUdpHolePunching(bool v) { writeField(&Conf::disableUdpHolePunching, v, &Self::disableUdpHolePunchingChanged); }

bool ConfigEditorViewModel::disableTcpHolePunching() const { return m_conf.disableTcpHolePunching; }
void ConfigEditorViewModel::setDisableTcpHolePunching(bool v) { writeField(&Conf::disableTcpHolePunching, v, &Self::disableTcpHolePunchingChanged); }

bool ConfigEditorViewModel::disableUpnp() const { return m_conf.disableUpnp; }
void ConfigEditorViewModel::setDisableUpnp(bool v) { writeField(&Conf::disableUpnp, v, &Self::disableUpnpChanged); }

bool ConfigEditorViewModel::needP2p() const { return m_conf.needP2p; }
void ConfigEditorViewModel::setNeedP2p(bool v) { writeField(&Conf::needP2p, v, &Self::needP2pChanged); }

bool ConfigEditorViewModel::lazyP2p() const { return m_conf.lazyP2p; }
void ConfigEditorViewModel::setLazyP2p(bool v) { writeField(&Conf::lazyP2p, v, &Self::lazyP2pChanged); }

bool ConfigEditorViewModel::p2pOnly() const { return m_conf.p2pOnly; }
void ConfigEditorViewModel::setP2pOnly(bool v) { writeField(&Conf::p2pOnly, v, &Self::p2pOnlyChanged); }

bool ConfigEditorViewModel::disableP2p() const { return m_conf.disableP2p; }
void ConfigEditorViewModel::setDisableP2p(bool v) { writeField(&Conf::disableP2p, v, &Self::disableP2pChanged); }

bool ConfigEditorViewModel::disableSymHolePunching() const { return m_conf.disableSymHolePunching; }
void ConfigEditorViewModel::setDisableSymHolePunching(bool v) { writeField(&Conf::disableSymHolePunching, v, &Self::disableSymHolePunchingChanged); }

bool ConfigEditorViewModel::relayAllPeerRpc() const { return m_conf.relayAllPeerRpc; }
void ConfigEditorViewModel::setRelayAllPeerRpc(bool v) { writeField(&Conf::relayAllPeerRpc, v, &Self::relayAllPeerRpcChanged); }

bool ConfigEditorViewModel::bindDevice() const { return m_conf.bindDevice; }
void ConfigEditorViewModel::setBindDevice(bool v) { writeField(&Conf::bindDevice, v, &Self::bindDeviceChanged); }

// ==================== 性能与系统 ====================

bool ConfigEditorViewModel::multiThread() const { return m_conf.multiThread; }
void ConfigEditorViewModel::setMultiThread(bool v) { writeField(&Conf::multiThread, v, &Self::multiThreadChanged); }

bool ConfigEditorViewModel::useSmoltcp() const { return m_conf.useSmoltcp; }
void ConfigEditorViewModel::setUseSmoltcp(bool v) { writeField(&Conf::useSmoltcp, v, &Self::useSmoltcpChanged); }

bool ConfigEditorViewModel::enableIpv6() const { return m_conf.enableIpv6; }
void ConfigEditorViewModel::setEnableIpv6(bool v) { writeField(&Conf::enableIpv6, v, &Self::enableIpv6Changed); }

QString ConfigEditorViewModel::devName() const { return m_conf.devName; }
void ConfigEditorViewModel::setDevName(const QString &v) { writeField(&Conf::devName, v, &Self::devNameChanged); }

// ==================== 网络服务与列表 ====================

bool ConfigEditorViewModel::enableExitNode() const { return m_conf.enableExitNode; }
void ConfigEditorViewModel::setEnableExitNode(bool v) { writeField(&Conf::enableExitNode, v, &Self::enableExitNodeChanged); }

bool ConfigEditorViewModel::systemForwarding() const { return m_conf.systemForwarding; }
void ConfigEditorViewModel::setSystemForwarding(bool v) { writeField(&Conf::systemForwarding, v, &Self::systemForwardingChanged); }

bool ConfigEditorViewModel::acceptDns() const { return m_conf.acceptDns; }
void ConfigEditorViewModel::setAcceptDns(bool v) { writeField(&Conf::acceptDns, v, &Self::acceptDnsChanged); }

QString ConfigEditorViewModel::defaultProtocol() const { return m_conf.defaultProtocol; }
void ConfigEditorViewModel::setDefaultProtocol(const QString &v) { writeField(&Conf::defaultProtocol, v, &Self::defaultProtocolChanged); }

QStringList ConfigEditorViewModel::exitNodes() const { return m_conf.exitNodes; }
void ConfigEditorViewModel::setExitNodes(const QStringList &v) { writeField(&Conf::exitNodes, v, &Self::exitNodesChanged); }

bool ConfigEditorViewModel::enableForeignNetworkWhitelist() const { return m_conf.enableForeignNetworkWhitelist; }
void ConfigEditorViewModel::setEnableForeignNetworkWhitelist(bool v)
{
    writeField(&Conf::enableForeignNetworkWhitelist, v, &Self::enableForeignNetworkWhitelistChanged);
}

QString ConfigEditorViewModel::foreignNetworkWhitelist() const { return m_conf.foreignNetworkWhitelist; }
void ConfigEditorViewModel::setForeignNetworkWhitelist(const QString &v)
{
    writeField(&Conf::foreignNetworkWhitelist, v, &Self::foreignNetworkWhitelistChanged);
}

// ==================== 安全模式 ====================

bool ConfigEditorViewModel::secureModeEnabled() const { return m_conf.secureModeEnabled; }
void ConfigEditorViewModel::setSecureModeEnabled(bool v) { writeField(&Conf::secureModeEnabled, v, &Self::secureModeEnabledChanged); }

QString ConfigEditorViewModel::localPrivateKey() const { return m_conf.localPrivateKey; }
void ConfigEditorViewModel::setLocalPrivateKey(const QString &v) { writeField(&Conf::localPrivateKey, v, &Self::localPrivateKeyChanged); }

/// 路径来自文件选择器或手输，去掉两端空白再落库（避免把 " /x.json " 原样存进配置）
QString ConfigEditorViewModel::credentialFile() const { return m_conf.credentialFile; }
void ConfigEditorViewModel::setCredentialFile(const QString &v) { writeField(&Conf::credentialFile, v.trimmed(), &Self::credentialFileChanged); }

// ==================== 密钥与路径工具 ====================

bool ConfigEditorViewModel::generateRandomPrivateKey()
{
    const QString key = X25519KeyHelper::generatePrivateKeyBase64();
    if (key.isEmpty())
        return false;
    setLocalPrivateKey(key);
    return true;
}

QString ConfigEditorViewModel::derivePublicKey()
{
    if (m_conf.localPrivateKey.isEmpty())
        return {};
    QString publicKey;
    if (!X25519KeyHelper::derivePublicKeyBase64(m_conf.localPrivateKey, &publicKey))
        return {};
    return publicKey;
}

QString ConfigEditorViewModel::toLocalFilePath(const QString &urlOrPath)
{
    if (urlOrPath.isEmpty())
        return {};
    const QUrl url(urlOrPath);
    if (url.isLocalFile())
        return url.toLocalFile();
    // 已是普通本地路径（手动输入），原样返回
    return urlOrPath;
}

// ==================== 编辑操作（load / save / cancel / clear）====================

void ConfigEditorViewModel::loadConfig(const QString &instanceName)
{
    // 切换配置前先刷写防抖窗口内的修改，避免最后几秒的编辑丢失
    m_autoSave.flush();

    const std::optional<NetworkConf> loaded =
        m_commandService ? m_commandService->load(instanceName) : std::nullopt;

    // 仓库无此实例时回落为空白草稿 + 错误消息，编辑器状态仍然可用（用户可以就地新建）
    m_conf = loaded.value_or(NetworkConf());
    m_errorMessages = loaded.has_value()
        ? QStringList{}
        : QStringList{QStringLiteral("配置不存在: %1").arg(instanceName)};

    // 此时内存草稿与仓库版本一致（空配置也算一致），脏标记归零
    m_autoSave.settle();

    emitCurrentChanged();
    emit errorMessagesChanged();
    emit currentInstanceNameChanged();
}

bool ConfigEditorViewModel::save()
{
    if (!m_commandService || !m_commandService->save(m_conf)) {
        m_errorMessages = QStringList{QStringLiteral("保存配置失败")};
        emit errorMessagesChanged();
        return false;  // 落库失败：脏标记由调用方（AutoSaveGate）保留，用户可重试
    }
    m_errorMessages.clear();
    m_autoSave.settle();
    emit errorMessagesChanged();
    // 落库成功要通知列表刷新：否则新建向导里改的 displayName 等字段
    // 只到下次 refresh/重启才出现在卡片上。
    emit configSaved(m_conf.instanceName());
    return true;
}

void ConfigEditorViewModel::cancel()
{
    if (m_conf.instanceName().isEmpty()) {
        // 无实例名 → 没有"仓库版本"可回退，退化为清空编辑器
        clear();
        return;
    }
    loadConfig(m_conf.instanceName());
}

void ConfigEditorViewModel::clear()
{
    // 清空前先刷写防抖窗口内的修改，避免尚未落库的编辑被丢弃
    m_autoSave.flush();

    m_conf = NetworkConf();
    m_errorMessages.clear();
    m_autoSave.settle();

    emitCurrentChanged();
    emit errorMessagesChanged();
    emit currentInstanceNameChanged();
}

void ConfigEditorViewModel::flushAutoSave()
{
    m_autoSave.flush();
}

bool ConfigEditorViewModel::resetToDefaults()
{
    const QString name = m_conf.instanceName();
    if (name.isEmpty()) {
        m_errorMessages = QStringList{QStringLiteral("无当前配置可重置")};
        emit errorMessagesChanged();
        return false;
    }

    // 默认值 + 保留显示名称（元数据，不属于网络设置）
    NetworkConf defaults(name);
    defaults.displayName = m_conf.displayName;

    if (!m_commandService || !m_commandService->save(defaults)) {
        m_errorMessages = QStringList{QStringLiteral("重置配置失败")};
        emit errorMessagesChanged();
        return false;
    }

    // 重置已直接落库：清掉待保存改动，不必再走一次防抖保存
    m_conf = defaults;
    m_errorMessages.clear();
    m_autoSave.settle();

    emitCurrentChanged();
    emit errorMessagesChanged();
    return true;
}

void ConfigEditorViewModel::syncDisplayName(const QString &instanceName, const QString &displayName)
{
    if (instanceName != m_conf.instanceName() || m_conf.displayName == displayName)
        return;

    // 重命名已由协调方落库，这里只同步内存快照：不置脏、不触发自动保存
    m_conf.displayName = displayName;
    emit displayNameChanged();
}

void ConfigEditorViewModel::discardAndClear()
{
    // 草稿作废而不是落库：否则已删除的配置会被 pending 修改"复活"
    m_autoSave.settle();

    m_conf = NetworkConf();
    m_errorMessages.clear();

    emitCurrentChanged();
    emit errorMessagesChanged();
    emit currentInstanceNameChanged();
}

void ConfigEditorViewModel::emitCurrentChanged()
{
    // 遍历本类自己声明的属性（propertyOffset 之后），逐个触发其 NOTIFY 信号，
    // 让 QML 侧所有字段绑定重新求值。整体替换草稿时逐个比较新旧值没有意义，
    // 全量广播是这里唯一正确的策略。
    const QMetaObject *meta = metaObject();
    for (int i = meta->propertyOffset(); i < meta->propertyCount(); ++i) {
        const QMetaProperty property = meta->property(i);
        if (stateProperties().contains(property.name()))
            continue;
        const QMetaMethod notify = property.notifySignal();
        if (notify.isValid())
            notify.invoke(this, Qt::DirectConnection);
    }
}
