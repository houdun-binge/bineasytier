/**
 * @file AutoStartBackend_win.cpp
 * @brief Windows 开机自启动后端：HKCU Run 注册表项
 *
 * 选择 HKCU 而非 HKLM 是有意为之：当前用户范围内的自启动无需管理员权限，
 * 也不会影响同机其他账户。
 */
#include "platform/AutoStartBackend.h"

#include <QCoreApplication>
#include <QDir>
#include <QSettings>

namespace bineasytier::platform {
namespace {

/// 当前用户自启动注册表路径
constexpr char kRunKey[] = "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run";
/// 同时作为注册表值名，卸载/查询都依赖它保持一致
constexpr char kValueName[] = "BinEasyTier";
/// 开机自启动标记参数，应用靠它区分手动启动与系统拉起
constexpr char kAutostartFlag[] = "--autostart";

/// QSettings 是 QObject 派生类，不可拷贝，只能在使用点就地构造
QString runKeyPath()
{
    return QLatin1String(kRunKey);
}

/// 注册表值内容："<exe 路径>" --autostart，路径加引号以容忍空格
QString registeredCommand()
{
    const QString exePath = QDir::toNativeSeparators(QCoreApplication::applicationFilePath());
    return QStringLiteral("\"%1\" %2").arg(exePath, QLatin1String(kAutostartFlag));
}

QString describeStatus(QSettings::Status status)
{
    switch (status) {
    case QSettings::NoError:
        return QString();
    case QSettings::AccessError:
        return QStringLiteral("注册表不可写，可能被安全策略或组策略限制");
    case QSettings::FormatError:
        return QStringLiteral("注册表项格式错误，无法解析 Run 键");
    }
    return QStringLiteral("未知的注册表错误");
}

class WindowsRunKeyBackend final : public AutoStartBackend {
public:
    QString artifactKind() const override { return QStringLiteral("注册表 Run 项"); }
    QString artifactLocation() const override { return QLatin1String(kRunKey); }

    bool isEnabled() const override
    {
        QSettings settings(runKeyPath(), QSettings::NativeFormat);
        return settings.contains(QLatin1String(kValueName));
    }

    AutoStartOutcome apply(bool enabled) override
    {
        QSettings settings(runKeyPath(), QSettings::NativeFormat);
        if (enabled)
            settings.setValue(QLatin1String(kValueName), registeredCommand());
        else
            settings.remove(QLatin1String(kValueName));

        // setValue/remove 只改内存缓存，sync 之后才真正落盘，状态也在 sync 后才有意义
        settings.sync();

        AutoStartOutcome outcome;
        outcome.ok = settings.status() == QSettings::NoError;
        if (!outcome.ok)
            outcome.detail = describeStatus(settings.status());
        return outcome;
    }
};

} // namespace

std::unique_ptr<AutoStartBackend> createAutoStartBackend()
{
    return std::make_unique<WindowsRunKeyBackend>();
}

} // namespace bineasytier::platform
