/**
 * @file tst_instance_list_smoke.cpp
 * @brief 实例列表页的 QML 冒烟测试：有配置时行 delegate 能完整实例化。
 *
 * 列表行的角色绑定（instanceName / displayName / running / runState / isExternal /
 * virtualIp / nodeCount / latencyMs）与行内动作按钮只有列表非空时才求值。
 * 页面容器冒烟测试跑在空库上，只验证到空态引导卡片，这一层此前无人看管。
 *
 * 同时覆盖两个对话框的打开流程（重命名 / 删除确认），它们只在用户操作时创建。
 */
#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QTest>
#include <QUrl>

#include "QmlSmokeSupport.h"
#include "app/AppServices.h"
#include "app/QmlSingletonRegistrar.h"
#include "core/viewmodels/ConfigListModel.h"
#include "sqlite_repository/DatabaseConnection.h"

#include <QTemporaryDir>
#include <memory>

namespace {

/// 载体 QML：一个 InstanceList 铺满窗口（见 tests/data/instance_list_harness.qml）
QString harnessPath()
{
    return QStringLiteral(BINEASYTIER_TEST_SOURCE_DIR "/data/instance_list_harness.qml");
}

} // namespace

class TestInstanceListSmoke : public QObject {
    Q_OBJECT

private:
    QTemporaryDir m_tempDir;
    std::unique_ptr<DatabaseConnection> m_db;

private slots:
    void init()
    {
        QVERIFY(m_tempDir.isValid());
        m_db = std::make_unique<DatabaseConnection>(
            m_tempDir.filePath(QStringLiteral("instance_list.db")));
        QVERIFY(m_db->open());
    }

    void cleanup()
    {
        m_db.reset();
    }

    /// 目标：一条配置在列表里渲染出行，两个对话框可打开，全程无 QML 错误
    void rowRendersAndDialogsOpenWithoutQmlErrors()
    {
        const QString buildDir = QStringLiteral(BINEASYTIER_TEST_QML_DIR);

        QQmlApplicationEngine engine;
        engine.addImportPath(buildDir);

        AppServices services(m_db->database(), &engine, AppServices::SkipDaemonConnection);
        registerQmlSingletons(engine, services);

        // 行 delegate 只在有数据时实例化
        const QString instanceName = services.configListModel()->createNewConfig();
        QVERIFY(!instanceName.isEmpty());

        bineasytier_test::MessageCapture capture;
        engine.load(QUrl::fromLocalFile(harnessPath()));

        if (engine.rootObjects().isEmpty()) {
            capture.stop();
            QFAIL(qPrintable(QStringLiteral("QML 加载失败:\n%1").arg(capture.report())));
        }

        QObject *window = engine.rootObjects().first();
        QObject *list = window->findChild<QObject *>(QStringLiteral("instanceList"));
        QVERIFY(list != nullptr);

        QTest::qWait(100);

        // 行 delegate 含状态点、两段文本、两个行内动作与启停按钮，子项远多于空态卡片
        QVERIFY2(list->findChildren<QQuickItem *>().size() > 10,
                 "实例行 delegate 未实例化，测试形同空转");

        // 两个对话框各自打开一次：只验证创建与布局，不做确认
        QVERIFY(QMetaObject::invokeMethod(list, "requestRename",
                                          Q_ARG(QVariant, instanceName),
                                          Q_ARG(QVariant, QStringLiteral("测试配置"))));
        QVERIFY(QMetaObject::invokeMethod(list, "requestDelete",
                                          Q_ARG(QVariant, instanceName),
                                          Q_ARG(QVariant, QStringLiteral("测试配置"))));
        QTest::qWait(100);

        capture.stop();
        QVERIFY2(capture.isEmpty(), qPrintable(capture.report()));
    }
};

QTEST_MAIN(TestInstanceListSmoke)
#include "tst_instance_list_smoke.moc"
