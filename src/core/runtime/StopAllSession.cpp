/**
 * @file StopAllSession.cpp
 * @brief stopAll 的收敛追踪实现
 */
#include "core/runtime/StopAllSession.h"

namespace bineasytier::runtime {

void StopAllSession::begin(const QStringList &pending)
{
    m_pending = QSet<QString>(pending.begin(), pending.end());
    m_issued.clear();
    m_failed = false;
}

void StopAllSession::markStopIssued(const QString &instanceName)
{
    m_issued.insert(instanceName);
}

void StopAllSession::markSettled(const QString &instanceName)
{
    m_pending.remove(instanceName);
    m_issued.remove(instanceName);
}

void StopAllSession::markFailed(const QString &instanceName)
{
    m_failed = true;
    markSettled(instanceName);
}

void StopAllSession::abort()
{
    m_pending.clear();
    m_issued.clear();
    m_failed = true;
}

bool StopAllSession::finish()
{
    const bool success = !m_failed;
    // 结束即重置失败标记，供下一轮 begin() 之前的安全检查使用
    m_failed = false;
    return success;
}

} // namespace bineasytier::runtime
