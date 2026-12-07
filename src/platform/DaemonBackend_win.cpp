/**
 * @file DaemonBackend_win.cpp
 * @brief Windows daemon 后端：SCM 服务 + UAC 提权
 *
 * 服务注册与启停都由 bineasytier-daemon.exe 自身的开关完成（--install/--start/
 * --stop/--uninstall），本后端只负责以管理员身份把它们拉起来并等结果。
 */
#include "platform/DaemonBackend.h"

#include "log/LogBus.h"
#include "platform/ProcessRunner.h"

#include <QDir>

#include <qt_windows.h>
#include <shellapi.h>

#include <string>

// windows.h 的 StartService 宏会污染同名方法，先解除宏定义再使用
#ifdef StartService
#undef StartService
#endif

namespace bineasytier::platform {
namespace {

constexpr char kLogTag[] = "DaemonRegister";
/// SCM 中注册的服务名，必须与 bineasytier-daemon 注册时使用的名字一致
constexpr char kServiceName[] = "bineasytier-daemon.sock";
constexpr char kDaemonFileName[] = "bineasytier-daemon.exe";

/// UAC 弹窗需要用户确认，超时给足
constexpr int kElevatedTimeoutMs = 120000;
constexpr int kQueryTimeoutMs = 5000;

/// 以管理员身份运行并等待退出；用户取消 UAC 时返回 false
bool runElevated(const QString &program, const QString &parameters)
{
    SHELLEXECUTEINFOW info = {};
    info.cbSize = sizeof(info);
    info.fMask = SEE_MASK_NOCLOSEPROCESS;
    info.lpVerb = L"runas";
    info.nShow = SW_SHOWNORMAL;

    // wide 字符串必须在 ShellExecuteExW 调用期间保持有效，故先落到局部变量
    const std::wstring programWide = QDir::toNativeSeparators(program).toStdWString();
    const std::wstring parametersWide = parameters.toStdWString();
    info.lpFile = programWide.c_str();
    info.lpParameters = parametersWide.c_str();

    if (!ShellExecuteExW(&info)) {
        bineasytier::log::warning(bineasytier::log::Channel::Daemon,
                            QStringLiteral("提权启动失败（可能被用户取消 UAC）：%1").arg(program),
                            kLogTag);
        return false;
    }

    // 少数情况下系统不返回进程句柄，此时无从得知结果，按成功处理以保持旧行为
    if (!info.hProcess)
        return true;

    bool ok = false;
    if (WaitForSingleObject(info.hProcess, static_cast<DWORD>(kElevatedTimeoutMs)) != WAIT_OBJECT_0) {
        bineasytier::log::warning(bineasytier::log::Channel::Daemon,
                            QStringLiteral("提权进程等待超时：%1").arg(program),
                            kLogTag);
    } else {
        DWORD exitCode = 1;
        ok = GetExitCodeProcess(info.hProcess, &exitCode) && exitCode == 0;
        if (!ok)
            bineasytier::log::warning(bineasytier::log::Channel::Daemon,
                                QStringLiteral("提权进程退出码非 0：%1 %2").arg(program, parameters),
                                kLogTag);
    }

    CloseHandle(info.hProcess);
    return ok;
}

/// 查询服务状态；输出包含 RUNNING 表示服务已启动
bool queryServiceState(QString *output)
{
    const ProcessOutcome outcome =
        runProcess(QStringLiteral("sc"),
                   {QStringLiteral("query"), QLatin1String(kServiceName)},
                   kQueryTimeoutMs);
    if (output)
        *output = outcome.output;
    return outcome.ok();
}

class WindowsServiceBackend final : public DaemonBackend {
public:
    QString serviceKind() const override { return QStringLiteral("Windows 服务"); }
    QString binaryFileName() const override { return QLatin1String(kDaemonFileName); }
    /// 服务注册在 SCM 数据库中，没有文件产物可供检查
    QString registryArtifactPath() const override { return QString(); }

    bool isRegistered(const QString &artifactPath) const override
    {
        Q_UNUSED(artifactPath)
        return queryServiceState(nullptr);
    }

    bool isProcessRunning() const override
    {
        QString output;
        if (!queryServiceState(&output))
            return false;
        return output.contains(QStringLiteral("RUNNING"), Qt::CaseInsensitive);
    }

    bool installAndStart(const QString &binaryPath) override
    {
        return runElevated(binaryPath, QStringLiteral("--install"))
            && runElevated(binaryPath, QStringLiteral("--start"));
    }

    bool start(const QString &binaryPath) override
    {
        return runElevated(binaryPath, QStringLiteral("--start"));
    }

    bool stopAndUninstall(const QString &binaryPath) override
    {
        // 两个动作各自需要一次提权，stop 失败时不再尝试 uninstall
        return runElevated(binaryPath, QStringLiteral("--stop"))
            && runElevated(binaryPath, QStringLiteral("--uninstall"));
    }
};

} // namespace

std::unique_ptr<DaemonBackend> createDaemonBackend()
{
    return std::make_unique<WindowsServiceBackend>();
}

} // namespace bineasytier::platform
