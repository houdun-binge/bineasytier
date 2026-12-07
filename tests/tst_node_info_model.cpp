/**
 * @file tst_node_info_model.cpp
 * @brief 在线节点列表模型的分段契约测试
 *
 * 分段是 QML 侧 ListView section 的唯一依据，一旦排序不再是「类别优先」，
 * 同一类别就会被其他类别切碎成多个段头，而界面上不会报错、只会看起来重复。
 * 因此这里锁死四件事：
 *   1. 类别判定（本机 > 服务器 > 用户，只看节点角色不看链路）；
 *   2. 类别序（本机 → 用户 → 服务器）压过延迟序，延迟只在段内生效；
 *   3. 段首标记与段内计数（段头由首行渲染，计数必须与可见行一致）；
 *   4. 隐藏服务器只影响可见行，清掉后能原样恢复。
 */
#include "core/runtime/NodeInfoModel.h"

#include <QSignalSpy>
#include <QTest>
#include <QVariantMap>

class TestNodeInfoModel : public QObject {
    Q_OBJECT

private slots:
    void classifiesLocalServerAndUser();
    void ordersSectionsEvenWhenInputIsShuffled();
    void marksSectionStartsAndCountsPerSection();
    void sortsByLatencyInsideSectionOnly();
    void disabledLatencySortKeepsSourceOrderWithinSection();
    void hidingServerNodesKeepsSourceAndRestoresCounts();
    void emptyListReportsZeroCounts();
    void repeatedIdenticalInjectionStaysSilent();
    void variantListEntryDerivesSectionFields();
    void localVirtualIpIgnoresNonLocalNodes();
};

namespace {

/// 造一条原始节点数据：只给出判定所需字段，类别由模型自行推导
NodeInfoItem makeNode(const QString &ip, const QString &type, int latencyMs, bool isLocal = false)
{
    NodeInfoItem item;
    item.virtualIp = ip;
    item.hostname = ip;
    item.isLocalNode = isLocal;
    item.connectionType = type;
    item.latencyMsValue = latencyMs;
    return item;
}

QVariant roleAt(const NodeInfoModel &model, int row, int role)
{
    return model.data(model.index(row, 0), role);
}

QString kindAt(const NodeInfoModel &model, int row)
{
    return roleAt(model, row, NodeInfoModel::NodeKindRole).toString();
}

} // namespace

void TestNodeInfoModel::classifiesLocalServerAndUser()
{
    NodeInfoModel model;
    model.setItems({
        makeNode(QStringLiteral("10.0.0.1"), QStringLiteral("Local"), 0, true),
        makeNode(QStringLiteral("10.0.0.2"), QStringLiteral("P2P"), 20),
        makeNode(QStringLiteral("10.0.0.3"), QStringLiteral("Relay"), 80),
        makeNode(QStringLiteral("10.0.0.4"), QStringLiteral("Server"), 40),
        // 未知连接类型仍属用户设备，不能因为认不出链路就归到服务器段
        makeNode(QStringLiteral("10.0.0.5"), QString(), 60),
    });

    QCOMPARE(model.count(), 5);
    QCOMPARE(model.localNodesCount(), 1);
    QCOMPARE(model.userNodesCount(), 3);
    QCOMPARE(model.serverNodesCount(), 1);

    // 类别序：本机 → 用户（按段内延迟 20/60/80）→ 服务器
    QCOMPARE(kindAt(model, 0), QStringLiteral("local"));
    QCOMPARE(kindAt(model, 1), QStringLiteral("user"));
    QCOMPARE(kindAt(model, 2), QStringLiteral("user"));
    QCOMPARE(kindAt(model, 3), QStringLiteral("user"));
    QCOMPARE(kindAt(model, 4), QStringLiteral("server"));

    QCOMPARE(roleAt(model, 0, NodeInfoModel::NodeKindTextRole).toString(),
             QStringLiteral("本机"));
    QCOMPARE(roleAt(model, 4, NodeInfoModel::NodeKindTextRole).toString(),
             QStringLiteral("服务器"));
}

void TestNodeInfoModel::ordersSectionsEvenWhenInputIsShuffled()
{
    NodeInfoModel model;
    // daemon 给的顺序是完全打乱的：服务器在前、用户夹在中间
    model.setItems({
        makeNode(QStringLiteral("srv-a"), QStringLiteral("Server"), 10),
        makeNode(QStringLiteral("user-a"), QStringLiteral("P2P"), 90),
        makeNode(QStringLiteral("local"), QStringLiteral("Local"), 0, true),
        makeNode(QStringLiteral("srv-b"), QStringLiteral("Server"), 5),
        makeNode(QStringLiteral("user-b"), QStringLiteral("Relay"), 30),
    });

    QCOMPARE(kindAt(model, 0), QStringLiteral("local"));
    QCOMPARE(roleAt(model, 0, NodeInfoModel::VirtualIpRole).toString(), QStringLiteral("local"));
    // 段内按延迟：user-b(30) 在 user-a(90) 之前，srv-b(5) 在 srv-a(10) 之前
    QCOMPARE(roleAt(model, 1, NodeInfoModel::VirtualIpRole).toString(), QStringLiteral("user-b"));
    QCOMPARE(roleAt(model, 2, NodeInfoModel::VirtualIpRole).toString(), QStringLiteral("user-a"));
    QCOMPARE(roleAt(model, 3, NodeInfoModel::VirtualIpRole).toString(), QStringLiteral("srv-b"));
    QCOMPARE(roleAt(model, 4, NodeInfoModel::VirtualIpRole).toString(), QStringLiteral("srv-a"));
}

void TestNodeInfoModel::marksSectionStartsAndCountsPerSection()
{
    NodeInfoModel model;
    model.setItems({
        makeNode(QStringLiteral("local"), QStringLiteral("Local"), 0, true),
        makeNode(QStringLiteral("user-a"), QStringLiteral("P2P"), 10),
        makeNode(QStringLiteral("user-b"), QStringLiteral("P2P"), 20),
        makeNode(QStringLiteral("srv-a"), QStringLiteral("Server"), 30),
        makeNode(QStringLiteral("srv-b"), QStringLiteral("Server"), 40),
        makeNode(QStringLiteral("srv-c"), QStringLiteral("Server"), 50),
    });

    QCOMPARE(roleAt(model, 0, NodeInfoModel::StartsSectionRole).toBool(), true);
    QCOMPARE(roleAt(model, 1, NodeInfoModel::StartsSectionRole).toBool(), true);
    QCOMPARE(roleAt(model, 2, NodeInfoModel::StartsSectionRole).toBool(), false);
    QCOMPARE(roleAt(model, 3, NodeInfoModel::StartsSectionRole).toBool(), true);
    QCOMPARE(roleAt(model, 4, NodeInfoModel::StartsSectionRole).toBool(), false);
    QCOMPARE(roleAt(model, 5, NodeInfoModel::StartsSectionRole).toBool(), false);

    // 段内所有行共享同一个计数，段头读首行即可
    QCOMPARE(roleAt(model, 0, NodeInfoModel::SectionCountRole).toInt(), 1);
    QCOMPARE(roleAt(model, 1, NodeInfoModel::SectionCountRole).toInt(), 2);
    QCOMPARE(roleAt(model, 2, NodeInfoModel::SectionCountRole).toInt(), 2);
    QCOMPARE(roleAt(model, 3, NodeInfoModel::SectionCountRole).toInt(), 3);
    QCOMPARE(roleAt(model, 5, NodeInfoModel::SectionCountRole).toInt(), 3);

    // 只有三处段首：段数等于不同类别数，不会因排序被切碎
    int starts = 0;
    for (int row = 0; row < model.count(); ++row) {
        if (roleAt(model, row, NodeInfoModel::StartsSectionRole).toBool())
            ++starts;
    }
    QCOMPARE(starts, 3);

    // 三段合计必须等于可见行数，否则标题栏的「用户 N · 服务器 N」会对不上列表
    QCOMPARE(model.localNodesCount() + model.userNodesCount() + model.serverNodesCount(),
             model.count());
}

void TestNodeInfoModel::sortsByLatencyInsideSectionOnly()
{
    NodeInfoModel model;
    model.setItems({
        makeNode(QStringLiteral("user-slow"), QStringLiteral("P2P"), 300),
        makeNode(QStringLiteral("srv-fast"), QStringLiteral("Server"), 8),
        makeNode(QStringLiteral("user-fast"), QStringLiteral("P2P"), 12),
        // 未知延迟在段内排末尾，但不能因此被挤到别的段去
        makeNode(QStringLiteral("user-unknown"), QStringLiteral("Relay"), -1),
        makeNode(QStringLiteral("local"), QStringLiteral("Local"), 0, true),
    });

    QCOMPARE(roleAt(model, 0, NodeInfoModel::VirtualIpRole).toString(), QStringLiteral("local"));
    QCOMPARE(roleAt(model, 1, NodeInfoModel::VirtualIpRole).toString(), QStringLiteral("user-fast"));
    QCOMPARE(roleAt(model, 2, NodeInfoModel::VirtualIpRole).toString(), QStringLiteral("user-slow"));
    QCOMPARE(roleAt(model, 3, NodeInfoModel::VirtualIpRole).toString(), QStringLiteral("user-unknown"));
    QCOMPARE(roleAt(model, 4, NodeInfoModel::VirtualIpRole).toString(), QStringLiteral("srv-fast"));
}

void TestNodeInfoModel::disabledLatencySortKeepsSourceOrderWithinSection()
{
    NodeInfoModel model;
    model.setSortByLatency(false);
    model.setItems({
        makeNode(QStringLiteral("user-slow"), QStringLiteral("P2P"), 300),
        makeNode(QStringLiteral("srv-fast"), QStringLiteral("Server"), 8),
        makeNode(QStringLiteral("user-fast"), QStringLiteral("P2P"), 12),
    });

    // 关掉开关只取消段内重排，类别分段必须保留，且段内维持 daemon 给的相对顺序
    QCOMPARE(kindAt(model, 0), QStringLiteral("user"));
    QCOMPARE(roleAt(model, 0, NodeInfoModel::VirtualIpRole).toString(), QStringLiteral("user-slow"));
    QCOMPARE(roleAt(model, 1, NodeInfoModel::VirtualIpRole).toString(), QStringLiteral("user-fast"));
    QCOMPARE(roleAt(model, 2, NodeInfoModel::VirtualIpRole).toString(), QStringLiteral("srv-fast"));
}

void TestNodeInfoModel::hidingServerNodesKeepsSourceAndRestoresCounts()
{
    NodeInfoModel model;
    model.setItems({
        makeNode(QStringLiteral("local"), QStringLiteral("Local"), 0, true),
        makeNode(QStringLiteral("user-a"), QStringLiteral("P2P"), 10),
        makeNode(QStringLiteral("srv-a"), QStringLiteral("Server"), 20),
        makeNode(QStringLiteral("srv-b"), QStringLiteral("Server"), 30),
    });
    QCOMPARE(model.count(), 4);
    QCOMPARE(model.serverNodesCount(), 2);

    model.setHideServerNodes(true);
    QCOMPARE(model.count(), 2);
    QCOMPARE(model.serverNodesCount(), 0);
    QCOMPARE(model.localNodesCount() + model.userNodesCount(), 2);
    for (int row = 0; row < model.count(); ++row)
        QVERIFY(kindAt(model, row) != QStringLiteral("server"));

    // 原始缓存不清空：关掉开关即可原样恢复
    model.setHideServerNodes(false);
    QCOMPARE(model.count(), 4);
    QCOMPARE(model.serverNodesCount(), 2);
}

void TestNodeInfoModel::emptyListReportsZeroCounts()
{
    NodeInfoModel model;
    QCOMPARE(model.count(), 0);
    QCOMPARE(model.localNodesCount(), 0);
    QCOMPARE(model.userNodesCount(), 0);
    QCOMPARE(model.serverNodesCount(), 0);
    QVERIFY(model.localVirtualIp().isEmpty());

    model.setItems({});
    QCOMPARE(model.count(), 0);
}

void TestNodeInfoModel::repeatedIdenticalInjectionStaysSilent()
{
    QList<NodeInfoItem> raw{
        makeNode(QStringLiteral("local"), QStringLiteral("Local"), 0, true),
        makeNode(QStringLiteral("user-a"), QStringLiteral("P2P"), 10),
        makeNode(QStringLiteral("srv-a"), QStringLiteral("Server"), 20),
    };

    NodeInfoModel model;
    QSignalSpy countsSpy(&model, &NodeInfoModel::countsChanged);
    QSignalSpy countSpy(&model, &NodeInfoModel::countChanged);

    model.setItems(raw);
    QCOMPARE(countsSpy.count(), 1);
    QCOMPARE(countSpy.count(), 1);

    // 心跳每 3 秒重注入同一份数据：模型必须保持安静，否则 QML 委托会被反复重建
    model.setItems(raw);
    model.setItems(raw);
    QCOMPARE(countsSpy.count(), 1);
    QCOMPARE(countSpy.count(), 1);

    // 数量变化时才发 countChanged；类别分布变化才发 countsChanged
    raw.append(makeNode(QStringLiteral("srv-b"), QStringLiteral("Server"), 25));
    model.setItems(raw);
    QCOMPARE(countsSpy.count(), 2);
    QCOMPARE(countSpy.count(), 2);

    raw.removeLast();
    raw.append(makeNode(QStringLiteral("user-b"), QStringLiteral("Relay"), 25));
    model.setItems(raw);
    QCOMPARE(countsSpy.count(), 3);
    QCOMPARE(countSpy.count(), 2);
}

void TestNodeInfoModel::variantListEntryDerivesSectionFields()
{
    NodeInfoModel model;
    QVariantMap local;
    local[QStringLiteral("virtualIp")] = QStringLiteral("10.1.0.1");
    local[QStringLiteral("hostname")] = QStringLiteral("me");
    local[QStringLiteral("isLocalNode")] = true;
    local[QStringLiteral("connType")] = QStringLiteral("Local");
    local[QStringLiteral("latencyMs")] = 0;

    QVariantMap peer;
    peer[QStringLiteral("virtualIp")] = QStringLiteral("10.1.0.2");
    peer[QStringLiteral("hostname")] = QStringLiteral("phone");
    peer[QStringLiteral("isLocalNode")] = false;
    peer[QStringLiteral("connType")] = QStringLiteral("P2P");
    peer[QStringLiteral("connMethod")] = QStringLiteral("udp");
    peer[QStringLiteral("latencyMs")] = 15;

    QVariantMap server;
    server[QStringLiteral("virtualIp")] = QStringLiteral("0.0.0.0");
    server[QStringLiteral("hostname")] = QStringLiteral("public-1");
    server[QStringLiteral("isLocalNode")] = false;
    server[QStringLiteral("connType")] = QStringLiteral("Server");
    server[QStringLiteral("latencyMs")] = 45;

    model.setFromVariantList({server, peer, local});

    QCOMPARE(model.count(), 3);
    QCOMPARE(kindAt(model, 0), QStringLiteral("local"));
    QCOMPARE(kindAt(model, 1), QStringLiteral("user"));
    QCOMPARE(kindAt(model, 2), QStringLiteral("server"));
    QCOMPARE(roleAt(model, 1, NodeInfoModel::NodeKindTextRole).toString(), QStringLiteral("用户"));
    QCOMPARE(roleAt(model, 1, NodeInfoModel::SectionCountRole).toInt(), 1);
    QCOMPARE(roleAt(model, 1, NodeInfoModel::ConnectionTypeTextRole).toString(),
             QStringLiteral("直连"));
    QCOMPARE(roleAt(model, 0, NodeInfoModel::StartsSectionRole).toBool(), true);
    QCOMPARE(model.localNodesCount(), 1);
    QCOMPARE(model.userNodesCount(), 1);
    QCOMPARE(model.serverNodesCount(), 1);
}

void TestNodeInfoModel::localVirtualIpIgnoresNonLocalNodes()
{
    NodeInfoModel model;
    model.setItems({
        makeNode(QStringLiteral("10.1.0.9"), QStringLiteral("Server"), 10),
        makeNode(QStringLiteral("10.1.0.1"), QStringLiteral("Local"), 0, true),
        makeNode(QStringLiteral("10.1.0.2"), QStringLiteral("P2P"), 30),
    });

    // 本机段恒在首位，复制虚拟 IP 必须拿到本机自己那条
    QCOMPARE(kindAt(model, 0), QStringLiteral("local"));
    QCOMPARE(model.localVirtualIp(), QStringLiteral("10.1.0.1"));

    // 隐藏服务器不影响本机 IP（服务器段被过滤后本机仍是首行）
    model.setHideServerNodes(true);
    QCOMPARE(model.localVirtualIp(), QStringLiteral("10.1.0.1"));
}

QTEST_MAIN(TestNodeInfoModel)
#include "tst_node_info_model.moc"
