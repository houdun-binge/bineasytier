/** @file TranslatorInstaller.cpp @brief QTranslator 装卸实现 */
#include "TranslatorInstaller.h"

#include "app/LanguageCatalog.h"

#include <QCoreApplication>
#include <QDebug>
#include <QTranslator>

namespace bineasytier::lang {

TranslatorInstaller::TranslatorInstaller(QObject *translatorParent)
    : m_parent(translatorParent)
{
}

TranslatorInstaller::~TranslatorInstaller()
{
    unload();
}

bool TranslatorInstaller::apply(const QString &locale)
{
    unload();

    // 简体中文是源语言：卸掉翻译器即为正确状态
    if (locale == sourceLocale())
        return false;

    auto *translator = new QTranslator(m_parent);
    if (!translator->load(translatorResource(locale))) {
        // qm 缺失时回退源语言，不阻塞启动；但失败必须可见，避免静默回归
        qWarning() << "LanguageController: 翻译资源加载失败，回退源语言"
                   << translatorResource(locale);
        translator->deleteLater();
        return false;
    }

    QCoreApplication::installTranslator(translator);
    m_translator = translator;
    return true;
}

void TranslatorInstaller::unload()
{
    if (!m_translator)
        return;

    QCoreApplication::removeTranslator(m_translator);
    m_translator->deleteLater();
    m_translator = nullptr;
}

} // namespace bineasytier::lang
