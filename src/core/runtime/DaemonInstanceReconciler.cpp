/**
 * @file DaemonInstanceReconciler.cpp
 * @brief daemon 实例清单对账器实现
 */
#include "core/runtime/DaemonInstanceReconciler.h"

#include "log/LogBus.h"

#include <QJsonValue>

namespace {

constexpr char kLogTag[] = "InstanceReconciler";

void logInfo(const QString &message)
{
    bineasytier::log::info(bineasytier::log::Channel::Runtime, message, kLogTag);
}

void logWarning(const QString &message)
{
    bineasytier::log::warning(bineasytier::log::Channel::Runtime, message, kLogTag);
}

} // namespace

namespace bineasytier::runtime {

namespace {

constexpr char kFieldKey[] = "key";

} // namespace

QSet<QString> DaemonInstanceReconciler::instanceNamesOf(const QJsonArray &instances)
{
    QSet<QString> names;
    names.reserve(instances.size());
    for (const QJsonValue &value : instances) {
        const QString key = value.toObject().value(QLatin1String(kFieldKey)).toString();
        if (!key.isEmpty())
            names.insert(key);
    }
    return names;
}

DaemonInstanceReconciler::DaemonInstanceReconciler(const ControllerTable &localControllers,
                                                   const ControllerTable &externalControllers,
                                                   ReconcileHooks hooks)
    : m_local(localControllers)
    , m_external(externalControllers)
    , m_hooks(std::move(hooks))
{
}

void DaemonInstanceReconciler::reconcile(const QSet<QString> &daemonInstances)
{
    alignLocalStates(daemonInstances);
    pruneVanishedExternals(daemonInstances);
    adoptNewExternals(daemonInstances);
}

void DaemonInstanceReconciler::alignLocalStates(const QSet<QString> &daemonInstances)
{
    for (auto it = m_local.begin(); it != m_local.end(); ++it) {
        VpnController *ctrl = it.value();
        const bool daemonKnows = daemonInstances.contains(it.key());

        if (daemonKnows && ctrl->state() != VpnController::State::Running) {
            // 停止流程进行中不能覆盖，否则冲掉停止回调的状态
            if (ctrl->state() == VpnController::State::Stopping)
                continue;
            logInfo(QStringLiteral("心跳发现 %1 在 daemon 中存在，纠正为 Running").arg(it.key()));
            ctrl->setState(VpnController::State::Running);
        } else if (!daemonKnows && ctrl->state() != VpnController::State::Unstarted) {
            // daemon 侧没有但本地仍认为在跑：多半是 daemon 重启或崩溃
            logWarning(
                QStringLiteral("心跳发现 %1 在 daemon 中已消失，重置为 Unstarted").arg(it.key()));
            ctrl->reset();
        }
    }
}

void DaemonInstanceReconciler::pruneVanishedExternals(const QSet<QString> &daemonInstances)
{
    // 外部项该移除的两种情况：daemon 不再返回，或本地配置接管了同名实例
    QStringList vanished;
    for (const QString &name : m_external.keys()) {
        if (!daemonInstances.contains(name) || m_local.contains(name))
            vanished.append(name);
    }

    for (const QString &name : std::as_const(vanished)) {
        logInfo(m_local.contains(name)
                    ? QStringLiteral("外部实例 %1 已成为本地配置，移除临时 controller").arg(name)
                    : QStringLiteral("外部实例 %1 已从 daemon 消失，移除 controller").arg(name));
        if (m_hooks.dropExternal)
            m_hooks.dropExternal(name);
    }
}

void DaemonInstanceReconciler::adoptNewExternals(const QSet<QString> &daemonInstances)
{
    // 断连期间被重置为 Unstarted 的存量外部实例，按 daemon 事实拉回 Running
    for (auto *ctrl : m_external) {
        if (ctrl->state() == VpnController::State::Unstarted)
            ctrl->setState(VpnController::State::Running);
    }

    // 既不在本地表也不在外部表 = daemon 新出现的外部实例
    bool adopted = false;
    for (const QString &name : daemonInstances) {
        if (m_local.contains(name) || m_external.contains(name))
            continue;

        logInfo(QStringLiteral("心跳发现外部实例 %1，创建临时 controller").arg(name));
        auto *created = m_hooks.ensureExternal ? m_hooks.ensureExternal(name) : nullptr;
        if (created)
            created->setState(VpnController::State::Running);
        adopted = true;
    }

    // 移除路径由 dropExternal 的宿主实现各自通知，这里只补新增
    if (adopted && m_hooks.onExternalsChanged)
        m_hooks.onExternalsChanged(m_external.keys());
}

} // namespace bineasytier::runtime
