/** @file LanguageController.cpp @brief LanguageController 实现 */
#include "LanguageController.h"

#include "core/viewmodels/SettingsViewModel.h"

#include <QCoreApplication>
#include <QDebug>
#include <QLocale>
#include <QQmlApplicationEngine>
#include <QTranslator>

namespace {

/**
 * @brief 一条语言选项：设置值 / 显示名 / 对应 locale
 *
 * 三者放在同一行，语言清单只此一处；新增语言只需补一行，
 * 显示顺序即 QML 下拉框顺序。
 * locale 为 nullptr 表示「跟随系统」，需按 QLocale::system() 推导。
 */
struct LanguageOption {
    const char *value;
    const char *label;
    const char *locale;
};

constexpr LanguageOption kOptions[] = {
    {"system", QT_TRANSLATE_NOOP("LanguageController", "跟随系统"), nullptr},
    {"zh_CN", QT_TRANSLATE_NOOP("LanguageController", "简体中文"), "zh_CN"},
    {"zh_TW", QT_TRANSLATE_NOOP("LanguageController", "繁體中文"), "zh_TW"},
    {"en", QT_TRANSLATE_NOOP("LanguageController", "English"), "en"},
};

/// 简体中文是源语言，不需要翻译器
constexpr char kSourceLocale[] = "zh_CN";

/// 未识别的设置值一律按简体中文处理（存储层已规范化，这里只作兜底）
const LanguageOption &fallbackOption()
{
    return kOptions[1];
}

const LanguageOption *findOption(const QString &value)
{
    for (const LanguageOption &option : kOptions) {
        if (value == QLatin1String(option.value))
            return &option;
    }
    return nullptr;
}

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
        return QString::fromLatin1(systemPrefersTraditionalChinese() ? "zh_TW" : kSourceLocale);
    case QLocale::English:
        return QStringLiteral("en");
    default:
        return QString::fromLatin1(kSourceLocale);
    }
}

/// 翻译资源路径，与 qt_add_translations（Qt 6.8）生成的 qrc alias 对齐
QString translatorResource(const QString &locale)
{
    return QStringLiteral(":/i18n/BinEasyTier_%1.qm").arg(locale);
}

} // namespace

LanguageController::LanguageController(QQmlApplicationEngine *engine,
                                       SettingsViewModel *settingsViewModel,
                                       QObject *parent)
    : QObject(parent)
    , m_engine(engine)
    , m_settingsViewModel(settingsViewModel)
{
    // 构造时按持久化的语言安装翻译器（发生在 engine.load 之前，首帧即正确语言）
    adoptSetting(m_settingsViewModel ? m_settingsViewModel->language()
                                     : QString::fromLatin1(kOptions[0].value));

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
    for (const LanguageOption &option : kOptions) {
        options.append(QVariantMap{
            {QStringLiteral("value"), QString::fromLatin1(option.value)},
            {QStringLiteral("label"),
             QCoreApplication::translate("LanguageController", option.label)},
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
    const LanguageOption *matched = findOption(value);
    const LanguageOption &option = matched ? *matched : fallbackOption();
    const QString setting = QString::fromLatin1(option.value);
    const QString locale = option.locale ? QString::fromLatin1(option.locale) : localeFromSystem();

    // 设置与 locale 都没变则完全空转（例如外部重复写入同一值）
    if (setting == m_setting && locale == m_appliedLocale)
        return;

    installFor(locale);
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

void LanguageController::installFor(const QString &locale)
{
    if (m_translator) {
        QCoreApplication::removeTranslator(m_translator);
        m_translator->deleteLater();
        m_translator = nullptr;
    }

    // 简体中文是源语言：卸掉翻译器即为正确状态
    if (locale == QLatin1String(kSourceLocale))
        return;

    auto *translator = new QTranslator(this);
    if (!translator->load(translatorResource(locale))) {
        // qm 缺失时回退源语言，不阻塞启动；但失败必须可见，避免静默回归
        qWarning() << "LanguageController: 翻译资源加载失败，回退源语言"
                   << translatorResource(locale);
        translator->deleteLater();
        return;
    }

    QCoreApplication::installTranslator(translator);
    m_translator = translator;
}
