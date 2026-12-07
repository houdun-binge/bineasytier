/**
 * @file TrafficRateTracker.cpp
 * @brief 累计字节到速率的换算实现
 */
#include "core/runtime/TrafficRateTracker.h"

#include <utility>

namespace bineasytier::runtime {

TrafficReading TrafficRateTracker::sample(const QString &instanceName,
                                          qint64 rxTotal,
                                          qint64 txTotal,
                                          qint64 nowMs)
{
    TrafficReading reading;
    reading.rxTotal = rxTotal;
    reading.txTotal = txTotal;

    const auto previous = m_lastSamples.constFind(instanceName);
    if (previous != m_lastSamples.constEnd()) {
        const double intervalSec = (nowMs - previous->timestampMs) / 1000.0;
        if (intervalSec > kMinIntervalSec) {
            // 重连后计数会归零，差值变负时按 0 处理并以本次为新基线
            const qint64 deltaRx = rxTotal - previous->rxBytes;
            const qint64 deltaTx = txTotal - previous->txBytes;
            if (deltaRx > 0)
                reading.rxRate = deltaRx / intervalSec;
            if (deltaTx > 0)
                reading.txRate = deltaTx / intervalSec;
        }
    }

    m_lastSamples.insert(instanceName, {rxTotal, txTotal, nowMs});
    return reading;
}

void TrafficRateTracker::forget(const QString &instanceName)
{
    m_lastSamples.remove(instanceName);
}

void TrafficRateTracker::clear()
{
    m_lastSamples.clear();
}

} // namespace bineasytier::runtime
