/**
 * @file DaemonBackend.h
 * @brief daemon 后端服务的平台动作接口
 *
 * 把「查状态 / 注册 / 启动 / 卸载」这四类平台动作抽成接口，Linux 走 systemd +
 * pkexec，Windows 走 SCM + UAC，各自独立编译单元。调用方（DaemonRegisterHelper）
 * 只负责判定该做什么，不再关心具体命令。
 *
 * 约定：所有动作返回 bool，失败原因由实现写入日志；本接口不抛异常。
 */
#pragma once

#include <QString>

#include <memory>

namespace bineasytier::platform {

/** @brief daemon 后端服务的平台动作集合 */
class DaemonBackend {
public:
    virtual ~DaemonBackend() = default;

    /// 服务形态描述，用于日志与提示文案，例如「systemd 服务」/「Windows 服务」
    virtual QString serviceKind() const = 0;
    /// daemon 可执行文件名（不含目录）
    virtual QString binaryFileName() const = 0;
    /// 服务注册产物路径；Windows 的服务注册在 SCM 中没有文件产物，返回空
    virtual QString registryArtifactPath() const = 0;

    /// 服务是否已注册；artifactPath 为 registryArtifactPath() 或被测试覆盖后的值
    virtual bool isRegistered(const QString &artifactPath) const = 0;
    /// daemon 进程/服务是否正在运行
    virtual bool isProcessRunning() const = 0;

    /// 注册服务并立即启动
    virtual bool installAndStart(const QString &binaryPath) = 0;
    /// 仅启动已注册的服务
    virtual bool start(const QString &binaryPath) = 0;
    /// 停止并注销服务
    virtual bool stopAndUninstall(const QString &binaryPath) = 0;
};

/**
 * @brief 按目标平台创建 daemon 后端
 * @return 后端实例；当前平台不支持时返回 nullptr
 */
std::unique_ptr<DaemonBackend> createDaemonBackend();

#if defined(Q_OS_LINUX)
/**
 * @brief 测试专用：覆盖 systemd unit 文件路径
 * @param path 为空则恢复 /etc/systemd/system/bineasytier-daemon.service
 */
void setSystemdUnitPathForTesting(const QString &path);
#endif

} // namespace bineasytier::platform
