/**
 * @file LogRepository.h
 * @brief 应用日志的持久化（app_logs 表）。
 *
 * 与其他仓储的区别：日志是高频写入、低频读取的数据，因此插入路径
 * 尽量轻（只有真的超限才裁剪），读取一律带 limit 并走时间戳索引。
 *
 * 插入与清空都会发信号，日志页据此刷新而不必轮询。
 */
#pragma once

#include "sqlite_repository/LogEntry.h"

#include <QList>
#include <QObject>
#include <QSqlDatabase>

class LogRepository : public QObject {
    Q_OBJECT
public:
    explicit LogRepository(QSqlDatabase db, QObject *parent = nullptr);

    /**
     * @brief 追加一条日志。
     * @param maxEntries 保留上限；<=0 表示不裁剪
     *
     * 裁剪只在计数超过上限时触发，不会每次都跑 DELETE。
     */
    bool insertLog(LogLevel level, const QString &message, const QString &context, int maxEntries);

    /**
     * @brief 批量追加日志：单事务提交，裁剪与 logInserted 各只执行一次。
     *
     * 高频日志由 SqliteLogTap 聚批后走本接口，把每条一次的 WAL 提交
     * 摊平成每批一次；条目内容与逐条 insertLog 完全一致。
     */
    bool insertLogs(const QList<LogEntry> &entries, int maxEntries);

    bool clearAll();

    int count() const;

    /** @brief 只保留最新的 maxEntries 条。 */
    bool trimToMax(int maxEntries);

    /** @brief 取最近 limit 条，按时间倒序（最新在前）。 */
    QList<LogEntry> loadRecent(int limit) const;

signals:
    void logInserted();
    void logsCleared();

private:
    QSqlDatabase m_db;
};
