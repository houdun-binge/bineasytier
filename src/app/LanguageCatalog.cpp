/** @file LanguageCatalog.cpp @brief 语言选项目录实现 */
#include "LanguageCatalog.h"

#include <QLocale>

namespace bineasytier::lang {

namespace {

constexpr LanguageOption kOptions[] = {
    {"system", QT_TRANSLATE_NOOP("LanguageController", "跟随系统"), nullptr},
    {"zh_CN", QT_TRANSLATE_NOOP("LanguageController", "简体中文"), "zh_CN"},
    {"zh_TW", QT_TRANSLATE_NOOP("LanguageController", "繁體中文"), "zh_TW"},
    {"en", QT_TRANSLATE_NOOP("LanguageController", "English"), "en"},
};

/// 系统 locale 是否属于繁体区（台湾 / 香港 / 澳门）
bool systemPrefersTraditionalChinese()
{
    const QLocale locale = QLocale::system();
    if (locale.language() != QLocale::Chinese)
        return false;

    switch (locale.territory()) {
    case QLocale::Taiwan:
    case QLocale::HongKong:
    case QLocale::Macau:
        return true;
    default:
        return false;
    }
}

/// 「跟随系统」推导出的 locale；非中英系统一律回落到简体源语言
QString localeFromSystem()
{
    switch (QLocale::system().language()) {
    case QLocale::Chinese:
        return QString::fromLatin1(systemPrefersTraditionalChinese() ? "zh_TW" : "zh_CN");
    case QLocale::English:
        return QStringLiteral("en");
    default:
        return QStringLiteral("zh_CN");
    }
}

} // namespace

const LanguageOption *optionTable(int &count)
{
    count = static_cast<int>(sizeof(kOptions) / sizeof(kOptions[0]));
    return kOptions;
}

const LanguageOption *findOption(const QString &value)
{
    int count = 0;
    const LanguageOption *options = optionTable(count);
    for (int i = 0; i < count; ++i) {
        if (value == QLatin1String(options[i].value))
            return &options[i];
    }
    return nullptr;
}

const LanguageOption &fallbackOption()
{
    // kOptions[1] 是简体中文
    return kOptions[1];
}

QString sourceLocale()
{
    return QStringLiteral("zh_CN");
}

QString localeFor(const LanguageOption &option)
{
    return option.locale ? QString::fromLatin1(option.locale) : localeFromSystem();
}

QString translatorResource(const QString &locale)
{
    return QStringLiteral(":/i18n/BinEasyTier_%1.qm").arg(locale);
}

} // namespace bineasytier::lang
