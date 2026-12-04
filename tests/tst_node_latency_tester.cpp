/**
 * @file tst_node_latency_tester.cpp
 * @brief 节点连通性测试服务的行为测试
 *
 * 拨测走真实 TCP 建连，因此测试在本机起一个 QTcpServer 当被拨对象：
 * 成功路径验建连耗时与「连通」文案，失败路径验端口拒绝与文案来源。
 * 协议判定与地址解析是纯函数，直接覆盖边界。
 */
#include "core/nettools/NodeLatencyTester.h"

#include <QTcpServer>
#include <QSignalSpy>
#include <QTest>

class TestNodeLatencyTester : public QObject {
    Q_OBJECT

private slots:
    void isTestable_acceptsTcpFamily_data();
    void isTestable_acceptsTcpFamily();
    void isTestable_rejectsUdpFamily();
    void isTestable_rejectsEmptyHost();

    void testNode_reportsSuccessAgainstListeningServer();
    void testNode_reportsRefusedConnection();
    void testNode_rejectsUdpWithoutDialing();
    void testNode_rejectsInvalidAddress();
    void testNode_ignoresDuplicateRequest();
    void testNode_settlesOnlyOnceDespiteTimeoutTimer();
    void cancelAll_clearsStateWithoutResult();
};

namespace {

/// 起一个只监听不 accept 的服务器：握手由内核完成，用于制造「可连通」目标
class LocalServer {
public:
    LocalServer()
    {
        m_server.listen(QHostAddress::LocalHost, 0);
    }

    quint16 port() const { return m_server.serverPort(); }
    QString uri() const { return QStringLiteral("tcp://127.0.0.1:%1").arg(port()); }

private:
    QTcpServer m_server;
};

/// 取一个刚被释放的端口：绑定后立即关闭，该端口上不会有监听者
quint16 releasedPort()
{
    QTcpServer probe;
    probe.listen(QHostAddress::LocalHost, 0);
    const quint16 port = probe.serverPort();
    probe.close();
    return port;
}

} // namespace

void TestNodeLatencyTester::isTestable_acceptsTcpFamily_data()
{
    QTest::addColumn<QString>("uri");

    // ws/wss 在握手阶段仍是 TCP，因此与 tcp/wg 一样可拨测
    QTest::newRow("tcp") << QStringLiteral("tcp://example.com:11010");
    QTest::newRow("wg") << QStringLiteral("wg://example.com:11010");
    QTest::newRow("ws") << QStringLiteral("ws://example.com:11010");
    QTest::newRow("wss") << QStringLiteral("wss://example.com:11010");
    // 省略端口走默认端口，仍算可测
    QTest::newRow("no-port") << QStringLiteral("tcp://example.com");
    // 大写前缀与首尾空白都应被规范化
    QTest::newRow("uppercase") << QStringLiteral("  TCP://example.com:11010  ");
    // IPv6 字面量：带端口与不带端口两种写法
    QTest::newRow("ipv6-port") << QStringLiteral("tcp://[::1]:11010");
    QTest::newRow("ipv6-no-port") << QStringLiteral("tcp://[::1]");
}

void TestNodeLatencyTester::isTestable_acceptsTcpFamily()
{
    QFETCH(QString, uri);

    NodeLatencyTester tester;
    QVERIFY2(tester.isTestable(uri), qPrintable(uri));
}

void TestNodeLatencyTester::isTestable_rejectsUdpFamily()
{
    NodeLatencyTester tester;
    QVERIFY(!tester.isTestable(QStringLiteral("udp://example.com:11010")));
    QVERIFY(!tester.isTestable(QStringLiteral("quic://example.com:11010")));
    QVERIFY(!tester.isTestable(QStringLiteral("UDP://example.com:11010")));
}

void TestNodeLatencyTester::isTestable_rejectsEmptyHost()
{
    NodeLatencyTester tester;
    QVERIFY(!tester.isTestable(QString()));
    QVERIFY(!tester.isTestable(QStringLiteral("   ")));
    // 只有协议前缀，主机为空
    QVERIFY(!tester.isTestable(QStringLiteral("tcp://")));
    QVERIFY(!tester.isTestable(QStringLiteral("tcp://   ")));
}

void TestNodeLatencyTester::testNode_reportsSuccessAgainstListeningServer()
{
    LocalServer server;
    QVERIFY(server.port() != 0);

    NodeLatencyTester tester;
    QSignalSpy started(&tester, &NodeLatencyTester::testStarted);
    QSignalSpy finished(&tester, &NodeLatencyTester::testFinished);
    QSignalSpy testingChanged(&tester, &NodeLatencyTester::testingChanged);

    tester.testNode(server.uri());
    QVERIFY(tester.testing());

    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 5000);
    QCOMPARE(started.count(), 1);
    QCOMPARE(started.first().at(0).toString(), server.uri());

    const QList<QVariant> args = finished.first();
    QCOMPARE(args.at(0).toString(), server.uri());
    QCOMPARE(args.at(1).toBool(), true);
    QVERIFY(args.at(2).toInt() >= 0);
    QCOMPARE(args.at(3).toString(), QStringLiteral("连通"));

    // 结束后状态回到空闲，且只翻转一次（不因多个完成路径重复通知）
    QVERIFY(!tester.testing());
    QCOMPARE(testingChanged.count(), 2);
}

void TestNodeLatencyTester::testNode_reportsRefusedConnection()
{
    const quint16 port = releasedPort();
    QVERIFY(port != 0);

    NodeLatencyTester tester;
    // 端口已释放，正常应立刻被拒绝；超时留足余量以防系统丢弃 SYN
    tester.setConnectTimeoutMs(3000);

    QSignalSpy finished(&tester, &NodeLatencyTester::testFinished);
    tester.testNode(QStringLiteral("tcp://127.0.0.1:%1").arg(port));
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 5000);

    const QList<QVariant> args = finished.first();
    QCOMPARE(args.at(1).toBool(), false);
    QVERIFY2(!args.at(3).toString().isEmpty(), "失败必须带原因，否则界面无法提示");
    QVERIFY(!tester.testing());
}

void TestNodeLatencyTester::testNode_rejectsUdpWithoutDialing()
{
    NodeLatencyTester tester;
    QSignalSpy started(&tester, &NodeLatencyTester::testStarted);
    QSignalSpy finished(&tester, &NodeLatencyTester::testFinished);
    QSignalSpy testingChanged(&tester, &NodeLatencyTester::testingChanged);

    tester.testNode(QStringLiteral("quic://127.0.0.1:11010"));

    // 未发起拨测：不进测试中状态，只有结果
    QCOMPARE(started.count(), 0);
    QCOMPARE(testingChanged.count(), 0);
    QVERIFY(!tester.testing());

    QCOMPARE(finished.count(), 1);
    QCOMPARE(finished.first().at(1).toBool(), false);
    QVERIFY(finished.first().at(3).toString().contains(QStringLiteral("UDP")));
}

void TestNodeLatencyTester::testNode_rejectsInvalidAddress()
{
    NodeLatencyTester tester;
    QSignalSpy started(&tester, &NodeLatencyTester::testStarted);
    QSignalSpy finished(&tester, &NodeLatencyTester::testFinished);

    tester.testNode(QStringLiteral("tcp://"));

    QCOMPARE(started.count(), 0);
    QCOMPARE(finished.count(), 1);
    QCOMPARE(finished.first().at(1).toBool(), false);
    QVERIFY(finished.first().at(3).toString().contains(QStringLiteral("地址格式无效")));
}

void TestNodeLatencyTester::testNode_ignoresDuplicateRequest()
{
    LocalServer server;

    NodeLatencyTester tester;
    QSignalSpy started(&tester, &NodeLatencyTester::testStarted);
    QSignalSpy finished(&tester, &NodeLatencyTester::testFinished);

    // 同一个地址连发两次：第二次必须被忽略，否则会话表里前一条会被顶掉、
    // 计时基线被重置
    tester.testNode(server.uri());
    tester.testNode(server.uri());

    QCOMPARE(started.count(), 1);

    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 5000);
    QTest::qWait(100);
    QCOMPARE(finished.count(), 1);
}

void TestNodeLatencyTester::testNode_settlesOnlyOnceDespiteTimeoutTimer()
{
    LocalServer server;

    NodeLatencyTester tester;
    // 超时设得比建连更快，验证结算后残留的超时定时器不会二次发结果
    tester.setConnectTimeoutMs(10);

    QSignalSpy finished(&tester, &NodeLatencyTester::testFinished);
    tester.testNode(server.uri());

    QTRY_VERIFY_WITH_TIMEOUT(finished.count() >= 1, 5000);
    QTest::qWait(150);
    QCOMPARE(finished.count(), 1);
}

void TestNodeLatencyTester::cancelAll_clearsStateWithoutResult()
{
    LocalServer server;

    NodeLatencyTester tester;
    QSignalSpy finished(&tester, &NodeLatencyTester::testFinished);
    QSignalSpy testingChanged(&tester, &NodeLatencyTester::testingChanged);

    tester.testNode(server.uri());
    QVERIFY(tester.testing());

    tester.cancelAll();
    QVERIFY(!tester.testing());
    QCOMPARE(testingChanged.count(), 2);

    // 取消不发结果；且取消后残留的信号不会再补发
    QTest::qWait(100);
    QCOMPARE(finished.count(), 0);

    // 幂等：没有进行中的测试时不再发信号
    tester.cancelAll();
    QCOMPARE(testingChanged.count(), 2);
}

QTEST_MAIN(TestNodeLatencyTester)
#include "tst_node_latency_tester.moc"
