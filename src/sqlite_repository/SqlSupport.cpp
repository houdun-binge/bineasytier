/**
 * @file SqlSupport.cpp
 */
#include "SqlSupport.h"

#include "log/LogBus.h"

#include <QSqlError>

namespace bineasytier::sql {

namespace {

void logFailure(const char *tag, const QString &sql, const QSqlError &error)
{
    bineasytier::log::error(bineasytier::log::Channel::Storage,
                      QStringLiteral("%1 失败：%2｜SQL: %3")
                          .arg(QLatin1String(tag), error.text(), sql.simplified()),
                      QStringLiteral("sql"));
}

} // namespace

Transaction::Transaction(QSqlDatabase db, const char *tag)
    : m_db(std::move(db))
    , m_tag(tag)
{
    m_active = m_db.transaction();
    if (!m_active) {
        logFailure(tag, QStringLiteral("BEGIN"), m_db.lastError());
    }
}

Transaction::~Transaction()
{
    if (m_active) {
        // 未提交就离开作用域，说明有路径提前返回
        m_db.rollback();
        m_active = false;
    }
}

bool Transaction::commit()
{
    if (!m_active) {
        return false;
    }
    const bool ok = m_db.commit();
    m_active = false;
    if (!ok) {
        logFailure(m_tag, QStringLiteral("COMMIT"), m_db.lastError());
        m_db.rollback();
    }
    return ok;
}

void Transaction::rollback()
{
    if (!m_active) {
        return;
    }
    m_db.rollback();
    m_active = false;
}

Statement::Statement(QSqlDatabase db, const QString &sql, const char *tag)
    : m_query(std::move(db))
    , m_sql(sql)
    , m_tag(tag)
{
}

Statement &Statement::bind(const QVariant &value)
{
    m_pending.append(value);
    return *this;
}

bool Statement::exec()
{
    if (!m_prepared) {
        m_prepared = m_query.prepare(m_sql);
        if (!m_prepared) {
            logFailure(m_tag, m_sql, m_query.lastError());
            return false;
        }
    } else if (m_executed) {
        // 复用同一语句前先释放上一次的结果集
        m_query.finish();
    }

    // 按位置重绑，这样同一条语句可以在循环里反复执行
    for (int i = 0; i < m_pending.size(); ++i) {
        m_query.bindValue(i, m_pending.at(i));
    }
    m_pending.clear();

    m_ok = m_query.exec();
    m_executed = true;
    if (!m_ok) {
        logFailure(m_tag, m_sql, m_query.lastError());
    }
    return m_ok;
}

bool exec(QSqlDatabase db, const QString &sql, const char *tag)
{
    QSqlQuery query(std::move(db));
    if (!query.exec(sql)) {
        logFailure(tag, sql, query.lastError());
        return false;
    }
    return true;
}

} // namespace bineasytier::sql
