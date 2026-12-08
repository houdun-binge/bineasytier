/**
 * @file SqliteLogTap.h
 * @brief 把日志总线上的记录聚批后落到 SQLite 仓储的消费端。
 *
 * 线程模型：onRecord 可能来自任意线程（LogBus 语义），这里只做
 * 「加锁入队 + 调度冲刷」两件轻事；真正的 DB 写入一律经
 * QueuedConnection 切回对象所属线程（主线程）执行，
 * 消除旧实现在发布线程直接用 QSqlDatabase 连接的跨线程隐患。
 *
 * 冲刷策略：队列满 kFlushBatch 条立即冲；否则延迟 kFlushIntervalMs
 * 兜底冲一次，保证低频日志也不会长期滞留内存。
 * 进程退出时析构函数同步冲刷，崩溃前最后一批（≤kFlushIntervalMs）
 * 可能丢失——这是批量化换 IO 的已知代价，与崩溃日志自激风险相比可接受。
 *
 * 与上游 RepositoryLogSink 的差异：
 * - 保留条数改为原子量，可从任意线程调整。
 * - 写入失败不做任何补偿（日志系统在失败路径上写日志会自激），由仓储自身告警。
 */
#pragma once

#include "log/LogTap.h"
#include "sqlite_repository/LogEntry.h"

#include <QList>
#include <QObject>
#include <QTimer>

#include <atomic>
#include <mutex>

class LogRepository;

namespace bineasytier::log {

/** @brief 将记录聚批持久化到 LogRepository，并按上限裁剪旧记录。 */
class SqliteLogTap final : public QObject, public Tap
{
    Q_OBJECT
public:
    /** @brief repository 不获得所有权；对象自身应挂到主线程 parent 下。 */
    explicit SqliteLogTap(LogRepository *repository, QObject *parent = nullptr);

    /** @brief 析构时同步冲刷缓冲，保证退出前日志不丢。 */
    ~SqliteLogTap() override;

    void onRecord(const Record &record) override;

    int maxEntries() const;
    void setMaxEntries(int maxEntries);

public slots:
    /** @brief 把缓冲中的一批记录以单事务写入仓储（应在对象所属线程调用）。 */
    void flush();

private:
    LogRepository *m_repository = nullptr;
    std::atomic<int> m_maxEntries{100};
    std::atomic<bool> m_delayScheduled{false};
    std::mutex m_mutex;
    QList<LogEntry> m_pending;
    QTimer *m_flushTimer = nullptr;
};

} // namespace bineasytier::log
