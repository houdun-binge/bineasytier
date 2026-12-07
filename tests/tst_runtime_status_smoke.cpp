/**
 * @file tst_runtime_status_smoke.cpp
 * @brief 运行状态页的 QML 冒烟测试：带节点数据渲染两个标签页
 *
 * 该页此前只在页面容器测试里被加载过一次，而那一次模型是空的：
 * 流量面板不显示、节点 delegate 从不实例化、日志面板也不出现。
 * 也就是说页面里最容易出错的两块（Canvas 绘制、delegate 角色绑定）从未被执行。
 *
 * 这里先往模型里注入两条节点（一条本机、一条对端），再加载页面，
 * 断言 delegate 真的建出来了、切到日志页不报错。
 */
#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QTest>
#include <QUrl>

#include "app/AppServices.h"
#include "app/QmlSingletonRegistrar.h"
#include "core/runtime/NodeInfoModel.h"
#include "core/runtime/VpnRuntimeService.h"
#include "sqlite_repository/DatabaseConnection.h"

#include "QmlSmokeSupport.h"

#include <QTemporaryDir>
#include <memory>

namespace {

QString harnessPath()
{
    return QStringLiteral(BINEASYTIER_TEST_SOURCE_DIR "/data/runtime_status_harness.qml");
}

/// 一条本机节点 + 一条对端节点：本机没有延迟，对端有延迟与流量
QList<NodeInfoItem> sampleNodes()
{
    NodeInfoItem local;
    local.virtualIp = QStringLiteral("10.126.126.1");
    local.hostname = QStringLiteral("self-host");
    local.isLocalNode = true;
    local.connectionTypeText = QStringLiteral("本机");
    local.connectionTypeLevel = QStringLiteral("green");
    local.showLatency = false;
    local.protocol = QStringLiteral("tcp");
    local.rxBytes = 300 * 1024;
    local.txBytes = 120 * 1024;

    NodeInfoItem peer;
    peer.virtualIp = QStringLiteral("10.126.126.2");
    peer.hostname = QStringLiteral("peer-host");
    peer.isLocalNode = false;
    peer.connectionTypeText = QStringLiteral("直连");
    peer.connectionTypeLevel = QStringLiteral("green");
    peer.latencyText = QStringLiteral("35 ms");
    peer.latencyLevel = QStringLiteral("green");
    peer.latencyMsValue = 35;
    peer.showLatency = true;
    peer.protocol = QStringLiteral("udp");
    peer.rxBytes = 8 * 1024 * 1024;
    peer.txBytes = 2 * 1024 * 1024;

    return { local, peer };
}

} // namespace

class TestRuntimeStatusSmoke : public QObject {
    Q_OBJECT

private:
    QTemporaryDir m_tempDir;
    std::unique_ptr<DatabaseConnection> m_db;

private slots:
    void init()
    {
        QVERIFY(m_tempDir.isValid());
        m_db = std::make_unique<DatabaseConnection>(
            m_tempDir.filePath(QStringLiteral("runtime_status.db")));
        QVERIFY(m_db->open());
    }

    void cleanup()
    {
        m_db.reset();
    }

    /// 目标：有节点时流量面板与节点行都实例化，切标签页不留 QML 错误
    void rendersNodesAndLogTabs()
    {
        const QString buildDir = QStringLiteral(BINEASYTIER_TEST_QML_DIR);

        QQmlApplicationEngine engine;
        engine.addImportPath(buildDir);

        AppServices services(m_db->database(), &engine, AppServices::SkipDaemonConnection);
        registerQmlSingletons(engine, services);

        NodeInfoModel *model = services.vpnRuntimeService()->nodeInfoModel();
        QVERIFY(model != nullptr);
        model->setItems(sampleNodes());
        QCOMPARE(model->rowCount(), 2);

        bineasytier_test::MessageCapture capture;
        engine.load(QUrl::fromLocalFile(harnessPath()));

        if (engine.rootObjects().isEmpty()) {
            capture.stop();
            QFAIL(qPrintable(QStringLiteral("QML 加载失败:\n%1").arg(capture.report())));
        }

        QObject *window = engine.rootObjects().first();
        QObject *page = window->findChild<QObject *>(QStringLiteral("runtimeStatus"));
        QObject *list = window->findChild<QObject *>(QStringLiteral("nodeListView"));
        QObject *panel = window->findChild<QObject *>(QStringLiteral("trafficPanel"));

        QVERIFY2(page != nullptr, "页面未实例化");
        QVERIFY2(list != nullptr, "节点列表未实例化");
        QVERIFY2(panel != nullptr, "流量面板未实例化");

        // 有节点时页面应显示内容、隐藏空态
        QCOMPARE(page->property("hasNodes").toBool(), true);
        QCOMPARE(list->property("count").toInt(), 2);
        QCOMPARE(panel->property("visible").toBool(), true);

        // delegate 实例化：contentItem 的子项就是行实例。数量为 0 说明
        // required property 注入失败，行根本没建出来（测试会静默空转）
        QTest::qWait(100);
        QQuickItem *content = list->property("contentItem").value<QQuickItem *>();
        QVERIFY(content != nullptr);
        QCOMPARE(content->childItems().size(), 2);

        // 切到日志页：日志为空，应显示空态且不报错。
        // 这一页的日志面板（ScrollView + TextArea）只在切换后才有意义地求值
        QObject *tabBar = window->findChild<QObject *>(QStringLiteral("tabBar"));
        QVERIFY(tabBar != nullptr);
        tabBar->setProperty("currentIndex", 1);
        QTest::qWait(50);
        QCOMPARE(page->property("hasLogs").toBool(), false);

        capture.stop();
        QVERIFY2(capture.isEmpty(), qPrintable(capture.report()));
    }
};

QTEST_MAIN(TestRuntimeStatusSmoke)
#include "tst_runtime_status_smoke.moc"
