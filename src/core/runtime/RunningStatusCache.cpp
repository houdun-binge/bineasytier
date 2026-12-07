/**
 * @file RunningStatusCache.cpp
 * @brief 单个网络实例的运行状态缓存实现
 */
#include "core/runtime/RunningStatusCache.h"

#include <utility>

namespace bineasytier::runtime {
namespace {

constexpr char kFieldRawTimestamp[] = "rawTimestamp";
constexpr char kFieldTimestamp[] = "timestamp";

} // namespace

QString logEntryTimestamp(const QVariant &entry)
{
    const QVariantMap map = entry.toMap();
    const QString raw = map.value(QLatin1String(kFieldRawTimestamp)).toString();
    return raw.isEmpty() ? map.value(QLatin1String(kFieldTimestamp)).toString() : raw;
}

void RunningStatusCache::setNodes(QVariantList nodes)
{
    m_nodes = std::move(nodes);
}

void RunningStatusCache::mergeLogs(const QVariantList &logs)
{
    if (m_logs.isEmpty()) {
        m_logs = logs;
        trim();
        return;
    }

    // 已有历史：只接收比末尾更新的条目，避免 daemon 重复推送造成堆积
    const QString latest = logEntryTimestamp(m_logs.last());
    for (const QVariant &entry : logs) {
        if (logEntryTimestamp(entry) > latest)
            m_logs.append(entry);
    }
    trim();
}

void RunningStatusCache::prependLog(QVariantMap entry)
{
    // 先腾位再插入，保证插入后不超上限且新条目留在顶部
    if (m_logs.size() >= kMaxLogEntries)
        m_logs.removeAt(0);
    m_logs.prepend(entry);
}

void RunningStatusCache::clear()
{
    m_nodes.clear();
    m_logs.clear();
}

void RunningStatusCache::trim()
{
    if (m_logs.size() <= kMaxLogEntries)
        return;
    m_logs = m_logs.mid(m_logs.size() - kMaxLogEntries);
}

} // namespace bineasytier::runtime
