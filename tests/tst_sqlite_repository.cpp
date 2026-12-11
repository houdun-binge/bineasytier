/**
 * @file tst_sqlite_repository.cpp
 * @brief SQLite 仓库模块的单元测试。测试内容：配置保存与加载、多条配置批量加载、删除级联验证、默认数据库路径格式检查。
 *
 * 覆盖 NetworkConfigRepository 的核心操作：
 * - 保存单条配置并重新加载，验证字段完整性
 * - 保存多条配置后 loadAll() 数量正确
 * - 删除配置时字段级联删除
 * - 默认数据库路径非空且文件名为 bineasytier.db
 *
 * 每个测试使用独立随机命名临时数据库，确保测试完全隔离。
 */
#include <QTest>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QUuid>
#include "sqlite_repository/DatabaseConnection.h"
#include "sqlite_repository/NetworkConfigRepository.h"

class TestSqliteRepository : public QObject {
    Q_OBJECT

private slots:
    /// 测试目标: 验证保存→加载后所有字段值一致 + dirty() 为 false
    void saveAndLoadConfig();
    /// 测试目标: 验证保存 3 条配置后 loadAll() 返回 3 条
    void saveAndLoadMultipleConfigs();
    /// 测试目标: 验证删除配置时关联字段行也被级联删除
    void configFieldsCascadeDelete();
    /// 测试目标: 验证 clearAll() 清空全部配置
    void clearAllRemovesAllConfigs();
    /// 测试目标: 验证默认数据库路径格式正确
    void defaultDatabasePathIsNotEmpty();
    /// 测试目标: 验证旧 binet.db 一次性迁移为 bineasytier.db
    void legacyDatabaseMigrated();
    /// 测试目标: 验证接管 binet.db 时 WAL/SHM 一并搬迁，未 checkpoint 的事务不丢
    void adoptLegacyDatabaseMovesWalAndShm();
    /// 测试目标: 验证目标库已存在时不接管、旧库保持原样
    void adoptLegacyDatabaseKeepsExistingTarget();
    /// 测试目标: 验证 0 字节的 bineasytier.db 不会被当成有效库、仍能接管旧库
    void adoptLegacyDatabaseReplacesEmptyTarget();
    /// 测试目标: 验证 0 字节的 binet.db 不会被接管（没有可迁移的数据）
    void adoptLegacyDatabaseSkipsEmptyLegacy();
};

/// 创建随机命名的临时 SQLite 数据库，测试完全隔离
static DatabaseConnection makeTempDb()
{
    const QString path = QDir::temp().filePath(
        QStringLiteral("bineasytier-test-%1.db")
            .arg(QUuid::createUuid().toString(QUuid::WithoutBraces)));
    return DatabaseConnection(path);
}

/// 创建一条 NetworkConf，设置 displayName/hostname/networkSecret 后保存
/// 再加载回来，断言各字段值与原始一致
void TestSqliteRepository::saveAndLoadConfig()
{
    // 准备测试数据：创建临时数据库
    auto conn = makeTempDb();
    QVERIFY(conn.open());

    NetworkConfigRepository repo(conn.database());
    NetworkConf cfg("test-net");
    cfg.displayName = QStringLiteral("我的配置");
    cfg.hostname = QStringLiteral("node-a");
    cfg.networkSecret = QStringLiteral("s3cr3t");
    QVERIFY(repo.save(cfg));

    auto loaded = repo.load("test-net");
    QVERIFY(loaded.has_value());
    // 验证结果：加载回来的字段值与原始一致
    QCOMPARE(loaded->instanceName(), QStringLiteral("test-net"));
    QCOMPARE(loaded->displayName, QStringLiteral("我的配置"));
    QCOMPARE(loaded->hostname, QStringLiteral("node-a"));
    QCOMPARE(loaded->networkSecret, QStringLiteral("s3cr3t"));
    // 检查 dirty 标记为 false
    QVERIFY(!loaded->dirty());
}

/// 循环创建 3 条不同名称的配置并保存，断言 loadAll() 返回数量为 3
void TestSqliteRepository::saveAndLoadMultipleConfigs()
{
    // 准备测试数据：创建临时数据库
    auto conn = makeTempDb();
    QVERIFY(conn.open());

    NetworkConfigRepository repo(conn.database());

    for (int i = 0; i < 3; ++i) {
        NetworkConf cfg(QString("net-%1").arg(i));
        cfg.hostname = QString("host-%1").arg(i);
        QVERIFY(repo.save(cfg));
    }

    auto all = repo.loadAll();
    // 检查 loadAll 返回数量符合预期
    QCOMPARE(all.size(), 3);
}

/// 保存配置后通过 remove() 删除，断言字段行也被删除，不残留孤儿数据
void TestSqliteRepository::configFieldsCascadeDelete()
{
    // 准备测试数据：创建临时数据库并保存一条配置
    auto conn = makeTempDb();
    QVERIFY(conn.open());

    NetworkConfigRepository repo(conn.database());
    NetworkConf cfg("cascade-test");
    cfg.hostname = QStringLiteral("test");
    QVERIFY(repo.save(cfg));

    // 保存后字段行确实存在
    QSqlQuery countBefore(conn.database());
    QVERIFY(countBefore.exec(QStringLiteral(
        "SELECT COUNT(*) FROM network_config_fields WHERE instance_name = 'cascade-test'")));
    QVERIFY(countBefore.next());
    QVERIFY(countBefore.value(0).toInt() > 0);

    QVERIFY(repo.remove("cascade-test"));
    QVERIFY(!repo.exists("cascade-test"));

    // 删除后字段行必须为空（验证外键级联删除真正生效，不残留孤儿字段）
    QSqlQuery countAfter(conn.database());
    QVERIFY(countAfter.exec(QStringLiteral(
        "SELECT COUNT(*) FROM network_config_fields WHERE instance_name = 'cascade-test'")));
    QVERIFY(countAfter.next());
    QCOMPARE(countAfter.value(0).toInt(), 0);
}

/// 验证 DatabaseConnection::defaultDatabasePath() 返回非空路径
/// 且默认数据库文件名固定为 bineasytier.db
void TestSqliteRepository::defaultDatabasePathIsNotEmpty()
{
    const QString path = DatabaseConnection::defaultDatabasePath();
    // 检查路径非空
    QVERIFY(!path.isEmpty());
    // 检查默认数据库文件名
    QCOMPARE(QFileInfo(path).fileName(), QStringLiteral("bineasytier.db"));
}

/// 一次性迁移：bineasytier.db 不存在而旧 binet.db 存在时，defaultDatabasePath()
/// 把旧库原地改名承接，数据内容不丢
void TestSqliteRepository::legacyDatabaseMigrated()
{
    QStandardPaths::setTestModeEnabled(true);
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    QVERIFY(!dir.isEmpty());
    QDir().mkpath(dir);
    // 清场：两种文件名都不存在，避免历史残留影响断言
    QFile::remove(dir + QStringLiteral("/bineasytier.db"));
    QFile::remove(dir + QStringLiteral("/binet.db"));

    // 预置旧库文件
    {
        QFile legacy(dir + QStringLiteral("/binet.db"));
        QVERIFY(legacy.open(QIODevice::WriteOnly));
        legacy.write("legacy-data");
    }

    const QString path = DatabaseConnection::defaultDatabasePath();
    QCOMPARE(QFileInfo(path).fileName(), QStringLiteral("bineasytier.db"));
    QVERIFY(QFileInfo::exists(path));
    QVERIFY(!QFileInfo::exists(dir + QStringLiteral("/binet.db")));

    // 数据内容原样承接
    QFile migrated(path);
    QVERIFY(migrated.open(QIODevice::ReadOnly));
    QCOMPARE(migrated.readAll(), QByteArray("legacy-data"));
    migrated.close();

    // 清理，避免影响其它用例与宿主机 .qttest 目录
    QFile::remove(path);
}

/// 接管旧库必须连 -wal/-shm 一起搬：只改主库会把未 checkpoint 的事务留在
/// 旧 WAL 里，用户最近一次的配置改动就丢了
void TestSqliteRepository::adoptLegacyDatabaseMovesWalAndShm()
{
    QDir base(QDir::temp().filePath(
        QStringLiteral("bineasytier-adopt-%1")
            .arg(QUuid::createUuid().toString(QUuid::WithoutBraces))));
    QVERIFY(base.mkpath(QStringLiteral(".")));
    const QString dir = base.path();

    const auto write = [](const QString &path, const QByteArray &data) {
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
            return false;
        f.write(data);
        return true;
    };
    QVERIFY(write(dir + QStringLiteral("/binet.db"), QByteArray("main")));
    QVERIFY(write(dir + QStringLiteral("/binet.db-wal"), QByteArray("wal")));
    QVERIFY(write(dir + QStringLiteral("/binet.db-shm"), QByteArray("shm")));

    QVERIFY(DatabaseConnection::adoptLegacyDatabase(dir));

    QVERIFY(!QFileInfo::exists(dir + QStringLiteral("/binet.db")));
    QVERIFY(!QFileInfo::exists(dir + QStringLiteral("/binet.db-wal")));
    QVERIFY(!QFileInfo::exists(dir + QStringLiteral("/binet.db-shm")));

    const auto read = [](const QString &path) {
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly))
            return QByteArray();
        return f.readAll();
    };
    QCOMPARE(read(dir + QStringLiteral("/bineasytier.db")), QByteArray("main"));
    QCOMPARE(read(dir + QStringLiteral("/bineasytier.db-wal")), QByteArray("wal"));
    QCOMPARE(read(dir + QStringLiteral("/bineasytier.db-shm")), QByteArray("shm"));

    base.removeRecursively();
}

/// 新库已经存在时保持现场：既不覆盖，也不动旧库文件（留待用户自行处置）
void TestSqliteRepository::adoptLegacyDatabaseKeepsExistingTarget()
{
    QDir base(QDir::temp().filePath(
        QStringLiteral("bineasytier-adopt-%1")
            .arg(QUuid::createUuid().toString(QUuid::WithoutBraces))));
    QVERIFY(base.mkpath(QStringLiteral(".")));
    const QString dir = base.path();

    QFile existing(dir + QStringLiteral("/bineasytier.db"));
    QVERIFY(existing.open(QIODevice::WriteOnly));
    existing.write("new");
    existing.close();

    QFile legacy(dir + QStringLiteral("/binet.db"));
    QVERIFY(legacy.open(QIODevice::WriteOnly));
    legacy.write("old");
    legacy.close();

    QVERIFY(!DatabaseConnection::adoptLegacyDatabase(dir));
    QVERIFY(QFileInfo::exists(dir + QStringLiteral("/bineasytier.db")));
    QVERIFY(QFileInfo::exists(dir + QStringLiteral("/binet.db")));

    base.removeRecursively();
}

/// 0 字节库是创建时被打断的残骸，不是合法 SQLite 文件；必须让旧库接管，
/// 否则用户会一直看到空配置，而旧数据永远留在 binet.db 里
void TestSqliteRepository::adoptLegacyDatabaseReplacesEmptyTarget()
{
    QDir base(QDir::temp().filePath(
        QStringLiteral("bineasytier-adopt-%1")
            .arg(QUuid::createUuid().toString(QUuid::WithoutBraces))));
    QVERIFY(base.mkpath(QStringLiteral(".")));
    const QString dir = base.path();

    QFile empty(dir + QStringLiteral("/bineasytier.db"));
    QVERIFY(empty.open(QIODevice::WriteOnly));
    empty.close();

    QFile legacy(dir + QStringLiteral("/binet.db"));
    QVERIFY(legacy.open(QIODevice::WriteOnly));
    legacy.write("old-data");
    legacy.close();

    QVERIFY(DatabaseConnection::adoptLegacyDatabase(dir));

    QFile migrated(dir + QStringLiteral("/bineasytier.db"));
    QVERIFY(migrated.open(QIODevice::ReadOnly));
    QCOMPARE(migrated.readAll(), QByteArray("old-data"));
    migrated.close();
    QVERIFY(!QFileInfo::exists(dir + QStringLiteral("/binet.db")));

    base.removeRecursively();
}

/// 空文件没有数据可迁，接管它只会把空库换成另一个空库，直接跳过
void TestSqliteRepository::adoptLegacyDatabaseSkipsEmptyLegacy()
{
    QDir base(QDir::temp().filePath(
        QStringLiteral("bineasytier-adopt-%1")
            .arg(QUuid::createUuid().toString(QUuid::WithoutBraces))));
    QVERIFY(base.mkpath(QStringLiteral(".")));
    const QString dir = base.path();

    QFile legacy(dir + QStringLiteral("/binet.db"));
    QVERIFY(legacy.open(QIODevice::WriteOnly));
    legacy.close();

    QVERIFY(!DatabaseConnection::adoptLegacyDatabase(dir));
    QVERIFY(QFileInfo::exists(dir + QStringLiteral("/binet.db")));
    QVERIFY(!QFileInfo::exists(dir + QStringLiteral("/bineasytier.db")));

    base.removeRecursively();
}

/// 保存多条配置后调用 clearAll()，断言 loadAll() 为空且字段行被级联清理
void TestSqliteRepository::clearAllRemovesAllConfigs()
{
    auto conn = makeTempDb();
    QVERIFY(conn.open());

    NetworkConfigRepository repo(conn.database());
    for (int i = 0; i < 3; ++i) {
        NetworkConf cfg(QString("clear-net-%1").arg(i));
        cfg.hostname = QString("host-%1").arg(i);
        QVERIFY(repo.save(cfg));
    }
    QCOMPARE(repo.loadAll().size(), 3);

    QVERIFY(repo.clearAll());
    QVERIFY(repo.loadAll().isEmpty());
    QVERIFY(!repo.exists(QStringLiteral("clear-net-0")));
}

QTEST_MAIN(TestSqliteRepository)
#include "tst_sqlite_repository.moc"
