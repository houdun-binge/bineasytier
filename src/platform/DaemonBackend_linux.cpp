/**
 * @file DaemonBackend_linux.cpp
 * @brief Linux daemon 后端：systemd unit + pkexec 提权
 *
 * 服务文件固定落在 /etc/systemd/system/bineasytier-daemon.service，安装/卸载需要
 * root 权限，统一通过 pkexec 提权（失败即视为用户取消或策略拒绝）。
 */
#include "platform/DaemonBackend.h"

#include "log/LogBus.h"
#include "platform/ProcessRunner.h"
#include "platform/SystemdUnit.h"

#include <QDir>
#include <QFile>
#include <QTemporaryFile>
#include <QTextStream>

namespace bineasytier::platform {
namespace {

constexpr char kLogTag[] = "DaemonRegister";
constexpr char kUnitName[] = "bineasytier-daemon.service";
constexpr char kDaemonName[] = "bineasytier-daemon";

/// 提权操作要等用户输密码并等 systemctl 完成，给足余量
constexpr int kElevatedTimeoutMs = 120000;
/// 状态查询必须快，卡住就按「未就绪」处理
constexpr int kQueryTimeoutMs = 5000;

/// 测试注入的 unit 路径；为空表示走 /etc/systemd/system
QString g_unitPathOverride;

QString unitPath()
{
    if (!g_unitPathOverride.isEmpty())
        return g_unitPathOverride;
    return QStringLiteral("/etc/systemd/system/") + QLatin1String(kUnitName);
}

/// 单引号包裹并转义内部单引号，保证传给 sh -c 的参数不被拆词
QString shellQuote(QString value)
{
    value.replace(QLatin1Char('\''), QStringLiteral("'\\''"));
    return QStringLiteral("'%1'").arg(value);
}

/// 运行需要 root 的命令；pkexec 返回非 0 表示用户取消或鉴权失败
bool runElevated(const QStringList &arguments)
{
    const ProcessOutcome outcome = runProcess(QStringLiteral("pkexec"), arguments, kElevatedTimeoutMs);
    if (outcome.ok())
        return true;

    if (!outcome.started) {
        bineasytier::log::warning(bineasytier::log::Channel::Daemon,
                            QStringLiteral("无法启动 pkexec，请确认 polkit 已安装并可用"),
                            kLogTag);
        return false;
    }

    bineasytier::log::warning(bineasytier::log::Channel::Daemon,
                        QStringLiteral("提权命令失败：exitCode=%1 timedOut=%2 output=%3")
                            .arg(outcome.exitCode)
                            .arg(outcome.timedOut)
                            .arg(outcome.output.trimmed()),
                        kLogTag);
    return false;
}

/// 把 unit 内容写进已打开的临时文件；失败返回 false
bool writeTemporaryUnit(QTemporaryFile &file, const QString &daemonPath)
{
    QTextStream stream(&file);
    stream << renderSystemdUnit(daemonPath);
    stream.flush();
    if (stream.status() != QTextStream::Ok)
        return false;

    file.close();
    return file.error() == QFileDevice::NoError;
}

class SystemdBackend final : public DaemonBackend {
public:
    QString serviceKind() const override { return QStringLiteral("systemd 服务"); }
    QString binaryFileName() const override { return QLatin1String(kDaemonName); }
    QString registryArtifactPath() const override { return unitPath(); }

    bool isRegistered(const QString &artifactPath) const override
    {
        return QFile::exists(artifactPath);
    }

    bool isProcessRunning() const override
    {
        const ProcessOutcome outcome =
            runProcess(QStringLiteral("pidof"), {QLatin1String(kDaemonName)}, kQueryTimeoutMs);
        return outcome.ok();
    }

    bool installAndStart(const QString &binaryPath) override
    {
        // 临时文件必须活到 install 执行完，故生命周期覆盖整个函数体
        QTemporaryFile unitFile(QDir::tempPath() + QStringLiteral("/bineasytier-daemon-XXXXXX.service"));
        unitFile.setAutoRemove(true);
        if (!unitFile.open() || !writeTemporaryUnit(unitFile, binaryPath)) {
            bineasytier::log::warning(bineasytier::log::Channel::Daemon,
                                QStringLiteral("生成 bineasytier-daemon systemd unit 临时文件失败"),
                                kLogTag);
            return false;
        }

        // 先完成文件安装与 daemon-reload，enable/start 才认得到新 unit
        const QString command =
            QStringLiteral("install -m 0644 %1 %2 && systemctl daemon-reload "
                           "&& systemctl enable %3 && systemctl start %3")
                .arg(shellQuote(unitFile.fileName()),
                     shellQuote(unitPath()),
                     shellQuote(QLatin1String(kUnitName)));

        return runElevated({QStringLiteral("sh"), QStringLiteral("-c"), command});
    }

    bool start(const QString &binaryPath) override
    {
        Q_UNUSED(binaryPath)
        return runElevated({QStringLiteral("systemctl"),
                            QStringLiteral("start"),
                            QLatin1String(kUnitName)});
    }

    bool stopAndUninstall(const QString &binaryPath) override
    {
        Q_UNUSED(binaryPath)
        // 停止/禁用失败不阻断后续步骤：服务可能已停止或本就未启用，
        // 最终以 rm 与 daemon-reload 的结果为准。
        const QString command =
            QStringLiteral("systemctl stop %1 2>/dev/null; "
                           "systemctl disable %1 2>/dev/null; "
                           "rm -f %2; systemctl daemon-reload")
                .arg(shellQuote(QLatin1String(kUnitName)),
                     shellQuote(unitPath()));

        return runElevated({QStringLiteral("sh"), QStringLiteral("-c"), command});
    }
};

} // namespace

void setSystemdUnitPathForTesting(const QString &path)
{
    g_unitPathOverride = path;
}

std::unique_ptr<DaemonBackend> createDaemonBackend()
{
    return std::make_unique<SystemdBackend>();
}

} // namespace bineasytier::platform
