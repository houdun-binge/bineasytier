/**
 * @file tst_favorite_nodes_smoke.cpp
 * @brief 节点收藏页的 QML 冒烟测试。
 *
 * 该页只在用户切到「节点收藏」时实例化，构建期检查覆盖不到。这里用真实
 * AppServices 装配，插入两个节点让列表真正渲染出行，再验证：
 *   1. 页面加载与行渲染过程中没有 QML 警告/错误；
 *   2. 行 delegate 确实建出来了（子项数量），避免空列表导致测试空转；
 *   3. 测速结果的写入路径（setResult 的整体赋值）能驱动界面刷新——
 *      这是历史 bug 所在：原地改写 var 属性不发通知，界面永远停在「未测速」。
 */
#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QTest>
#include <QUrl>
#include <QTemporaryDir>

#include <memory>

#include "QmlSmokeSupport.h"
#include "app/AppServices.h"
#include "app/QmlSingletonRegistrar.h"
#include "core/viewmodels/FavoriteNodeViewModel.h"
#include "sqlite_repository/DatabaseConnection.h"

namespace {

/// 载体 QML：插入两个节点后渲染收藏页（见 tests/data/favorite_nodes_harness.qml）
QString harnessPath()
{
    return QStringLiteral(BINEASYTIER_TEST_SOURCE_DIR "/data/favorite_nodes_harness.qml");
}

} // namespace

class TestFavoriteNodesSmoke : public QObject {
    Q_OBJECT

private:
    QTemporaryDir m_tempDir;
    std::unique_ptr<DatabaseConnection> m_db;

private slots:
    void init()
    {
        QVERIFY(m_tempDir.isValid());
        m_db = std::make_unique<DatabaseConnection>(
            m_tempDir.filePath(QStringLiteral("favorite_nodes.db")));
        QVERIFY(m_db->open());
    }

    void cleanup()
    {
        m_db.reset();
    }

    /// 目标：收藏页带着数据完成渲染，且测速结果能推到界面上
    void pageRendersRowsAndRefreshesTestResult()
    {
        QQmlApplicationEngine engine;
        engine.addImportPath(QStringLiteral(BINEASYTIER_TEST_QML_DIR));

        AppServices services(m_db->database(), &engine, AppServices::SkipDaemonConnection);
        registerQmlSingletons(engine, services);

        bineasytier_test::MessageCapture capture;
        engine.load(QUrl::fromLocalFile(harnessPath()));

        if (engine.rootObjects().isEmpty()) {
            capture.stop();
            QFAIL(qPrintable(QStringLiteral("QML 加载失败:\n%1").arg(capture.report())));
        }

        QObject *window = engine.rootObjects().first();
        QObject *page = window->findChild<QObject *>(QStringLiteral("favoritesPage"));
        QVERIFY2(page != nullptr, "未找到收藏页");

        QTest::qWait(100);

        // 两个节点已入库并进入模型
        QCOMPARE(FavoriteNodeViewModel_count(services), 2);
        // 行 delegate 是否真的建出来：两行含状态点、标签、安全标记与三个动作按钮
        QVERIFY2(page->findChildren<QQuickItem *>().size() > 20,
                 "收藏页行 delegate 未实例化，测试形同空转");

        // 测速结果的写入必须整体替换 testResults，否则依赖它的绑定不会刷新
        const QString uri = QStringLiteral("tcp://127.0.0.1:11010");
        QVariantMap result;
        result.insert(QStringLiteral("state"), QStringLiteral("done"));
        result.insert(QStringLiteral("ok"), true);
        result.insert(QStringLiteral("latency"), 42);
        result.insert(QStringLiteral("message"), QString());

        QVERIFY(QMetaObject::invokeMethod(page, "setResult",
                                          Q_ARG(QVariant, uri), Q_ARG(QVariant, result)));
        QTest::qWait(20);

        // resultText 是界面取文案的唯一入口，顺带验证结果缓存可读
        QVariant text;
        QVERIFY(QMetaObject::invokeMethod(page, "resultText", Q_RETURN_ARG(QVariant, text),
                                          Q_ARG(QVariant, uri)));
        QCOMPARE(text.toString(), QStringLiteral("42 ms"));

        QTest::qWait(50);
        capture.stop();

        QVERIFY2(capture.isEmpty(), qPrintable(capture.report()));
    }

private:
    /// 便捷读取：收藏节点数量（ViewModel 由 AppServices 持有）
    static int FavoriteNodeViewModel_count(AppServices &services)
    {
        auto *viewModel = services.favoriteNodeViewModel();
        return viewModel ? viewModel->count() : -1;
    }
};

QTEST_MAIN(TestFavoriteNodesSmoke)
#include "tst_favorite_nodes_smoke.moc"
