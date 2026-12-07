/** @file StopAllCoordinator.cpp @brief 「停止所有实例」收敛编排实现 */
#include "core/runtime/StopAllCoordinator.h"

#include "core/runtime/VpnController.h"
#include "log/LogBus.h"

namespace bineasytier::runtime {

namespace {

constexpr char kLogTag[] = "StopAllCoordinator";

void logInfo(const QString &message)
{
    bineasytier::log::info(bineasytier::log::Channel::Runtime, message, kLogTag);
}

void logWarning(const QString &message)
{
    bineasytier::log::warning(bineasytier::log::Channel::Runtime, message, kLogTag);
}

} // namespace

StopAllCoordinator::StopAllCoordinator(const ControllerTable &localControllers,
                                       const ControllerTable &externalControllers,
                                       QObject *parent)
    : QObject(parent)
    , m_localControllers(localControllers)
    , m_externalControllers(externalControllers)
    , m_timeoutTimer(new QTimer(this))
{
    m_timeoutTimer->setSingleShot(true);
    m_timeoutTimer->setInterval(kTimeoutMs);
    connect(m_timeoutTimer, &QTimer::timeout, this, [this]() {
        logWarning(QStringLiteral("停止所有实例超时，按失败结束"));
        m_session.abort();
        tryFinish();
    });
}

VpnController *StopAllCoordinator::findController(const QString &instanceName) const
{
    // value() 对缺失键返回 nullptr，正好就是「找不到」的语义
    if (auto *local = m_localControllers.value(instanceName))
        return local;
    return m_externalControllers.value(instanceName);
}

void StopAllCoordinator::begin()
{
    logInfo(QStringLiteral("收到停止所有实例请求"));

    // 收集所有非 Unstarted 的实例：Starting 也要等，否则会漏停
    QStringList pending;
    const auto collect = [&pending](const ControllerTable &controllers) {
        for (auto it = controllers.cbegin(); it != controllers.cend(); ++it) {
            if (it.value()->state() != VpnController::State::Unstarted)
                pending.append(it.key());
        }
    };
    collect(m_localControllers);
    collect(m_externalControllers);

    m_session.begin(pending);

    if (m_session.isEmpty()) {
        logInfo(QStringLiteral("停止所有实例：无运行中的实例"));
        emit finished(true);
        return;
    }

    // 安全超时：daemon 无响应时不能让流程一直挂着
    m_timeoutTimer->start();

    // Running 的立即发停止；Starting 的等它收敛到 Running 后再补发
    for (const QString &name : std::as_const(pending)) {
        auto *ctrl = findController(name);
        if (ctrl && ctrl->state() == VpnController::State::Running) {
            m_session.markStopIssued(name);
            ctrl->stop();
        }
    }
}

void StopAllCoordinator::onStateChanged(const QString &instanceName, VpnController::State state)
{
    if (!m_session.contains(instanceName))
        return;

    if (state == VpnController::State::Unstarted) {
        m_session.markSettled(instanceName);
        tryFinish();
        return;
    }

    // Starting 收敛到 Running：现在才轮到发停止请求
    if (state == VpnController::State::Running && !m_session.stopIssued(instanceName)) {
        m_session.markStopIssued(instanceName);
        if (auto *ctrl = findController(instanceName))
            ctrl->stop();
    }
}

void StopAllCoordinator::onStopFailed(const QString &instanceName)
{
    if (!m_session.contains(instanceName))
        return;

    logWarning(QStringLiteral("停止所有实例：%1 停止失败").arg(instanceName));
    m_session.markFailed(instanceName);
    tryFinish();
}

void StopAllCoordinator::tryFinish()
{
    if (!m_session.isEmpty())
        return;

    m_timeoutTimer->stop();
    const bool success = m_session.finish();
    logInfo(QStringLiteral("停止所有实例完成：success=%1").arg(success));
    emit finished(success);
}

} // namespace bineasytier::runtime
