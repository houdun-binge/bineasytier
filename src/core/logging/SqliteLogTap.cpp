/**
 * @file SqliteLogTap.cpp
 */
#include "SqliteLogTap.h"

#include "sqlite_repository/LogRepository.h"

#include <QDateTime>
#include <QThread>

namespace bineasytier::log {

namespace {
/// 满 32 条立即冲刷：单批事务的 WAL 提交开销已经摊薄，再大会拖长退出前尾延迟
constexpr int kFlushBatch = 32;
/// 低频日志的兜底冲刷间隔
constexpr int kFlushIntervalMs = 200;
} // namespace

SqliteLogTap::SqliteLogTap(LogRepository *repository, QObject *parent)
    : QObject(parent)
    , m_repository(repository)
{
    m_flushTimer = new QTimer(this);
    m_flushTimer->setSingleShot(true);
    connect(m_flushTimer, &QTimer::timeout, this, &SqliteLogTap::flush);
}

SqliteLogTap::~SqliteLogTap()
{
    if (m_flushTimer) {
        m_flushTimer->stop();
    }
    flush();
}

void SqliteLogTap::onRecord(const Record &record)
{
    if (!m_repository) {
        return;
    }
    // 仓储接口沿用「级别 + 正文 + 来源」三元组；来源优先取细粒度 tag，
    // 没有 tag 时退化为通道名，保证日志页仍能看出子系统来源。
    LogEntry entry;
    entry.timestamp = QDateTime::currentMSecsSinceEpoch();
    entry.level = static_cast<LogLevel>(record.severity);
    entry.context = record.tag.isEmpty() ? channelName(record.channel) : record.tag;
    entry.message = record.text;

    bool flushNow = false;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_pending.append(entry);
        flushNow = m_pending.size() >= kFlushBatch;
    }

    if (flushNow) {
        // 直接排队冲刷；同一线程（通常主线程发布）时也走队列，
        // 统一序列化，避免与兜底定时器竞争同一连接
        QMetaObject::invokeMethod(this, &SqliteLogTap::flush, Qt::QueuedConnection);
        return;
    }

    // 兜底延迟冲刷：每个间隔窗口只调度一次，避免高频日志刷爆事件队列
    if (!m_delayScheduled.exchange(true)) {
        QMetaObject::invokeMethod(
            this,
            [this]() {
                m_delayScheduled.store(false);
                if (!m_flushTimer->isActive()) {
                    m_flushTimer->start(kFlushIntervalMs);
                }
            },
            Qt::QueuedConnection);
    }
}

void SqliteLogTap::flush()
{
    // 允许析构路径在所属线程同步调用；防御性重排队异步调用
    if (QThread::currentThread() != thread()) {
        QMetaObject::invokeMethod(this, &SqliteLogTap::flush, Qt::QueuedConnection);
        return;
    }

    QList<LogEntry> batch;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        batch = std::move(m_pending);
        m_pending.clear();
    }
    if (batch.isEmpty()) {
        return;
    }
    m_repository->insertLogs(batch, m_maxEntries.load(std::memory_order_relaxed));
}

int SqliteLogTap::maxEntries() const
{
    return m_maxEntries.load(std::memory_order_relaxed);
}

void SqliteLogTap::setMaxEntries(int maxEntries)
{
    m_maxEntries.store(maxEntries, std::memory_order_relaxed);
}

} // namespace bineasytier::log
