/**
 * @file SqliteLogTap.cpp
 */
#include "SqliteLogTap.h"

#include "sqlite_repository/LogRepository.h"

namespace bineasytier::log {

SqliteLogTap::SqliteLogTap(LogRepository *repository)
    : m_repository(repository)
{
}

void SqliteLogTap::onRecord(const Record &record)
{
    if (!m_repository) {
        return;
    }
    // 仓储接口沿用「级别 + 正文 + 来源」三元组；来源优先取细粒度 tag，
    // 没有 tag 时退化为通道名，保证日志页仍能看出子系统来源。
    const QString origin = record.tag.isEmpty() ? channelName(record.channel) : record.tag;
    m_repository->insertLog(record.severity, record.text, origin, m_maxEntries.load(std::memory_order_relaxed));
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
