/**
 * @file tst_log_bus.cpp
 * @brief 日志总线的行为测试。
 *
 * 覆盖点：
 * - 级别阈值过滤与「关闭」哨兵；
 * - 环形缓冲的容量、顺序与覆盖语义；
 * - Scope 的自动挂接/摘除（原实现靠手工 add/remove，容易悬垂）；
 * - 消费者内部再次写日志不会死锁（分发在锁外进行）；
 * - 通道与来源名在记录中的保真；
 * - 与 SQLite 消费端串联后的落库与上限裁剪。
 */
#include <QTest>
#include <QTemporaryDir>
#include <QVector>

#include "core/logging/SqliteLogTap.h"
#include "log/LogBus.h"
#include "sqlite_repository/DatabaseConnection.h"
#include "sqlite_repository/LogRepository.h"

using bineasytier::log::Channel;
using bineasytier::log::Record;
using bineasytier::log::Severity;

namespace {

/** @brief 把收到的记录原样存下来的测试替身。 */
class Collector final : public bineasytier::log::Tap
{
public:
    void onRecord(const Record &record) override { records.append(record); }

    QVector<Record> records;
};

} // namespace

class TestLogBus : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void filtersBelowThreshold();
    void silentDropsEverything();
    void acceptsMatchesThreshold();
    void historyKeepsOrderAndLimit();
    void historyRespectsCapacity();
    void scopeDetachesOnDestruction();
    void tapMayPublishWhileHandling();
    void recordCarriesChannelAndTag();
    void sequenceIsMonotonic();
    void legacyLevelMapping();
    void sqliteTapPersistsAndTrims();

private:
    QTemporaryDir m_tempDir;
};

void TestLogBus::init()
{
    bineasytier::log::bus::clearTaps();
    bineasytier::log::bus::setThreshold(Severity::Warning);
    bineasytier::log::bus::setConsoleEnabled(false);
    bineasytier::log::bus::setHistoryCapacity(512);
    bineasytier::log::bus::clearHistory();
}

void TestLogBus::cleanup()
{
    bineasytier::log::bus::clearTaps();
    bineasytier::log::bus::setThreshold(Severity::Warning);
    bineasytier::log::bus::setHistoryCapacity(512);
}

void TestLogBus::filtersBelowThreshold()
{
    Collector collector;
    bineasytier::log::Scope scope(&collector);

    bineasytier::log::info(Channel::Core, QStringLiteral("info"));
    bineasytier::log::warning(Channel::Core, QStringLiteral("warn"));
    bineasytier::log::error(Channel::Core, QStringLiteral("error"));

    QCOMPARE(collector.records.size(), 2);
    QCOMPARE(collector.records.at(0).severity, Severity::Warning);
    QCOMPARE(collector.records.at(0).text, QStringLiteral("warn"));
    QCOMPARE(collector.records.at(1).severity, Severity::Error);
}

void TestLogBus::silentDropsEverything()
{
    Collector collector;
    bineasytier::log::Scope scope(&collector);
    bineasytier::log::bus::setThreshold(Severity::Silent);

    bineasytier::log::info(Channel::Core, QStringLiteral("info"));
    bineasytier::log::error(Channel::Core, QStringLiteral("error"));

    QVERIFY(collector.records.isEmpty());
}

void TestLogBus::acceptsMatchesThreshold()
{
    bineasytier::log::bus::setThreshold(Severity::Info);
    QVERIFY(bineasytier::log::bus::accepts(Severity::Info));
    QVERIFY(bineasytier::log::bus::accepts(Severity::Error));
    QVERIFY(!bineasytier::log::bus::accepts(Severity::Debug));

    bineasytier::log::bus::setThreshold(Severity::Silent);
    QVERIFY(!bineasytier::log::bus::accepts(Severity::Error));
}

void TestLogBus::historyKeepsOrderAndLimit()
{
    bineasytier::log::bus::setThreshold(Severity::Info);
    for (int i = 0; i < 5; ++i) {
        bineasytier::log::info(Channel::Config, QStringLiteral("m%1").arg(i));
    }

    const QVector<Record> last3 = bineasytier::log::bus::recent(3);
    QCOMPARE(last3.size(), 3);
    QCOMPARE(last3.at(0).text, QStringLiteral("m2"));
    QCOMPARE(last3.at(1).text, QStringLiteral("m3"));
    QCOMPARE(last3.at(2).text, QStringLiteral("m4"));

    // 请求超出已有条数时只返回实际存在的部分
    QCOMPARE(bineasytier::log::bus::recent(100).size(), 5);
    // 非法入参返回空
    QVERIFY(bineasytier::log::bus::recent(0).isEmpty());
    QVERIFY(bineasytier::log::bus::recent(-1).isEmpty());
}

void TestLogBus::historyRespectsCapacity()
{
    bineasytier::log::bus::setThreshold(Severity::Info);
    bineasytier::log::bus::setHistoryCapacity(3);

    for (int i = 0; i < 10; ++i) {
        bineasytier::log::info(Channel::Core, QStringLiteral("m%1").arg(i));
    }

    const QVector<Record> all = bineasytier::log::bus::recent(10);
    QCOMPARE(all.size(), 3);
    QCOMPARE(all.at(0).text, QStringLiteral("m7"));
    QCOMPARE(all.at(2).text, QStringLiteral("m9"));

    // 关闭历史后不再累积
    bineasytier::log::bus::setHistoryCapacity(0);
    bineasytier::log::info(Channel::Core, QStringLiteral("ignored"));
    QVERIFY(bineasytier::log::bus::recent(10).isEmpty());
}

void TestLogBus::scopeDetachesOnDestruction()
{
    Collector first;
    {
        bineasytier::log::Scope scope(&first);
        QCOMPARE(bineasytier::log::bus::tapCount(), 1);
        bineasytier::log::warning(Channel::Core, QStringLiteral("inside"));
    }
    QCOMPARE(bineasytier::log::bus::tapCount(), 0);

    bineasytier::log::warning(Channel::Core, QStringLiteral("outside"));
    QCOMPARE(first.records.size(), 1);
}

void TestLogBus::tapMayPublishWhileHandling()
{
    /** 收到警告就补一条 Info 的消费者，用于验证重入不死锁。 */
    class Reentrant final : public bineasytier::log::Tap
    {
    public:
        int handled = 0;
        void onRecord(const Record &record) override
        {
            ++handled;
            if (record.severity == Severity::Warning && handled < 5) {
                // 分发在锁外进行，这里再写不会自锁
                bineasytier::log::debug(Channel::Core, QStringLiteral("follow-up"));
            }
        }
    };

    Reentrant tap;
    bineasytier::log::Scope scope(&tap);
    bineasytier::log::bus::setThreshold(Severity::Debug);

    bineasytier::log::warning(Channel::Core, QStringLiteral("trigger"));
    QCOMPARE(tap.handled, 2); // warning + 由它触发的 debug
}

void TestLogBus::recordCarriesChannelAndTag()
{
    Collector collector;
    bineasytier::log::Scope scope(&collector);
    bineasytier::log::bus::setThreshold(Severity::Info);

    bineasytier::log::info(Channel::Daemon, QStringLiteral("registered"), QStringLiteral("DaemonRegister"));

    QCOMPARE(collector.records.size(), 1);
    const Record &record = collector.records.first();
    QCOMPARE(record.channel, Channel::Daemon);
    QCOMPARE(record.tag, QStringLiteral("DaemonRegister"));
    QVERIFY(record.epochMs > 0);
    QVERIFY(!record.toConsoleLine().isEmpty());
    QVERIFY(record.toConsoleLine().contains(QStringLiteral("daemon/DaemonRegister")));
}

void TestLogBus::sequenceIsMonotonic()
{
    Collector collector;
    bineasytier::log::Scope scope(&collector);
    bineasytier::log::bus::setThreshold(Severity::Info);

    bineasytier::log::info(Channel::Core, QStringLiteral("a"));
    bineasytier::log::info(Channel::Core, QStringLiteral("b"));

    QCOMPARE(collector.records.size(), 2);
    QVERIFY(collector.records.at(1).seq > collector.records.at(0).seq);
}

void TestLogBus::legacyLevelMapping()
{
    // 设置项里保存的历史取值必须原样还原
    QCOMPARE(bineasytier::log::severityFromLegacy(0), Severity::Info);
    QCOMPARE(bineasytier::log::severityFromLegacy(1), Severity::Warning);
    QCOMPARE(bineasytier::log::severityFromLegacy(2), Severity::Error);
    QCOMPARE(bineasytier::log::severityFromLegacy(3), Severity::Silent);
    QCOMPARE(bineasytier::log::severityFromLegacy(-1), Severity::Debug);
    // 越界值一律按关闭处理，避免误开海量日志
    QCOMPARE(bineasytier::log::severityFromLegacy(99), Severity::Silent);
    QCOMPARE(bineasytier::log::severityFromLegacy(-42), Severity::Silent);
}

void TestLogBus::sqliteTapPersistsAndTrims()
{
    QVERIFY(m_tempDir.isValid());
    const QString dbPath = QDir(m_tempDir.path()).filePath(QStringLiteral("log-bus.db"));
    DatabaseConnection db(dbPath);
    QVERIFY(db.open());

    LogRepository repo(db.database());
    repo.clearAll();

    bineasytier::log::SqliteLogTap tap(&repo);
    tap.setMaxEntries(2);

    bineasytier::log::Scope scope(&tap);
    bineasytier::log::bus::setThreshold(Severity::Info);

    bineasytier::log::info(Channel::Config, QStringLiteral("first"));
    bineasytier::log::warning(Channel::Runtime, QStringLiteral("second"), QStringLiteral("VpnController"));
    bineasytier::log::error(Channel::Storage, QStringLiteral("third"));

    // tap 现在聚批落库：显式冲刷缓冲后再断言（生产环境由 32 条/200ms 策略驱动）
    tap.flush();

    // 上限为 2，最旧的一条应被裁剪
    QCOMPARE(repo.count(), 2);
    const QList<LogEntry> rows = repo.loadRecent(10);
    QCOMPARE(rows.size(), 2);
    // loadRecent 按时间倒序返回，最后写入的一条在最前
    QCOMPARE(rows.at(0).context, QStringLiteral("storage"));
    QCOMPARE(rows.at(0).level, Severity::Error);
    // 来源优先使用细粒度 tag，没有 tag 时退化为通道名
    QCOMPARE(rows.at(1).context, QStringLiteral("VpnController"));
    QCOMPARE(rows.at(1).level, Severity::Warning);
}

QTEST_GUILESS_MAIN(TestLogBus)
#include "tst_log_bus.moc"
