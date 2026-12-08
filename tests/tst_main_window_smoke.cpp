/**
 * @file tst_main_window_smoke.cpp
 * @brief 主窗口的 QML 冒烟测试
 *
 * MainV2.qml 是整个应用的 QML 入口，此前没有任何自动验证：它加载失败只会在
 * 启动时表现为白窗口，编译期检查覆盖不到绑定求值。
 *
 * 这里加载真实的 MainV2.qml，断言三件事：
 *   1. 三块骨架（侧边栏 / 页面容器 / 状态栏）都实例化成功
 *   2. 侧边栏点击后的索引同步确实生效（onItemClicked 里两行赋值）
 *   3. 断连时状态栏进入告警态 —— 验证状态经属性传入后绑定仍然连通
 */
#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QTest>
#include <QUrl>

#include "app/AppServices.h"
#include "app/QmlSingletonRegistrar.h"
#include "sqlite_repository/DatabaseConnection.h"

#include "QmlSmokeSupport.h"

#include <QTemporaryDir>
#include <memory>

namespace {

/// 构建树里的 MainV2.qml（由根 CMake 注册到 BinEasyTier 模块下）
QString mainQmlPath()
{
    return QStringLiteral(BINEASYTIER_TEST_QML_DIR "/BinEasyTier/MainV2.qml");
}

} // namespace

class TestMainWindowSmoke : public QObject {
    Q_OBJECT

private:
    QTemporaryDir m_tempDir;
    std::unique_ptr<DatabaseConnection> m_db;

private slots:
    void init()
    {
        if (bineasytier_test::isOffscreenPlatform())
            QSKIP("offscreen 平台下主窗口 QML 渲染崩溃（场景图路径，非业务缺陷），视觉冒烟在真实显示环境执行");
        QVERIFY(m_tempDir.isValid());
        m_db = std::make_unique<DatabaseConnection>(
            m_tempDir.filePath(QStringLiteral("main_window.db")));
        QVERIFY(m_db->open());
    }

    void cleanup()
    {
        m_db.reset();
    }

    void windowLoadsWithSkeleton()
    {
        const QString buildDir = QStringLiteral(BINEASYTIER_TEST_QML_DIR);

        QQmlApplicationEngine engine;
        engine.addImportPath(buildDir);

        AppServices services(m_db->database(), &engine, AppServices::SkipDaemonConnection);
        registerQmlSingletons(engine, services);

        bineasytier_test::MessageCapture capture;
        engine.load(QUrl::fromLocalFile(mainQmlPath()));

        if (engine.rootObjects().isEmpty()) {
            capture.stop();
            QFAIL(qPrintable(QStringLiteral("QML 加载失败:\n%1").arg(capture.report())));
        }

        QObject *window = engine.rootObjects().first();
        QObject *sidebar = window->findChild<QObject *>(QStringLiteral("sidebar"));
        QObject *pageContainer = window->findChild<QObject *>(QStringLiteral("pageContainer"));
        QObject *statusBar = window->findChild<QObject *>(QStringLiteral("statusBar"));

        QVERIFY2(sidebar != nullptr, "侧边栏未实例化");
        QVERIFY2(pageContainer != nullptr, "页面容器未实例化");
        QVERIFY2(statusBar != nullptr, "状态栏未实例化");

        // 启动时窗口不显示，由 main.cpp 决定何时 show
        QCOMPARE(window->property("visible").toBool(), false);

        // 没有后端时状态栏应处于断连态：这条同时验证了
        // connected/connecting 两个属性到 disconnected 的推导仍连通
        QCOMPARE(statusBar->property("connected").toBool(), false);
        QCOMPARE(statusBar->property("connecting").toBool(), false);
        QCOMPARE(statusBar->property("disconnected").toBool(), true);

        // 断连时版本号让位给「重新连接」：版本文案传进来了，但不可见
        QVERIFY(!statusBar->property("versionText").toString().isEmpty());

        capture.stop();
        QVERIFY2(capture.isEmpty(), qPrintable(capture.report()));
    }

    void sidebarClickSwitchesPage()
    {
        const QString buildDir = QStringLiteral(BINEASYTIER_TEST_QML_DIR);

        QQmlApplicationEngine engine;
        engine.addImportPath(buildDir);

        AppServices services(m_db->database(), &engine, AppServices::SkipDaemonConnection);
        registerQmlSingletons(engine, services);

        bineasytier_test::MessageCapture capture;
        engine.load(QUrl::fromLocalFile(mainQmlPath()));
        if (engine.rootObjects().isEmpty()) {
            capture.stop();
            QFAIL(qPrintable(QStringLiteral("QML 加载失败:\n%1").arg(capture.report())));
        }

        QObject *window = engine.rootObjects().first();
        QObject *sidebar = window->findChild<QObject *>(QStringLiteral("sidebar"));
        QObject *pageContainer = window->findChild<QObject *>(QStringLiteral("pageContainer"));
        QVERIFY(sidebar != nullptr);
        QVERIFY(pageContainer != nullptr);

        // 直接触发侧边栏信号，验证「两行赋值」把索引同步到页面容器
        QVERIFY(QMetaObject::invokeMethod(sidebar, "itemClicked", Q_ARG(int, 2)));
        QTest::qWait(50);

        QCOMPARE(sidebar->property("currentIndex").toInt(), 2);
        QCOMPARE(pageContainer->property("currentIndex").toInt(), 2);

        capture.stop();
        QVERIFY2(capture.isEmpty(), qPrintable(capture.report()));
    }
};

QTEST_MAIN(TestMainWindowSmoke)
#include "tst_main_window_smoke.moc"
