/**
 * @file AutoStartBackend_linux.cpp
 * @brief Linux 开机自启动后端：XDG Autostart 条目
 *
 * 条目落在 ~/.config/autostart/<应用名>.desktop，符合 XDG Autostart 规范，
 * GNOME / KDE / XFCE 等桌面环境会在登录时自动扫描该目录。
 */
#include "platform/AutoStartBackend.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QStandardPaths>

#include <optional>

namespace bineasytier::platform {
namespace {

constexpr char kEntryFileName[] = "BinEasyTier.desktop";
constexpr char kAutostartFlag[] = "--autostart";

/// 测试注入的条目路径；为空表示走默认的 ~/.config/autostart
QString g_entryPathOverride;

/// 默认条目路径：QStandardPaths::ConfigLocation 在 Linux 上即 ~/.config
QString defaultEntryPath()
{
    const QString configDir = QStandardPaths::writableLocation(QStandardPaths::ConfigLocation);
    return QDir(configDir).filePath(QStringLiteral("autostart/") + QLatin1String(kEntryFileName));
}

QString entryPath()
{
    return g_entryPathOverride.isEmpty() ? defaultEntryPath() : g_entryPathOverride;
}

/// 按 XDG 规范渲染条目内容；Exec 值不加引号（桌面环境按空白切分）
QString renderEntry(const QString &executablePath)
{
    return QStringLiteral(
               "[Desktop Entry]\n"
               "Type=Application\n"
               "Name=BinEasyTier\n"
               "Exec=%1 %2\n"
               "Comment=Start BinEasyTier at login\n"
               "X-GNOME-Autostart-enabled=true\n")
        .arg(executablePath, QLatin1String(kAutostartFlag));
}

/// 写入条目；QSaveFile 保证要么完整落盘要么保持原样，避免半截文件
std::optional<QString> writeEntry(const QString &path)
{
    const QDir parentDir = QFileInfo(path).absoluteDir();
    if (!parentDir.exists() && !QDir().mkpath(parentDir.absolutePath()))
        return QStringLiteral("无法创建自启动目录：%1").arg(parentDir.absolutePath());

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
        return QStringLiteral("无法写入自启动条目：%1").arg(file.errorString());

    file.write(renderEntry(QCoreApplication::applicationFilePath()).toUtf8());

    if (!file.commit())
        return QStringLiteral("提交自启动条目失败：%1").arg(file.errorString());

    // 部分桌面环境（如 GNOME）要求 .desktop 具备可执行权限才会加载
    QFile::setPermissions(path,
                          QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    return std::nullopt;
}

class XdgAutostartBackend final : public AutoStartBackend {
public:
    QString artifactKind() const override { return QStringLiteral("XDG Autostart 条目"); }
    QString artifactLocation() const override { return entryPath(); }

    bool isEnabled() const override { return QFile::exists(entryPath()); }

    AutoStartOutcome apply(bool enabled) override
    {
        const QString path = entryPath();

        if (enabled) {
            if (const auto failure = writeEntry(path)) {
                AutoStartOutcome outcome;
                outcome.detail = *failure;
                return outcome; // ok 保持 false
            }
            return AutoStartOutcome{true, QString()};
        }

        // 取消自启动：条目不存在视为已达成目标，保持幂等
        if (!QFile::exists(path))
            return AutoStartOutcome{true, QString()};

        if (!QFile::remove(path)) {
            AutoStartOutcome outcome;
            outcome.detail = QStringLiteral("无法删除自启动条目：%1").arg(path);
            return outcome;
        }
        return AutoStartOutcome{true, QString()};
    }
};

} // namespace

void setAutostartEntryPathForTesting(const QString &path)
{
    g_entryPathOverride = path;
}

std::unique_ptr<AutoStartBackend> createAutoStartBackend()
{
    return std::make_unique<XdgAutostartBackend>();
}

} // namespace bineasytier::platform
