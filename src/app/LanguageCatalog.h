/**
 * @file LanguageCatalog.h
 * @brief 语言选项目录：取值表、显示名与 locale 推导的纯函数集合
 *
 * 语言取值（与 settings3.json 的 language 键一致）：
 * - system：跟随系统（zh_TW/zh_HK/zh_MO→繁體，English 系→English，其余含 zh_CN→简体源）
 * - zh_CN：简体中文（源语言，不安装翻译器）
 * - zh_TW：繁體中文
 * - en：English
 *
 * 新增语言只需在 LanguageCatalog.cpp 的选项表补一行，显示顺序即 QML 下拉框顺序。
 */
#pragma once

#include <QString>

namespace bineasytier::lang {

/** @brief 一条语言选项：设置值 / 显示名（QT_TRANSLATE_NOOP 上下文固定为 LanguageController）/ 对应 locale */
struct LanguageOption {
    const char *value;
    const char *label;
    const char *locale;
};

/** @brief 选项表（只读遍历用），未识别值不在其中 */
const LanguageOption *optionTable(int &count);

/** @brief 按设置值查选项；找不到返回 nullptr */
const LanguageOption *findOption(const QString &value);

/** @brief 未识别设置值的兜底项（简体中文，存储层已规范化，这里只作兜底） */
const LanguageOption &fallbackOption();

/** @brief 简体中文是源语言，不需要翻译器 */
QString sourceLocale();

/** @brief 解析选项的 locale；「跟随系统」按系统区域推导，非中英系统回落源语言 */
QString localeFor(const LanguageOption &option);

/** @brief 翻译资源路径，与 qt_add_translations（Qt 6.8）生成的 qrc alias 对齐 */
QString translatorResource(const QString &locale);

} // namespace bineasytier::lang
