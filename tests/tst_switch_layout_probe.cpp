/**
 * @file tst_switch_layout_probe.cpp
 * @brief BinEasytierSwitch 布局回归：开关不得越过详情卡片右边框
 *
 * 历史 bug：Qt Basic 样式 Switch 的 implicitWidth 公式不含 indicator，而
 * BinEasytierSwitch 的自定义 contentItem（空文本）内容宽仅 spacing，控件盒 20px
 * 而 40px 轨道右端溢出控件盒 26px，在 NetworkRuningStatus 标题行越过卡片
 * 边框 9px（圆钮压线）。修复后本测试在多个窗口宽度下断言：
 *   开关控件右缘 <= 卡片右缘 - 16（页边距）
 * BINEASYTIER_SNAPSHOT_DIR 设置时附带抓帧落盘供人工复核。
 */
#include <QApplication>
#include <QFile>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTest>
#include <QUrl>
#include <functional>

#include "app/AppServices.h"
#include "app/QmlSingletonRegistrar.h"
#include "core/runtime/NodeInfoModel.h"
#include "core/runtime/VpnRuntimeService.h"
#include "sqlite_repository/DatabaseConnection.h"

#include "QmlSmokeSupport.h"

#include <QTemporaryDir>
#include <memory>

namespace {

QString harnessPath()
{
    return QStringLiteral(BINEASYTIER_TEST_SOURCE_DIR "/data/switch_layout_probe_harness.qml");
}

QList<NodeInfoItem> sampleNodes()
{
    NodeInfoItem local;
    local.virtualIp = QStringLiteral("10.126.126.1");
    local.hostname = QStringLiteral("self-host");
    local.isLocalNode = true;
    local.connectionTypeText = QStringLiteral("本机");
    local.connectionTypeLevel = QStringLiteral("green");
    local.showLatency = false;
    local.protocol = QStringLiteral("tcp");

    NodeInfoItem peer;
    peer.virtualIp = QStringLiteral("10.126.126.2");
    peer.hostname = QStringLiteral("peer-host");
    peer.isLocalNode = false;
    peer.connectionTypeText = QStringLiteral("直连");
    peer.connectionTypeLevel = QStringLiteral("green");
    peer.latencyText = QStringLiteral("35 ms");
    peer.latencyLevel = QStringLiteral("green");
    peer.latencyMsValue = 35;
    peer.showLatency = true;
    peer.protocol = QStringLiteral("udp");

    return { local, peer };
}

QString treeDump(QQuickItem *item, int depth = 0)
{
    if (item == nullptr)
        return QString();
    const QPointF topLeft = item->mapToScene(QPointF(0, 0)).toPoint();
    QString line = QStringLiteral("%1[%2] %3 scene=(%4,%5) size=%6x%7 implicit=%8x%9\n")
                       .arg(QString(depth * 2, QChar(' ')),
                            QString::fromLatin1(item->metaObject()->className()),
                            item->objectName().isEmpty() ? QStringLiteral("-") : item->objectName())
                       .arg(topLeft.x(), 0, 'f', 1)
                       .arg(topLeft.y(), 0, 'f', 1)
                       .arg(item->width(), 0, 'f', 1)
                       .arg(item->height(), 0, 'f', 1)
                       .arg(item->implicitWidth(), 0, 'f', 1)
                       .arg(item->implicitHeight(), 0, 'f', 1);
    for (QObject *child : item->childItems())
        line += treeDump(qobject_cast<QQuickItem *>(child), depth + 1);
    return line;
}

QQuickItem *findByName(QQuickItem *root, const QString &name)
{
    if (root == nullptr)
        return nullptr;
    if (root->objectName() == name)
        return root;
    for (QObject *child : root->childItems()) {
        if (auto *hit = findByName(qobject_cast<QQuickItem *>(child), name))
            return hit;
    }
    return nullptr;
}

} // namespace

class TestSwitchLayoutProbe : public QObject {
    Q_OBJECT

private:
    QTemporaryDir m_tempDir;
    std::unique_ptr<DatabaseConnection> m_db;

private slots:
    void init()
    {
        QVERIFY(m_tempDir.isValid());
        m_db = std::make_unique<DatabaseConnection>(
            m_tempDir.filePath(QStringLiteral("switch_probe.db")));
        QVERIFY(m_db->open());
    }

    void cleanup()
    {
        m_db.reset();
    }

    void switchStaysInsideCard()
    {
        const QString buildDir = QStringLiteral(BINEASYTIER_TEST_QML_DIR);
        const QString outDir = qEnvironmentVariable("BINEASYTIER_SNAPSHOT_DIR");

        QQmlApplicationEngine engine;
        engine.addImportPath(buildDir);

        AppServices services(m_db->database(), &engine, AppServices::SkipDaemonConnection);
        registerQmlSingletons(engine, services);

        NodeInfoModel *model = services.vpnRuntimeService()->nodeInfoModel();
        QVERIFY(model != nullptr);
        model->setItems(sampleNodes());

        bineasytier_test::MessageCapture capture;
        engine.load(QUrl::fromLocalFile(harnessPath()));
        if (engine.rootObjects().isEmpty()) {
            capture.stop();
            QFAIL(qPrintable(QStringLiteral("QML 加载失败:\n%1").arg(capture.report())));
        }

        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window != nullptr);
        window->setHeight(780);
        window->setVisible(true);
        QVERIFY(QTest::qWaitForWindowExposed(window, 3000));
        QTest::qWait(300);

        QQuickItem *card = findByName(window->contentItem(), QStringLiteral("contentCard"));
        QVERIFY2(card != nullptr, "卡片未实例化");

        QString report;
        // 窗口最小宽 760（MainV2/Main.minimumWidth），覆盖最小/中等/常规三档
        for (int width : { 760, 860, 1180 }) {
            window->setWidth(width);
            QTest::qWait(200);

            report += QStringLiteral("---- 窗口宽度 %1 ----\n").arg(width);

            // 找排序开关：Switch 属性组合（checked + position + pressed）
            QQuickItem *sw = nullptr;
            std::function<QQuickItem *(QQuickItem *)> findSwitch =
                [&](QQuickItem *root) -> QQuickItem * {
                const QString cls = QString::fromLatin1(root->metaObject()->className());
                if (cls.contains(QStringLiteral("Switch")))
                    return root;
                if (root->property("checked").isValid()
                    && root->property("position").isValid()
                    && root->property("pressed").isValid())
                    return root;
                for (QObject *child : root->childItems()) {
                    if (auto *hit = findSwitch(qobject_cast<QQuickItem *>(child)))
                        return hit;
                }
                return nullptr;
            };
            sw = findSwitch(window->contentItem());
            if (sw == nullptr) {
                report += QStringLiteral("未找到 Switch 节点，整树 dump：\n")
                          + treeDump(window->contentItem());
                break;
            }

            // 排序标签：按文本找 Text
            QQuickItem *sortLabel = nullptr;
            std::function<QQuickItem *(QQuickItem *)> findText =
                [&](QQuickItem *root) -> QQuickItem * {
                const QVariant v = root->property("text");
                if (v.isValid() && v.toString() == QStringLiteral("按延迟排序"))
                    return root;
                for (QObject *child : root->childItems()) {
                    if (auto *hit = findText(qobject_cast<QQuickItem *>(child)))
                        return hit;
                }
                return nullptr;
            };
            sortLabel = findText(window->contentItem());

            const QPointF swRight = sw->mapToScene(QPointF(sw->width(), 0));
            const QPointF swLeft = sw->mapToScene(QPointF(0, 0));
            const QPointF cardRight = card->mapToScene(QPointF(card->width(), 0));
            const QPointF labelRight = sortLabel
                ? sortLabel->mapToScene(QPointF(sortLabel->width(), 0))
                : QPointF(-1, -1);

            report += QStringLiteral("卡片右缘 scene.x = %1（边框线位置）\n").arg(cardRight.x(), 0, 'f', 1);
            report += QStringLiteral("排序标签右缘 scene.x = %1\n").arg(labelRight.x(), 0, 'f', 1);
            report += QStringLiteral("开关控件 scene.x = %1 宽 %2 implicit %3\n")
                          .arg(swLeft.x(), 0, 'f', 1).arg(sw->width(), 0, 'f', 1).arg(sw->implicitWidth(), 0, 'f', 1);
            report += QStringLiteral("开关控件右缘 scene.x = %1\n").arg(swRight.x(), 0, 'f', 1);
            report += treeDump(sw);
            report += QLatin1Char('\n');

            // 失败时补整页子树 dump，便于定位是哪一层没收缩
            if (swRight.x() > cardRight.x() - 15.9) {
                QQuickItem *page = findByName(window->contentItem(), QStringLiteral("runtimeStatus"));
                if (page != nullptr)
                    report += QStringLiteral("整页 dump：\n") + treeDump(page, 1);
            }

            // 回归断言：开关控件右缘不得越过卡片右缘 - 16（页边距）
            QVERIFY2(swRight.x() <= cardRight.x() - 15.9,
                     qPrintable(QStringLiteral("窗口 %1: 开关右缘 %2 > 卡片右缘 %3 - 16\n%4")
                                    .arg(width).arg(swRight.x(), 0, 'f', 1)
                                    .arg(cardRight.x(), 0, 'f', 1).arg(report)));

            if (!outDir.isEmpty()) {
                const QString path = outDir + QStringLiteral("/switch_probe_%1.png").arg(width);
                window->grabWindow().save(path);
            }
        }

        if (!outDir.isEmpty()) {
            const QString reportPath = outDir + QStringLiteral("/switch_probe_report.txt");
            QFile rf(reportPath);
            QVERIFY2(rf.open(QIODevice::WriteOnly | QIODevice::Text), qPrintable(reportPath));
            rf.write(report.toUtf8());
            rf.close();
        }

        capture.stop();
    }
};

QTEST_MAIN(TestSwitchLayoutProbe)
#include "tst_switch_layout_probe.moc"
