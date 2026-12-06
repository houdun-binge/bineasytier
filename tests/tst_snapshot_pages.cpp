/*
 * @file tst_snapshot_pages.cpp
 * @brief 视觉验收抓帧工具（手动运行，不作为常规回归）
 *
 * 加载真实 Main.qml，逐个导航页 grabWindow 落 PNG，供人工/视觉检查。
 * 仅当环境变量 BINET_SNAPSHOT_DIR 指向可写目录时执行，否则 QSKIP，
 * 保证常规 ctest 不受影响。
 *
 * 用法：
 *   BINET_SNAPSHOT_DIR=D:/work/.../snapshots ./Output/tst_snapshot_pages.exe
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
#include "app/QmlSingletonRegistrar.h"
#include "sqlite_repository/DatabaseConnection.h"

#include "QmlSmokeSupport.h"

#include <QTemporaryDir>
#include <memory>

namespace {

QString mainQmlPath()
{
    return QStringLiteral(BINET_TEST_QML_DIR "/BinEasyTier/Main.qml");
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
        const QString outDir = qEnvironmentVariable("BINET_SNAPSHOT_DIR");
        if (outDir.isEmpty())
            QSKIP("BINET_SNAPSHOT_DIR 未设置，跳过抓帧");

        QDir().mkpath(outDir);

        const QString buildDir = QStringLiteral(BINET_TEST_QML_DIR);

        QQmlApplicationEngine engine;
        engine.addImportPath(buildDir);

        // 设置文件指向临时目录：抓帧改写的 themeMode/uiMaterial 不得污染真实用户配置
        AppServices services(m_db->database(), &engine, AppServices::SkipDaemonConnection,
                             m_tempDir.filePath(QStringLiteral("settings3.json")));
        registerQmlSingletons(engine, services);

        binet_test::MessageCapture capture;
        engine.load(QUrl::fromLocalFile(mainQmlPath()));
        if (engine.rootObjects().isEmpty()) {
            capture.stop();
            QFAIL(qPrintable(QStringLiteral("QML 加载失败:\n%1").arg(capture.report())));
        }

        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window != nullptr);

        // 主题参数：BINET_SNAPSHOT_THEME=dark/light 显式指定，缺省跟随系统
        const QString theme = qEnvironmentVariable("BINET_SNAPSHOT_THEME");
        if (theme == QStringLiteral("dark") || theme == QStringLiteral("light"))
            services.settingsViewModel()->setThemeMode(theme);

        // 材质参数：BINET_SNAPSHOT_MATERIAL=classic/frost 抓对应材质，默认柔光玻璃
        const QString material = qEnvironmentVariable("BINET_SNAPSHOT_MATERIAL");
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
            binet_test::MessageCapture capture;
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
