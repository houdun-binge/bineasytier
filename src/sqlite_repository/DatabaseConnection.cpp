/**
 * @file DatabaseConnection.cpp
 *
 * 表结构以"声明式脚本 + 版本号"维护：
 * - 所有语句都是 IF NOT EXISTS，因此对已有库是幂等的；
 * - 整体包在一个事务里，失败即整体回滚；
 * - 成功后把 SQLite 的 user_version 写成当前版本，供诊断时确认库是否已就绪。
 *
 * 之所以不搞逐版本增量迁移：本应用的 schema 只有五张表，且没有需要
 * 数据搬迁的变更。等到真的要做加列/改列时，再在 migrations() 里按
 * user_version 分档追加，接口不用变。
 */
#include "DatabaseConnection.h"

#include "SqlSupport.h"
#include "log/LogBus.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QUuid>

namespace {

constexpr int kSchemaVersion = 1;

/** @brief 建表与索引脚本，顺序无依赖但保持"先表后索引"的可读性。 */
QStringList schemaScripts()
{
    return {
        // 配置元数据：一行一个配置
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS network_configs ("
            "  instance_name TEXT PRIMARY KEY,"
            "  display_name  TEXT NOT NULL,"
            "  created_at    INTEGER NOT NULL,"
            "  updated_at    INTEGER NOT NULL,"
            "  favorite      INTEGER NOT NULL DEFAULT 0,"
            "  temporary     INTEGER NOT NULL DEFAULT 0"
            ")"),
        // 配置字段明细：一行一个字段，便于只改一个字段而不重写整行
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS network_config_fields ("
            "  instance_name TEXT NOT NULL,"
            "  field_name    TEXT NOT NULL,"
            "  field_json    TEXT NOT NULL,"
            "  updated_at    INTEGER NOT NULL,"
            "  PRIMARY KEY (instance_name, field_name),"
            "  FOREIGN KEY (instance_name) REFERENCES network_configs(instance_name)"
            "    ON DELETE CASCADE"
            ")"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS idx_ncf_instance_name "
                       "ON network_config_fields(instance_name)"),
        // 收藏节点
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS favorite_nodes ("
            "  id         INTEGER PRIMARY KEY AUTOINCREMENT,"
            "  name       TEXT NOT NULL,"
            "  uri        TEXT NOT NULL UNIQUE,"
            "  public_key TEXT,"
            "  created_at INTEGER NOT NULL"
            ")"),
        // 运行时缓存（daemon 上报的快照）
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS runtime_instances ("
            "  instance_name TEXT PRIMARY KEY,"
            "  is_running    INTEGER,"
            "  info_json     TEXT,"
            "  updated_at    INTEGER"
            ")"),
        // 应用日志
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS app_logs ("
            "  id        INTEGER PRIMARY KEY AUTOINCREMENT,"
            "  timestamp INTEGER NOT NULL,"
            "  level     INTEGER NOT NULL,"
            "  context   TEXT,"
            "  message   TEXT NOT NULL"
            ")"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS idx_app_logs_timestamp "
                       "ON app_logs(timestamp DESC, id DESC)"),
    };
}

} // namespace

DatabaseConnection::DatabaseConnection(const QString &dbPath)
    : m_dbPath(dbPath)
    , m_connectionName(QUuid::createUuid().toString(QUuid::WithoutBraces))
{
}

DatabaseConnection::~DatabaseConnection()
{
    // 连接必须在 removeDatabase 之前关闭，否则 Qt 会警告仍有查询持有它
    {
        QSqlDatabase db = QSqlDatabase::database(m_connectionName, /*open=*/false);
        if (db.isOpen()) {
            db.close();
        }
    }
    if (QSqlDatabase::contains(m_connectionName)) {
        QSqlDatabase::removeDatabase(m_connectionName);
    }
}

QString DatabaseConnection::defaultDatabasePath()
{
    const QString configDir = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    adoptLegacyDatabase(configDir);
    return configDir + QStringLiteral("/bineasytier.db");
}

bool DatabaseConnection::adoptLegacyDatabase(const QString &configDir)
{
    if (configDir.isEmpty())
        return false;

    const QFileInfo dirInfo(configDir);
    if (!dirInfo.isDir() && !QDir().mkpath(configDir)) {
        return false;
    }

    const QString target = QDir(configDir).filePath(QStringLiteral("bineasytier.db"));
    const QString legacy = QDir(configDir).filePath(QStringLiteral("binet.db"));
    // 0 字节的 bineasytier.db 不是合法 SQLite 库（多半是上次创建时进程被杀/磁盘满），
    // 若把它当成「目标已存在」就会永久挡住旧库接管，用户从此看到空配置。
    if (QFileInfo::exists(target) && QFileInfo(target).size() == 0) {
        QFile::remove(target);
        QFile::remove(target + QStringLiteral("-wal"));
        QFile::remove(target + QStringLiteral("-shm"));
    }
    if (QFileInfo::exists(target) || !QFileInfo::exists(legacy)
        || QFileInfo(legacy).size() == 0) {
        return false;
    }

    // 先搬附属文件、最后搬主库：中途失败时整体回滚，下次启动还能整组重试。
    const QStringList suffixes = { QStringLiteral("-wal"), QStringLiteral("-shm"), QString() };
    QList<QPair<QString, QString>> moved;
    for (const QString &suffix : suffixes) {
        const QString from = legacy + suffix;
        if (!QFileInfo::exists(from)) {
            continue;
        }
        const QString to = target + suffix;
        if (!QFile::rename(from, to)) {
            for (auto it = moved.crbegin(); it != moved.crend(); ++it) {
                QFile::rename(it->second, it->first);
            }
            bineasytier::log::warning(bineasytier::log::Channel::Storage,
                                      QStringLiteral("旧数据库迁移失败：%1 无法重命名为 %2")
                                          .arg(from, to),
                                      QStringLiteral("Database"));
            return false;
        }
        moved.append(qMakePair(from, to));
    }

    bineasytier::log::info(
        bineasytier::log::Channel::Storage,
        QStringLiteral("已将旧数据库 %1 迁移为 %2（含 WAL/SHM）").arg(legacy, target),
        QStringLiteral("Database"));
    return true;
}

int DatabaseConnection::schemaVersion()
{
    return kSchemaVersion;
}

bool DatabaseConnection::open()
{
    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    db.setDatabaseName(m_dbPath);
    if (!db.open()) {
        bineasytier::log::error(bineasytier::log::Channel::Storage,
                          QStringLiteral("数据库打开失败：%1（路径 %2）")
                              .arg(db.lastError().text(), m_dbPath),
                          QStringLiteral("Database"));
        return false;
    }

    // 并发写等待：后台线程或双实例同时写时，最多等 5 秒再返回 SQLITE_BUSY，
    // 避免瞬时锁冲突被当成硬失败。非致命项，失败只记录警告。
    QSqlQuery pragma(db);
    if (!pragma.exec(QStringLiteral("PRAGMA busy_timeout=5000"))) {
        bineasytier::log::warning(bineasytier::log::Channel::Storage,
                            QStringLiteral("busy_timeout 设置失败，并发写将立即返回 SQLITE_BUSY：%1")
                                .arg(pragma.lastError().text()),
                            QStringLiteral("Database"));
    }

    // WAL 让读不阻塞写。这一条不能在事务里执行，所以放在迁移之前单独跑。
    if (!pragma.exec(QStringLiteral("PRAGMA journal_mode=WAL"))) {
        // 不是致命错误：某些只读挂载或网络盘会拒绝切换日志模式，仍可继续
        bineasytier::log::warning(bineasytier::log::Channel::Storage,
                            QStringLiteral("WAL 模式启用失败，继续使用默认日志模式：%1")
                                .arg(pragma.lastError().text()),
                            QStringLiteral("Database"));
    }
    if (!pragma.exec(QStringLiteral("PRAGMA foreign_keys=ON"))) {
        bineasytier::log::error(bineasytier::log::Channel::Storage,
                          QStringLiteral("外键约束启用失败，级联删除将不会生效：%1")
                              .arg(pragma.lastError().text()),
                          QStringLiteral("Database"));
        return false;
    }
    return runMigrations();
}

QSqlDatabase DatabaseConnection::database() const
{
    return QSqlDatabase::database(m_connectionName);
}

bool DatabaseConnection::runMigrations()
{
    QSqlDatabase db = database();

    bineasytier::sql::Transaction transaction(db, "DatabaseConnection::runMigrations");
    if (!transaction.isActive()) {
        return false;
    }

    for (const QString &sql : schemaScripts()) {
        if (!bineasytier::sql::exec(db, sql, "DatabaseConnection::migrate")) {
            // 事务守卫会在析构时回滚，这里直接返回即可
            return false;
        }
    }

    if (!transaction.commit()) {
        return false;
    }

    // 版本号写在表结构就绪之后，作为"这个库可以被当前版本使用"的标记
    QSqlQuery version(db);
    if (!version.exec(QStringLiteral("PRAGMA user_version = %1").arg(kSchemaVersion))) {
        bineasytier::log::warning(bineasytier::log::Channel::Storage,
                            QStringLiteral("写入 schema 版本失败：%1").arg(version.lastError().text()),
                            QStringLiteral("Database"));
    }
    return true;
}
