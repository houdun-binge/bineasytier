/**
 * @file tst_legacy_brand_migration.cpp
 * @brief 旧品牌客户端数据迁移的单元测试。
 *
 * 覆盖：缺失文件复制、目标已存在不覆盖、WAL 伴随文件、迁移标记幂等、
 * 旧目录不存在时静默跳过。旧品牌名在测试里同样分片拼接，避免仓库出现连续字面量。
 */
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTest>

#include "core/settings/LegacyBrandDataMigrator.h"
#include "sqlite_repository/DatabaseConnection.h"

class TestLegacyBrandMigration : public QObject {
    Q_OBJECT

private slots:
    void copiesMissingFiles();
    void doesNotOverwriteExistingData();
    void copiesWalCompanion();
    void replacesOrphanTargetWal();
    void doesNotAttachLegacyWalToExistingDb();
    void skipsDbWhenNewerBrandDbPending();
    void adoptLegacyRunsBeforeLegacyDirMigration();
    void markerMakesMigrationIdempotent();
    void missingLegacyDirIsNoop();

private:
    static QString legacyDbName();
    static void writeFile(const QString &path, const QByteArray &content);
    static QByteArray readFile(const QString &path);
};

QString TestLegacyBrandMigration::legacyDbName()
{
    return QStringLiteral("qt") + QStringLiteral("easy") + QStringLiteral("tier")
           + QStringLiteral(".db");
}

void TestLegacyBrandMigration::writeFile(const QString &path, const QByteArray &content)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(content);
    f.close();
}

QByteArray TestLegacyBrandMigration::readFile(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        return {};
    }
    return f.readAll();
}

void TestLegacyBrandMigration::copiesMissingFiles()
{
    QTemporaryDir legacy;
    QTemporaryDir target;
    QVERIFY(legacy.isValid() && target.isValid());

    writeFile(QDir(legacy.path()).filePath(legacyDbName()), "legacy-db");
    writeFile(QDir(legacy.path()).filePath(QStringLiteral("settings3.json")), "{\"k\":1}");

    const auto result = bineasytier::settings::migrateLegacyBrandDataFrom(
        legacy.path(), target.path());

    QVERIFY(result.error.isEmpty());
    QCOMPARE(result.copiedFiles, 2);
    QVERIFY(result.ran);
    QCOMPARE(readFile(QDir(target.path()).filePath(QStringLiteral("bineasytier.db"))),
             QByteArray("legacy-db"));
    QCOMPARE(readFile(QDir(target.path()).filePath(QStringLiteral("settings3.json"))),
             QByteArray("{\"k\":1}"));
    QVERIFY(QFileInfo::exists(
        QDir(target.path()).filePath(QStringLiteral("legacy-brand-migration.done"))));
}

void TestLegacyBrandMigration::doesNotOverwriteExistingData()
{
    QTemporaryDir legacy;
    QTemporaryDir target;
    QVERIFY(legacy.isValid() && target.isValid());

    writeFile(QDir(legacy.path()).filePath(legacyDbName()), "legacy-db");
    writeFile(QDir(target.path()).filePath(QStringLiteral("bineasytier.db")), "new-db");

    const auto result = bineasytier::settings::migrateLegacyBrandDataFrom(
        legacy.path(), target.path());

    QVERIFY(result.error.isEmpty());
    QCOMPARE(result.copiedFiles, 0);
    QCOMPARE(readFile(QDir(target.path()).filePath(QStringLiteral("bineasytier.db"))),
             QByteArray("new-db"));
}

void TestLegacyBrandMigration::copiesWalCompanion()
{
    QTemporaryDir legacy;
    QTemporaryDir target;
    QVERIFY(legacy.isValid() && target.isValid());

    writeFile(QDir(legacy.path()).filePath(legacyDbName()), "db");
    writeFile(QDir(legacy.path()).filePath(legacyDbName() + QStringLiteral("-wal")), "wal");

    const auto result = bineasytier::settings::migrateLegacyBrandDataFrom(
        legacy.path(), target.path());

    QCOMPARE(result.copiedFiles, 2);
    QCOMPARE(readFile(QDir(target.path()).filePath(QStringLiteral("bineasytier.db-wal"))),
             QByteArray("wal"));
}

void TestLegacyBrandMigration::replacesOrphanTargetWal()
{
    QTemporaryDir legacy;
    QTemporaryDir target;
    QVERIFY(legacy.isValid() && target.isValid());

    writeFile(QDir(legacy.path()).filePath(legacyDbName()), "legacy-db");
    writeFile(QDir(legacy.path()).filePath(legacyDbName() + QStringLiteral("-wal")), "legacy-wal");
    writeFile(QDir(target.path()).filePath(QStringLiteral("bineasytier.db-wal")), "stale-wal");

    const auto result = bineasytier::settings::migrateLegacyBrandDataFrom(
        legacy.path(), target.path());

    QVERIFY(result.error.isEmpty());
    QCOMPARE(result.copiedFiles, 2);
    QCOMPARE(readFile(QDir(target.path()).filePath(QStringLiteral("bineasytier.db-wal"))),
             QByteArray("legacy-wal"));
}

void TestLegacyBrandMigration::doesNotAttachLegacyWalToExistingDb()
{
    QTemporaryDir legacy;
    QTemporaryDir target;
    QVERIFY(legacy.isValid() && target.isValid());

    writeFile(QDir(legacy.path()).filePath(legacyDbName()), "legacy-db");
    writeFile(QDir(legacy.path()).filePath(legacyDbName() + QStringLiteral("-wal")), "legacy-wal");
    writeFile(QDir(target.path()).filePath(QStringLiteral("bineasytier.db")), "new-db");

    const auto result = bineasytier::settings::migrateLegacyBrandDataFrom(
        legacy.path(), target.path());

    QVERIFY(result.error.isEmpty());
    QCOMPARE(result.copiedFiles, 0);
    QCOMPARE(readFile(QDir(target.path()).filePath(QStringLiteral("bineasytier.db"))),
             QByteArray("new-db"));
    QVERIFY(!QFileInfo::exists(
        QDir(target.path()).filePath(QStringLiteral("bineasytier.db-wal"))));
}

/// 目标目录里存在上一代品牌的 binet.db 时，不能被更老的目录数据抢先占位：
/// 该文件随后会被 DatabaseConnection 原地接管成 bineasytier.db
void TestLegacyBrandMigration::skipsDbWhenNewerBrandDbPending()
{
    QTemporaryDir legacy;
    QTemporaryDir target;
    QVERIFY(legacy.isValid() && target.isValid());

    writeFile(QDir(legacy.path()).filePath(legacyDbName()), "legacy-db");
    writeFile(QDir(legacy.path()).filePath(legacyDbName() + QStringLiteral("-wal")), "legacy-wal");
    writeFile(QDir(target.path()).filePath(QStringLiteral("binet.db")), "newer-db");

    const auto result = bineasytier::settings::migrateLegacyBrandDataFrom(
        legacy.path(), target.path());

    QVERIFY(result.error.isEmpty());
    QCOMPARE(result.copiedFiles, 0);
    QVERIFY(!QFileInfo::exists(QDir(target.path()).filePath(QStringLiteral("bineasytier.db"))));
    QVERIFY(!QFileInfo::exists(QDir(target.path()).filePath(QStringLiteral("bineasytier.db-wal"))));
    QCOMPARE(readFile(QDir(target.path()).filePath(QStringLiteral("binet.db"))),
             QByteArray("newer-db"));
}

/// 复刻 main() 的启动顺序：先 adoptLegacyDatabase() 把上一代品牌的 binet.db
/// 接管成 bineasytier.db，再按目录补缺。顺序反了就会让更老的数据占住新库名。
void TestLegacyBrandMigration::adoptLegacyRunsBeforeLegacyDirMigration()
{
    QTemporaryDir base;
    QVERIFY(base.isValid());
    const QString configDir = QDir(base.path()).filePath(QStringLiteral("config"));
    const QString legacyDir = QDir(base.path()).filePath(QStringLiteral("legacy"));
    QVERIFY(QDir().mkpath(configDir));
    QVERIFY(QDir().mkpath(legacyDir));

    writeFile(QDir(configDir).filePath(QStringLiteral("binet.db")), "newer-brand");
    writeFile(QDir(legacyDir).filePath(legacyDbName()), "older-brand");

    QVERIFY(DatabaseConnection::adoptLegacyDatabase(configDir));
    bineasytier::settings::migrateLegacyBrandDataFrom(legacyDir, configDir);

    QCOMPARE(readFile(QDir(configDir).filePath(QStringLiteral("bineasytier.db"))),
             QByteArray("newer-brand"));
}

void TestLegacyBrandMigration::markerMakesMigrationIdempotent()
{
    QTemporaryDir legacy;
    QTemporaryDir target;
    QVERIFY(legacy.isValid() && target.isValid());

    writeFile(QDir(legacy.path()).filePath(legacyDbName()), "db");
    const auto first = bineasytier::settings::migrateLegacyBrandDataFrom(
        legacy.path(), target.path());
    QCOMPARE(first.copiedFiles, 1);

    // 迁移后再往旧目录放设置文件：标记已存在，不应再复制
    writeFile(QDir(legacy.path()).filePath(QStringLiteral("settings3.json")), "{}");
    const auto second = bineasytier::settings::migrateLegacyBrandDataFrom(
        legacy.path(), target.path());
    QCOMPARE(second.copiedFiles, 0);
    QVERIFY(!second.ran);
    QVERIFY(!QFileInfo::exists(
        QDir(target.path()).filePath(QStringLiteral("settings3.json"))));
}

void TestLegacyBrandMigration::missingLegacyDirIsNoop()
{
    QTemporaryDir target;
    QVERIFY(target.isValid());
    const auto result = bineasytier::settings::migrateLegacyBrandDataFrom(
        QDir(target.path()).filePath(QStringLiteral("does-not-exist")), target.path());
    QVERIFY(!result.ran);
    QCOMPARE(result.copiedFiles, 0);
    QVERIFY(result.error.isEmpty());
}

QTEST_MAIN(TestLegacyBrandMigration)
#include "tst_legacy_brand_migration.moc"