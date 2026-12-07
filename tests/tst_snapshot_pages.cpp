/*
 * @file tst_snapshot_pages.cpp
 * @brief 视觉验收抓帧工具（手动运行，不作为常规回归）
 *
 * 加载真实 Main.qml（BINEASYTIER_SNAPSHOT_QML=v2 时加载 MainV2.qml 无边框壳），
 * 逐个导航页 grabWindow 落 PNG，供人工/视觉检查。
 * 仅当环境变量 BINEASYTIER_SNAPSHOT_DIR 指向可写目录时执行，否则 QSKIP，
 * 保证常规 ctest 不受影响。
 *
 * 用法：
 *   BINEASYTIER_SNAPSHOT_DIR=D:/work/.../snapshots ./Output/tst_snapshot_pages.exe
 *   BINEASYTIER_SNAPSHOT_MATERIAL=frost BINEASYTIER_SNAPSHOT_THEME=light
 *   BINEASYTIER_SNAPSHOT_QML=v2                    加载 MainV2.qml（无边框壳）
 *   BINEASYTIER_SNAPSHOT_DETAIL=1                  追加抓配置详情页
 */
#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QDir>
#include <QFile>
#include <QTest>
#include <QUrl>

#include "app/AppServices.h"
#include "core/viewmodels/SettingsViewModel.h"
#include "core/viewmodels/ConfigListModel.h"
#include "app/QmlSingletonRegistrar.h"
#include "sqlite_repository/DatabaseConnection.h"

#include "QmlSmokeSupport.h"

#include <QTemporaryDir>
#include <functional>
#include <memory>

namespace {

QString mainQmlPath()
{
    if (qEnvironmentVariable("BINEASYTIER_SNAPSHOT_QML") == QStringLiteral("v2"))
        return QStringLiteral(BINEASYTIER_TEST_QML_DIR "/BinEasyTier/MainV2.qml");
    return QStringLiteral(BINEASYTIER_TEST_QML_DIR "/BinEasyTier/Main.qml");
}

/* 递归查找拥有指定动态属性的对象（如 NetworkPage 内持有 overviewMode 的容器） */
QObject *findObjectWithProperty(QObject *root, const char *propertyName)
{
    if (root == nullptr)
        return nullptr;
    if (root->property(propertyName).isValid())
        return root;
    const auto children = root->children();
    for (QObject *child : children) {
        if (QObject *hit = findObjectWithProperty(child, propertyName))
            return hit;
    }
    return nullptr;
}

struct PageSpec {
    int index;
    const char *name;
};

} // namespace

class TestSnapshotPages : public QObject {
    Q_OBJECT

private:
    QTemporaryDir m_tempDir;
    std::unique_ptr<DatabaseConnection> m_db;

private slots:
    void init()
    {
        QVERIFY(m_tempDir.isValid());
        m_db = std::make_unique<DatabaseConnection>(
            m_tempDir.filePath(QStringLiteral("snapshot.db")));
        QVERIFY(m_db->open());
    }

    void cleanup()
    {
        m_db.reset();
    }

    void snapshotAllPages()
    {
        const QString outDir = qEnvironmentVariable("BINEASYTIER_SNAPSHOT_DIR");
        if (outDir.isEmpty())
            QSKIP("BINEASYTIER_SNAPSHOT_DIR 未设置，跳过抓帧");

        QDir().mkpath(outDir);

        const QString buildDir = QStringLiteral(BINEASYTIER_TEST_QML_DIR);

        QQmlApplicationEngine engine;
        engine.addImportPath(buildDir);

        // 设置文件指向临时目录：抓帧改写的 themeMode/uiMaterial 不得污染真实用户配置
        AppServices services(m_db->database(), &engine, AppServices::SkipDaemonConnection,
                             m_tempDir.filePath(QStringLiteral("settings3.json")));
        registerQmlSingletons(engine, services);

        bineasytier_test::MessageCapture capture;
        engine.load(QUrl::fromLocalFile(mainQmlPath()));
        if (engine.rootObjects().isEmpty()) {
            capture.stop();
            QFAIL(qPrintable(QStringLiteral("QML 加载失败:\n%1").arg(capture.report())));
        }

        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window != nullptr);

        // 主题参数：BINEASYTIER_SNAPSHOT_THEME=dark/light 显式指定，缺省跟随系统
        const QString theme = qEnvironmentVariable("BINEASYTIER_SNAPSHOT_THEME");
        if (theme == QStringLiteral("dark") || theme == QStringLiteral("light"))
            services.settingsViewModel()->setThemeMode(theme);

        // 材质参数：BINEASYTIER_SNAPSHOT_MATERIAL=classic/frost 抓对应材质，默认柔光玻璃
        const QString material = qEnvironmentVariable("BINEASYTIER_SNAPSHOT_MATERIAL");
        if (material == QStringLiteral("classic") || material == QStringLiteral("frost"))
            services.settingsViewModel()->setUiMaterial(material);

        window->setWidth(1180);
        window->setHeight(780);
        window->setVisible(true);
        QTest::qWaitForWindowExposed(window, 3000);
        QTest::qWait(300);

        QObject *sidebar = window->findChild<QObject *>(QStringLiteral("sidebar"));
        QVERIFY(sidebar != nullptr);

        const QList<PageSpec> pages = {
            { 0, "page0_network" },
            { 1, "page1_favorites" },
            { 2, "page2_logs" },
            { 3, "page3_settings" },
        };

        QStringList warnings;
        for (const PageSpec &page : pages) {
            bineasytier_test::MessageCapture capture;
            QVERIFY(QMetaObject::invokeMethod(sidebar, "itemClicked", Q_ARG(int, page.index)));
            QTest::qWait(500);

            const QImage frame = window->grabWindow();
            const QString path = outDir + QStringLiteral("/%1.png").arg(QLatin1String(page.name));
            QVERIFY2(frame.save(path), qPrintable(QStringLiteral("保存失败: %1").arg(path)));
            QTest::qWait(100);

            if (!capture.isEmpty())
                warnings << QStringLiteral("---- %1 ----\n%2")
                                .arg(QLatin1String(page.name), capture.report());
            capture.stop();
        }

        // 配置详情页：BINEASYTIER_SNAPSHOT_DETAIL=1 时进入第一条配置的详情并抓帧。
        // 页面经 Loader 惰性加载，须先切回网络页再找视图容器
        if (qEnvironmentVariable("BINEASYTIER_SNAPSHOT_DETAIL") == QStringLiteral("1")) {
            bineasytier_test::MessageCapture capture;
            QVERIFY(QMetaObject::invokeMethod(sidebar, "itemClicked", Q_ARG(int, 0)));
            QTest::qWait(500);

            services.configListModel()->refresh();
            QTest::qWait(200);

            const QModelIndex first = services.configListModel()->index(0, 0);
            const QString instanceName = first.data(Qt::UserRole + 2).toString(); // DisplayNameRole
            QVERIFY2(!instanceName.isEmpty(), "配置列表为空，无法抓详情页");

            QObject *host = findObjectWithProperty(window, "overviewMode");
            QVERIFY2(host != nullptr, "未找到 NetworkPage 的视图容器（overviewMode）");
            QVERIFY(QMetaObject::invokeMethod(host, "enterDetail", Q_ARG(QString, instanceName)));
            QTest::qWait(500);

            const QImage detailFrame = window->grabWindow();
            const QString detailPath = outDir + QStringLiteral("/page4_detail.png");
            QVERIFY2(detailFrame.save(detailPath), qPrintable(QStringLiteral("保存失败: %1").arg(detailPath)));
            QTest::qWait(100);

            if (!capture.isEmpty())
                warnings << QStringLiteral("---- page4_detail ----\n%1").arg(capture.report());
            capture.stop();
        }

        const QString warnPath = outDir + QStringLiteral("/qml_warnings.txt");
        QFile wf(warnPath);
        if (wf.open(QIODevice::WriteOnly | QIODevice::Text))
            wf.write(warnings.join(QLatin1String("\n\n")).toUtf8());

        // 抓帧页面加载期不允许出现 QML 错误（告警级不阻断，便于渐进修）
        for (const QString &w : warnings)
            qWarning("%s", qPrintable(w));
    }
};

QTEST_MAIN(TestSnapshotPages)
#include "tst_snapshot_pages.moc"
