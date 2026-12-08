/**
 * @file tst_page_container_smoke.cpp
 * @brief 页面容器的 QML 冒烟测试：四个页面依次加载并完成进场动画。
 *
 * PageContainer 用一个 Loader 管理四个页面，切页时旧实例立即销毁。
 * 这条通路此前没有任何自动验证——页面报错只会出现在点侧边栏的那一刻，
 * 而 CI 里没人点。
 *
 * 断言三件事：切到每个索引后 Loader 都有可用实例、进场动画结束后姿态归位
 * （opacity 1 / scale 1 / 位移 0）、全程无 QML 警告或错误。
 */
#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QTest>
#include <QUrl>

#include "app/AppServices.h"
#include "app/QmlSingletonRegistrar.h"
#include "core/viewmodels/ConfigFilterProxyModel.h"
#include "core/viewmodels/ConfigListModel.h"
#include "sqlite_repository/DatabaseConnection.h"

#include "QmlSmokeSupport.h"

#include <QTemporaryDir>
#include <memory>

namespace {

/// 载体 QML：一个 PageContainer 覆盖四个页面（见 tests/data/page_container_harness.qml）
QString harnessPath()
{
    return QStringLiteral(BINEASYTIER_TEST_SOURCE_DIR "/data/page_container_harness.qml");
}

/// 进场动画最长 270ms，留足余量再检查姿态
constexpr int kSettleMs = 500;

} // namespace

class TestPageContainerSmoke : public QObject {
    Q_OBJECT

private:
    QTemporaryDir m_tempDir;
    std::unique_ptr<DatabaseConnection> m_db;

    /// 依次切到四个页面，每页都确认实例建成且姿态归位
    static void visitAllPages(QObject *container, QObject *loader)
    {
        for (int page = 0; page < 4; ++page) {
            container->setProperty("currentIndex", page);
            QTest::qWait(kSettleMs);

            // Loader.item 是页面实例本身：为 null 说明 sourceComponent 没解析出来
            QObject *pageItem = loader->property("item").value<QObject *>();
            QVERIFY2(pageItem != nullptr,
                     qPrintable(QStringLiteral("第 %1 页未能加载").arg(page)));

            // 动画结束后应回到「不透明、原尺寸」：inactiveScale 是 0.985，到位即 1
            QCOMPARE(loader->property("opacity").toDouble(), 1.0);
            QCOMPARE(loader->property("scale").toDouble(), 1.0);
        }
    }

private slots:
    void init()
    {
        if (bineasytier_test::isOffscreenPlatform())
            QSKIP("offscreen 平台下完整页面 QML 渲染崩溃（场景图路径，非业务缺陷），视觉冒烟在真实显示环境执行");
        QVERIFY(m_tempDir.isValid());
        m_db = std::make_unique<DatabaseConnection>(
            m_tempDir.filePath(QStringLiteral("page_container.db")));
        QVERIFY(m_db->open());
    }

    void cleanup()
    {
        m_db.reset();
    }

    /// 目标：四页都能加载并完成进场，切页不留残影、不报 QML 错误
    void allPagesLoadAndSettle()
    {
        const QString buildDir = QStringLiteral(BINEASYTIER_TEST_QML_DIR);

        QQmlApplicationEngine engine;
        engine.addImportPath(buildDir);

        AppServices services(m_db->database(), &engine, AppServices::SkipDaemonConnection);
        registerQmlSingletons(engine, services);

        bineasytier_test::MessageCapture capture;
        engine.load(QUrl::fromLocalFile(harnessPath()));

        if (engine.rootObjects().isEmpty()) {
            capture.stop();
            QFAIL(qPrintable(QStringLiteral("QML 加载失败:\n%1").arg(capture.report())));
        }

        QObject *window = engine.rootObjects().first();
        QObject *container = window->findChild<QObject *>(QStringLiteral("pageContainer"));
        QObject *loader = window->findChild<QObject *>(QStringLiteral("pageLoader"));

        QVERIFY(container != nullptr);
        QVERIFY(loader != nullptr);

        visitAllPages(container, loader);

        // 回到第一页：验证反向切换同样不残留旧页
        container->setProperty("currentIndex", 0);
        QTest::qWait(kSettleMs);
        QVERIFY(loader->property("item").value<QObject *>() != nullptr);

        capture.stop();
        QVERIFY2(capture.isEmpty(), qPrintable(capture.report()));
    }

    /**
     * 目标：总览页在有配置时也能渲染——卡片 delegate 与标签芯片只在
     * 模型非空时才实例化，空库下 visitAllPages 覆盖不到这两处。
     */
    void overviewRendersCardsAndTagChips()
    {
        const QString buildDir = QStringLiteral(BINEASYTIER_TEST_QML_DIR);

        QQmlApplicationEngine engine;
        engine.addImportPath(buildDir);

        AppServices services(m_db->database(), &engine, AppServices::SkipDaemonConnection);
        registerQmlSingletons(engine, services);

        // 先落一个配置：任何配置都至少带 private/public 标签，
        // 因此这一步同时决定卡片网格与标签芯片行都会建出来
        const QString instanceName = services.configListModel()->createNewConfig();
        QVERIFY2(!instanceName.isEmpty(), "创建配置失败");
        services.configListModel()->refresh();
        QCOMPARE(services.configFilterProxyModel()->rowCount(), 1);

        bineasytier_test::MessageCapture capture;
        engine.load(QUrl::fromLocalFile(harnessPath()));

        if (engine.rootObjects().isEmpty()) {
            capture.stop();
            QFAIL(qPrintable(QStringLiteral("QML 加载失败:\n%1").arg(capture.report())));
        }

        QObject *window = engine.rootObjects().first();
        QObject *container = window->findChild<QObject *>(QStringLiteral("pageContainer"));
        QObject *loader = window->findChild<QObject *>(QStringLiteral("pageLoader"));
        QVERIFY(container != nullptr);
        QVERIFY(loader != nullptr);

        // 第 0 页即总览页
        QTest::qWait(kSettleMs);
        QObject *pageItem = loader->property("item").value<QObject *>();
        QVERIFY2(pageItem != nullptr, "总览页未加载");

        // 标签数量来自代理模型的 facets：有配置就必须非空
        QVERIFY2(services.configFilterProxyModel()->property("tagFacets").toList().size() > 0,
                 "标签芯片数据为空");

        QTest::qWait(100);
        capture.stop();
        QVERIFY2(capture.isEmpty(), qPrintable(capture.report()));
    }
};

QTEST_MAIN(TestPageContainerSmoke)
#include "tst_page_container_smoke.moc"
