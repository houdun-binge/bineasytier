/**
 * @file DaemonRegisterHelper.h
 * @brief daemon 后端服务的注册与生命周期编排
 *
 * 本类只做「判定该做什么」和「把动作结果归一成枚举」，平台命令由
 * platform::DaemonBackend 的实现单元承担。
 *
 * 判定顺序是固定的：二进制可用 → 服务已注册 → 进程在运行。前一环节不满足时
 * 不再探测后续环节，既省掉无谓的子进程调用，也让日志能明确停在第一个断点。
 */
#pragma once

#include <QString>
#include <QtGlobal>

class DaemonRegisterHelper {
public:
    /// ensureDaemonService() 的最终结果
    enum class EnsureResult {
        AlreadyRunning,               ///< 二进制可用、服务已注册、进程在跑，无需动作
        RegisteredAndStartRequested,  ///< 本次完成了注册并已请求启动
        StartRequested,               ///< 服务已注册，本次仅请求启动
        RegisterFailed,               ///< 注册或启动失败（含用户取消提权）
        StartFailed,                  ///< 仅启动失败（含用户取消提权）
        DaemonBinaryMissing,          ///< 找不到可执行的 daemon
        UnsupportedPlatform,          ///< 当前平台不支持服务化
    };

    /// 当前环境还缺哪一步才能让 daemon 跑起来
    enum class RequiredAction {
        None,                 ///< 一切就绪
        RegisterService,      ///< 需要注册服务（注册动作会顺带启动）
        StartService,         ///< 服务已注册，只需启动
        DaemonBinaryMissing,  ///< 需要先补齐 daemon 可执行文件
        UnsupportedPlatform,  ///< 当前平台不支持服务化
    };

    /// 探测当前环境并给出所需动作，不产生任何副作用
    static RequiredAction requiredAction();
    /// 按 requiredAction() 的结果执行必要动作（可能触发提权弹窗）
    static EnsureResult ensureDaemonService();
    /// 停止并注销服务；未注册时直接返回 false，不触发提权
    static bool uninstallDaemonService();
    /// 服务是否已注册（Linux 看 unit 文件，Windows 问 SCM）
    static bool isServiceRegistered();
    /// daemon 进程/服务是否在运行
    static bool isDaemonProcessRunning();
    /// daemon 可执行文件路径；当前平台不支持时返回空
    static QString daemonBinaryPath();

    /// toggleService() 的归一结果
    struct ToggleResult {
        bool success = false;   ///< 安装/卸载是否成功
        QString failMessage;    ///< 失败时的用户文案，成功为空
    };

    /**
     * @brief 按当前状态切换后端服务：已安装则卸载，未安装则注册并启动。
     *
     * 「操作前的状态决定文案」语义由调用方保证——本函数只按传入的
     * wasInstalled 分流执行并归一结果，不再回头探测状态（探测结果
     * 可能在提权弹窗期间翻转，说了与用户预期相反的话）。
     * 同步阻塞，可能触发提权弹窗。
     */
    static ToggleResult toggleService(bool wasInstalled);

#if defined(Q_OS_LINUX)
    /// 测试专用：覆盖 systemd unit 路径
    static void setSystemdServicePathOverrideForTesting(const QString &path);
    /// 测试专用：覆盖 daemon 可执行文件路径
    static void setDaemonBinaryPathOverrideForTesting(const QString &path);
    /// 测试专用：覆盖「进程是否在运行」的探测结果
    static void setDaemonProcessRunningOverrideForTesting(bool enabled, bool running);
    /// 测试专用：直接渲染 unit 内容，避免为了断言而真的安装服务
    static QString systemdServiceContentForTesting(const QString &daemonPath);
#endif

#if defined(Q_OS_WIN)
    /// 测试专用：覆盖 daemon 可执行文件路径
    static void setDaemonBinaryPathOverrideForTesting(const QString &path);
    /// 测试专用：覆盖「服务是否已注册」的探测结果
    static void setServiceRegisteredOverrideForTesting(bool enabled, bool registered);
    /// 测试专用：覆盖「进程是否在运行」的探测结果
    static void setDaemonProcessRunningOverrideForTesting(bool enabled, bool running);
#endif

private:
    /// 纯静态工具类，禁止实例化
    DaemonRegisterHelper() = delete;
};
