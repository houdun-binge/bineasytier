/**
 * @file StopAllSession.h
 * @brief stopAll 的收敛追踪
 *
 * 「停止所有实例」不是一次 RPC，而是要等每个实例的状态机收敛到 Unstarted。
 * 其中还有点时序问题：处于 Starting 的实例必须先等它变成 Running 才能发停止
 * 请求。把这些判断从服务类里抽出来，收敛逻辑就能被单独推敲。
 */
#pragma once

#include <QSet>
#include <QString>
#include <QStringList>

namespace bineasytier::runtime {

/** @brief 一轮 stopAll 的收敛状态 */
class StopAllSession {
public:
    /// 用待停止实例集合开启一轮追踪
    void begin(const QStringList &pending);

    bool isEmpty() const { return m_pending.isEmpty(); }
    bool contains(const QString &instanceName) const { return m_pending.contains(instanceName); }
    /// 是否已向其发过停止请求
    bool stopIssued(const QString &instanceName) const { return m_issued.contains(instanceName); }
    /// 是否已记录过失败
    bool hasFailed() const { return m_failed; }

    /// 记录已发停止请求
    void markStopIssued(const QString &instanceName);
    /// 实例已收敛到 Unstarted
    void markSettled(const QString &instanceName);
    /// 实例停止失败，无法继续等待
    void markFailed(const QString &instanceName);
    /// 超时：放弃剩下的实例并按失败结束
    void abort();

    /// 结束本轮并返回整体是否成功
    bool finish();

private:
    QSet<QString> m_pending; ///< 仍在等待收敛的实例
    QSet<QString> m_issued;  ///< 已发过停止请求的实例
    bool m_failed = false;
};

} // namespace bineasytier::runtime
