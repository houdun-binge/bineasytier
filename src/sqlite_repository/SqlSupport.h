/**
 * @file SqlSupport.h
 * @brief 仓储层共用的语句执行与事务守卫。
 *
 * 为什么要这一层：四个仓储原本各自 `m_db.transaction()` + 多处早退
 * `m_db.rollback()`，少写一处就会把连接留在打开的事务里，后续写入
 * 全部挤在同一个事务中直到进程退出。这里把"未提交即回滚"交给析构函数，
 * 早退路径不必再逐个记得收尾。
 */
#pragma once

#include <QSqlDatabase>
#include <QSqlQuery>
#include <QString>
#include <QList>
#include <QVariant>

namespace bineasytier::sql {

/**
 * @brief 事务守卫。
 *
 * 用法：
 *     Transaction tx(db, "NetworkConfig::save");
 *     ...                                // 任意早退都安全
 *     return tx.commit();                // 只有显式 commit 才落盘
 */
class Transaction
{
public:
    Transaction(QSqlDatabase db, const char *tag);
    ~Transaction();

    Transaction(const Transaction &) = delete;
    Transaction &operator=(const Transaction &) = delete;

    /** @brief 提交；失败时自动回滚并返回 false。 */
    bool commit();

    /** @brief 主动回滚；析构时不会重复执行。 */
    void rollback();

    /** @brief 事务是否仍然打开。 */
    bool isActive() const { return m_active; }

private:
    QSqlDatabase m_db;
    const char *m_tag;
    bool m_active = false;
};

/**
 * @brief 预编译语句。
 *
 * 相比裸 QSqlQuery，这里把"prepare 失败"和"exec 失败"都统一成
 * ok() 为 false 并记录一条带 SQL 与标签的日志，仓储代码只判断返回值。
 */
class Statement
{
public:
    Statement(QSqlDatabase db, const QString &sql, const char *tag);

    Statement(const Statement &) = delete;
    Statement &operator=(const Statement &) = delete;

    /**
     * @brief 记录一个位置参数，按调用顺序对应 SQL 中的 ?。
     *
     * 只入队不立即绑定：同一条语句在循环里执行时，每次 exec() 会按位置
     * 重新 bindValue(i, ...)。若用 addBindValue 复用，参数会不断追加，
     * 第二次执行就会因参数个数不匹配而失败。
     */
    Statement &bind(const QVariant &value);

    /** @brief 执行。每次调用前会重置绑定位置，支持同一条语句循环执行。 */
    bool exec();

    /** @brief 是否已经成功执行过至少一次。 */
    bool ok() const { return m_ok; }

    /** @brief 取底层查询以便读取结果集。 */
    QSqlQuery &query() { return m_query; }

private:
    QSqlQuery m_query;
    QString m_sql;
    QList<QVariant> m_pending;
    const char *m_tag;
    bool m_prepared = false;
    bool m_executed = false;
    bool m_ok = false;
};

/** @brief 执行一条不需要结果集的语句（DDL / DELETE 等）。 */
bool exec(QSqlDatabase db, const QString &sql, const char *tag);

} // namespace bineasytier::sql
