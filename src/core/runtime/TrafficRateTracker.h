/**
 * @file TrafficRateTracker.h
 * @brief 按心跳间隔把累计收发字节换算成速率
 *
 * daemon 只给累计计数，界面需要「当前速度」。每次心跳取一次差值除以时间间隔
 * 即可，但有两个坑必须处理：首次采样没有基线、重连后计数会归零（差值变负）。
 */
#pragma once

#include <QHash>
#include <QString>

namespace bineasytier::runtime {

/// 一次采样的结果
struct TrafficReading {
    double rxRate = 0; ///< 接收速率（字节/秒）
    double txRate = 0; ///< 发送速率（字节/秒）
    qint64 rxTotal = 0;
    qint64 txTotal = 0;
};

/** @brief 每个实例各自维护一份采样基线 */
class TrafficRateTracker {
public:
    /// 间隔小于该值时视为同一轮，不算速率（否则除出来的数字剧烈抖动）
    static constexpr double kMinIntervalSec = 0.2;

    /**
     * @brief 记录一次采样并给出速率
     * @param instanceName 实例名
     * @param rxTotal 累计接收字节
     * @param txTotal 累计发送字节
     * @param nowMs 采样时刻（毫秒）
     */
    TrafficReading sample(const QString &instanceName, qint64 rxTotal, qint64 txTotal, qint64 nowMs);

    /// 忘记某实例的基线（配置被删除时调用，避免下次同名配置沿用旧差值）
    void forget(const QString &instanceName);
    void clear();

private:
    struct Snapshot {
        qint64 rxBytes = 0;
        qint64 txBytes = 0;
        qint64 timestampMs = 0;
    };

    QHash<QString, Snapshot> m_lastSamples;
};

} // namespace bineasytier::runtime
