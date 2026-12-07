/**
 * @file DaemonRegisterHelper.cpp
 * @brief daemon 后端服务的注册与生命周期编排实现
 */
#include "platform/DaemonRegisterHelper.h"

#include "log/LogBus.h"
#include "platform/DaemonBackend.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QStringList>

#include <mutex>
#include <optional>

#if defined(Q_OS_LINUX)
#include "platform/SystemdUnit.h"
#endif

namespace {

constexpr char kLogTag[] = "DaemonRegister";

/// 测试注入的探测结果与路径覆盖。
/// 集中成一个结构而非散落的全局变量，保证读写都在同一把锁内完成，
/// 也避免新增探测项时到处补 if。
struct ProbeOverrides {
    QString artifactPath;           ///< 服务注册产物路径覆盖（仅 Linux 有产物）
    QString binaryPath;             ///< daemon 可执行文件路径覆盖
    std::optional<bool> registered; ///< 服务注册状态覆盖；无值表示走真实探测
    std::optional<bool> running;    ///< 进程运行状态覆盖；无值表示走真实探测
};

std::mutex g_overrideMutex;
ProbeOverrides g_overrides;

ProbeOverrides snapshotOverrides()
{
    const std::lock_guard<std::mutex> lock(g_overrideMutex);
    return g_overrides;
}

template <typename Mutator>
void mutateOverrides(Mutator &&mutator)
{
    const std::lock_guard<std::mutex> lock(g_overrideMutex);
    mutator(g_overrides);
}

/// 一次探测得到的原始事实，后续判定只看这里，不再触发任何副作用
struct Facts {
    QString binaryPath;        ///< daemon 可执行文件路径
    bool binaryUsable = false; ///< 存在、是普通文件、且具备执行权限
    bool registered = false;   ///< 服务是否已注册
    bool running = false;      ///< 进程/服务是否在运行
};

QString resolveBinaryPath(const bineasytier::platform::DaemonBackend &backend)
{
    const ProbeOverrides overrides = snapshotOverrides();
    if (!overrides.binaryPath.isEmpty())
        return overrides.binaryPath;
    return QDir(QCoreApplication::applicationDirPath()).filePath(backend.binaryFileName());
}

/// 采集当前环境事实；遇到第一个不满足的环节就停下，避免无意义的子进程调用
Facts collectFacts(const bineasytier::platform::DaemonBackend &backend)
{
    Facts facts;
    const ProbeOverrides overrides = snapshotOverrides();

    facts.binaryPath = resolveBinaryPath(backend);
    const QFileInfo binaryInfo(facts.binaryPath);
    facts.binaryUsable = binaryInfo.exists() && binaryInfo.isFile() && binaryInfo.isExecutable();
    if (!facts.binaryUsable) {
        bineasytier::log::warning(bineasytier::log::Channel::Daemon,
                            QStringLiteral("daemon 不可用：exists=%1 isFile=%2 executable=%3 path=%4")
                                .arg(binaryInfo.exists())
                                .arg(binaryInfo.isFile())
                                .arg(binaryInfo.isExecutable())
                                .arg(facts.binaryPath),
                            kLogTag);
        return facts;
    }

    const QString artifactPath = overrides.artifactPath.isEmpty() ? backend.registryArtifactPath()
                                                                  : overrides.artifactPath;
    facts.registered = overrides.registered.value_or(backend.isRegistered(artifactPath));
    if (!facts.registered)
        return facts;

    facts.running = overrides.running.value_or(backend.isProcessRunning());
    return facts;
}

DaemonRegisterHelper::RequiredAction decide(const Facts &facts)
{
    using RequiredAction = DaemonRegisterHelper::RequiredAction;

    if (!facts.binaryUsable)
        return RequiredAction::DaemonBinaryMissing;
    if (!facts.registered)
        return RequiredAction::RegisterService;
    if (!facts.running)
        return RequiredAction::StartService;
    return RequiredAction::None;
}

/// 把判定结果翻译成一句可读的结论，日志里一眼能看出停在哪一步
QString describe(const Facts &facts)
{
    QStringList steps;
    steps << (facts.binaryUsable ? QStringLiteral("daemon 可执行") : QStringLiteral("daemon 缺失"));
    if (facts.binaryUsable)
        steps << (facts.registered ? QStringLiteral("服务已注册") : QStringLiteral("服务未注册"));
    if (facts.binaryUsable && facts.registered)
        steps << (facts.running ? QStringLiteral("进程运行中") : QStringLiteral("进程未运行"));
    return steps.join(QStringLiteral("，"));
}

} // namespace

DaemonRegisterHelper::RequiredAction DaemonRegisterHelper::requiredAction()
{
    const auto backend = bineasytier::platform::createDaemonBackend();
    if (!backend) {
        bineasytier::log::info(bineasytier::log::Channel::Daemon,
                         QStringLiteral("检测结果：当前平台不支持服务化后端"),
                         kLogTag);
        return RequiredAction::UnsupportedPlatform;
    }

    const Facts facts = collectFacts(*backend);
    const RequiredAction action = decide(facts);
    bineasytier::log::info(bineasytier::log::Channel::Daemon,
                     QStringLiteral("检测结果：%1").arg(describe(facts)),
                     kLogTag);
    return action;
}

DaemonRegisterHelper::EnsureResult DaemonRegisterHelper::ensureDaemonService()
{
    const auto backend = bineasytier::platform::createDaemonBackend();
    if (!backend)
        return EnsureResult::UnsupportedPlatform;

    const Facts facts = collectFacts(*backend);
    const QString kind = backend->serviceKind();

    switch (decide(facts)) {
    case RequiredAction::None:
        return EnsureResult::AlreadyRunning;

    case RequiredAction::DaemonBinaryMissing:
        bineasytier::log::warning(bineasytier::log::Channel::Daemon,
                            QStringLiteral("bineasytier-daemon 不存在或不可执行：%1").arg(facts.binaryPath),
                            kLogTag);
        return EnsureResult::DaemonBinaryMissing;

    case RequiredAction::RegisterService:
        if (!backend->installAndStart(facts.binaryPath)) {
            bineasytier::log::warning(bineasytier::log::Channel::Daemon,
                                QStringLiteral("注册并启动 bineasytier-daemon %1失败").arg(kind),
                                kLogTag);
            return EnsureResult::RegisterFailed;
        }
        bineasytier::log::info(bineasytier::log::Channel::Daemon,
                         QStringLiteral("已请求注册并启动 bineasytier-daemon %1").arg(kind),
                         kLogTag);
        return EnsureResult::RegisteredAndStartRequested;

    case RequiredAction::StartService:
        if (!backend->start(facts.binaryPath)) {
            bineasytier::log::warning(bineasytier::log::Channel::Daemon,
                                QStringLiteral("启动 bineasytier-daemon %1失败").arg(kind),
                                kLogTag);
            return EnsureResult::StartFailed;
        }
        bineasytier::log::info(bineasytier::log::Channel::Daemon,
                         QStringLiteral("已请求启动 bineasytier-daemon %1").arg(kind),
                         kLogTag);
        return EnsureResult::StartRequested;

    case RequiredAction::UnsupportedPlatform:
        break;
    }
    return EnsureResult::UnsupportedPlatform;
}

DaemonRegisterHelper::ToggleResult DaemonRegisterHelper::toggleService(bool wasInstalled)
{
    ToggleResult result;
    if (wasInstalled) {
        result.success = uninstallDaemonService();
        if (!result.success)
            result.failMessage =
                QStringLiteral("停止并卸载后端服务失败，请检查管理员权限后重试");
        return result;
    }

    const EnsureResult ensure = ensureDaemonService();
    result.success = (ensure == EnsureResult::AlreadyRunning
                      || ensure == EnsureResult::RegisteredAndStartRequested
                      || ensure == EnsureResult::StartRequested);
    if (!result.success)
        result.failMessage = QStringLiteral("安装或启动后端服务失败，请检查管理员权限后重试");
    return result;
}

bool DaemonRegisterHelper::uninstallDaemonService()
{
    const auto backend = bineasytier::platform::createDaemonBackend();
    if (!backend) {
        bineasytier::log::info(bineasytier::log::Channel::Daemon,
                         QStringLiteral("当前平台不支持卸载后端服务"),
                         kLogTag);
        return false;
    }

    if (!isServiceRegistered()) {
        bineasytier::log::warning(bineasytier::log::Channel::Daemon,
                            QStringLiteral("卸载忽略：后端服务尚未注册"),
                            kLogTag);
        return false;
    }

    const QString kind = backend->serviceKind();
    if (!backend->stopAndUninstall(daemonBinaryPath())) {
        bineasytier::log::warning(bineasytier::log::Channel::Daemon,
                            QStringLiteral("停止并卸载 bineasytier-daemon %1失败").arg(kind),
                            kLogTag);
        return false;
    }

    bineasytier::log::info(bineasytier::log::Channel::Daemon,
                     QStringLiteral("已请求停止并卸载 bineasytier-daemon %1").arg(kind),
                     kLogTag);
    return true;
}

bool DaemonRegisterHelper::isServiceRegistered()
{
    const auto backend = bineasytier::platform::createDaemonBackend();
    if (!backend)
        return false;

    const ProbeOverrides overrides = snapshotOverrides();
    if (overrides.registered.has_value())
        return *overrides.registered;

    const QString artifactPath = overrides.artifactPath.isEmpty() ? backend->registryArtifactPath()
                                                                  : overrides.artifactPath;
    return backend->isRegistered(artifactPath);
}

bool DaemonRegisterHelper::isDaemonProcessRunning()
{
    const auto backend = bineasytier::platform::createDaemonBackend();
    if (!backend)
        return false;

    const ProbeOverrides overrides = snapshotOverrides();
    if (overrides.running.has_value())
        return *overrides.running;
    return backend->isProcessRunning();
}

QString DaemonRegisterHelper::daemonBinaryPath()
{
    const auto backend = bineasytier::platform::createDaemonBackend();
    if (!backend)
        return QString();
    return resolveBinaryPath(*backend);
}

#if defined(Q_OS_LINUX)
void DaemonRegisterHelper::setSystemdServicePathOverrideForTesting(const QString &path)
{
    bineasytier::platform::setSystemdUnitPathForTesting(path);
    mutateOverrides([&path](ProbeOverrides &overrides) { overrides.artifactPath = path; });
}

void DaemonRegisterHelper::setDaemonBinaryPathOverrideForTesting(const QString &path)
{
    mutateOverrides([&path](ProbeOverrides &overrides) { overrides.binaryPath = path; });
}

void DaemonRegisterHelper::setDaemonProcessRunningOverrideForTesting(bool enabled, bool running)
{
    mutateOverrides([enabled, running](ProbeOverrides &overrides) {
        overrides.running = enabled ? std::optional<bool>(running) : std::nullopt;
    });
}

QString DaemonRegisterHelper::systemdServiceContentForTesting(const QString &daemonPath)
{
    return bineasytier::platform::renderSystemdUnit(daemonPath);
}
#endif

#if defined(Q_OS_WIN)
void DaemonRegisterHelper::setDaemonBinaryPathOverrideForTesting(const QString &path)
{
    mutateOverrides([&path](ProbeOverrides &overrides) { overrides.binaryPath = path; });
}

void DaemonRegisterHelper::setServiceRegisteredOverrideForTesting(bool enabled, bool registered)
{
    mutateOverrides([enabled, registered](ProbeOverrides &overrides) {
        overrides.registered = enabled ? std::optional<bool>(registered) : std::nullopt;
    });
}

void DaemonRegisterHelper::setDaemonProcessRunningOverrideForTesting(bool enabled, bool running)
{
    mutateOverrides([enabled, running](ProbeOverrides &overrides) {
        overrides.running = enabled ? std::optional<bool>(running) : std::nullopt;
    });
}
#endif
