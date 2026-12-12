/**
 * @file ConfigEditorViewModel.h
 * @brief Schema 驱动的配置编辑器 ViewModel
 *
 * 本类是配置编辑器的核心 ViewModel，负责：
 * 1. 将 NetworkConf 的每个字段暴露为独立的 Q_PROPERTY，供 QML 双向绑定
 * 2. 通过 ConfigCommandService 实现配置的加载、保存、取消、清除
 *
 * 设计特点：
 * - 每个字段仍有独立的 getter/setter/NOTIFY 信号（QML 按字段名绑定、反射读写都依赖它们），
 *   但 setter 只剩一行转发：值比较 → 赋值 → 置脏 → 通知 的语义只在 writeField() 一处实现
 * - 防抖自动保存交给 bineasytier::config_edit::AutoSaveGate，脏标记与计时不再散落在本类
 * - load/clear 之后由 emitCurrentChanged() 遍历自身属性表广播 NOTIFY，
 *   新增字段无需再到某个 emit 清单里登记一笔
 * - 不持有 commandService 的所有权（由外部传入，生命周期由调用方管理）
 */
#pragma once
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>

#include "ConfigAutoSaveGate.h"
#include "config/NetworkConf.h"

class ConfigCommandService;

/**
 * @brief Schema 驱动的配置编辑器 ViewModel，将 NetworkConf 各字段暴露为独立 Q_PROPERTY 供 QML 双向绑定
 */
class ConfigEditorViewModel : public QObject {
    Q_OBJECT

    // ==================== 编辑器状态属性 ====================

    /// 当前正在编辑的配置实例名称（如 "my-vpn-1"）
    Q_PROPERTY(QString currentInstanceName READ currentInstanceName NOTIFY currentInstanceNameChanged FINAL)

    /// 是否有尚未保存的修改（true 时 QML 启用"保存"按钮、"放弃修改"提示等）
    Q_PROPERTY(bool hasUnsavedChanges READ hasUnsavedChanges NOTIFY hasUnsavedChangesChanged FINAL)

    /// 操作结果的错误消息列表（空列表表示无错误，QML 据此显示/隐藏错误提示）
    Q_PROPERTY(QStringList errorMessages READ errorMessages NOTIFY errorMessagesChanged FINAL)

    /**
     * @brief 表单结构元数据（构造时一次性构建）
     *
     * 供 QML 薄壳动态渲染配置编辑页，实现数据与 UI 分离。
     * 结构与字段描述格式见 core/viewmodels/ConfigFormSchema.h。
     */
    Q_PROPERTY(QVariantList formSections READ formSections NOTIFY formSectionsChanged FINAL)

    // ==================== 元数据 ====================

    /// 配置的显示名称（仅存储于 network_configs 元数据表，不进入 TOML 导出）
    Q_PROPERTY(QString displayName READ displayName WRITE setDisplayName NOTIFY displayNameChanged FINAL)

    // ==================== 基础设置 ====================

    /// 当前设备的主机名标识
    Q_PROPERTY(QString hostname READ hostname WRITE setHostname NOTIFY hostnameChanged FINAL)
    /// 网络名称（节点间加入同一网络用）
    Q_PROPERTY(QString networkName READ networkName WRITE setNetworkName NOTIFY networkNameChanged FINAL)
    /// 网络密钥（加入网络的认证凭证）
    Q_PROPERTY(QString networkSecret READ networkSecret WRITE setNetworkSecret NOTIFY networkSecretChanged FINAL)
    /// 是否使用 DHCP 自动分配 IP（关闭时手动配置 ipv4）
    Q_PROPERTY(bool dhcp READ dhcp WRITE setDhcp NOTIFY dhcpChanged FINAL)
    /// 静态 IPv4 地址（dhcp 为 false 时生效）
    Q_PROPERTY(QString ipv4 READ ipv4 WRITE setIpv4 NOTIFY ipv4Changed FINAL)
    /// 是否优先选择低延迟路径（而非默认的高吞吐路径）
    Q_PROPERTY(bool latencyFirst READ latencyFirst WRITE setLatencyFirst NOTIFY latencyFirstChanged FINAL)
    /// 私密模式（不共享节点信息给其他 peer）
    Q_PROPERTY(bool privateMode READ privateMode WRITE setPrivateMode NOTIFY privateModeChanged FINAL)
    /// 服务器列表（QVariantList 包装，每项含 uri 和 publicKey 两个字符串字段）
    Q_PROPERTY(QVariantList servers READ servers WRITE setServers NOTIFY serversChanged FINAL)

    // ==================== 加密基础 ====================

    /// 是否启用端到端加密
    Q_PROPERTY(bool enableEncryption READ enableEncryption WRITE setEnableEncryption NOTIFY enableEncryptionChanged FINAL)
    /// 加密算法名称（如 "aes-gcm"）
    Q_PROPERTY(QString encryptionAlgorithm READ encryptionAlgorithm WRITE setEncryptionAlgorithm NOTIFY encryptionAlgorithmChanged FINAL)
    /// 不创建 TUN 虚拟网卡（仅作代理转发，不接管系统路由）
    Q_PROPERTY(bool noTun READ noTun WRITE setNoTun NOTIFY noTunChanged FINAL)
    /// TUN 设备 MTU 值（默认 1380）
    Q_PROPERTY(int mtu READ mtu WRITE setMtu NOTIFY mtuChanged FINAL)
    /// 监听的本地地址列表
    Q_PROPERTY(QStringList listenAddresses READ listenAddresses WRITE setListenAddresses NOTIFY listenAddressesChanged FINAL)
    /// 代理网络列表
    Q_PROPERTY(QVariantList proxyNetworks READ proxyNetworks WRITE setProxyNetworks NOTIFY proxyNetworksChanged FINAL)
    /// 自定义路由列表
    Q_PROPERTY(QStringList customRoutes READ customRoutes WRITE setCustomRoutes NOTIFY customRoutesChanged FINAL)

    // ==================== 传输协议 ====================

    /// 是否启用 KCP 代理隧道
    Q_PROPERTY(bool enableKcpProxy READ enableKcpProxy WRITE setEnableKcpProxy NOTIFY enableKcpProxyChanged FINAL)
    /// 是否禁用 KCP 入站连接
    Q_PROPERTY(bool disableKcpInput READ disableKcpInput WRITE setDisableKcpInput NOTIFY disableKcpInputChanged FINAL)
    /// 是否启用 QUIC 代理隧道
    Q_PROPERTY(bool enableQuicProxy READ enableQuicProxy WRITE setEnableQuicProxy NOTIFY enableQuicProxyChanged FINAL)
    /// 是否禁用 QUIC 入站连接
    Q_PROPERTY(bool disableQuicInput READ disableQuicInput WRITE setDisableQuicInput NOTIFY disableQuicInputChanged FINAL)
    /// 是否禁用中继节点的 KCP 传输
    Q_PROPERTY(bool disableRelayKcp READ disableRelayKcp WRITE setDisableRelayKcp NOTIFY disableRelayKcpChanged FINAL)
    /// 是否禁用中继节点的 QUIC 传输
    Q_PROPERTY(bool disableRelayQuic READ disableRelayQuic WRITE setDisableRelayQuic NOTIFY disableRelayQuicChanged FINAL)
    /// 是否允许外部网络中继走 KCP
    Q_PROPERTY(bool enableRelayForeignNetworkKcp READ enableRelayForeignNetworkKcp WRITE setEnableRelayForeignNetworkKcp NOTIFY enableRelayForeignNetworkKcpChanged FINAL)
    /// 是否允许外部网络中继走 QUIC
    Q_PROPERTY(bool enableRelayForeignNetworkQuic READ enableRelayForeignNetworkQuic WRITE setEnableRelayForeignNetworkQuic NOTIFY enableRelayForeignNetworkQuicChanged FINAL)

    // ==================== P2P 连接 ====================

    /// 是否禁用 UDP 打洞
    Q_PROPERTY(bool disableUdpHolePunching READ disableUdpHolePunching WRITE setDisableUdpHolePunching NOTIFY disableUdpHolePunchingChanged FINAL)
    /// 是否禁用 TCP 打洞
    Q_PROPERTY(bool disableTcpHolePunching READ disableTcpHolePunching WRITE setDisableTcpHolePunching NOTIFY disableTcpHolePunchingChanged FINAL)
    /// 是否禁用 UPnP 端口映射
    Q_PROPERTY(bool disableUpnp READ disableUpnp WRITE setDisableUpnp NOTIFY disableUpnpChanged FINAL)
    /// 是否需要尝试建立 P2P 直连
    Q_PROPERTY(bool needP2p READ needP2p WRITE setNeedP2p NOTIFY needP2pChanged FINAL)
    /// 是否启用懒加载 P2P（按需建立而非启动即连）
    Q_PROPERTY(bool lazyP2p READ lazyP2p WRITE setLazyP2p NOTIFY lazyP2pChanged FINAL)
    /// 是否仅使用 P2P 模式（强制直连，不走中继）
    Q_PROPERTY(bool p2pOnly READ p2pOnly WRITE setP2pOnly NOTIFY p2pOnlyChanged FINAL)
    /// 是否完全禁用 P2P 连接
    Q_PROPERTY(bool disableP2p READ disableP2p WRITE setDisableP2p NOTIFY disableP2pChanged FINAL)
    /// 是否禁用对称 NAT 打洞
    Q_PROPERTY(bool disableSymHolePunching READ disableSymHolePunching WRITE setDisableSymHolePunching NOTIFY disableSymHolePunchingChanged FINAL)
    /// 是否将所有 peer 的 RPC 都通过中继转发
    Q_PROPERTY(bool relayAllPeerRpc READ relayAllPeerRpc WRITE setRelayAllPeerRpc NOTIFY relayAllPeerRpcChanged FINAL)
    /// 是否绑定特定网络设备
    Q_PROPERTY(bool bindDevice READ bindDevice WRITE setBindDevice NOTIFY bindDeviceChanged FINAL)

    // ==================== 性能与系统 ====================

    /// 是否启用多线程处理
    Q_PROPERTY(bool multiThread READ multiThread WRITE setMultiThread NOTIFY multiThreadChanged FINAL)
    /// 是否使用 smoltcp 用户态协议栈（替代系统内核协议栈）
    Q_PROPERTY(bool useSmoltcp READ useSmoltcp WRITE setUseSmoltcp NOTIFY useSmoltcpChanged FINAL)
    /// 是否启用 IPv6 支持
    Q_PROPERTY(bool enableIpv6 READ enableIpv6 WRITE setEnableIpv6 NOTIFY enableIpv6Changed FINAL)
    /// TUN 虚拟网卡设备名称
    Q_PROPERTY(QString devName READ devName WRITE setDevName NOTIFY devNameChanged FINAL)

    // ==================== 网络服务与列表 ====================

    /// 是否启用出口节点功能（作为网关转发流量）
    Q_PROPERTY(bool enableExitNode READ enableExitNode WRITE setEnableExitNode NOTIFY enableExitNodeChanged FINAL)
    /// 是否启用系统级 IP 转发
    Q_PROPERTY(bool systemForwarding READ systemForwarding WRITE setSystemForwarding NOTIFY systemForwardingChanged FINAL)
    /// 是否接受 DNS 请求
    Q_PROPERTY(bool acceptDns READ acceptDns WRITE setAcceptDns NOTIFY acceptDnsChanged FINAL)
    /// 默认传输协议（如 "tcp"、"kcp"、"quic"）
    Q_PROPERTY(QString defaultProtocol READ defaultProtocol WRITE setDefaultProtocol NOTIFY defaultProtocolChanged FINAL)
    /// 出口节点列表
    Q_PROPERTY(QStringList exitNodes READ exitNodes WRITE setExitNodes NOTIFY exitNodesChanged FINAL)
    /// 是否启用外部网络白名单模式
    Q_PROPERTY(bool enableForeignNetworkWhitelist READ enableForeignNetworkWhitelist WRITE setEnableForeignNetworkWhitelist NOTIFY enableForeignNetworkWhitelistChanged FINAL)
    /// 外部网络白名单内容（启用白名单时生效）
    Q_PROPERTY(QString foreignNetworkWhitelist READ foreignNetworkWhitelist WRITE setForeignNetworkWhitelist NOTIFY foreignNetworkWhitelistChanged FINAL)

    // ==================== 安全模式 ====================

    /// 是否启用安全模式（要求本地私钥认证）
    Q_PROPERTY(bool secureModeEnabled READ secureModeEnabled WRITE setSecureModeEnabled NOTIFY secureModeEnabledChanged FINAL)
    /// 本地私钥（安全模式下使用）
    Q_PROPERTY(QString localPrivateKey READ localPrivateKey WRITE setLocalPrivateKey NOTIFY localPrivateKeyChanged FINAL)
    /// 临时密钥对文件路径（.json，仅记录路径，交给 daemon 的 credential_file）
    Q_PROPERTY(QString credentialFile READ credentialFile WRITE setCredentialFile NOTIFY credentialFileChanged FINAL)

public:
    /**
     * @brief 构造编辑器 ViewModel
     * @param commandService 配置命令服务指针（读写、增删改，外部管理生命周期，不转移所有权）
     * @param parent 父 QObject，通常为 QQmlApplicationEngine 以避免 double-free
     */
    explicit ConfigEditorViewModel(ConfigCommandService *commandService, QObject *parent = nullptr);

    // 编辑器状态访问器
    QString currentInstanceName() const;
    bool hasUnsavedChanges() const;
    QStringList errorMessages() const;

    /// 表单结构元数据（见 ConfigFormSchema.h；语言切换后经 refreshFormSections() 重建）
    QVariantList formSections() const;

    /// 按当前翻译重建表单元数据缓存并通知 QML（由 LanguageController::retranslated 触发）
    void refreshFormSections();

    // ==================== 元数据 getter/setter ====================
    QString displayName() const;         void setDisplayName(const QString &v);

    // ==================== 基础设置 getters/setters ====================
    QString hostname() const;            void setHostname(const QString &v);
    QString networkName() const;         void setNetworkName(const QString &v);
    QString networkSecret() const;       void setNetworkSecret(const QString &v);
    bool dhcp() const;                   void setDhcp(bool v);
    QString ipv4() const;                void setIpv4(const QString &v);
    bool latencyFirst() const;           void setLatencyFirst(bool v);
    bool privateMode() const;            void setPrivateMode(bool v);
    QVariantList servers() const;         void setServers(const QVariantList &v);

    // ==================== 加密基础 getters/setters ====================
    bool enableEncryption() const;       void setEnableEncryption(bool v);
    QString encryptionAlgorithm() const; void setEncryptionAlgorithm(const QString &v);
    bool noTun() const;                  void setNoTun(bool v);
    int mtu() const;                     void setMtu(int v);
    QStringList listenAddresses() const; void setListenAddresses(const QStringList &v);
    QVariantList proxyNetworks() const;  void setProxyNetworks(const QVariantList &v);
    QStringList customRoutes() const;    void setCustomRoutes(const QStringList &v);

    // ==================== 传输协议 getters/setters ====================
    bool enableKcpProxy() const;          void setEnableKcpProxy(bool v);
    bool disableKcpInput() const;         void setDisableKcpInput(bool v);
    bool enableQuicProxy() const;         void setEnableQuicProxy(bool v);
    bool disableQuicInput() const;        void setDisableQuicInput(bool v);
    bool disableRelayKcp() const;         void setDisableRelayKcp(bool v);
    bool disableRelayQuic() const;        void setDisableRelayQuic(bool v);
    bool enableRelayForeignNetworkKcp() const;  void setEnableRelayForeignNetworkKcp(bool v);
    bool enableRelayForeignNetworkQuic() const; void setEnableRelayForeignNetworkQuic(bool v);

    // ==================== P2P 连接 getters/setters ====================
    bool disableUdpHolePunching() const;  void setDisableUdpHolePunching(bool v);
    bool disableTcpHolePunching() const;  void setDisableTcpHolePunching(bool v);
    bool disableUpnp() const;             void setDisableUpnp(bool v);
    bool needP2p() const;                 void setNeedP2p(bool v);
    bool lazyP2p() const;                 void setLazyP2p(bool v);
    bool p2pOnly() const;                 void setP2pOnly(bool v);
    bool disableP2p() const;              void setDisableP2p(bool v);
    bool disableSymHolePunching() const;  void setDisableSymHolePunching(bool v);
    bool relayAllPeerRpc() const;         void setRelayAllPeerRpc(bool v);
    bool bindDevice() const;              void setBindDevice(bool v);

    // ==================== 性能与系统 getters/setters ====================
    bool multiThread() const;             void setMultiThread(bool v);
    bool useSmoltcp() const;              void setUseSmoltcp(bool v);
    bool enableIpv6() const;              void setEnableIpv6(bool v);
    QString devName() const;              void setDevName(const QString &v);

    // ==================== 网络服务与列表 getters/setters ====================
    bool enableExitNode() const;          void setEnableExitNode(bool v);
    bool systemForwarding() const;        void setSystemForwarding(bool v);
    bool acceptDns() const;               void setAcceptDns(bool v);
    QString defaultProtocol() const;      void setDefaultProtocol(const QString &v);
    QStringList exitNodes() const;        void setExitNodes(const QStringList &v);
    bool enableForeignNetworkWhitelist() const; void setEnableForeignNetworkWhitelist(bool v);
    QString foreignNetworkWhitelist() const;    void setForeignNetworkWhitelist(const QString &v);

    // ==================== 安全模式 getters/setters ====================
    bool secureModeEnabled() const;        void setSecureModeEnabled(bool v);
    QString localPrivateKey() const;        void setLocalPrivateKey(const QString &v);
    QString credentialFile() const;         void setCredentialFile(const QString &v);

    /**
     * @brief 生成一个随机的 X25519 私钥并写入本地私钥字段
     *
     * 由 OpenSSL 生成 32 字节随机私钥（已按 RFC 7748 clamp），
     * 写入后走既有防抖自动保存流程落库。
     *
     * @return true 生成并写入成功，false 生成失败
     */
    Q_INVOKABLE bool generateRandomPrivateKey();

    /**
     * @brief 由当前本地私钥实时计算公钥
     *
     * 公钥不持久化，仅按需计算。私钥为空或无效时返回空字符串。
     *
     * @return 44 字符 Base64 公钥；失败（空/无效私钥）返回空字符串
     */
    Q_INVOKABLE QString derivePublicKey();

    /**
     * @brief 将文件选择器返回的 file:// URL（或本地路径）转换为本地文件路径
     *
     * 平台路径处理统一交给 Qt 的 QUrl：Windows 返回 C:/...，Linux 返回 /home/...。
     *
     * @param urlOrPath 可能是 file:// URL，也可能是普通本地路径
     * @return 本地路径字符串；输入为空时返回空字符串
     */
    Q_INVOKABLE QString toLocalFilePath(const QString &urlOrPath);

    /**
     * @brief 从仓库加载指定实例名称的配置到编辑器
     * @param instanceName 配置实例名（对应 network_configs 表主键）
     *
     * 加载前先刷写待保存修改；随后用仓库数据（或默认空配置 + 错误消息）整体替换
     * 内存草稿，并一次性广播全部字段与状态信号。此方法被 QML 直接调用，也被 cancel() 复用。
     */
    Q_INVOKABLE void loadConfig(const QString &instanceName);

    /**
     * @brief 将当前编辑的配置保存到仓库
     * @return true 保存成功，false 保存失败（错误消息写入 errorMessages）
     *
     * 保存失败时 hasUnsavedChanges 保持为 true——数据尚未持久化，用户仍可重试。
     */
    Q_INVOKABLE bool save();

    /**
     * @brief 放弃所有未保存的修改，重新从仓库加载
     *
     * 实际上是 loadConfig(currentInstanceName()) 的语义糖。
     * 当 currentInstanceName 为空（即新建配置尚未保存过）时退化为 clear()。
     */
    Q_INVOKABLE void cancel();

    /**
     * @brief 清空当前编辑器状态为默认值
     *
     * 清空前先刷写防抖窗口内的修改，避免尚未落库的编辑被丢弃。
     * 通常用于"新建配置"场景——先 clear() 再进入空白编辑界面。
     */
    Q_INVOKABLE void clear();

    /**
     * @brief 立即刷写尚未触发的自动保存（防抖定时器未到期的修改）
     *
     * 在切换配置 / 销毁编辑页面等"即将离开"场景前调用，确保不丢失修改。
     * 没有待保存修改时不做任何事。
     */
    Q_INVOKABLE void flushAutoSave();

    /**
     * @brief 将当前实例的全部网络设置恢复为默认值并立即落库
     * @return true 重置成功，false 失败（无当前实例名或写库失败，错误消息写入 errorMessages）
     *
     * 语义：
     * 1. 仅保留显示名称 displayName（元数据，不属于网络设置），其余字段恢复默认
     * 2. 立即写入仓库并刷新编辑器所有字段绑定
     * 3. 重置后 hasUnsavedChanges 置 false（内存与仓库一致）
     */
    Q_INVOKABLE bool resetToDefaults();

    /**
     * @brief 按字段名读取当前值（反射直达具名 Q_PROPERTY）
     *
     * @param key 字段名（与本类具名属性同名，如 "hostname"、"servers"）
     * @return 字段当前值；key 不存在时返回无效 QVariant
     */
    Q_INVOKABLE QVariant fieldValue(const QString &key) const;

    /**
     * @brief 按字段名写入新值（反射直达具名属性的 WRITE setter）
     *
     * 自动继承具名 setter 的全部语义：值比较去重、置脏、
     * 300ms 防抖自动保存、NOTIFY 信号刷新 QML 绑定。
     *
     * @param key 字段名
     * @param value 新值（QVariant 自动转换为属性类型）
     * @return true 写入成功；key 不存在或属性只读时返回 false
     */
    Q_INVOKABLE bool setFieldValue(const QString &key, const QVariant &value);

    /**
     * @brief 同步外部重命名的显示名称到当前编辑快照
     *
     * 仅当 instanceName 是当前编辑实例时更新 m_conf.displayName；
     * 不标记 dirty、不触发自动保存——重命名已由协调方落库。
     * 用于防止用户重命名列表项后，后续完整保存把编辑器旧显示名覆盖回去。
     *
     * @param instanceName 被重命名的配置实例名
     * @param displayName 新的显示名称
     */
    void syncDisplayName(const QString &instanceName, const QString &displayName);

    /**
     * @brief 丢弃当前编辑快照并清空编辑器，不刷写待保存修改
     *
     * 与 clear() 不同：clear() 会先刷写待保存修改，本方法直接丢弃。
     * 用于配置已被删除 / 外部对象失效等场景，
     * 避免把已删除配置的编辑器快照重新保存回仓库（"复活"配置）。
     */
    void discardAndClear();

signals:
    // ==================== 编辑器状态信号 ====================
    /// 当前编辑的配置实例名称发生变更（loadConfig / clear 时触发）
    void currentInstanceNameChanged();
    /// 未保存变更状态发生变化（字段被编辑 / 保存 / 加载 / 清空时触发）
    void hasUnsavedChangesChanged();
    /// 错误消息列表发生变化（加载失败 / 保存失败 / 错误被清除时触发）
    void errorMessagesChanged();
    /// 表单元数据重建（语言切换后 refreshFormSections() 触发）
    void formSectionsChanged();
    /// 草稿已成功落库（save() 成功时触发），供列表模型刷新对应行
    void configSaved(const QString &instanceName);

    // ==================== 字段变更信号 ====================
    // 每个 Q_PROPERTY 对应一个 NOTIFY 信号，QML 引擎依赖这些信号实现属性绑定更新
    // 命名规则：{propertyName}Changed；批量替换草稿后由 emitCurrentChanged() 统一广播

    void displayNameChanged();
    void hostnameChanged();
    void networkNameChanged();
    void networkSecretChanged();
    void dhcpChanged();
    void ipv4Changed();
    void latencyFirstChanged();
    void privateModeChanged();
    void serversChanged();
    void enableEncryptionChanged();
    void encryptionAlgorithmChanged();
    void noTunChanged();
    void mtuChanged();
    void listenAddressesChanged();
    void proxyNetworksChanged();
    void customRoutesChanged();
    void enableKcpProxyChanged();
    void disableKcpInputChanged();
    void enableQuicProxyChanged();
    void disableQuicInputChanged();
    void disableRelayKcpChanged();
    void disableRelayQuicChanged();
    void enableRelayForeignNetworkKcpChanged();
    void enableRelayForeignNetworkQuicChanged();
    void disableUdpHolePunchingChanged();
    void disableTcpHolePunchingChanged();
    void disableUpnpChanged();
    void needP2pChanged();
    void lazyP2pChanged();
    void p2pOnlyChanged();
    void disableP2pChanged();
    void disableSymHolePunchingChanged();
    void relayAllPeerRpcChanged();
    void bindDeviceChanged();
    void multiThreadChanged();
    void useSmoltcpChanged();
    void enableIpv6Changed();
    void devNameChanged();
    void enableExitNodeChanged();
    void systemForwardingChanged();
    void acceptDnsChanged();
    void defaultProtocolChanged();
    void exitNodesChanged();
    void enableForeignNetworkWhitelistChanged();
    void foreignNetworkWhitelistChanged();
    void secureModeEnabledChanged();
    void localPrivateKeyChanged();
    void credentialFileChanged();

private:
    /**
     * @brief 写入一个字段：值相同则什么都不做，否则赋值 → 置脏 → 广播 NOTIFY
     *
     * 47 个具名 setter 都只是它的一行转发，因此"比较-赋值-置脏-通知"这套语义
     * 只有一处实现。置脏顺带完成防抖自动保存的调度（见 AutoSaveGate::touch）。
     *
     * @param cell NetworkConf 的成员指针（字段本身即存储位置，编辑器不再另存一份）
     * @param value 新值
     * @param notify 该字段对应的 NOTIFY 信号
     *
     * 定义在 .cpp，只在本编译单元实例化——不需要（也不应）暴露给其他翻译单元。
     */
    template <typename Cell>
    void writeField(Cell NetworkConf::*cell, const Cell &value,
                    void (ConfigEditorViewModel::*notify)());

    /**
     * @brief 一次性广播所有字段的变更信号
     *
     * 用于整体替换草稿的场景（load / clear / reset）：遍历本类自己的属性表，
     * 逐个触发其 NOTIFY 信号，让 QML 侧所有绑定重新求值。
     * 状态类属性（实例名 / 脏标记 / 错误消息 / 表单元数据）各有显式信号驱动，
     * 此处跳过，避免 load 时同一信号被发两次。
     *
     * 新增 NetworkConf 字段时无需在此登记——这是它与手写 emit 清单的关键差别。
     */
    void emitCurrentChanged();

    /// 配置命令服务（非本类所有，生命周期由外部管理）
    ConfigCommandService *m_commandService;

    /// 当前在编辑器中暂存的网络配置副本（字段的唯一定义处）
    NetworkConf m_conf;

    /// 防抖自动保存闸门：脏标记 + 单次定时器 + 落库回调
    bineasytier::config_edit::AutoSaveGate m_autoSave;

    /// 操作结果错误消息列表（空列表表示无错误）
    QStringList m_errorMessages;

    /// 表单结构元数据缓存（构造时由 ConfigFormSchema 填充，语言切换后重建）
    QVariantList m_formSections;
};
