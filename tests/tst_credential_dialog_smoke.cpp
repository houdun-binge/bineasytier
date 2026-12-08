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

#include "QmlSmokeSupport.h"
#include "app/AppServices.h"
#include "app/QmlSingletonRegistrar.h"
#include "sqlite_repository/DatabaseConnection.h"

namespace {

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

/// 单独承载列表行与结果视图：列表为空时 delegate 不会被创建，
/// 这里直接给行灌入固定值，覆盖 delegate 侧的派生文案与可选行。
constexpr char kRowHarness[] = R"QML(
import QtQuick
import BinEasyTier

Window {
    width: 600
    height: 700
    visible: false

    Column {
        spacing: 8

        CredentialRow {
            objectName: "rowFull"
            width: 560
            credentialId: "cred-alpha"
            expiryUnix: 1767225600
            groups: ["office", "lab"]
            allowRelay: true
            reusable: true
            allowedProxyCidrs: ["10.0.0.0/8"]
            publicKeyFingerprint: "AA:BB:CC:DD"
        }

        CredentialRow {
            objectName: "rowBare"
            width: 560
            credentialId: "cred-beta"
            expiryUnix: 0
            groups: []
            allowRelay: false
            reusable: false
            allowedProxyCidrs: []
            publicKeyFingerprint: ""
        }

        CredentialOutcomeView {
            objectName: "outcomeFailed"
            width: 560
            failed: true
            title: "查询失败"
            text: "守护进程未响应"
        }
    }
}
)QML";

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

        // 签发结果视图：密钥分支（过期时间为 Unix 秒，由视图统一格式化）
        QVERIFY(QMetaObject::invokeMethod(dialog,
                                          "showIssuedCredential",
                                          Q_ARG(QVariant, QStringLiteral("cred-1")),
                                          Q_ARG(QVariant, QStringLiteral("secret-value")),
                                          Q_ARG(QVariant, QVariant::fromValue<qint64>(1767225600))));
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
        if (bineasytier_test::isOffscreenPlatform())
            QSKIP("offscreen 平台下完整对话框 QML 渲染崩溃（场景图路径，非业务缺陷），视觉冒烟在真实显示环境执行");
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
        const QString buildDir = QStringLiteral(BINEASYTIER_TEST_QML_DIR);

        QQmlApplicationEngine engine;
        // 构建树根下有 BinEasyTier/ 与 SwbControls/ 两个模块目录（由 copy_qml 目标生成）
        engine.addImportPath(buildDir);

        AppServices services(m_db->database(), &engine, AppServices::SkipDaemonConnection);
        registerQmlSingletons(engine, services);

        bineasytier_test::MessageCapture capture;
        engine.loadData(QByteArray(kHarness));

        if (engine.rootObjects().isEmpty()) {
            capture.stop();
            QFAIL(qPrintable(QStringLiteral("QML 加载失败:\n%1").arg(capture.report())));
        }

        QObject *dialog = engine.rootObjects().first()->findChild<QObject *>(
            QStringLiteral("credentialDialog"));
        exerciseViews(dialog);

        // 让 Timer（复制提示）等延迟任务走完，避免析构期才暴露问题
        QTest::qWait(100);
        capture.stop();

        QVERIFY2(capture.isEmpty(), qPrintable(capture.report()));
    }

    /// 目标：列表行与结果视图脱离模型也能渲染，派生文案按字段正确成句
    void rowRendersDerivedTextWithoutModel()
    {
        const QString buildDir = QStringLiteral(BINEASYTIER_TEST_QML_DIR);

        QQmlApplicationEngine engine;
        engine.addImportPath(buildDir);

        AppServices services(m_db->database(), &engine, AppServices::SkipDaemonConnection);
        registerQmlSingletons(engine, services);

        bineasytier_test::MessageCapture capture;
        engine.loadData(QByteArray(kRowHarness));

        if (engine.rootObjects().isEmpty()) {
            capture.stop();
            QFAIL(qPrintable(QStringLiteral("QML 加载失败:\n%1").arg(capture.report())));
        }

        QObject *root = engine.rootObjects().first();
        auto *full = root->findChild<QObject *>(QStringLiteral("rowFull"));
        auto *bare = root->findChild<QObject *>(QStringLiteral("rowBare"));
        QVERIFY(full != nullptr);
        QVERIFY(bare != nullptr);

        // 约束摘要只列生效项，顺序为 组 / 中继 / 复用
        const QString fullText = full->property("constraintText").toString();
        QVERIFY2(fullText.contains(QStringLiteral("组：office、lab")), qPrintable(fullText));
        QVERIFY2(fullText.contains(QStringLiteral("允许中继")), qPrintable(fullText));
        QVERIFY2(fullText.contains(QStringLiteral("可复用")), qPrintable(fullText));

        // 全空的凭证：摘要为空且不显示指纹行
        QCOMPARE(bare->property("constraintText").toString(), QString());
        QCOMPARE(bare->property("fingerprint").toString(), QString());

        QTest::qWait(100);
        capture.stop();
        QVERIFY2(capture.isEmpty(), qPrintable(capture.report()));
    }
};

QTEST_MAIN(TestCredentialDialogSmoke)
#include "tst_credential_dialog_smoke.moc"
