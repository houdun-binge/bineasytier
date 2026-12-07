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
#include <QQuickWindow>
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

/// 一条本机 + 一条用户节点 + 一条服务器节点：覆盖三个类别分段
QList<NodeInfoItem> sampleNodes()
{
    NodeInfoItem local;
    local.virtualIp = QStringLiteral("10.126.126.1");
    local.hostname = QStringLiteral("self-host");
    local.isLocalNode = true;
    local.connectionType = QStringLiteral("Local");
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
    peer.connectionType = QStringLiteral("P2P");
    peer.connectionTypeText = QStringLiteral("直连");
    peer.connectionTypeLevel = QStringLiteral("green");
    peer.latencyText = QStringLiteral("35 ms");
    peer.latencyLevel = QStringLiteral("green");
    peer.latencyMsValue = 35;
    peer.showLatency = true;
    peer.protocol = QStringLiteral("udp");
    peer.rxBytes = 8 * 1024 * 1024;
    peer.txBytes = 2 * 1024 * 1024;

    NodeInfoItem server;
    server.virtualIp = QStringLiteral("0.0.0.0");
    server.hostname = QStringLiteral("public-server");
    server.isLocalNode = false;
    server.connectionType = QStringLiteral("Server");
    server.connectionTypeText = QStringLiteral("服务器");
    server.connectionTypeLevel = QStringLiteral("blue");
    server.latencyText = QStringLiteral("76 ms");
    server.latencyLevel = QStringLiteral("orange");
    server.latencyMsValue = 76;
    server.showLatency = true;
    server.protocol = QStringLiteral("tcp");
    server.rxBytes = 179 * 1024;
    server.txBytes = 1209 * 1024;

    return { local, peer, server };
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
        QCOMPARE(model->rowCount(), 3);

        bineasytier_test::MessageCapture capture;
        engine.load(QUrl::fromLocalFile(harnessPath()));

        if (engine.rootObjects().isEmpty()) {
            capture.stop();
            QFAIL(qPrintable(QStringLiteral("QML 加载失败:\n%1").arg(capture.report())));
        }

        QObject *window = engine.rootObjects().first();
        // 窗口必须真正显示：ListView 只给视口内的行建 delegate，窗口不可见时
        // 只会预建两行，第三行（服务器段）永远不实例化，断言就会假失败
        if (auto *quickWindow = qobject_cast<QQuickWindow *>(window)) {
            quickWindow->setVisible(true);
            QVERIFY(QTest::qWaitForWindowExposed(quickWindow, 3000));
            QTest::qWait(100);
        }

        QObject *page = window->findChild<QObject *>(QStringLiteral("runtimeStatus"));
        QObject *list = window->findChild<QObject *>(QStringLiteral("nodeListView"));
        QObject *panel = window->findChild<QObject *>(QStringLiteral("trafficPanel"));

        QVERIFY2(page != nullptr, "页面未实例化");
        QVERIFY2(list != nullptr, "节点列表未实例化");
        QVERIFY2(panel != nullptr, "流量面板未实例化");

        // 有节点时页面应显示内容、隐藏空态
        QCOMPARE(page->property("hasNodes").toBool(), true);
        QCOMPARE(list->property("count").toInt(), 3);
        QCOMPARE(panel->property("visible").toBool(), true);

        // delegate 实例化：contentItem 的子项就是行实例。数量为 0 说明
        // required property 注入失败，行根本没建出来（测试会静默空转）
        QTest::qWait(100);
        QQuickItem *content = list->property("contentItem").value<QQuickItem *>();
        QVERIFY(content != nullptr);
        // 三个类别各一行，因此三行都是段首；ListView 可能预建额外 delegate，故用 >=
        QVERIFY(content->childItems().size() >= 3);

        // 分段标题由段首行渲染：三个段首行都应带段头，行高大于行体 56
        const auto childHeight = [content](int index) {
            const auto items = content->childItems();
            return index < items.size() ? items.at(index)->height() : 0.0;
        };
        QVERIFY2(childHeight(0) > 56, "本机段首行未渲染段头");
        QVERIFY2(childHeight(1) > 56, "用户段首行未渲染段头");
        QVERIFY2(childHeight(2) > 56, "服务器段首行未渲染段头");

        // 可选抓帧：BINEASYTIER_SMOKE_SNAPSHOT=<png 路径> 时把带数据的页面存成图片，
        // 供人工核对分段/标签/配色（本测试不依赖图片比对，未设变量时不产生文件）。
        // 必须在切到日志页之前抓，否则截到的是日志空态
        const QString shotPath = qEnvironmentVariable("BINEASYTIER_SMOKE_SNAPSHOT");
        if (!shotPath.isEmpty()) {
            auto *shotWindow = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
            QVERIFY(shotWindow != nullptr);
            QTest::qWait(100);
            QVERIFY2(shotWindow->grabWindow().save(shotPath), qPrintable(shotPath));
        }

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
