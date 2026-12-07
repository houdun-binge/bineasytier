/**
 * @file RunningStatusCache.h
 * @brief 单个网络实例的运行状态缓存
 *
 * 节点信息每次心跳整体刷新，事件日志则是增量追加：daemon 每次都把近期事件
 * 全量推来，重复条目必须按时间戳过滤掉，否则日志会成倍膨胀。合并规则与
 * 条数上限集中在这里，VpnController 不必再关心。
 */
#pragma once

#include <QString>
#include <QVariantList>
#include <QVariantMap>

namespace bineasytier::runtime {

/** @brief 节点信息 + 事件日志的运行期缓存 */
class RunningStatusCache {
public:
    /// 日志条数上限，超出后丢弃最旧的
    static constexpr int kMaxLogEntries = 200;

    void setNodes(QVariantList nodes);

    /**
     * @brief 合并一批新到达的事件日志
     *
     * 首轮直接接管；后续只追加时间戳严格晚于现有末尾的条目。
     */
    void mergeLogs(const QVariantList &logs);

    /// 在顶部插入一条本地生成的日志（如启动时的 TOML 快照）
    void prependLog(QVariantMap entry);

    void clear();

    const QVariantList &nodes() const { return m_nodes; }
    const QVariantList &logs() const { return m_logs; }
    bool isEmpty() const { return m_nodes.isEmpty() && m_logs.isEmpty(); }

private:
    /// 从尾部保留最新的 kMaxLogEntries 条
    void trim();

    QVariantList m_nodes;
    QVariantList m_logs;
};

/// 取日志条目的原始时间戳；缺失时退回格式化时间戳，便于稳定比较
QString logEntryTimestamp(const QVariant &entry);

} // namespace bineasytier::runtime
