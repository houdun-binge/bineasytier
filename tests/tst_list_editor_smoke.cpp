/**
 * @file tst_list_editor_smoke.cpp
 * @brief 配置表单三个列表编辑器与服务器字段渲染器的 QML 冒烟测试。
 *
 * 服务器地址 / 代理子网 / 通用字符串列表共用一个行渲染组件 EditableListItem，
 * 行内容按模型角色绑定（uri、publicKey、cidr、mappedCidr、allow）。这些绑定只有
 * 列表真有数据时才求值——而 NetworkOptions 的冒烟测试跑在空库上，delegate 根本
 * 不会实例化，所以角色名写错、副文本绑定失效都发现不了。
 *
 * 这里给三个编辑器各塞两行再渲染，另外用 FormServerList 走一遍
 * 「ViewModel 值 -> loadRows -> 行」的通路，并直接验 appendRows 的去重语义。
 * 任何 QML 警告/错误都判为失败。
 */
#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QSignalSpy>
#include <QTest>
#include <QUrl>

#include "app/AppServices.h"
#include "app/QmlSingletonRegistrar.h"
#include "sqlite_repository/DatabaseConnection.h"

#include "QmlSmokeSupport.h"

#include <QTemporaryDir>
#include <memory>

namespace {

/// 载体 QML：三个编辑器各塞两行数据（见 tests/data/list_editor_harness.qml）
QString harnessPath()
{
    return QStringLiteral(BINEASYTIER_TEST_SOURCE_DIR "/data/list_editor_harness.qml");
}

} // namespace

class TestListEditorSmoke : public QObject {
    Q_OBJECT

private:
    QTemporaryDir m_tempDir;
    std::unique_ptr<DatabaseConnection> m_db;

    /// 拿编辑器内部 ListModel 的行数，确认数据确实进了模型
    static int rowCountOf(QObject *editor)
    {
        auto *listModel = editor->property("model").value<QObject *>();
        return listModel ? listModel->property("count").toInt() : -1;
    }

private slots:
    void init()
    {
        QVERIFY(m_tempDir.isValid());
        m_db = std::make_unique<DatabaseConnection>(
            m_tempDir.filePath(QStringLiteral("list_editor.db")));
        QVERIFY(m_db->open());
    }

    void cleanup()
    {
        m_db.reset();
    }

    /// 目标：列表编辑器在有数据时完成行渲染，字段渲染器把 ViewModel 值灌进编辑器
    void editorsRenderRowsWithoutQmlErrors()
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
        QObject *serverEditor = window->findChild<QObject *>(QStringLiteral("serverEditor"));
        QObject *proxyEditor = window->findChild<QObject *>(QStringLiteral("proxyEditor"));
        QObject *stringEditor = window->findChild<QObject *>(QStringLiteral("stringEditor"));
        QObject *serverField = window->findChild<QObject *>(QStringLiteral("serverField"));

        QTest::qWait(100);

        QVERIFY(serverEditor != nullptr);
        QVERIFY(proxyEditor != nullptr);
        QVERIFY(stringEditor != nullptr);
        QVERIFY(serverField != nullptr);

        // 数据入模型后 delegate 才会实例化，行数也算一次断言
        QCOMPARE(rowCountOf(serverEditor), 2);
        QCOMPARE(rowCountOf(proxyEditor), 2);
        QCOMPARE(rowCountOf(stringEditor), 2);

        // 行数只说明数据进了模型；delegate 是否真的建出来要看子项数量。
        // 两行数据各自含行容器、两个标签、两个图标按钮，加上添加按钮已远超 8。
        QVERIFY2(serverEditor->findChildren<QQuickItem *>().size() > 8,
                 "服务器地址列表的 delegate 未实例化，测试形同空转");

        // 字段渲染器：values 绑定到 ViewModel，两行数据应已落到编辑器里
        QCOMPARE(serverField->property("values").toList().size(), 2);
        QVERIFY2(serverField->findChildren<QQuickItem *>().size() > 8,
                 "FormServerList 未把值交给编辑器，导入按钮与行都未建出");

        // appendRows：已存在的 uri 跳过，只新增一条，且只发一次 changed()
        QVariantMap duplicateRow;
        duplicateRow.insert(QStringLiteral("uri"), QStringLiteral("tcp://example.com:11010"));
        QVariantMap freshRow;
        freshRow.insert(QStringLiteral("uri"), QStringLiteral("tcp://example.com:11012"));
        freshRow.insert(QStringLiteral("publicKey"), QStringLiteral("NEWKEY"));
        const QVariant incoming = QVariantList{duplicateRow, freshRow};

        QSignalSpy changedSpy(serverEditor, SIGNAL(changed()));
        QVariant addResult;
        QVERIFY(QMetaObject::invokeMethod(serverEditor,
                                          "appendRows",
                                          Q_RETURN_ARG(QVariant, addResult),
                                          Q_ARG(QVariant, incoming)));
        QCOMPARE(addResult.toInt(), 1);
        QCOMPARE(rowCountOf(serverEditor), 3);
        QCOMPARE(changedSpy.count(), 1);

        capture.stop();
        QVERIFY2(capture.isEmpty(), qPrintable(capture.report()));
    }
};

QTEST_MAIN(TestListEditorSmoke)
#include "tst_list_editor_smoke.moc"
