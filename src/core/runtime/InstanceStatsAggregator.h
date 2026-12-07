/**
 * @file InstanceStatsAggregator.h
 * @brief 节点信息列表的统计聚合纯函数
 *
 * 输入是 StatusMonitor 解析出的节点条目（QVariantMap），字段约定见
 * InstanceInfoDecoder。聚合结果供 VpnRuntimeService 发布
 * instanceStatsChanged / instanceTrafficChanged 两个信号。
 */
#pragma once

#include <QtGlobal>

#include <QString>
#include <QVariantList>

namespace bineasytier::runtime {

/** @brief 单实例的概要统计 */
struct InstanceStats {
    QString localIp;       ///< 本机虚拟 IP（无本机节点时为空）
    int nodeCount = 0;     ///< 节点总数
    int fastestLatencyMs = -1; ///< 所有远端节点中的最小延迟（-1 表示无有效数据）
};

/** @brief 单实例的流量合计 */
struct TrafficTotals {
    qint64 rxTotal = 0;
    qint64 txTotal = 0;
};

/// 提取本机虚拟 IP、节点总数与最快远端延迟
InstanceStats aggregateInstanceStats(const QVariantList &nodeInfos);

/// 汇总收发字节量：本机节点的数值已是全部 peer 合计；无本机节点时退化为远端求和
TrafficTotals aggregateTrafficTotals(const QVariantList &nodeInfos);

} // namespace bineasytier::runtime
