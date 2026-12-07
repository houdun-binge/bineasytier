/**
 * @file DaemonInstanceReconciler.h
 * @brief daemon 心跳实例清单与本地/外部 controller 两张表的对账器
 *
 * 职责：输入 daemon 返回的实例名集合，输出三张表的状态对齐动作：
 * - 本地 controller 纠偏（daemon 在跑 → Running；daemon 消失 → reset）
 * - 外部 controller 清理（daemon 不再返回、或被本地配置接管）
 * - 新外部实例的收养（由宿主通过钩子回调完成实际创建）
 *
 * 本类不持有 QObject 生命周期，全部通过钩子回调与宿主交互，
 * 因此可以脱离信号槽独立测试。
 */
#pragma once

#include "core/runtime/VpnController.h"

#include <QHash>
#include <QJsonArray>
#include <QSet>
#include <QString>
#include <QStringList>

#include <functional>

namespace bineasytier::runtime {

/** @brief controller 表：本地配置与 daemon 外部实例各一张，操作方式完全相同 */
using ControllerTable = QHash<QString, VpnController *>;

/**
 * @brief 对账过程中需要宿主执行的动作集合
 *
 * - ensureExternal：为 daemon 新出现的外部实例创建 controller（返回值可为 nullptr）
 * - dropExternal：移除并销毁指定外部 controller（宿主负责同步流量基线）
 * - onExternalsChanged：外部实例集合发生增删后通知
 */
struct ReconcileHooks {
    std::function<VpnController *(const QString &)> ensureExternal;
    std::function<void(const QString &)> dropExternal;
    std::function<void(const QStringList &)> onExternalsChanged;
};

/** @brief daemon 实例清单对账器（无状态，可重复调用） */
class DaemonInstanceReconciler {
public:
    /// 心跳响应 instances 数组中的实例名集合（空 key 跳过）
    static QSet<QString> instanceNamesOf(const QJsonArray &instances);

    DaemonInstanceReconciler(const ControllerTable &localControllers,
                             const ControllerTable &externalControllers,
                             ReconcileHooks hooks);

    /**
     * @brief 用 daemon 事实对齐两张表
     *
     * 顺序固定：先纠偏本地状态，再清理失效外部项，最后收养新外部实例。
     */
    void reconcile(const QSet<QString> &daemonInstances);

private:
    /// 本地 controller 与 daemon 事实对齐
    void alignLocalStates(const QSet<QString> &daemonInstances);
    /// 移除已消失或已被本地接管的外部 controller
    void pruneVanishedExternals(const QSet<QString> &daemonInstances);
    /// 为 daemon 中新出现的外部实例请求宿主创建 controller
    void adoptNewExternals(const QSet<QString> &daemonInstances);

    const ControllerTable &m_local;
    const ControllerTable &m_external;
    ReconcileHooks m_hooks;
};

} // namespace bineasytier::runtime
