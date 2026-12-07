/**
 * @file TranslatorInstaller.h
 * @brief QTranslator 生命周期管理：按 locale 装卸翻译器
 *
 * 只负责「卸旧装新」一件事：locale 为源语言（zh_CN）时卸掉翻译器即为正确状态；
 * 加载失败回退源语言并告警，不阻塞调用方。
 */
#pragma once

#include <QObject>
#include <QString>

class QTranslator;

namespace bineasytier::lang {

class TranslatorInstaller {
public:
    explicit TranslatorInstaller(QObject *translatorParent);

    TranslatorInstaller(const TranslatorInstaller &) = delete;
    TranslatorInstaller &operator=(const TranslatorInstaller &) = delete;

    ~TranslatorInstaller();

    /**
     * @brief 切换到指定 locale
     * @return 是否处于「已安装翻译器」状态（源语言为 false）
     */
    bool apply(const QString &locale);

private:
    void unload();

    QObject *m_parent = nullptr;
    QTranslator *m_translator = nullptr;
};

} // namespace bineasytier::lang
