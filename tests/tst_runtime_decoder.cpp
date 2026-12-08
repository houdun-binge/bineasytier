/**
 * @file tst_runtime_decoder.cpp
 * @brief 运行状态数据层的纯逻辑测试。
 *
 * 覆盖：daemon 载荷解码（节点/日志）、事件格式化、时间戳格式化、
 * 流量速率差分、运行日志缓存的时间戳去重与条数上限。
 */
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTest>
#include <QVariantMap>

#include "core/runtime/InstanceInfoDecoder.h"
#include "core/runtime/RunningStatusCache.h"
#include "core/runtime/TrafficRateTracker.h"

namespace {

/// 构造一份贴近 daemon 实际返回的实例 JSON
QJsonObject sampleInstanceJson()
{
    const auto address = [](quint32 value) {
        return QJsonObject{{QStringLiteral("address"),
                                                                  QJsonObject{{QStringLiteral("addr"), static_cast<qint64>(value)}}}};
    };

    // 10.0.0.1 / 10.0.0.2 / 10.0.0.3 / 10.0.0.4
    const QJsonArray routes{
        QJsonObject{{QStringLiteral("peer_id"), 1},
                    {QStringLiteral("ipv4_addr"), address(0x0A000001)},
                    {QStringLiteral("hostname"), QStringLiteral("self")}},
        QJsonObject{{QStringLiteral("peer_id"), 2},
                    {QStringLiteral("ipv4_addr"), address(0x0A000002)},
                    {QStringLiteral("hostname"), QStringLiteral("direct-peer")},
                    {QStringLiteral("path_latency"), 99},
                    {QStringLiteral("stun_info"),
                     QJsonObject{{QStringLiteral("udp_nat_type"), QStringLiteral("Symmetric")},
                                 {QStringLiteral("tcp_nat_type"), QStringLiteral("FullCone")}}}},
        QJsonObject{{QStringLiteral("peer_id"), 3},
                    {QStringLiteral("ipv4_addr"), address(0x0A000003)},
                    {QStringLiteral("hostname"), QStringLiteral("public-server")},
                    {QStringLiteral("path_latency"), 30},
                    {QStringLiteral("stun_info"),
                     QJsonObject{{QStringLiteral("udp_nat_type"), QStringLiteral("FullCone")}}},
                    {QStringLiteral("feature_flag"),
                     QJsonObject{{QStringLiteral("is_public_server"), true}}}},
        QJsonObject{{QStringLiteral("peer_id"), 4},
                    {QStringLiteral("ipv4_addr"), address(0x0A000004)},
                    {QStringLiteral("hostname"), QStringLiteral("relay-node")},
                    {QStringLiteral("path_latency"), 80}},
    };

    const QJsonArray peers{
        QJsonObject{{QStringLiteral("peer_id"), 2},
                    {QStringLiteral("conns"),
                     QJsonArray{QJsonObject{
                         {QStringLiteral("tunnel"), QJsonObject{{QStringLiteral("tunnel_type"), QStringLiteral("tcp")}}},
                         {QStringLiteral("stats"),
                          QJsonObject{{QStringLiteral("latency_us"), 15000},
                                      {QStringLiteral("rx_bytes"), 100},
                                      {QStringLiteral("tx_bytes"), 200}}}}}}},
    };

    const QJsonObject myNodeInfo{
        {QStringLiteral("peer_id"), 1},
        {QStringLiteral("hostname"), QStringLiteral("me")},
        {QStringLiteral("virtual_ipv4"), address(0x0A000001)},
        {QStringLiteral("listeners"),
         QJsonArray{QJsonObject{{QStringLiteral("url"), QStringLiteral("tcp://0.0.0.0:11010")}},
                    QJsonObject{{QStringLiteral("url"), QStringLiteral("udp://0.0.0.0:11010")}},
                    QJsonObject{{QStringLiteral("url"), QStringLiteral("wg://0.0.0.0:11011")}}}},
        {QStringLiteral("stun_info"),
         QJsonObject{{QStringLiteral("udp_nat_type"), QStringLiteral("PortRestricted")}}},
    };

    return QJsonObject{{QStringLiteral("routes"), routes},
                       {QStringLiteral("peers"), peers},
                       {QStringLiteral("my_node_info"), myNodeInfo}};
}

/// 事件流：daemon 按最新在前推送
QJsonArray sampleEvents()
{
    return QJsonArray{
        QStringLiteral(R"({"time":"2026-04-05T08:53:01","event":{"PeerAdded":2}})"),
        QStringLiteral(R"({"time":"2026-04-05T08:52:59","event":{"TunDeviceReady":"tun0"}})"),
    };
}

} // namespace

class TestRuntimeDecoder : public QObject {
    Q_OBJECT

private slots:
    /// IPv4 整数 → 点分十进制
    void ipv4TextFormatsDottedQuad()
    {
        QCOMPARE(bineasytier::runtime::ipv4Text(0xC0A80101u), QStringLiteral("192.168.1.1"));
        QCOMPARE(bineasytier::runtime::ipv4Text(0u), QStringLiteral("0.0.0.0"));
    }

    /// ISO 时间戳裁剪为 MM-dd HH:mm:ss；无 T 时原样返回
    void formatEventTimeTrimsDateAndZone()
    {
        QCOMPARE(bineasytier::runtime::formatEventTime(QStringLiteral("2026-04-05T08:52:59")),
                 QStringLiteral("04-05 08:52:59"));
        QCOMPARE(bineasytier::runtime::formatEventTime(QStringLiteral("2026-04-05T08:52:59.123Z")),
                 QStringLiteral("04-05 08:52:59"));
        QCOMPARE(bineasytier::runtime::formatEventTime(QStringLiteral("nonsense")),
                 QStringLiteral("nonsense"));
    }

    /// 已识别事件转中文描述，未识别事件带上原始数据
    void describeEventHandlesKnownAndUnknown()
    {
        QCOMPARE(bineasytier::runtime::describeEvent(QStringLiteral("PeerAdded"), QJsonValue(qint64(7))),
                 QStringLiteral("节点加入: ID=7"));
        QCOMPARE(bineasytier::runtime::describeEvent(QStringLiteral("ConnectError"),
                                               QJsonValue(QJsonArray{QStringLiteral("a"), QStringLiteral("b")})),
                 QStringLiteral("连接错误: a - b"));
        // 连接接受只有数组形态才可读，其他形态回落为通用格式
        QCOMPARE(bineasytier::runtime::describeEvent(QStringLiteral("ConnectionAccepted"), QJsonValue(qint64(5))),
                 QStringLiteral("ConnectionAccepted: 5"));
        QVERIFY(bineasytier::runtime::describeEvent(QStringLiteral("Whatever"), QJsonValue(true))
                    .startsWith(QStringLiteral("Whatever: ")));
    }

    /// 节点解析：本机在首位且带汇总流量，远端按直连/服务器/中继分类
    void decodeNodesClassifiesNodes()
    {
        const QVariantList nodes = bineasytier::runtime::decodeNodes(sampleInstanceJson());
        // 路由表含自身，本机不得重复出现
        QCOMPARE(nodes.size(), 4);

        const QVariantMap local = nodes.at(0).toMap();
        QCOMPARE(local.value(QStringLiteral("isLocalNode")).toBool(), true);
        QCOMPARE(local.value(QStringLiteral("virtualIp")).toString(), QStringLiteral("10.0.0.1"));
        QCOMPARE(local.value(QStringLiteral("connType")).toString(), QStringLiteral("Local"));
        // 只保留 tcp/udp 监听器，且去重
        QCOMPARE(local.value(QStringLiteral("protocol")).toString(), QStringLiteral("TCP,UDP"));
        QCOMPARE(local.value(QStringLiteral("rxBytes")).toLongLong(), 100LL);
        QCOMPARE(local.value(QStringLiteral("txBytes")).toLongLong(), 200LL);

        const QVariantMap direct = nodes.at(1).toMap();
        QCOMPARE(direct.value(QStringLiteral("connType")).toString(), QStringLiteral("P2P"));
        QCOMPARE(direct.value(QStringLiteral("protocol")).toString(), QStringLiteral("TCP"));
        // 直连时以连接实测延迟为准，覆盖 path_latency
        QCOMPARE(direct.value(QStringLiteral("latencyMs")).toInt(), 15);

        const QVariantMap server = nodes.at(2).toMap();
        QCOMPARE(server.value(QStringLiteral("connType")).toString(), QStringLiteral("Server"));
        QCOMPARE(server.value(QStringLiteral("latencyMs")).toInt(), 30);
        QVERIFY(!server.contains(QStringLiteral("protocol")));

        const QVariantMap relay = nodes.at(3).toMap();
        QCOMPARE(relay.value(QStringLiteral("connType")).toString(), QStringLiteral("Relay"));
        QCOMPARE(relay.value(QStringLiteral("latencyMs")).toInt(), 80);
        // 中继节点没有连接统计，收发记 0
        QCOMPARE(relay.value(QStringLiteral("rxBytes")).toLongLong(), 0LL);
    }

    /// NAT 类型：本机取 my_node_info、节点取 route；UDP 优先，缺失才看 TCP
    void decodeNodesCarriesNatType()
    {
        const QVariantList nodes = bineasytier::runtime::decodeNodes(sampleInstanceJson());
        QCOMPARE(nodes.size(), 4);

        // 本机来自 my_node_info.stun_info
        QCOMPARE(nodes.at(0).toMap().value(QStringLiteral("natType")).toString(),
                 QStringLiteral("端口受限"));
        // 直连节点同时有 UDP/TCP 两个值时，只认 UDP（P2P 打洞走 UDP）
        QCOMPARE(nodes.at(1).toMap().value(QStringLiteral("natType")).toString(),
                 QStringLiteral("对称型"));
        // 公共服务器只有 UDP 探测结果时也能显示
        QCOMPARE(nodes.at(2).toMap().value(QStringLiteral("natType")).toString(),
                 QStringLiteral("全锥形"));
        // 中继节点没有 stun_info：不写该字段，行内直接不渲染
        QVERIFY(!nodes.at(3).toMap().contains(QStringLiteral("natType")));
    }

    /// UDP 未探测出来时退回 TCP；两个都缺失时同样不写字段
    void decodeNodesNatTypeFallsBackToTcp()
    {
        const auto address = [](quint32 value) {
            return QJsonObject{{QStringLiteral("address"),
                                QJsonObject{{QStringLiteral("addr"), static_cast<qint64>(value)}}}};
        };

        const QJsonObject json{
            {QStringLiteral("routes"),
             QJsonArray{QJsonObject{{QStringLiteral("peer_id"), 7},
                                    {QStringLiteral("ipv4_addr"), address(0x0A000007)},
                                    {QStringLiteral("hostname"), QStringLiteral("tcp-only")},
                                    {QStringLiteral("stun_info"),
                                     QJsonObject{{QStringLiteral("tcp_nat_type"),
                                                  QStringLiteral("Restricted")}}}},
                        QJsonObject{{QStringLiteral("peer_id"), 8},
                                    {QStringLiteral("ipv4_addr"), address(0x0A000008)},
                                    {QStringLiteral("hostname"), QStringLiteral("no-stun")}}}}};

        const QVariantList nodes = bineasytier::runtime::decodeNodes(json);
        QCOMPARE(nodes.size(), 2);
        QCOMPARE(nodes.at(0).toMap().value(QStringLiteral("natType")).toString(),
                 QStringLiteral("地址受限"));
        QVERIFY(!nodes.at(1).toMap().contains(QStringLiteral("natType")));
    }

    /// 事件日志：按时间升序输出，并带上格式化时间戳
    void decodeEventsReversesToAscending()
    {
        QJsonObject json = sampleInstanceJson();
        json.insert(QStringLiteral("events"), sampleEvents());

        const QVariantList logs = bineasytier::runtime::decodeEvents(json);
        QCOMPARE(logs.size(), 2);

        const QVariantMap first = logs.at(0).toMap();
        QCOMPARE(first.value(QStringLiteral("timestamp")).toString(), QStringLiteral("04-05 08:52:59"));
        QCOMPARE(first.value(QStringLiteral("message")).toString(), QStringLiteral("TUN 设备就绪: tun0"));
        QCOMPARE(logs.at(1).toMap().value(QStringLiteral("message")).toString(),
                 QStringLiteral("节点加入: ID=2"));
    }

    /// Base64 载荷往返；非法载荷标记为 invalid 而不是抛异常
    void decodeInstancePayloadValidatesInput()
    {
        QJsonObject json = sampleInstanceJson();
        json.insert(QStringLiteral("events"), sampleEvents());

        const QString payload =
            QString::fromUtf8(QJsonDocument(json).toJson(QJsonDocument::Compact).toBase64());
        const auto decoded = bineasytier::runtime::decodeInstancePayload(payload);
        QVERIFY(decoded.valid);
        QCOMPARE(decoded.nodes.size(), 4);
        QCOMPARE(decoded.logs.size(), 2);

        QVERIFY(!bineasytier::runtime::decodeInstancePayload(QStringLiteral("bm90LWpzb24=")).valid);
        QVERIFY(!bineasytier::runtime::decodeInstancePayload(QStringLiteral("!!!")).valid);
    }

    /// 首次采样无基线，速率为 0；有基线后按时间差换算
    void trafficRateNeedsTwoSamples()
    {
        bineasytier::runtime::TrafficRateTracker tracker;

        auto reading = tracker.sample(QStringLiteral("a"), 1000, 2000, 1000);
        QCOMPARE(reading.rxRate, 0.0);
        QCOMPARE(reading.rxTotal, 1000LL);

        // 1 秒后新增 500/1000 字节 → 500 B/s 与 1000 B/s
        reading = tracker.sample(QStringLiteral("a"), 1500, 3000, 2000);
        QCOMPARE(reading.rxRate, 500.0);
        QCOMPARE(reading.txRate, 1000.0);
    }

    /// 计数器归零（重连）时不应算出负速率
    void trafficRateIgnoresCounterReset()
    {
        bineasytier::runtime::TrafficRateTracker tracker;
        tracker.sample(QStringLiteral("a"), 5000, 5000, 1000);

        const auto reading = tracker.sample(QStringLiteral("a"), 10, 20, 2000);
        QCOMPARE(reading.rxRate, 0.0);
        QCOMPARE(reading.txRate, 0.0);
        QCOMPARE(reading.rxTotal, 10LL);
    }

    /// 忘记实例后重新采样应视为首次
    void trafficRateForgetDropsBaseline()
    {
        bineasytier::runtime::TrafficRateTracker tracker;
        tracker.sample(QStringLiteral("a"), 100, 100, 1000);
        tracker.forget(QStringLiteral("a"));

        const auto reading = tracker.sample(QStringLiteral("a"), 200, 200, 2000);
        QCOMPARE(reading.rxRate, 0.0);
    }

    /// 日志合并只收比末尾更新的条目
    void statusCacheMergesOnlyNewerLogs()
    {
        bineasytier::runtime::RunningStatusCache cache;
        cache.mergeLogs({QVariantMap{{QStringLiteral("rawTimestamp"), QStringLiteral("t2")},
                                     {QStringLiteral("message"), QStringLiteral("second")}}});
        QCOMPARE(cache.logs().size(), 1);

        // 旧条目与重复条目都应被丢掉，只有更新的追加
        cache.mergeLogs({QVariantMap{{QStringLiteral("rawTimestamp"), QStringLiteral("t1")},
                                     {QStringLiteral("message"), QStringLiteral("older")}},
                         QVariantMap{{QStringLiteral("rawTimestamp"), QStringLiteral("t2")},
                                     {QStringLiteral("message"), QStringLiteral("second")}},
                         QVariantMap{{QStringLiteral("rawTimestamp"), QStringLiteral("t3")},
                                     {QStringLiteral("message"), QStringLiteral("third")}}});
        QCOMPARE(cache.logs().size(), 2);
        QCOMPARE(cache.logs().last().toMap().value(QStringLiteral("message")).toString(),
                 QStringLiteral("third"));
    }

    /// 本地插入的启动快照留在顶部，且不超上限
    void statusCachePrependKeepsOrderAndLimit()
    {
        bineasytier::runtime::RunningStatusCache cache;
        QVariantList logs;
        for (int i = 0; i < bineasytier::runtime::RunningStatusCache::kMaxLogEntries; ++i) {
            logs.append(QVariantMap{{QStringLiteral("rawTimestamp"), QString::number(i)},
                                    {QStringLiteral("message"), QString::number(i)}});
        }
        cache.mergeLogs(logs);
        QCOMPARE(cache.logs().size(), bineasytier::runtime::RunningStatusCache::kMaxLogEntries);

        cache.prependLog(QVariantMap{{QStringLiteral("rawTimestamp"), QStringLiteral("startup")},
                                     {QStringLiteral("message"), QStringLiteral("toml")}});
        QCOMPARE(cache.logs().size(), bineasytier::runtime::RunningStatusCache::kMaxLogEntries);
        QCOMPARE(cache.logs().first().toMap().value(QStringLiteral("message")).toString(),
                 QStringLiteral("toml"));
        // 最旧的一条被挤掉
        QCOMPARE(cache.logs().at(1).toMap().value(QStringLiteral("message")).toString(),
                 QStringLiteral("1"));
    }

    /// 清空后缓存状态归零
    void statusCacheClearResetsEverything()
    {
        bineasytier::runtime::RunningStatusCache cache;
        cache.setNodes({QVariantMap{{QStringLiteral("virtualIp"), QStringLiteral("10.0.0.1")}}});
        cache.mergeLogs({QVariantMap{{QStringLiteral("message"), QStringLiteral("x")}}});
        QVERIFY(!cache.isEmpty());

        cache.clear();
        QVERIFY(cache.isEmpty());
        QVERIFY(cache.nodes().isEmpty());
        QVERIFY(cache.logs().isEmpty());
    }
};

QTEST_MAIN(TestRuntimeDecoder)
#include "tst_runtime_decoder.moc"
