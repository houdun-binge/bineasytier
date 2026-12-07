/**
 * @file StopAllCoordinator.h
 * @brief 「停止所有实例」的收敛编排：收集 → 下发 → 追踪 → 超时兜底
 *
 * 基于引用注入的两张 controller 表工作（本地表优先、外部表兜底）：
 * - begin() 收集所有非 Unstarted 实例，Running 立即下发停止并启动安全超时；
 * - Starting 的实例等它收敛到 Running 后再补发（时序判断在 StopAllSession）；
 * - 全部收敛 / 任一失败 / 超时后以 finished(success) 收尾并停表。
 */
#pragma once

#include "core/runtime/DaemonInstanceReconciler.h"
#include "core/runtime/StopAllSession.h"

#include <QObject>
#include <QTimer>

class VpnController;

namespace bineasytier::runtime {

class StopAllCoordinator : public QObject {
    Q_OBJECT

public:
    explicit StopAllCoordinator(const ControllerTable &localControllers,
                                const ControllerTable &externalControllers,
                                QObject *parent = nullptr);

    /// 开启一轮停止：无待停实例时直接 finished(true)
    void begin();

public slots:
    /// 某实例状态变化（来自 VpnController::stateChanged）
    void onStateChanged(const QString &instanceName, VpnController::State state);
    /// 某实例停止失败（来自 VpnController::stopFailed）
    void onStopFailed(const QString &instanceName);

signals:
    /// 本轮结束：全部收敛为 true，失败或超时为 false
    void finished(bool success);

private:
    /// 本地表优先、外部表兜底
    VpnController *findController(const QString &instanceName) const;
    /// 全部收敛或放弃后停表并收尾
    void tryFinish();

    const ControllerTable &m_localControllers;
    const ControllerTable &m_externalControllers;

    StopAllSession m_session;
    QTimer *m_timeoutTimer;

    static constexpr int kTimeoutMs = 30000;
};

} // namespace bineasytier::runtime
