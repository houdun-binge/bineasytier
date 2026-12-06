/**
 * @file SettingsStore.h
 * @brief 应用设置的 JSON 持久化。
 *
 * 只存少数几个用户偏好；其余状态（自启动、窗口几何等）由系统或界面自己管，
 * 不进这个文件。字段名一旦发布就不能改 —— 老版本读不到新名字会静默回落默认值。
 *
 * 写入使用 QSaveFile：直接 QFile::open(WriteOnly) 会先把原文件截断，
 * 若此时进程被杀或磁盘写满，用户的全部设置就变成半个 JSON 甚至空文件。
 */
#pragma once

#include <QString>

class SettingsStore {
public:
    /** @brief 可持久化的设置项，成员默认值即出厂值。 */
    struct Settings {
        bool autoCheckUpdates = true;
        bool showExitPrompt = true;
        bool hideServerNodes = false;
        int logLevel = 1;                            ///< 0=Info 1=Warning 2=Error 3=关闭
        int maxLogEntries = 100;
        QString themeMode = QStringLiteral("auto");  ///< auto / light / dark
        QString uiMaterial = QStringLiteral("glass"); ///< classic（简洁实底）/ glass（柔光玻璃）/ frost（清透磨砂）
        QString language = QStringLiteral("system"); ///< system / zh_CN / zh_TW / en
    };

    explicit SettingsStore(QString filePath = defaultFilePath());

    /** @brief 读取；文件缺失或损坏时返回出厂值。 */
    Settings load() const;

    /** @brief 读取，缺失字段用 defaults 补齐。 */
    Settings load(const Settings &defaults) const;

    /** @brief 原子写入；磁盘上要么是旧文件，要么是完整的新文件。 */
    bool save(const Settings &settings) const;

    QString filePath() const;

    static QString defaultFilePath();

    /** @brief 把越界或无法识别的取值收回合法范围。 */
    static Settings normalized(Settings settings);

private:
    QString m_filePath;
};
