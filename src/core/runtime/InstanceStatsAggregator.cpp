/**
 * @file InstanceStatsAggregator.cpp
 * @brief 节点信息列表的统计聚合纯函数实现
 */
#include "core/runtime/InstanceStatsAggregator.h"

// 与 InstanceInfoDecoder 的输出约定一致
namespace {
constexpr char kFieldIsLocalNode[] = "isLocalNode";
constexpr char kFieldVirtualIp[] = "virtualIp";
constexpr char kFieldLatencyMs[] = "latencyMs";
constexpr char kFieldRxBytes[] = "rxBytes";
constexpr char kFieldTxBytes[] = "txBytes";
} // namespace

namespace bineasytier::runtime {

InstanceStats aggregateInstanceStats(const QVariantList &nodeInfos)
{
    InstanceStats stats;
    stats.nodeCount = nodeInfos.size();

    for (const QVariant &entry : nodeInfos) {
        const QVariantMap info = entry.toMap();
        if (info.value(QLatin1String(kFieldIsLocalNode)).toBool()) {
            stats.localIp = info.value(QLatin1String(kFieldVirtualIp)).toString();
            continue;
        }
        const int latencyMs = info.value(QLatin1String(kFieldLatencyMs)).toInt();
        if (latencyMs > 0
            && (stats.fastestLatencyMs < 0 || latencyMs < stats.fastestLatencyMs))
            stats.fastestLatencyMs = latencyMs;
    }
    return stats;
}

TrafficTotals aggregateTrafficTotals(const QVariantList &nodeInfos)
{
    TrafficTotals totals;
    bool localSeen = false;
    for (const QVariant &entry : nodeInfos) {
        const QVariantMap info = entry.toMap();
        if (info.value(QLatin1String(kFieldIsLocalNode)).toBool()) {
            totals.rxTotal = info.value(QLatin1String(kFieldRxBytes)).toLongLong();
            totals.txTotal = info.value(QLatin1String(kFieldTxBytes)).toLongLong();
            localSeen = true;
        } else if (!localSeen) {
            totals.rxTotal += info.value(QLatin1String(kFieldRxBytes)).toLongLong();
            totals.txTotal += info.value(QLatin1String(kFieldTxBytes)).toLongLong();
        }
    }
    return totals;
}

} // namespace bineasytier::runtime
