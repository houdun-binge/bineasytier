/**
 * @file tst_dialog_snapshot.cpp
 * @brief BinEasytierDialog footer 主题化复核：标准按钮走 BinEasytierButton 且文案已本地化
 *
 * 历史 bug：BinEasytierDialog 的 footer 是裸 DialogButtonBox（Basic 样式默认
 * palette.window 底色 + palette.button 深灰按钮），在浅色卡片上方出现一条
 * 深色底条，OK/Cancel 还是英文。修复后 footer 的 delegate 统一为 BinEasytierButton
 * （肯定类 solid / 否定类 outline），标准按钮文案按当前语言映射。
 *
 * 本测试断言：
 *   1. 输入对话框确认按钮为 BinEasytierButton（solid）且文案「确定」；
 *   2. 确认对话框为 是/否 两个 BinEasytierButton；
 *   3. BINEASYTIER_SNAPSHOT_DIR 设置时抓帧落盘供人工复核。
 */
#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTest>
#include <QUrl>
#include <functional>

#include "app/AppServices.h"
#include "app/QmlSingletonRegistrar.h"
#include "sqlite_repository/DatabaseConnection.h"

#include "QmlSmokeSupport.h"

#include <QTemporaryDir>
#include <memory>

namespace {

QString harnessPath()
{
    return QStringLiteral(BINEASYTIER_TEST_SOURCE_DIR "/data/dialog_probe_harness.qml");
}

/* 按 objectName 在 QObject 树递归查找（QML 声明的 Dialog 是 Window 的 QObject 子级，
 * 其可视内容挂在 PopupItem 下，不在 contentItem 的 childItems 里） */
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
    return nullptr;
}

/* 按 className 子串在 QObject 树递归查找 */
QObject *findByClass(QObject *root, const QString &needle)
{
    if (root == nullptr)
        return nullptr;
    if (QString::fromLatin1(root->metaObject()->className()).contains(needle))
        return root;
    for (QObject *child : root->children()) {
        if (auto *hit = findByClass(child, needle))
            return hit;
    }
    return nullptr;
}

/* QObject 树 dump（含非 Item 中间层，标注 Item 的几何） */
QString dumpQmlTree(QObject *root, int depth = 0)
{
    if (root == nullptr)
        return QString();
    auto *item = qobject_cast<QQuickItem *>(root);
    QString line = QStringLiteral("%1[%2] %3")
                       .arg(QString(depth * 2, QChar(' ')),
                            QString::fromLatin1(root->metaObject()->className()),
                            root->objectName().isEmpty() ? QStringLiteral("-") : root->objectName());
    if (item)
        line += QStringLiteral(" size=%1x%2 vis=%3").arg(item->width(), 0, 'f', 0)
                    .arg(item->height(), 0, 'f', 0).arg(item->isVisible() ? 1 : 0);
    line += QLatin1Char('\n');
    for (QObject *child : root->children())
        line += dumpQmlTree(child, depth + 1);
    return line;
}

/* 在子树里找带 variant 属性的 BinEasytierButton，按 text 匹配。
 * 双通道遍历：footer 是 Dialog 的 QObject 子级（其 item 父级未必在 popupItem
 * 的 childItems 里），因此 QObject children() 与 item childItems() 都要走。 */
QQuickItem *findButtonByText(QObject *root, const QString &text)
{
    if (root == nullptr)
        return nullptr;
    if (root->property("variant").isValid()) {
        const QVariant v = root->property("text");
        if (v.isValid() && v.toString() == text)
            return qobject_cast<QQuickItem *>(root);
    }
    for (QObject *child : root->children()) {
        if (auto *hit = findButtonByText(child, text))
            return hit;
    }
    if (auto *item = qobject_cast<QQuickItem *>(root)) {
        for (QObject *child : item->childItems()) {
            if (auto *hit = findButtonByText(child, text))
                return hit;
        }
    }
    return nullptr;
}

/* 诊断：读取按钮 attached 的 buttonRole 数值（QQuickDialogButtonBoxAttached
 * 是按钮的 QObject 子级，可反射读取） */
QString dumpButtonRoles(QObject *dialog)
{
    QString out;
    std::function<void(QObject *)> walk = [&](QObject *obj) {
        if (obj != nullptr
            && QString::fromLatin1(obj->metaObject()->className())
                   .contains(QStringLiteral("BinEasytierButton"))) {
            for (QObject *child : obj->children()) {
                if (QString::fromLatin1(child->metaObject()->className())
                        .contains(QStringLiteral("DialogButtonBoxAttached"))) {
                    out += QStringLiteral("text=%1 variant=%2 role=%3\n")
                               .arg(obj->property("text").toString(),
                                    obj->property("variant").toString(),
                                    child->property("buttonRole").toString());
                }
            }
        }
        for (QObject *child : obj->children())
            walk(child);
        if (auto *item = qobject_cast<QQuickItem *>(obj)) {
            for (QObject *child : item->childItems())
                walk(child);
        }
    };
    walk(dialog);
    return out;
}

/* 诊断：收集子树里所有 text 属性非空项（类名 + 文本） */
QString dumpTexts(QQuickItem *root, int depth = 0)
{
    if (root == nullptr)
        return QString();
    QString line;
    const QVariant v = root->property("text");
    if (v.isValid() && !v.toString().isEmpty())
        line += QStringLiteral("%1[%2] text=%3\n")
                    .arg(QString(depth * 2, QChar(' ')),
                         QString::fromLatin1(root->metaObject()->className()), v.toString());
    for (QObject *child : root->childItems())
        line += dumpTexts(qobject_cast<QQuickItem *>(child), depth + 1);
    return line;
}

/* Dialog(Popup) 的可视根：popupItem 含 header/contentItem/footer，
 * 而 contentItem 只有正文 */
QQuickItem *visualRoot(QObject *dialog)
{
    if (dialog == nullptr)
        return nullptr;
    const QVariant pv = dialog->property("popupItem");
    if (const auto item = pv.value<QQuickItem *>())
        return item;
    return dialog->property("contentItem").value<QQuickItem *>();
}

} // namespace

class TestDialogSnapshot : public QObject {
    Q_OBJECT

private:
    QTemporaryDir m_tempDir;
    std::unique_ptr<DatabaseConnection> m_db;

private slots:
    void init()
    {
        QVERIFY(m_tempDir.isValid());
        m_db = std::make_unique<DatabaseConnection>(
            m_tempDir.filePath(QStringLiteral("dialog_probe.db")));
        QVERIFY(m_db->open());
    }

    void cleanup()
    {
        m_db.reset();
    }

    void footerButtonsAreThemed()
    {
        const QString buildDir = QStringLiteral(BINEASYTIER_TEST_QML_DIR);
        const QString outDir = qEnvironmentVariable("BINEASYTIER_SNAPSHOT_DIR");

        QQmlApplicationEngine engine;
        engine.addImportPath(buildDir);

        AppServices services(m_db->database(), &engine, AppServices::SkipDaemonConnection);
        registerQmlSingletons(engine, services);

        // 抓帧主题（BINEASYTIER_SNAPSHOT_THEME=light/dark，缺省跟随系统）
        const QString theme = qEnvironmentVariable("BINEASYTIER_SNAPSHOT_THEME");
        engine.rootContext()->setContextProperty(QStringLiteral("snapshotTheme"), theme);

        bineasytier_test::MessageCapture capture;
        engine.load(QUrl::fromLocalFile(harnessPath()));
        if (engine.rootObjects().isEmpty()) {
            capture.stop();
            QFAIL(qPrintable(QStringLiteral("QML 加载失败:\n%1").arg(capture.report())));
        }

        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window != nullptr);
        window->setVisible(true);
        QVERIFY(QTest::qWaitForWindowExposed(window, 3000));
        QTest::qWait(200);

        QObject *inputDialog = findByName(window, QStringLiteral("inputDialog"));
        QObject *confirmDialog = findByName(window, QStringLiteral("confirmDialog"));
        QVERIFY2(inputDialog != nullptr, "BinEasytierInputDialog 未实例化");
        QVERIFY2(confirmDialog != nullptr, "BinEasytierConfirmDialog 未实例化");

        // 输入对话框：openWith 预填文本
        const QString prefill = QStringLiteral("URL导入配置");
        QVERIFY2(QMetaObject::invokeMethod(inputDialog, "openWith", Q_ARG(QVariant, prefill)),
                 "openWith 调用失败");
        QTest::qWait(400);

        if (!outDir.isEmpty())
            window->grabWindow().save(outDir + QStringLiteral("/dialog_input.png"));

        QQuickItem *okButton = findButtonByText(inputDialog, QStringLiteral("确定"));
        QQuickItem *cancelButton = findButtonByText(inputDialog, QStringLiteral("取消"));
        QVERIFY2(okButton != nullptr && cancelButton != nullptr,
                 qPrintable(QStringLiteral("footer 按钮未找到（本地化文案缺失或层级不符）\n"
                                          "roles：\n%1\nQML 消息：\n%2\n"
                                          "DialogButtonBox 子树：\n%3\n"
                                          "inputDialog 整树：\n%4")
                                .arg(dumpButtonRoles(inputDialog),
                                     capture.report(),
                                     dumpQmlTree(findByClass(inputDialog, QStringLiteral("DialogButtonBox"))),
                                     dumpQmlTree(inputDialog))));
        QVERIFY2(okButton->property("variant").toString() == QStringLiteral("solid"),
                 qPrintable(QStringLiteral("OK 按钮 variant 异常\nroles：\n%1")
                                .arg(dumpButtonRoles(inputDialog))));
        QVERIFY2(cancelButton->property("variant").toString() == QStringLiteral("outline"),
                 qPrintable(QStringLiteral("取消按钮 variant 异常\nroles：\n%1")
                                .arg(dumpButtonRoles(inputDialog))));

        if (!outDir.isEmpty())
            window->grabWindow().save(outDir + QStringLiteral("/dialog_input.png"));

        inputDialog->setProperty("visible", false);
        QTest::qWait(200);

        // 确认对话框：是/否
        QVERIFY2(QMetaObject::invokeMethod(confirmDialog, "open"), "confirmDialog.open 调用失败");
        QTest::qWait(400);

        if (!outDir.isEmpty())
            window->grabWindow().save(outDir + QStringLiteral("/dialog_confirm.png"));

        QQuickItem *yesButton = findButtonByText(confirmDialog, QStringLiteral("是"));
        QQuickItem *noButton = findButtonByText(confirmDialog, QStringLiteral("否"));
        QVERIFY2(yesButton != nullptr, "「是」按钮未找到");
        QVERIFY2(noButton != nullptr, "「否」按钮未找到");
        QVERIFY2(yesButton->property("variant").toString() == QStringLiteral("solid"),
                 qPrintable(QStringLiteral("「是」按钮 variant 异常\nroles：\n%1")
                                .arg(dumpButtonRoles(confirmDialog))));
        QVERIFY2(noButton->property("variant").toString() == QStringLiteral("outline"),
                 qPrintable(QStringLiteral("「否」按钮 variant 异常\nroles：\n%1")
                                .arg(dumpButtonRoles(confirmDialog))));

        confirmDialog->setProperty("visible", false);
        capture.stop();
    }
};

QTEST_MAIN(TestDialogSnapshot)
#include "tst_dialog_snapshot.moc"
