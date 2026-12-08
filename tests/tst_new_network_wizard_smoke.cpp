/**
 * @file tst_new_network_wizard_smoke.cpp
 * @brief 新建网络四步向导的 QML 冒烟测试（一期 B-2/B-4）。
 *
 * 向导只有从总览页「新建」按钮才能拉起，日常回归摸不到；属性写错、
 * 校验漏分支、finish 数据链路断掉都只能点开界面才发现。这里用真实
 * AppServices 装配 + registerQmlSingletons 搭 QML 环境，依次验证：
 *   1. 实例化与默认状态（step0 未选模式时不可下一步）
 *   2. 每一步的校验门（网络名/密钥/静态 IP 分支）
 *   3. peers 文本批量解析（注释行/带公钥行/纯 URI 行）
 *   4. finish 全链路：createConfig → 写编辑器字段 → save 落库
 *
 * 无守护进程环境，autoStart 固定置 false，不触碰启动链路。
 */
#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QSignalSpy>
#include <QSqlDatabase>
#include <QTemporaryDir>
#include <QTest>
#include <memory>

#include "QmlSmokeSupport.h"
#include "app/AppServices.h"
#include "app/QmlSingletonRegistrar.h"
#include "core/viewmodels/ConfigEditorViewModel.h"
#include "sqlite_repository/DatabaseConnection.h"
#include "core/viewmodels/ConfigListModel.h"

namespace {

/// 承载向导的最小窗口：Dialog 是 Popup，需要 Overlay，不能单独当根对象加载
constexpr char kHarness[] = R"QML(
import QtQuick
import BinEasyTier

Window {
    id: harness
    width: 800
    height: 900
    visible: false

    NewNetworkWizard {
        objectName: "newNetworkWizard"
    }
}
)QML";

} // namespace

class TestNewNetworkWizardSmoke : public QObject {
    Q_OBJECT

private:
    QTemporaryDir m_tempDir;
    std::unique_ptr<DatabaseConnection> m_db;

    static QObject *wizardOf(QQmlApplicationEngine &engine)
    {
        return engine.rootObjects().first()->findChild<QObject *>(
            QStringLiteral("newNetworkWizard"));
    }

    /// QML function 的返回值一律以 QVariant 承接：Q_RETURN_ARG(bool) 在
    /// QML 方法上解析不到签名，invokeMethod 会静默失败并留下假 false
    static bool invokeValid(QObject *wizard)
    {
        QVariant ok;
        QMetaObject::invokeMethod(wizard, "stepValid", Q_RETURN_ARG(QVariant, ok));
        return ok.toBool();
    }

    static QVariantList invokePeers(QObject *wizard)
    {
        return wizard->property("peers").value<QVariantList>();
    }

private slots:
    void init()
    {
        if (bineasytier_test::isOffscreenPlatform())
            QSKIP("offscreen 平台下完整向导 QML 渲染崩溃（场景图路径，非业务缺陷），视觉冒烟在真实显示环境执行");
        QVERIFY(m_tempDir.isValid());
        m_db = std::make_unique<DatabaseConnection>(
            m_tempDir.filePath(QStringLiteral("wizard_smoke.db")));
        QVERIFY(m_db->open());
    }

    void cleanup()
    {
        m_db.reset();
    }

    /// 目标：向导在真实装配环境实例化，默认 step0 且未选模式时不可推进
    void wizardLoadsWithDefaultState()
    {
        const QString buildDir = QStringLiteral(BINEASYTIER_TEST_QML_DIR);

        QQmlApplicationEngine engine;
        engine.addImportPath(buildDir);

        AppServices services(m_db->database(), &engine, AppServices::SkipDaemonConnection);
        registerQmlSingletons(engine, services);

        bineasytier_test::MessageCapture capture;
        engine.loadData(QByteArray(kHarness));

        if (engine.rootObjects().isEmpty()) {
            capture.stop();
            QFAIL(qPrintable(QStringLiteral("QML 加载失败:\n%1").arg(capture.report())));
        }

        QObject *wizard = wizardOf(engine);
        QVERIFY(wizard != nullptr);

        QCOMPARE(wizard->property("stepCount").toInt(), 4);
        QCOMPARE(wizard->property("step").toInt(), 0);
        QCOMPARE(wizard->property("mode").toString(), QString());
        QCOMPARE(wizard->property("useDhcp").toBool(), true);
        QCOMPARE(wizard->property("autoStart").toBool(), true);

        // 未选模式：不允许下一步
        QCOMPARE(invokeValid(wizard), false);

        // 选了模式：step0 放行
        wizard->setProperty("mode", QStringLiteral("quick"));
        QCOMPARE(invokeValid(wizard), true);

        QTest::qWait(100);
        capture.stop();
        QVERIFY2(capture.isEmpty(), qPrintable(capture.report()));
    }

    /// 目标：step1 的校验门覆盖 空网络名 / 空密钥 / 静态 IP 缺失与格式 四个分支
    void validationGatesOnStep1()
    {
        const QString buildDir = QStringLiteral(BINEASYTIER_TEST_QML_DIR);

        QQmlApplicationEngine engine;
        engine.addImportPath(buildDir);

        AppServices services(m_db->database(), &engine, AppServices::SkipDaemonConnection);
        registerQmlSingletons(engine, services);

        bineasytier_test::MessageCapture capture;
        engine.loadData(QByteArray(kHarness));
        if (engine.rootObjects().isEmpty()) {
            capture.stop();
            QFAIL(qPrintable(QStringLiteral("QML 加载失败:\n%1").arg(capture.report())));
        }
        QObject *wizard = wizardOf(engine);
        QVERIFY(wizard != nullptr);

        wizard->setProperty("mode", QStringLiteral("create"));
        wizard->setProperty("step", 1);

        // 全空：拦截
        QCOMPARE(invokeValid(wizard), false);

        // 只填网络名：缺密钥仍拦截
        wizard->setProperty("networkName", QStringLiteral("office-net"));
        QCOMPARE(invokeValid(wizard), false);

        // 密钥也填上：DHCP 默认开，放行
        wizard->setProperty("networkSecret", QStringLiteral("s3cret"));
        QCOMPARE(invokeValid(wizard), true);

        // 关 DHCP 但没填静态 IP：拦截
        wizard->setProperty("useDhcp", false);
        QCOMPARE(invokeValid(wizard), false);

        // 静态 IP 格式错：拦截
        wizard->setProperty("virtualIp", QStringLiteral("10.144.144"));
        QCOMPARE(invokeValid(wizard), false);

        // 合法 CIDR：放行
        wizard->setProperty("virtualIp", QStringLiteral("10.144.144.1/24"));
        QCOMPARE(invokeValid(wizard), true);

        QTest::qWait(50);
        capture.stop();
        QVERIFY2(capture.isEmpty(), qPrintable(capture.report()));
    }

    /// 目标：peers 文本框按行解析，# 注释忽略，空格分隔公钥
    void collectPeersParsesLines()
    {
        const QString buildDir = QStringLiteral(BINEASYTIER_TEST_QML_DIR);

        QQmlApplicationEngine engine;
        engine.addImportPath(buildDir);

        AppServices services(m_db->database(), &engine, AppServices::SkipDaemonConnection);
        registerQmlSingletons(engine, services);

        bineasytier_test::MessageCapture capture;
        engine.loadData(QByteArray(kHarness));
        if (engine.rootObjects().isEmpty()) {
            capture.stop();
            QFAIL(qPrintable(QStringLiteral("QML 加载失败:\n%1").arg(capture.report())));
        }
        QObject *wizard = wizardOf(engine);
        QVERIFY(wizard != nullptr);

        auto *peersInput = wizard->findChild<QObject *>(QStringLiteral("peersInput"));
        QVERIFY2(peersInput != nullptr, "peersInput 未找到（objectName 丢失）");

        peersInput->setProperty("text", QStringLiteral(
            "# 这是注释行\n"
            "tcp://public.easytier.top:11010 abc123key\n"
            "\n"
            "udp://192.168.1.10:11010\n"));

        QVERIFY(QMetaObject::invokeMethod(wizard, "collectPeers"));

        const QVariantList peers = invokePeers(wizard);
        QCOMPARE(peers.size(), 2);

        const QVariantMap first = peers.at(0).toMap();
        QCOMPARE(first.value(QStringLiteral("uri")).toString(),
                 QStringLiteral("tcp://public.easytier.top:11010"));
        QCOMPARE(first.value(QStringLiteral("publicKey")).toString(),
                 QStringLiteral("abc123key"));

        const QVariantMap second = peers.at(1).toMap();
        QCOMPARE(second.value(QStringLiteral("uri")).toString(),
                 QStringLiteral("udp://192.168.1.10:11010"));
        QCOMPARE(second.value(QStringLiteral("publicKey")).toString(), QString());

        QTest::qWait(50);
        capture.stop();
        QVERIFY2(capture.isEmpty(), qPrintable(capture.report()));
    }

    /// 目标：finish 全链路建实例、写字段、落库，发出 created 且状态复位
    void finishCreatesConfigAndWritesFields()
    {
        const QString buildDir = QStringLiteral(BINEASYTIER_TEST_QML_DIR);

        QQmlApplicationEngine engine;
        engine.addImportPath(buildDir);

        AppServices services(m_db->database(), &engine, AppServices::SkipDaemonConnection);
        registerQmlSingletons(engine, services);

        // createConfig 的承接方：真实 ConfigListModel 单例
        auto *configList = services.configListModel();
        QVERIFY2(configList != nullptr, "ConfigListModel 未创建");

        bineasytier_test::MessageCapture capture;
        engine.loadData(QByteArray(kHarness));
        if (engine.rootObjects().isEmpty()) {
            capture.stop();
            QFAIL(qPrintable(QStringLiteral("QML 加载失败:\n%1").arg(capture.report())));
        }
        QObject *wizard = wizardOf(engine);
        QVERIFY(wizard != nullptr);

        // 无守护进程：不触发启动链路
        wizard->setProperty("autoStart", false);
        wizard->setProperty("mode", QStringLiteral("quick"));
        wizard->setProperty("displayName", QStringLiteral("向导冒烟"));
        wizard->setProperty("networkName", QStringLiteral("smoke-net"));
        wizard->setProperty("networkSecret", QStringLiteral("s3cret"));
        wizard->setProperty("hostname", QStringLiteral("smoke-host"));
        wizard->setProperty("useDhcp", true);

        QSignalSpy createdSpy(wizard, SIGNAL(created(QString)));
        QVERIFY(createdSpy.isValid());

        QVariant finished;
        QVERIFY(QMetaObject::invokeMethod(wizard, "finish", Q_RETURN_ARG(QVariant, finished)));
        QCOMPARE(finished.toBool(), true);

        QCOMPARE(createdSpy.size(), 1);
        const QString instanceName = createdSpy.at(0).at(0).toString();
        QVERIFY2(!instanceName.isEmpty(), "created 信号未带回实例名");

        // 落库断言：列表多了 1 条配置
        QCOMPARE(configList->property("count").toInt(), 1);

        // 状态复位：向导回到 step0，收集字段清空
        QCOMPARE(wizard->property("step").toInt(), 0);
        QCOMPARE(wizard->property("networkName").toString(), QString());
        QCOMPARE(wizard->property("mode").toString(), QString());

        QTest::qWait(100);
        capture.stop();
        QVERIFY2(capture.isEmpty(), qPrintable(capture.report()));
    }

    /// 目标：高级折叠区的输入真的写进了配置（分隔符容错 / 去重 / 空值不覆盖）
    void finishWritesAdvancedFields()
    {
        const QString buildDir = QStringLiteral(BINEASYTIER_TEST_QML_DIR);

        QQmlApplicationEngine engine;
        engine.addImportPath(buildDir);

        AppServices services(m_db->database(), &engine, AppServices::SkipDaemonConnection);
        registerQmlSingletons(engine, services);

        ConfigEditorViewModel *editor = services.configEditorViewModel();
        QVERIFY2(editor != nullptr, "ConfigEditorViewModel 未创建");

        bineasytier_test::MessageCapture capture;
        engine.loadData(QByteArray(kHarness));
        if (engine.rootObjects().isEmpty()) {
            capture.stop();
            QFAIL(qPrintable(QStringLiteral("QML 加载失败:\n%1").arg(capture.report())));
        }
        QObject *wizard = wizardOf(engine);
        QVERIFY(wizard != nullptr);

        wizard->setProperty("autoStart", false);
        wizard->setProperty("mode", QStringLiteral("create"));
        wizard->setProperty("networkName", QStringLiteral("adv-net"));
        wizard->setProperty("networkSecret", QStringLiteral("s3cret"));
        wizard->setProperty("advancedOpen", true);
        wizard->setProperty("enableIpv6", false);
        // 空格 / 英文逗号 / 中文逗号 / 分号混用，且带一个重复项
        wizard->setProperty("exitNodesText",
                            QStringLiteral("10.126.126.1, 10.126.126.2  10.126.126.1"));
        wizard->setProperty("routesText", QStringLiteral("192.168.10.0/24；192.168.20.0/24"));
        wizard->setProperty("proxyCidrsText", QStringLiteral("192.168.1.0/24，192.168.2.0/24"));

        // 摘要只列改动项：IPv6 关闭 + 2 个出口 + 2 条路由 + 2 个代理子网。
        // 必须在 finish 之前取——finish 成功后会 resetWizard 清空高级输入
        QVariant summary;
        QVERIFY(QMetaObject::invokeMethod(wizard, "advancedSummary", Q_RETURN_ARG(QVariant, summary)));
        QVERIFY2(summary.toString().contains(QStringLiteral("IPv6")),
                 qPrintable(summary.toString()));

        QVariant finished;
        QVERIFY(QMetaObject::invokeMethod(wizard, "finish", Q_RETURN_ARG(QVariant, finished)));
        QCOMPARE(finished.toBool(), true);

        QCOMPARE(editor->property("enableIpv6").toBool(), false);
        QCOMPARE(editor->property("exitNodes").toStringList(),
                 (QStringList{QStringLiteral("10.126.126.1"), QStringLiteral("10.126.126.2")}));
        QCOMPARE(editor->property("customRoutes").toStringList(),
                 (QStringList{QStringLiteral("192.168.10.0/24"), QStringLiteral("192.168.20.0/24")}));

        const QVariantList networks = editor->property("proxyNetworks").toList();
        QCOMPARE(networks.size(), 2);
        QCOMPARE(networks.at(0).toMap().value(QStringLiteral("cidr")).toString(),
                 QStringLiteral("192.168.1.0/24"));

        QTest::qWait(50);
        capture.stop();
        QVERIFY2(capture.isEmpty(), qPrintable(capture.report()));
    }
};

QTEST_MAIN(TestNewNetworkWizardSmoke)
#include "tst_new_network_wizard_smoke.moc"
