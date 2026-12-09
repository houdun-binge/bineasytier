/**
 * @file tst_clipboard_config_watcher.cpp
 * @brief 剪贴板分享链接检测器的判定与守卫逻辑
 *
 * 剪贴板文本经 clipboardText() 缝隙注入，不触碰平台剪贴板，offscreen 也能跑。
 * 覆盖六类路径：有效链接识别与网络名解析、非链接/坏链接/官方链接静默、
 * 已处理链接不再弹、换新链接重新弹、弹窗未关闭期间防重入、窗口隐藏不弹。
 */
#include <QTest>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QWindow>

#include "app/ClipboardConfigWatcher.h"
#include "config/ConfigUrlCodec.h"

static const char *kFieldMappingJson = R"({
  "version": 1,
  "reserved": { "0": false, "1": true },
  "mapping": {
    "hostname": 2, "ipv4": 3, "dhcp": 4, "instance_name": 5,
    "listeners": 6, "exit_nodes": 7, "routes": 8,
    "network_identity": 9, "network_name": 10, "network_secret": 11,
    "peer": 12, "uri": 13, "peer_public_key": 14,
    "proxy_network": 15, "cidr": 16, "mapped_cidr": 17, "allow": 18,
    "flags": 19,
    "enable_encryption": 20, "encryption_algorithm": 21, "latency_first": 22,
    "private_mode": 23, "no_tun": 24, "mtu": 25, "enable_kcp_proxy": 26,
    "disable_kcp_input": 27, "enable_quic_proxy": 28, "disable_quic_input": 29,
    "enable_relay_foreign_network_kcp": 32, "enable_relay_foreign_network_quic": 33,
    "secure_mode": 53, "enabled": 54, "local_private_key": 55
  }
})";

/** @brief 测试替身：剪贴板文本由用例直接注入 */
class StubWatcher : public ClipboardConfigWatcher
{
public:
    using ClipboardConfigWatcher::ClipboardConfigWatcher;

    QString stubText;

protected:
    QString clipboardText() const override { return stubText; }
};

class TestClipboardConfigWatcher : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_tempDir;
    int m_uniqueSuffix = 0;

    /** @brief 生成一条有效的 bin:// 分享链接；网络名可自定义以区分用例 */
    QString makeUrl(const QString &networkName)
    {
        const QString toml = QStringLiteral(
                                 "hostname = \"clip-node\"\n"
                                 "dhcp = true\n\n"
                                 "[network_identity]\n"
                                 "network_name = \"%1\"\n"
                                 "network_secret = \"s3cret\"\n")
                                 .arg(networkName);
        const ConfigTextResult encoded = ConfigUrlCodec::encodeToml(toml);
        Q_ASSERT(encoded.success);
        return encoded.value;
    }

    /** @brief 每个用例独立 ini：处理记录互不串扰 */
    QString settingsPath()
    {
        return m_tempDir.filePath(QStringLiteral("watcher-%1.ini").arg(++m_uniqueSuffix));
    }

private slots:
    void init()
    {
        QVERIFY(m_tempDir.isValid());
        const QString path = m_tempDir.filePath(QStringLiteral("field_mapping.json"));
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Text));
        file.write(kFieldMappingJson);
        file.close();
        ConfigUrlCodec::setMappingFilePath(path);
    }

    /** @brief 有效链接：发 configDetected，url 原样透传，网络名解析正确 */
    void detectsValidLinkAndNetworkName()
    {
        StubWatcher watcher(nullptr, nullptr, nullptr, settingsPath());
        const QString url = makeUrl(QStringLiteral("office-net"));

        QSignalSpy spy(&watcher, &ClipboardConfigWatcher::configDetected);
        watcher.stubText = url;
        watcher.checkNow();

        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.first().at(0).toString(), url);
        QCOMPARE(spy.first().at(1).toString(), QStringLiteral("office-net"));
    }

    /** @brief 粘贴噪声（首尾引号与换行）不阻碍识别 */
    void toleratesPasteNoise()
    {
        StubWatcher watcher(nullptr, nullptr, nullptr, settingsPath());
        const QString url = makeUrl(QStringLiteral("noisy-net"));

        QSignalSpy spy(&watcher, &ClipboardConfigWatcher::configDetected);
        watcher.stubText = QStringLiteral("\"  %1  \"\n").arg(url);
        watcher.checkNow();

        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.first().at(1).toString(), QStringLiteral("noisy-net"));
    }

    /** @brief 普通文本与残缺链接静默 */
    void ignoresNonLinkAndBrokenLink()
    {
        StubWatcher watcher(nullptr, nullptr, nullptr, settingsPath());
        QSignalSpy spy(&watcher, &ClipboardConfigWatcher::configDetected);

        watcher.stubText = QStringLiteral("hello world");
        watcher.checkNow();
        QCOMPARE(spy.count(), 0);

        // 前缀在但载荷是坏 Base64/JSON：decodeUrl 兜底拒绝
        watcher.stubText = QStringLiteral("bin://!!!!broken");
        watcher.checkNow();
        QCOMPARE(spy.count(), 0);
    }

    /** @brief 官方 easytier:// 链接不弹（格式不同，导入会失败） */
    void ignoresOfficialEasytierLink()
    {
        StubWatcher watcher(nullptr, nullptr, nullptr, settingsPath());
        QSignalSpy spy(&watcher, &ClipboardConfigWatcher::configDetected);

        watcher.stubText = QStringLiteral("easytier://1234567890");
        watcher.checkNow();
        QCOMPARE(spy.count(), 0);
    }

    /** @brief 忽略过的链接不再弹；换新链接才重新询问 */
    void declinedLinkRememberedNewLinkPrompted()
    {
        const QString first = makeUrl(QStringLiteral("net-first"));
        const QString second = makeUrl(QStringLiteral("net-second"));

        StubWatcher watcher(nullptr, nullptr, nullptr, settingsPath());
        QSignalSpy spy(&watcher, &ClipboardConfigWatcher::configDetected);

        watcher.stubText = first;
        watcher.checkNow();
        QCOMPARE(spy.count(), 1);
        watcher.declineImport(first);

        watcher.checkNow();
        QCOMPARE(spy.count(), 1);  // 同一条链接已处理，静默

        watcher.stubText = second;
        watcher.checkNow();
        QCOMPARE(spy.count(), 2);  // 新内容重新询问
        QCOMPARE(spy.at(1).at(0).toString(), second);
    }

    /** @brief 弹窗未关闭期间（未 accept/decline）防重入：不叠加第二个询问 */
    void busyGuardBlocksSecondPrompt()
    {
        const QString first = makeUrl(QStringLiteral("net-busy"));
        const QString second = makeUrl(QStringLiteral("net-other"));

        StubWatcher watcher(nullptr, nullptr, nullptr, settingsPath());
        QSignalSpy spy(&watcher, &ClipboardConfigWatcher::configDetected);

        watcher.stubText = first;
        watcher.checkNow();
        QCOMPARE(spy.count(), 1);

        watcher.stubText = second;
        watcher.checkNow();
        QCOMPARE(spy.count(), 1);  // 上一条还压着，忽略新检查
    }

    /** @brief 主窗口不可见（开机自启常驻）时不弹 */
    void hiddenWindowSuppressesPrompt()
    {
        StubWatcher watcher(nullptr, nullptr, nullptr, settingsPath());
        QWindow window;  // 不 show，保持隐藏
        watcher.setMainWindow(&window);

        QSignalSpy spy(&watcher, &ClipboardConfigWatcher::configDetected);
        watcher.stubText = makeUrl(QStringLiteral("net-hidden"));
        watcher.checkNow();

        QCOMPARE(spy.count(), 0);
    }

    /** @brief 处理记录持久化：换个 watcher（模拟重启）也不再弹同一条链接 */
    void handledStateSurvivesRestart()
    {
        const QString url = makeUrl(QStringLiteral("net-persist"));
        const QString path = settingsPath();

        {
            StubWatcher firstWatcher(nullptr, nullptr, nullptr, path);
            QSignalSpy firstSpy(&firstWatcher, &ClipboardConfigWatcher::configDetected);
            firstWatcher.stubText = url;
            firstWatcher.checkNow();
            QCOMPARE(firstSpy.count(), 1);
            firstWatcher.acceptImport(url);
        }  // 析构把 QSettings 落盘，模拟进程重启

        StubWatcher secondWatcher(nullptr, nullptr, nullptr, path);
        QSignalSpy secondSpy(&secondWatcher, &ClipboardConfigWatcher::configDetected);
        secondWatcher.stubText = url;
        secondWatcher.checkNow();

        QCOMPARE(secondSpy.count(), 0);
    }
};

QTEST_MAIN(TestClipboardConfigWatcher)
#include "tst_clipboard_config_watcher.moc"
