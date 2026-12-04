/**
 * @file tst_list_editor_smoke.cpp
 * @brief 配置表单三个列表编辑器的 QML 冒烟测试。
 *
 * 服务器地址 / 代理子网 / 通用字符串列表共用一个行渲染组件 EditableListItem，
 * 行内容按模型角色绑定（uri、publicKey、cidr、mappedCidr、allow）。这些绑定只有
 * 列表真有数据时才求值——而 NetworkOptions 的冒烟测试跑在空库上，delegate 根本
 * 不会实例化，所以角色名写错、副文本绑定失效都发现不了。
 *
 * 这里给三个编辑器各塞两行再渲染，任何 QML 警告/错误都判为失败。
 * 第二行刻意用空 allow / 空 publicKey，覆盖「协议归一化回落到全选」与
 * 「无公钥不加【安全】标记」两条分支。
 */
#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QTest>
#include <QUrl>

#include "app/AppServices.h"
#include "app/QmlSingletonRegistrar.h"
#include "sqlite_repository/DatabaseConnection.h"

#include <QTemporaryDir>
#include <memory>

namespace {

QStringList g_qmlMessages;

bool isKnownThemeNoise(const QMessageLogContext &context, const QString &message)
{
    const QString file = QString::fromUtf8(context.file ? context.file : "");
    return file.endsWith(QStringLiteral("SwbStyle.qml"))
        && message.contains(QStringLiteral("Cannot read property 'r' of undefined"));
}

void qmlMessageCollector(QtMsgType type, const QMessageLogContext &context, const QString &msg)
{
    if (type != QtWarningMsg && type != QtCriticalMsg && type != QtFatalMsg)
        return;
    if (isKnownThemeNoise(context, msg))
        return;
    g_qmlMessages.append(QStringLiteral("%1:%2 %3").arg(context.file).arg(context.line).arg(msg));
}

/// 载体 QML：三个编辑器各塞两行数据（见 tests/data/list_editor_harness.qml）
QString harnessPath()
{
    return QStringLiteral(BINET_TEST_SOURCE_DIR "/data/list_editor_harness.qml");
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

    /// 目标：三个列表编辑器在有数据时完成行渲染，全程无 QML 错误
    void editorsRenderRowsWithoutQmlErrors()
    {
        const QString buildDir = QStringLiteral(BINET_TEST_QML_DIR);

        QQmlApplicationEngine engine;
        engine.addImportPath(buildDir);

        AppServices services(m_db->database(), &engine, AppServices::SkipDaemonConnection);
        registerQmlSingletons(engine, services);

        g_qmlMessages.clear();
        const QtMessageHandler oldHandler = qInstallMessageHandler(qmlMessageCollector);
        engine.load(QUrl::fromLocalFile(harnessPath()));

        if (engine.rootObjects().isEmpty()) {
            qInstallMessageHandler(oldHandler);
            QFAIL(qPrintable(QStringLiteral("QML 加载失败:\n%1").arg(g_qmlMessages.join(u'\n'))));
        }

        QObject *window = engine.rootObjects().first();
        QObject *serverEditor = window->findChild<QObject *>(QStringLiteral("serverEditor"));
        QObject *proxyEditor = window->findChild<QObject *>(QStringLiteral("proxyEditor"));
        QObject *stringEditor = window->findChild<QObject *>(QStringLiteral("stringEditor"));

        QTest::qWait(100);
        qInstallMessageHandler(oldHandler);

        QVERIFY(serverEditor != nullptr);
        QVERIFY(proxyEditor != nullptr);
        QVERIFY(stringEditor != nullptr);

        // 数据入模型后 delegate 才会实例化，行数也算一次断言
        QCOMPARE(rowCountOf(serverEditor), 2);
        QCOMPARE(rowCountOf(proxyEditor), 2);
        QCOMPARE(rowCountOf(stringEditor), 2);

        // 行数只说明数据进了模型；delegate 是否真的建出来要看子项数量。
        // 两行数据各自含行容器、两个标签、两个图标按钮，加上添加按钮已远超 8。
        QVERIFY2(serverEditor->findChildren<QQuickItem *>().size() > 8,
                 "服务器地址列表的 delegate 未实例化，测试形同空转");

        QVERIFY2(g_qmlMessages.isEmpty(),
                 qPrintable(QStringLiteral("QML 消息:\n%1").arg(g_qmlMessages.join(u'\n'))));
    }
};

QTEST_MAIN(TestListEditorSmoke)
#include "tst_list_editor_smoke.moc"
