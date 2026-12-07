/**
 * @file SqliteLogTap.h
 * @brief 把日志总线上的记录落到 SQLite 仓储的消费端。
 *
 * 与上游 RepositoryLogSink 的差异：
 * - 不再继承 QObject。原实现继承 QObject 只为在 connect() 里充当上下文对象，
 *   代价是引入 moc 与对象树语义；这里改为纯 Tap，连接上下文交给持有者。
 * - 保留条数改为原子量，可从任意线程调整。
 * - 写入失败不做任何补偿（日志系统在失败路径上写日志会自激），由仓储自身告警。
 */
#pragma once

#include "log/LogTap.h"

#include <atomic>

class LogRepository;

namespace bineasytier::log {

/** @brief 将记录持久化到 LogRepository，并按上限裁剪旧记录。 */
class SqliteLogTap final : public Tap
{
public:
    explicit SqliteLogTap(LogRepository *repository);

    void onRecord(const Record &record) override;

    int maxEntries() const;
    void setMaxEntries(int maxEntries);

private:
    LogRepository *m_repository = nullptr;
    std::atomic<int> m_maxEntries{100};
};

} // namespace bineasytier::log
