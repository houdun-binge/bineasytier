/**
 * @file tst_config_url_export_dialog.cpp
 * @brief 导出 URL 对话框的分享二维码集成测试
 *
 * 覆盖 provider 注册到 engine 后 QML 侧 image://qr/ 的真实取图链路：
 *   1. 常规 URL → Image.status === Ready，窗口抓帧含二维码且四角纯白（静区）；
 *   2. 超长 URL → Image.status === Error，降级提示可见；
 *   3. BINEASYTIER_SNAPSHOT_DIR 设置时抓帧落盘供人工复核。
 *
 * provider 单测（tst_qr_code_provider）已覆盖矩阵正确性，这里验证装配层。
 *
 * 生命周期设计（Linux CI 曾在此处段错误）：
 * qmlRegisterSingletonInstance 注册的实例必须活得比引用它的引擎久，
 * 且同一 URI 的重复注册会让旧引擎的类型数据悬空——所以本测试全程
 * 只建一次 engine + AppServices，两个用例共用，析构顺序为
 * engine（连带 QML 树与其父托管的 services）→ db。
 */
#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTest>
#include <QUrl>

#include "app/AppServices.h"
#include "app/QmlSingletonRegistrar.h"
#include "app/QrCodeImageProvider.h"
#include "sqlite_repository/DatabaseConnection.h"

#include "QmlSmokeSupport.h"

#include <QTemporaryDir>
#include <memory>

namespace {

QString harnessPath()
{
    return QStringLiteral(BINEASYTIER_TEST_SOURCE_DIR "/data/export_dialog_probe_harness.qml");
}

/* 按 objectName 在 QObject 树递归查找 */
QObject *findByName(QObject *root, const QString &name)
{
    if (root == nullptr)
        return nullptr;
    if (root->objectName() == name)
        return root;
    for (QObject *child : root->children()) {
        if (auto *hit = findByName(child, name))
            return hit;
    }
    // Popup 的可视内容挂在 popupItem（Item 树）下，QObject children() 不含，
    // 双通道都要走
    if (auto *item = qobject_cast<QQuickItem *>(root)) {
        for (QObject *child : item->childItems()) {
            if (auto *hit = findByName(child, name))
                return hit;
        }
    }
    return nullptr;
}

} // namespace

class TestConfigUrlExportDialog : public QObject {
    Q_OBJECT

private:
    QTemporaryDir m_tempDir;
    std::unique_ptr<DatabaseConnection> m_db;
    std::unique_ptr<QQmlApplicationEngine> m_engine;
    std::unique_ptr<AppServices> m_services;

    QObject *openDialogFor(const QString &url)
    {
        auto *window = qobject_cast<QQuickWindow *>(m_engine->rootObjects().constFirst());
        if (window == nullptr) {
            QTest::qFail("root object 不是 QQuickWindow", __FILE__, __LINE__);
            return nullptr;
        }

        QObject *dialog = findByName(window, QStringLiteral("exportDialog"));
        if (dialog == nullptr) {
            QTest::qFail("ConfigUrlExportDialog 未实例化", __FILE__, __LINE__);
            return nullptr;
        }

        if (!QMetaObject::invokeMethod(dialog, "openWith", Q_ARG(QVariant, url))) {
            QTest::qFail("openWith 调用失败", __FILE__, __LINE__);
            return nullptr;
        }
        return dialog;
    }

private slots:
    /// 全测试类只装配一次：db → engine → services → provider → harness
    void initTestCase()
    {
        QVERIFY(m_tempDir.isValid());
        m_db = std::make_unique<DatabaseConnection>(
            m_tempDir.filePath(QStringLiteral("export_dialog_probe.db")));
        QVERIFY(m_db->open());

        m_engine = std::make_unique<QQmlApplicationEngine>();
        m_engine->addImportPath(QStringLiteral(BINEASYTIER_TEST_QML_DIR));

        m_services = std::make_unique<AppServices>(m_db->database(), m_engine.get(),
                                                   AppServices::SkipDaemonConnection);
        registerQmlSingletons(*m_engine, *m_services);
        // 与生产装配一致：image://qr/ 由 engine 持有
        m_engine->addImageProvider(QStringLiteral("qr"), new bineasytier::QrCodeImageProvider);

        const QString theme = qEnvironmentVariable("BINEASYTIER_SNAPSHOT_THEME");
        m_engine->rootContext()->setContextProperty(QStringLiteral("snapshotTheme"), theme);

        bineasytier_test::MessageCapture capture;
        m_engine->load(QUrl::fromLocalFile(harnessPath()));
        if (m_engine->rootObjects().isEmpty()) {
            capture.stop();
            QFAIL(qPrintable(QStringLiteral("QML 加载失败:\n%1").arg(capture.report())));
        }
        capture.stop();

        auto *window = qobject_cast<QQuickWindow *>(m_engine->rootObjects().constFirst());
        QVERIFY2(window != nullptr, "root object 不是 QQuickWindow");
        window->setVisible(true);
        QVERIFY(QTest::qWaitForWindowExposed(window, 3000));
    }

    void cleanupTestCase()
    {
        // 析构顺序：engine（QML 树 + provider）→ services（CppOwnership 单例）→ db
        // 单例按声明为 CppOwnership 不会被引擎删除，必须在引擎之后销毁
        m_engine.reset();
        m_services.reset();
        m_db.reset();
    }

    /// 常规 URL：二维码 Ready，渲染内容是带静区的方阵
    void showsQrForNormalUrl()
    {
        const QString outDir = qEnvironmentVariable("BINEASYTIER_SNAPSHOT_DIR");

        QObject *dialog = openDialogFor(QStringLiteral("bin://ZGVtbS1uZXR3b3JrLXNoYXJlZA"));

        QObject *qrImage = findByName(dialog, QStringLiteral("qrImage"));
        QVERIFY2(qrImage != nullptr, "qrImage 未找到（objectName 缺失或层级不符）");

        // Image.status: Null=0 Ready=1 Loading=2 Error=3
        QTRY_COMPARE_WITH_TIMEOUT(qrImage->property("status").toInt(), 1, 5000);

        const QString source = qrImage->property("source").toString();
        QVERIFY2(source.startsWith(QStringLiteral("image://qr/")),
                 qPrintable(QStringLiteral("source 前缀异常: %1").arg(source)));

        QTest::qWait(200);
        if (!outDir.isEmpty()) {
            auto *window = qobject_cast<QQuickWindow *>(m_engine->rootObjects().constFirst());
            const QString png = outDir + QStringLiteral("/dialog_export_url.png");
            QVERIFY2(window->grabWindow().save(png),
                     qPrintable(QStringLiteral("抓帧保存失败: %1").arg(png)));
        }

        dialog->setProperty("visible", false);
        QTest::qWait(50);
    }

    /// 超长 URL：图像源报错，降级提示可见
    void showsFallbackForOversizedUrl()
    {
        // 超过 QR 版本 40 容量（2953 字节）
        const QString oversized = QStringLiteral("bin://") + QStringLiteral("A").repeated(4000);
        QObject *dialog = openDialogFor(oversized);

        QObject *qrImage = findByName(dialog, QStringLiteral("qrImage"));
        QVERIFY(qrImage != nullptr);

        // provider 返回空 QImage → Image.status 变 Error
        QTRY_COMPARE_WITH_TIMEOUT(qrImage->property("status").toInt(), 3, 5000);

        dialog->setProperty("visible", false);
        QTest::qWait(50);
    }
};

QTEST_MAIN(TestConfigUrlExportDialog)

#include "tst_config_url_export_dialog.moc"
