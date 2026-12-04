/**
 * @file tst_credential_dialog_smoke.cpp
 * @brief 临时节点密钥对话框的 QML 冒烟测试。
 *
 * 该对话框只在运行中由「管理临时节点密钥」按钮弹出，日常构建与单元测试都摸不到它，
 * 改坏属性名、漏写 id、绑定成环都只能在点开界面时才发现。这里用真实 AppServices
 * 装配 + registerQmlSingletons 搭出 QML 环境，把五种视图状态依次走一遍，
 * 任何 QML 警告/错误都判为失败。
 *
 * 无守护进程时 CredentialViewModel 的服务为空，listCredentials 等调用是空操作，
 * 因此本测试不依赖网络，也不会向视图回灌假数据。
 */
#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QSqlDatabase>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>
#include <memory>

#include "app/AppServices.h"
#include "app/QmlSingletonRegistrar.h"
#include "sqlite_repository/DatabaseConnection.h"

namespace {

/// 收集 QML 错误/警告的消息缓冲
QStringList g_qmlMessages;

/**
 * @brief 第三方主题库在离屏环境下的已知噪声（与 tst_network_options_smoke 一致）。
 *
 * SwbPalette 的派生色以 withAlpha(primary, ...) 求值，离屏引擎首帧拿到的调色板
 * 实例尚未完成注入，报 "Cannot read property 'r' of undefined"。真实窗口下不出现。
 */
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

/// 承载对话框的最小窗口：Popup 需要 Overlay，因此不能把对话框单独当根对象加载
constexpr char kHarness[] = R"QML(
import QtQuick
import BinEasyTier

Window {
    id: harness
    width: 800
    height: 900
    visible: false

    CredentialManageDialog {
        objectName: "credentialDialog"
    }
}
)QML";

} // namespace

class TestCredentialDialogSmoke : public QObject {
    Q_OBJECT

private:
    QTemporaryDir m_tempDir;
    std::unique_ptr<DatabaseConnection> m_db;

    /// 依次切换视图状态，每步都留出事件循环让绑定完成求值
    ///
    /// 刻意不调用 open()：守护进程缺席时 refreshList 必然回 listFailed，
    /// 会把视图切到 error 并掩盖其余状态的渲染。弹窗内容在组件完成时即已实例化，
    /// 因此只验证渲染所需的绑定求值不受影响。
    static void exerciseViews(QObject *dialog)
    {
        QVERIFY(dialog != nullptr);

        // 内容树已实例化：否则下面的状态切换只会改属性而不会真正渲染
        auto *content = dialog->property("contentItem").value<QQuickItem *>();
        QVERIFY2(content != nullptr, "对话框 contentItem 未创建");
        QVERIFY2(!content->childItems().isEmpty(), "对话框内容未实例化");

        // 列表视图（默认状态）
        QCOMPARE(dialog->property("viewState").toString(), QStringLiteral("list"));

        // 新增表单视图：重置 form 并把控件回填
        QVERIFY(QMetaObject::invokeMethod(dialog, "beginCreate"));
        QTest::qWait(50);
        QCOMPARE(dialog->property("viewState").toString(), QStringLiteral("edit"));
        QCOMPARE(dialog->property("creating").toBool(), true);

        // 签发结果视图：密钥分支
        QVERIFY(QMetaObject::invokeMethod(dialog,
                                          "showIssuedCredential",
                                          Q_ARG(QVariant, QStringLiteral("cred-1")),
                                          Q_ARG(QVariant, QStringLiteral("secret-value")),
                                          Q_ARG(QVariant, QStringLiteral("2026-01-01 00:00:00"))));
        QTest::qWait(50);
        QCOMPARE(dialog->property("viewState").toString(), QStringLiteral("success"));

        // 结果视图：无密钥的文案分支
        QVERIFY(QMetaObject::invokeMethod(dialog,
                                          "showNotice",
                                          Q_ARG(QVariant, QStringLiteral("更新成功")),
                                          Q_ARG(QVariant, QStringLiteral("凭证「cred-1」已更新。"))));
        QTest::qWait(50);
        QCOMPARE(dialog->property("viewState").toString(), QStringLiteral("success"));

        // 失败视图（消息为空走「未知错误」兜底）
        QVERIFY(QMetaObject::invokeMethod(dialog,
                                          "showError",
                                          Q_ARG(QVariant, QStringLiteral("查询失败")),
                                          Q_ARG(QVariant, QVariant())));
        QTest::qWait(50);
        QCOMPARE(dialog->property("viewState").toString(), QStringLiteral("error"));

        // 取原密钥中的过渡视图
        dialog->setProperty("viewState", QStringLiteral("fetching"));
        QTest::qWait(50);
        QCOMPARE(dialog->property("viewState").toString(), QStringLiteral("fetching"));
    }

private slots:
    void init()
    {
        QVERIFY(m_tempDir.isValid());
        m_db = std::make_unique<DatabaseConnection>(
            m_tempDir.filePath(QStringLiteral("credential_dialog.db")));
        QVERIFY(m_db->open());
    }

    void cleanup()
    {
        m_db.reset();
    }

    /// 目标：对话框在真实装配环境下实例化、五种视图依次渲染，全程无 QML 错误
    void dialogRendersEveryViewWithoutQmlErrors()
    {
        const QString buildDir = QStringLiteral(BINET_TEST_QML_DIR);

        QQmlApplicationEngine engine;
        // 构建树根下有 BinEasyTier/ 与 SwbControls/ 两个模块目录（由 copy_qml 目标生成）
        engine.addImportPath(buildDir);

        AppServices services(m_db->database(), &engine, AppServices::SkipDaemonConnection);
        registerQmlSingletons(engine, services);

        g_qmlMessages.clear();
        const QtMessageHandler oldHandler = qInstallMessageHandler(qmlMessageCollector);
        engine.loadData(QByteArray(kHarness));

        if (engine.rootObjects().isEmpty()) {
            qInstallMessageHandler(oldHandler);
            QFAIL(qPrintable(QStringLiteral("QML 加载失败:\n%1").arg(g_qmlMessages.join(u'\n'))));
        }

        QObject *dialog = engine.rootObjects().first()->findChild<QObject *>(
            QStringLiteral("credentialDialog"));
        exerciseViews(dialog);

        // 让 Timer（复制提示）等延迟任务走完，避免析构期才暴露问题
        QTest::qWait(100);
        qInstallMessageHandler(oldHandler);

        QVERIFY2(g_qmlMessages.isEmpty(),
                 qPrintable(QStringLiteral("QML 消息:\n%1").arg(g_qmlMessages.join(u'\n'))));
    }
};

QTEST_MAIN(TestCredentialDialogSmoke)
#include "tst_credential_dialog_smoke.moc"
