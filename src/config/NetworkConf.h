/**
 * @file NetworkConf.h
 * @brief 单个网络实例的强类型配置模型。
 *
 * 设计取舍：
 * - 字段以公开成员暴露，供 ConfigEditorViewModel 与 QML 表单直接绑定。
 *   曾考虑全部改成 getter/setter，但每次改字段都要动十几个调用点，
 *   收益只在"自动标脏"这一点上，不值。
 * - 标脏因此是手动的：直接改成员不会自动置脏，调用方在提交前调
 *   markDirty()。setInstanceName() 是唯一自动置脏的入口，因为它是主键。
 * - 与数据库的边界是 QVariantMap（toFieldMap / fromFieldMap）。字段名
 *   使用 snake_case，与 EasyTier 的 TOML 键保持一致，转换时不必再维护
 *   第二套命名。
 * - servers / proxyNetworks 是嵌套结构，序列化规则单独处理（跳过空项），
 *   因此不参与标量字段表。
 */
#pragma once

#include <QString>
#include <QStringList>
#include <QVariantMap>
#include <QVector>

/**
 * @brief 一个服务器节点。
 *
 * uri 形如 `tcp://host:port`；publicKey 仅在使用非对称握手时需要，
 * 为空表示不做公钥校验。
 */
struct ServerPeer {
    QString uri;
    QString publicKey;

    /// 逐字段相等：编辑器据此判断列表是否真的变了（不变则不标脏）
    bool operator==(const ServerPeer &) const = default;
};

/**
 * @brief 一段代理子网。
 *
 * cidr 必填；mappedCidr 用于把本端网段映射到对端不同网段；
 * allow 限定放行的协议（tcp / udp / icmp），为空表示不限制。
 */
struct ProxyNetwork {
    QString cidr;
    QString mappedCidr;
    QStringList allow;

    /// 逐字段相等：编辑器据此判断列表是否真的变了（不变则不标脏）
    bool operator==(const ProxyNetwork &) const = default;
};

/**
 * @brief 网络实例配置。
 *
 * 生命周期内的三种状态：
 * 1. 新建 —— 构造函数套用默认值，dirty 为 true；
 * 2. 从库加载 —— fromFieldMap 读取并 markClean；
 * 3. 编辑中 —— 调用方改字段后自行 markDirty，保存成功后 markClean。
 */
class NetworkConf {
public:
    /** @brief 构造并套用默认值。@param instanceName 主键，可留空待创建时赋值 */
    explicit NetworkConf(const QString &instanceName = QString());

    /// @brief 实例名（主键）
    QString instanceName() const;
    /// @brief 改主键，自动置脏
    void setInstanceName(const QString &name);

    /// @brief 自上次 markClean 以来是否有改动
    bool dirty() const;
    /// @brief 清除脏标记（保存成功后调用）
    void markClean();
    /// @brief 手动置脏（直接改公开成员后调用）
    void markDirty();

    /**
     * @brief 导出为字段映射，供仓储层逐列写入。
     *
     * 只包含配置字段，不含 displayName 与实例名 —— 前者是本地元数据，
     * 后者是主键，由调用方单独传参。
     */
    QVariantMap toFieldMap() const;

    /**
     * @brief 从字段映射还原配置。
     *
     * 缺失字段回落到默认值而不是零值（例如 mtu 缺失应为 1380 而非 0），
     * 这样旧版本写入的记录升级后仍能正常工作。返回对象的 dirty 为 false。
     */
    static NetworkConf fromFieldMap(const QVariantMap &map, const QString &instanceName);

    /**
     * @brief 补齐可推导的默认值。
     *
     * 只填空值，不覆盖已有配置：用户显式填过的协议不会被改回 tcp。
     */
    static void applyDefaults(NetworkConf &conf);

    // ---------------- 本地元数据（不入库的配置列、不进导出 TOML） ----------------

    QString displayName; ///< 列表与页面标题里展示的名字

    // ---------------- 组网基础 ----------------

    QString hostname;         ///< 本机加入网络后的主机名
    QString networkName;      ///< 网络名，参与网络标识推导
    QString networkSecret;    ///< 网络密钥，所有节点需一致
    bool    dhcp = true;      ///< 由网络分配地址；关闭后使用 ipv4
    QString ipv4;             ///< 静态地址，dhcp 为 false 时生效
    bool    latencyFirst = false; ///< 选路时优先低延迟而非高带宽
    bool    privateMode = true;   ///< 拒绝转发非本网络的流量
    QVector<ServerPeer> servers;  ///< 初始连接的对端列表

    // ---------------- 加密与链路 ----------------

    bool    enableEncryption = true;
    QString encryptionAlgorithm; ///< 空则由 applyDefaults 补 aes-gcm
    bool    noTun = false;       ///< 不创建虚拟网卡，只做中转
    int     mtu = 1380;
    QStringList listenAddresses;          ///< 显式监听地址，空则由系统决定
    QVector<ProxyNetwork> proxyNetworks;  ///< 对外代理的网段
    QStringList customRoutes;             ///< 额外下发到系统路由表的网段

    // ---------------- 传输协议（KCP / QUIC） ----------------

    bool enableKcpProxy = false;
    bool disableKcpInput = false;
    bool enableQuicProxy = false;
    bool disableQuicInput = false;
    bool disableRelayKcp = false;
    bool disableRelayQuic = false;
    bool enableRelayForeignNetworkKcp = false;
    bool enableRelayForeignNetworkQuic = false;

    // ---------------- P2P 与穿透 ----------------

    bool disableUdpHolePunching = false;
    bool disableTcpHolePunching = false;
    bool disableUpnp = false;
    bool needP2p = false;
    bool lazyP2p = false;
    bool p2pOnly = false;
    bool disableP2p = false;
    bool disableSymHolePunching = false;
    bool relayAllPeerRpc = false;
    bool bindDevice = true; ///< 绑定物理设备，避免流量走错网卡

    // ---------------- 运行参数 ----------------

    bool    multiThread = true;
    bool    useSmoltcp = false;
    bool    enableIpv6 = true;
    QString devName; ///< 自定义网卡名，空则由系统生成

    // ---------------- 出口节点与白名单 ----------------

    bool    enableExitNode = false;
    bool    systemForwarding = false;
    bool    acceptDns = false;
    QString defaultProtocol; ///< 空则由 applyDefaults 补 tcp
    QStringList exitNodes;
    bool    enableForeignNetworkWhitelist = false;
    QString foreignNetworkWhitelist;

    // ---------------- 安全模式（临时密钥） ----------------

    bool    secureModeEnabled = false;
    QString localPrivateKey;  ///< X25519 私钥（base64），用于推导公钥
    QString credentialFile;   ///< 由 daemon 托管的临时凭证文件路径

private:
    /**
     * @brief 列表字段的宽松读取。
     *
     * 历史版本曾把 servers 存成纯字符串数组，现版本存对象数组；
     * 两种格式都要能读出来，否则老用户的配置会变成空列表。
     */
    static QStringList toStringList(const QVariant &v);

    QString m_instanceName;
    bool m_dirty = false;
};
