/**
 * @file SettingsStore.cpp
 */
#include "SettingsStore.h"

#include "log/LogBus.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>

#include <utility>

namespace {

constexpr char kAutoCheckUpdates[] = "autoCheckUpdates";
constexpr char kShowExitPrompt[] = "showExitPrompt";
constexpr char kHideServerNodes[] = "hideServerNodes";
constexpr char kLogLevel[] = "logLevel";
constexpr char kMaxLogEntries[] = "maxLogEntries";
constexpr char kThemeMode[] = "themeMode";
constexpr char kUiMaterial[] = "uiMaterial";
constexpr char kLanguage[] = "language";

const QSet<QString> &themeModes()
{
    static const QSet<QString> values = {
        QStringLiteral("auto"), QStringLiteral("light"), QStringLiteral("dark")};
    return values;
}

const QSet<QString> &uiMaterials()
{
    static const QSet<QString> values = {QStringLiteral("classic"), QStringLiteral("glass"),
                                         QStringLiteral("frost")};
    return values;
}

const QSet<QString> &languages()
{
    static const QSet<QString> values = {QStringLiteral("system"), QStringLiteral("zh_CN"),
                                         QStringLiteral("zh_TW"), QStringLiteral("en")};
    return values;
}

} // namespace

SettingsStore::SettingsStore(QString filePath)
    : m_filePath(std::move(filePath))
{
}

SettingsStore::Settings SettingsStore::load() const
{
    return load(Settings());
}

SettingsStore::Settings SettingsStore::load(const Settings &defaults) const
{
    QFile file(m_filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        // 首次运行没有这个文件，属于正常情况
        return defaults;
    }

    QJsonParseError parseError{};
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        // 不能静默吞掉：用户手改坏文件后，得从日志里看到"为什么设置回到了默认"
        bineasytier::log::warning(bineasytier::log::Channel::Settings,
                            QStringLiteral("设置文件无法解析，已回落到默认值：%1（%2）")
                                .arg(parseError.errorString(), m_filePath),
                            QStringLiteral("SettingsStore"));
        return defaults;
    }

    // 逐字段读取，缺失项用 defaults 补齐。
    // 旧版文件里的 autoStart 字段已被废弃：自启动状态以系统为准，
    // 下次保存时会被新 JSON 自然覆盖掉。
    const QJsonObject object = doc.object();
    Settings settings = defaults;
    settings.autoCheckUpdates =
        object.value(QLatin1String(kAutoCheckUpdates)).toBool(settings.autoCheckUpdates);
    settings.showExitPrompt =
        object.value(QLatin1String(kShowExitPrompt)).toBool(settings.showExitPrompt);
    settings.hideServerNodes =
        object.value(QLatin1String(kHideServerNodes)).toBool(settings.hideServerNodes);
    settings.logLevel = object.value(QLatin1String(kLogLevel)).toInt(settings.logLevel);
    settings.maxLogEntries =
        object.value(QLatin1String(kMaxLogEntries)).toInt(settings.maxLogEntries);
    settings.themeMode = object.value(QLatin1String(kThemeMode)).toString(settings.themeMode);
    settings.uiMaterial = object.value(QLatin1String(kUiMaterial)).toString(settings.uiMaterial);
    settings.language = object.value(QLatin1String(kLanguage)).toString(settings.language);

    return normalized(settings);
}

bool SettingsStore::save(const Settings &settings) const
{
    const Settings safe = normalized(settings);

    QJsonObject object;
    object[QLatin1String(kAutoCheckUpdates)] = safe.autoCheckUpdates;
    object[QLatin1String(kShowExitPrompt)] = safe.showExitPrompt;
    object[QLatin1String(kHideServerNodes)] = safe.hideServerNodes;
    object[QLatin1String(kLogLevel)] = safe.logLevel;
    object[QLatin1String(kMaxLogEntries)] = safe.maxLogEntries;
    object[QLatin1String(kThemeMode)] = safe.themeMode;
    object[QLatin1String(kUiMaterial)] = safe.uiMaterial;
    object[QLatin1String(kLanguage)] = safe.language;

    const QFileInfo info(m_filePath);
    if (!info.dir().exists() && !QDir().mkpath(info.path())) {
        bineasytier::log::error(bineasytier::log::Channel::Settings,
                          QStringLiteral("无法创建设置目录：%1").arg(info.path()),
                          QStringLiteral("SettingsStore"));
        return false;
    }

    // QSaveFile 先写临时文件再原子替换，进程在写一半时被杀也不会毁掉旧设置
    QSaveFile file(m_filePath);
    if (!file.open(QIODevice::WriteOnly)) {
        bineasytier::log::error(bineasytier::log::Channel::Settings,
                          QStringLiteral("设置文件不可写：%1").arg(m_filePath),
                          QStringLiteral("SettingsStore"));
        return false;
    }
    file.write(QJsonDocument(object).toJson(QJsonDocument::Compact));
    if (!file.commit()) {
        bineasytier::log::error(bineasytier::log::Channel::Settings,
                          QStringLiteral("设置写入失败：%1").arg(file.errorString()),
                          QStringLiteral("SettingsStore"));
        return false;
    }
    return true;
}

QString SettingsStore::filePath() const
{
    return m_filePath;
}

QString SettingsStore::defaultFilePath()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    return QDir(dir).filePath(QStringLiteral("settings3.json"));
}

SettingsStore::Settings SettingsStore::normalized(Settings settings)
{
    if (settings.logLevel < 0 || settings.logLevel > 3) {
        settings.logLevel = Settings{}.logLevel;
    }

    // 条数上限夹到边界而不是回默认：用户填 5000 的意图是"多留点"，
    // 直接变回 100 会让人以为设置没生效
    if (settings.maxLogEntries < 1) {
        settings.maxLogEntries = 1;
    } else if (settings.maxLogEntries > 1000) {
        settings.maxLogEntries = 1000;
    }

    if (!themeModes().contains(settings.themeMode)) {
        settings.themeMode = QStringLiteral("auto");
    }
    if (!uiMaterials().contains(settings.uiMaterial)) {
        settings.uiMaterial = QStringLiteral("glass");
    }
    if (!languages().contains(settings.language)) {
        settings.language = QStringLiteral("system");
    }
    return settings;
}
