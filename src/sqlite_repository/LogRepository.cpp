/**
 * @file LogRepository.cpp
 * @brief 应用日志的持久化。
 *
 * 关键改动：原实现每插入一条日志都执行一次 `DELETE ... WHERE id NOT IN
 * (SELECT ...)`。这个语句要扫全表并为每一行执行子查询，日志写入越频繁
 * 越慢，而日志恰恰是最频繁的写操作。现在改为先计数、只有真正超限才裁剪，
 * 且裁剪语句换成 `ORDER BY ... LIMIT -1 OFFSET n`，一次扫描定位要删的行。
 */
#include "LogRepository.h"

#include "SqlSupport.h"
#include "log/LogBus.h"

#include <QDateTime>

LogRepository::LogRepository(QSqlDatabase db, QObject *parent)
    : QObject(parent)
    , m_db(std::move(db))
{
}

bool LogRepository::insertLog(LogLevel level, const QString &message, const QString &context,
                              int maxEntries)
{
    bineasytier::sql::Statement insert(
        m_db,
        QStringLiteral("INSERT INTO app_logs (timestamp, level, context, message) VALUES (?, ?, ?, ?)"),
        "LogRepository::insertLog");
    insert.bind(QDateTime::currentMSecsSinceEpoch())
        .bind(static_cast<int>(level))
        .bind(context)
        .bind(message);
    if (!insert.exec()) {
        return false;
    }

    // 只有真的超限才裁剪：绝大多数插入不需要碰 DELETE
    if (maxEntries > 0 && count() > maxEntries) {
        trimToMax(maxEntries);
    }

    emit logInserted();
    return true;
}

bool LogRepository::insertLogs(const QList<LogEntry> &entries, int maxEntries)
{
    if (entries.isEmpty()) {
        return true;
    }

    // 单事务批量写入：WAL 提交从每条一次摊平到每批一次
    if (!m_db.transaction()) {
        // 事务开启失败（如驱动不支持）则退回逐条写入，行为不劣化于旧路径
        for (const LogEntry &entry : entries) {
            insertLog(entry.level, entry.message, entry.context, 0);
        }
        if (maxEntries > 0 && count() > maxEntries) {
            trimToMax(maxEntries);
        }
        emit logInserted();
        return true;
    }

    bool ok = true;
    {
        bineasytier::sql::Statement insert(
            m_db,
            QStringLiteral("INSERT INTO app_logs (timestamp, level, context, message) VALUES (?, ?, ?, ?)"),
            "LogRepository::insertLogs");
        for (const LogEntry &entry : entries) {
            insert.bind(entry.timestamp)
                .bind(static_cast<int>(entry.level))
                .bind(entry.context)
                .bind(entry.message);
            ok = insert.exec() && ok;
        }
    }

    if (!m_db.commit()) {
        ok = false;
    }
    if (!ok) {
        m_db.rollback();
        return false;
    }

    // 整批只裁剪一次
    if (maxEntries > 0 && count() > maxEntries) {
        trimToMax(maxEntries);
    }

    emit logInserted();
    return true;
}

bool LogRepository::clearAll()
{
    if (!bineasytier::sql::exec(m_db, QStringLiteral("DELETE FROM app_logs"), "LogRepository::clearAll")) {
        return false;
    }
    emit logsCleared();
    return true;
}

int LogRepository::count() const
{
    bineasytier::sql::Statement statement(m_db, QStringLiteral("SELECT COUNT(*) FROM app_logs"),
                                    "LogRepository::count");
    if (!statement.exec() || !statement.query().next()) {
        return 0;
    }
    return statement.query().value(0).toInt();
}

bool LogRepository::trimToMax(int maxEntries)
{
    if (maxEntries <= 0) {
        return true;
    }

    // LIMIT -1 OFFSET n 表示"跳过最新 n 条，其余全部匹配"，
    // SQLite 会按索引顺序扫描，比 NOT IN 子查询快一个量级
    bineasytier::sql::Statement statement(
        m_db,
        QStringLiteral(
            "DELETE FROM app_logs WHERE id IN ("
            "  SELECT id FROM app_logs ORDER BY timestamp DESC, id DESC LIMIT -1 OFFSET ?"
            ")"),
        "LogRepository::trimToMax");
    statement.bind(maxEntries);
    return statement.exec();
}

QList<LogEntry> LogRepository::loadRecent(int limit) const
{
    QList<LogEntry> result;
    if (limit <= 0) {
        return result;
    }

    bineasytier::sql::Statement statement(
        m_db,
        QStringLiteral(
            "SELECT id, timestamp, level, context, message FROM app_logs "
            "ORDER BY timestamp DESC, id DESC LIMIT ?"),
        "LogRepository::loadRecent");
    statement.bind(limit);
    if (!statement.exec()) {
        return result;
    }

    QSqlQuery &query = statement.query();
    result.reserve(limit < 512 ? limit : 512);
    while (query.next()) {
        LogEntry entry;
        entry.id = query.value(0).toLongLong();
        entry.timestamp = query.value(1).toLongLong();
        entry.level = static_cast<LogLevel>(query.value(2).toInt());
        entry.context = query.value(3).toString();
        entry.message = query.value(4).toString();
        result.append(entry);
    }
    return result;
}
