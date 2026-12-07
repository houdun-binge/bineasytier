/** @file LanguageController.cpp @brief LanguageController 实现 */
#include "LanguageController.h"

#include "app/LanguageCatalog.h"
#include "app/TranslatorInstaller.h"
#include "core/viewmodels/SettingsViewModel.h"

#include <QCoreApplication>
#include <QQmlApplicationEngine>

using bineasytier::lang::fallbackOption;
using bineasytier::lang::findOption;
using bineasytier::lang::localeFor;
using bineasytier::lang::optionTable;

LanguageController::LanguageController(QQmlApplicationEngine *engine,
                                       SettingsViewModel *settingsViewModel,
                                       QObject *parent)
    : QObject(parent)
    , m_engine(engine)
    , m_settingsViewModel(settingsViewModel)
    , m_installer(new bineasytier::lang::TranslatorInstaller(this))
{
    // 构造时按持久化的语言安装翻译器（发生在 engine.load 之前，首帧即正确语言）
    adoptSetting(m_settingsViewModel ? m_settingsViewModel->language()
                                     : QStringLiteral("system"));

    // 语言写入唯一路径在 SettingsViewModel，这里监听变化并生效
    if (m_settingsViewModel) {
        connect(m_settingsViewModel, &SettingsViewModel::languageChanged, this, [this]() {
            adoptSetting(m_settingsViewModel->language());
        });
    }
}

QString LanguageController::language() const
{
    return m_setting;
}

QVariantList LanguageController::availableLanguages() const
{
    // label 走 translate()：随当前安装的翻译呈现对应语言名称
    QVariantList options;
    int count = 0;
    const auto *entries = optionTable(count);
    for (int i = 0; i < count; ++i) {
        options.append(QVariantMap{
            {QStringLiteral("value"), QString::fromLatin1(entries[i].value)},
            {QStringLiteral("label"),
             QCoreApplication::translate("LanguageController", entries[i].label)},
        });
    }
    return options;
}

void LanguageController::setLanguage(const QString &value)
{
    if (m_settingsViewModel)
        m_settingsViewModel->setLanguage(value);
}

void LanguageController::adoptSetting(const QString &value)
{
    const bineasytier::lang::LanguageOption *matched = findOption(value);
    const bineasytier::lang::LanguageOption &option = matched ? *matched : fallbackOption();
    const QString setting = QString::fromLatin1(option.value);
    const QString locale = localeFor(option);

    // 设置与 locale 都没变则完全空转（例如外部重复写入同一值）
    if (setting == m_setting && locale == m_appliedLocale)
        return;

    m_installer->apply(locale);
    m_appliedLocale = locale;

    const bool settingChanged = (setting != m_setting);
    m_setting = setting;
    if (settingChanged)
        emit languageChanged();

    // QML 绑定即时重求值；C++ 缓存元数据（formSections 等）监听 retranslated 重建
    if (m_engine)
        m_engine->retranslate();
    emit retranslated();
}
