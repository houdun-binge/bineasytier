/**
 * @file DaemonServiceBootstrapper.h
 * @brief daemon 系统服务的一次性引导器
 *
 * daemon 断开后调用：检测后端二进制与服务注册状态，
 * 需要时经平台弹窗征得用户同意后注册并启动服务。
 * 引导是应用生命周期一次性的，尝试标记由宿主持有。
 */
#pragma once

namespace bineasytier::platform {

/** @brief 引导结果 */
enum class BootstrapOutcome {
    Ready,        ///< 服务在位或已成功注册启动
    QuitRequired, ///< 后端缺失 / 用户拒绝 / 注册失败，宿主应退出应用
};

/** @brief daemon 系统服务引导器（无状态，可独立测试） */
class DaemonServiceBootstrapper {
public:
    /**
     * @brief 确保后端系统服务可用
     * @param attempted 一次性尝试标记；进入即置位，重复调用直接返回 Ready
     * @return QuitRequired 表示宿主应退出应用
     */
    BootstrapOutcome ensureOnce(bool &attempted);
};

} // namespace bineasytier::platform
